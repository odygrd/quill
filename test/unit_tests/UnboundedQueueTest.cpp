#include "doctest/doctest.h"
#include "quill/core/FrontendOptions.h"

#include "quill/core/UnboundedSPSCQueue.h"
#include <cstring>
#include <thread>
#include <vector>

TEST_SUITE_BEGIN("UnboundedQueue");

using namespace quill::detail;

TEST_CASE("unbounded_queue_shrink")
{
  constexpr size_t CHUNK{256};
  constexpr size_t INITIAL_SIZE{1024};

  UnboundedSPSCQueue buffer{INITIAL_SIZE, quill::FrontendOptions::unbounded_queue_max_capacity};
  REQUIRE_EQ(buffer.producer_capacity(), INITIAL_SIZE);

  // This queue will grow as we request 5 * 256
  for (uint32_t i = 0; i < 5; ++i)
  {
    auto* write_buffer = buffer.prepare_write(CHUNK);

    REQUIRE(write_buffer);
    buffer.finish_write(CHUNK);
    buffer.commit_write();
  }

  // The byte counts include every node of the queue
  REQUIRE_EQ(buffer.bytes_written(), 5 * CHUNK);
  REQUIRE_EQ(buffer.bytes_read(), 0);

  {
    UnboundedSPSCQueue::ReadResult res = buffer.prepare_read();
    REQUIRE(res.read_pos);
    buffer.finish_read(INITIAL_SIZE);
    buffer.commit_read();
  }

  REQUIRE_EQ(buffer.bytes_read(), INITIAL_SIZE);

  {
    // Now read again the next part from the allocated queue
    UnboundedSPSCQueue::ReadResult res = buffer.prepare_read();
    REQUIRE(res.read_pos);
    REQUIRE(res.allocation);
    REQUIRE_EQ(res.previous_capacity, INITIAL_SIZE);
    REQUIRE_EQ(res.new_capacity, INITIAL_SIZE * 2);
    buffer.finish_read(CHUNK);
    buffer.commit_read();
  }

  REQUIRE_EQ(buffer.bytes_written(), 5 * CHUNK);
  REQUIRE_EQ(buffer.bytes_read(), 5 * CHUNK);

  // Shrink the queue
  REQUIRE_EQ(buffer.producer_capacity(), INITIAL_SIZE * 2);
  buffer.shrink(INITIAL_SIZE);
  REQUIRE_EQ(buffer.producer_capacity(), INITIAL_SIZE);

  {
    // On next read we should see the new queue - old is gone
    UnboundedSPSCQueue::ReadResult res = buffer.prepare_read();
    REQUIRE_EQ(res.read_pos, nullptr);
    REQUIRE(res.allocation);
    REQUIRE_EQ(res.previous_capacity, INITIAL_SIZE * 2);
    REQUIRE_EQ(res.new_capacity, INITIAL_SIZE);
    // Note: finish_read()/commit_read() must not be called after a prepare_read() that returned
    // no data; it would publish a reader position ahead of the writer position
  }

  REQUIRE_EQ(buffer.bytes_written(), 5 * CHUNK);
  REQUIRE_EQ(buffer.bytes_read(), 5 * CHUNK);

  // Both requests round to one byte, so the reader should switch nodes only once.
  buffer.shrink(0);
  buffer.shrink(0);

  auto const result = buffer.prepare_read();
  REQUIRE(result.allocation);
  REQUIRE_EQ(result.new_capacity, 1u);
  REQUIRE(buffer.empty());
}

TEST_CASE("unbounded_queue_allocation_within_limit")
{
  UnboundedSPSCQueue buffer{1024, std::numeric_limits<uint32_t>::max()};

  static constexpr size_t two_mb = 2u * 1024u * 1024u;

  // Attempt to allocate a buffer size that exceeds the default limit,
  // ensuring that allocation within configurable bounds does not throw.
  auto* write_buffer = buffer.prepare_write(2 * two_mb);
  REQUIRE(write_buffer);
  REQUIRE_EQ(buffer.producer_capacity(), 2 * two_mb);
}

TEST_CASE("unbounded_queue_rounds_max_capacity")
{
  UnboundedSPSCQueue buffer{1024, 3000};

  auto* write_buffer = buffer.prepare_write(2500);
  REQUIRE(write_buffer);
  REQUIRE_EQ(buffer.producer_capacity(), 4096);
}

TEST_CASE("unbounded_queue_allocation_exceeds_limit")
{
  constexpr static uint64_t two_mb = 2u * 1024u * 1024u;

  UnboundedSPSCQueue buffer{1024, two_mb};

#if !defined(QUILL_NO_EXCEPTIONS)
  // Attempt to allocate a buffer size that exceeds the specified capacity,
  // which should trigger an exception.
  auto func = [&buffer]()
  {
    auto* write_buffer_z = buffer.prepare_write(2 * two_mb);
    return write_buffer_z;
  };

  REQUIRE_THROWS_AS(func(), quill::QuillError);
#endif
  REQUIRE_EQ(buffer.producer_capacity(), 1024);
}

TEST_CASE("unbounded_queue_record_beyond_doubling_range_exceeds_limit")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  // Doubling the capacity up to this size overflows, as for a record over 2 GiB on a 32-bit
  // system. It is larger than the maximum capacity, so it is rejected without growing the queue
  UnboundedSPSCQueue buffer{1024, 2u * 1024u * 1024u};
  size_t const message_size = (SIZE_MAX / 2u) + 2u;

  REQUIRE_THROWS_AS((void)buffer.prepare_write(message_size), quill::QuillError);
  REQUIRE_EQ(buffer.producer_capacity(), 1024);

  // The queue is still usable
  std::byte* const write_buffer = buffer.prepare_write(64);
  REQUIRE_NE(write_buffer, nullptr);
  write_buffer[0] = std::byte{42};
  buffer.finish_and_commit_write(64);

  UnboundedSPSCQueue::ReadResult const res = buffer.prepare_read();
  REQUIRE_EQ(res.read_pos, write_buffer);
  REQUIRE_EQ(std::to_integer<int>(res.read_pos[0]), 42);
  buffer.finish_read(64);
  buffer.commit_read();
  REQUIRE(buffer.empty());
#endif
}

TEST_CASE("unbounded_queue_failed_growth_returns_nullptr")
{
  if constexpr (sizeof(size_t) >= 8)
  {
    // The next node needs 2^47 bytes of address space (twice its capacity), which no process can
    // map. Growth must fail like reaching the maximum capacity instead of throwing.
    UnboundedSPSCQueue buffer{1024, size_t{1} << 62u};
    size_t const message_size = (size_t{1} << 45u) + 1u;

    REQUIRE_EQ(buffer.prepare_write(message_size), nullptr);
    REQUIRE_EQ(buffer.producer_capacity(), 1024);

    // The current node is still usable
    std::byte* write_buffer = buffer.prepare_write(64);
    REQUIRE_NE(write_buffer, nullptr);
    buffer.finish_and_commit_write(64);
    REQUIRE_FALSE(buffer.empty());
  }
}

TEST_CASE("unbounded_queue_cached_reservation_across_nodes")
{
  // What a log statement does: a cached reservation and, when that fails, prepare_write(), which
  // reloads the read position and moves the producer to a larger node if the queue is still full.
  // Every record holds its sequence number.
  static constexpr size_t record_size{64};
  constexpr size_t initial_capacity{1024};
  constexpr uint32_t record_count{200};

  UnboundedSPSCQueue buffer{initial_capacity, quill::FrontendOptions::unbounded_queue_max_capacity};

  auto write_record = [&buffer](uint32_t sequence)
  {
    std::byte* write_buffer = buffer.prepare_write_reserve_cached(record_size).write_buffer;

    if (write_buffer == nullptr)
    {
      write_buffer = buffer.prepare_write(record_size);
    }

    REQUIRE_NE(write_buffer, nullptr);
    std::memcpy(write_buffer, &sequence, sizeof(sequence));
    buffer.finish_and_commit_write(record_size);
  };

  auto read_record = [&buffer]()
  {
    UnboundedSPSCQueue::ReadResult const res = buffer.prepare_read();
    REQUIRE_NE(res.read_pos, nullptr);

    uint32_t sequence;
    std::memcpy(&sequence, res.read_pos, sizeof(sequence));

    buffer.finish_read(record_size);
    buffer.commit_read();
    return sequence;
  };

  // Nothing is read, so the producer moves to nodes of 2048, 4096 and 8192 bytes
  for (uint32_t i = 0; i < record_count; ++i)
  {
    write_record(i);
    // Repeated counts include new writes to the last node and any nodes added after it.
    REQUIRE_EQ(buffer.bytes_written(), (i + 1u) * record_size);
  }

  REQUIRE_EQ(buffer.producer_capacity(), 8 * initial_capacity);

  for (uint32_t i = 0; i < record_count; ++i)
  {
    REQUIRE_EQ(read_record(), i);
  }

  REQUIRE(buffer.empty());
  REQUIRE_EQ(buffer.bytes_read(), record_count * record_size);

  // The reader keeps up now: the producer goes around its node several times without growing.
  // Each time the cached read limit is reached, prepare_write() finds the space the reader freed.
  for (uint32_t i = 0; i < 4 * record_count; ++i)
  {
    write_record(i);
    REQUIRE_EQ(read_record(), i);
  }

  REQUIRE(buffer.empty());
  REQUIRE_EQ(buffer.producer_capacity(), 8 * initial_capacity);
  REQUIRE_EQ(buffer.bytes_written(), 5 * record_count * record_size);
  REQUIRE_EQ(buffer.bytes_read(), 5 * record_count * record_size);

  // After shrinking, the next lap must wrap at the new capacity and use the new storage.
  buffer.shrink(initial_capacity);
  for (uint32_t i = 0; i < 2 * initial_capacity / record_size; ++i)
  {
    write_record(i);
    REQUIRE_EQ(read_record(), i);
  }
  REQUIRE_EQ(buffer.producer_capacity(), initial_capacity);
  REQUIRE(buffer.empty());
}

TEST_CASE("unbounded_queue_read_write_multithreaded_plain_ints")
{
  UnboundedSPSCQueue buffer{1024, quill::FrontendOptions::unbounded_queue_max_capacity};

  std::thread producer_thread(
    [&buffer]()
    {
      for (uint32_t wrap_cnt = 0; wrap_cnt < 20; ++wrap_cnt)
      {
        for (uint32_t i = 0; i < 8192; ++i)
        {
          auto* write_buffer = buffer.prepare_write(sizeof(uint32_t));

          while (!write_buffer)
          {
            std::this_thread::sleep_for(std::chrono::microseconds{2});

            write_buffer = buffer.prepare_write(sizeof(uint32_t));
          }

          std::memcpy(write_buffer, &i, sizeof(uint32_t));
          buffer.finish_write(sizeof(uint32_t));
          buffer.commit_write();
        }
      }
    });

  // Delay creating the consumer thread
  std::this_thread::sleep_for(std::chrono::milliseconds{300});

  std::thread consumer_thread(
    [&buffer]()
    {
      for (uint32_t wrap_cnt = 0; wrap_cnt < 20; ++wrap_cnt)
      {
        for (uint32_t i = 0; i < 8192; ++i)
        {
          auto read_result = buffer.prepare_read();
          while (!read_result.read_pos)
          {
            std::this_thread::sleep_for(std::chrono::microseconds{2});
            read_result = buffer.prepare_read();
          }

          auto const value = reinterpret_cast<uint32_t const*>(read_result.read_pos);
          REQUIRE_EQ(*value, i);
          buffer.finish_read(sizeof(uint32_t));
          buffer.commit_read();
        }
      }
    });

  producer_thread.join();
  consumer_thread.join();
  REQUIRE(buffer.empty());
  // The consumer has already deleted earlier nodes before the first count.
  REQUIRE_EQ(buffer.bytes_written(), buffer.bytes_read());
}

TEST_SUITE_END();
