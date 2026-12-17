#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/StringRef.h"
#include "quill/bundled/fmt/format.h"
#include "quill/core/Attributes.h"
#include "quill/core/LoggerBase.h"
#include "quill/sinks/Sink.h"
#include "quill/std/Vector.h"

#include <cstddef>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// ThreadSanitizer supplies its own global new/delete definitions, which cannot be replaced.
// The test also skips the MSVC debug STL because allocating container proxies can terminate.
#if !defined(QUILL_NO_EXCEPTIONS) && !QUILL_HAS_FEATURE(thread_sanitizer) &&                       \
  !defined(__SANITIZE_THREAD__) && (!defined(_ITERATOR_DEBUG_LEVEL) || (_ITERATOR_DEBUG_LEVEL == 0))
namespace
{
// Only the calling thread's next allocation fails; producer allocations are unaffected.
thread_local bool fail_next_allocation{false};

// Set to fail the first allocation that follows the formatting of a payload
bool fail_allocation_after_payload_format{false};

// Set to fail the next allocation of a FailingAllocator
bool fail_next_failing_allocator_allocation{false};

/** Fails an allocation on request, to make the decoder of a std::vector throw */
template <typename T>
struct FailingAllocator
{
  using value_type = T;

  FailingAllocator() = default;

  template <typename U>
  FailingAllocator(FailingAllocator<U> const&) noexcept
  {
  }

  T* allocate(std::size_t count)
  {
    if (fail_next_failing_allocator_allocation)
    {
      fail_next_failing_allocator_allocation = false;
      throw std::bad_alloc{};
    }

    return std::allocator<T>{}.allocate(count);
  }

  void deallocate(T* memory, std::size_t count) noexcept
  {
    std::allocator<T>{}.deallocate(memory, count);
  }

  template <typename U>
  bool operator==(FailingAllocator<U> const&) const noexcept
  {
    return true;
  }

  template <typename U>
  bool operator!=(FailingAllocator<U> const&) const noexcept
  {
    return false;
  }
};

/** Owns heap memory and can only be copied */
struct CopyOnlyPayload
{
  explicit CopyOnlyPayload(std::string value) : text(std::move(value)) { ++live_count; }
  CopyOnlyPayload(CopyOnlyPayload const& other) : text(other.text) { ++live_count; }
  CopyOnlyPayload(CopyOnlyPayload&&) = delete;
  CopyOnlyPayload& operator=(CopyOnlyPayload const&) = delete;
  CopyOnlyPayload& operator=(CopyOnlyPayload&&) = delete;
  ~CopyOnlyPayload() { --live_count; }

  std::string text;
  static int live_count;
};

int CopyOnlyPayload::live_count{0};

/** Owns heap memory and can be moved */
struct MovablePayload
{
  explicit MovablePayload(std::string value) : text(std::move(value)) { ++live_count; }
  MovablePayload(MovablePayload&& other) noexcept : text(std::move(other.text)) { ++live_count; }
  MovablePayload(MovablePayload const&) = delete;
  MovablePayload& operator=(MovablePayload const&) = delete;
  MovablePayload& operator=(MovablePayload&&) = delete;
  ~MovablePayload() { --live_count; }

  std::string text;
  static int live_count;
};

int MovablePayload::live_count{0};

/** Owns heap memory and has no formatter: it is formatted through its conversion to std::string */
struct TextPayload
{
  explicit TextPayload(std::string value) : text(std::move(value)) { ++live_count; }
  TextPayload(TextPayload&& other) noexcept : text(std::move(other.text)) { ++live_count; }
  TextPayload(TextPayload const&) = delete;
  TextPayload& operator=(TextPayload const&) = delete;
  TextPayload& operator=(TextPayload&&) = delete;
  ~TextPayload() { --live_count; }

  operator std::string() const { return text; }

  std::string text;
  static int live_count;
};

int TextPayload::live_count{0};

/** Owns heap memory and has no formatter: it is formatted as the number that format_as() returns */
struct NumberPayload
{
  explicit NumberPayload(int value) : numbers(64, value) { ++live_count; }
  NumberPayload(NumberPayload&& other) noexcept : numbers(std::move(other.numbers))
  {
    ++live_count;
  }
  NumberPayload(NumberPayload const&) = delete;
  NumberPayload& operator=(NumberPayload const&) = delete;
  NumberPayload& operator=(NumberPayload&&) = delete;
  ~NumberPayload() { --live_count; }

  std::vector<int> numbers;
  static int live_count;
};

int NumberPayload::live_count{0};

int format_as(NumberPayload const& payload) { return payload.numbers.front(); }

/** Formats the text of a payload, and fails the allocation that follows when the test asks for it */
template <typename TPayload>
auto format_payload(TPayload const& payload, fmtquill::format_context& ctx)
{
  auto out = fmtquill::format_to(ctx.out(), "{}", payload.text);

  if (fail_allocation_after_payload_format)
  {
    fail_allocation_after_payload_format = false;
    fail_next_allocation = true;
  }

  return out;
}
} // namespace

template <>
struct fmtquill::formatter<CopyOnlyPayload>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(CopyOnlyPayload const& payload, format_context& ctx) const
  {
    return format_payload(payload, ctx);
  }
};

template <>
struct quill::Codec<CopyOnlyPayload> : quill::DeferredFormatCodec<CopyOnlyPayload>
{
};

template <>
struct fmtquill::formatter<MovablePayload>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(MovablePayload const& payload, format_context& ctx) const
  {
    return format_payload(payload, ctx);
  }
};

template <>
struct quill::Codec<MovablePayload> : quill::DeferredFormatCodec<MovablePayload>
{
};

template <>
struct quill::Codec<TextPayload> : quill::DeferredFormatCodec<TextPayload>
{
};

template <>
struct quill::Codec<NumberPayload> : quill::DeferredFormatCodec<NumberPayload>
{
};

/** Its decoder always throws, as a custom decoder with a bug could */
struct DecodeFailure
{
};

template <>
struct quill::Codec<DecodeFailure>
{
  static size_t compute_encoded_size(quill::SizeCacheVector&, DecodeFailure) noexcept { return 0; }
  static void encode(std::byte*&, quill::SizeCacheVector const&, uint32_t&, DecodeFailure) noexcept
  {
  }
  static void decode_and_store_arg(std::byte*&, quill::DynamicFormatArgStore*)
  {
    throw std::runtime_error{"decode failed"};
  }
};

  #if !defined(__CUDA_ARCH__)
// This executable replaces global operator new to simulate a single allocation failure
// without exhausting memory. Other test executables use their normal allocator.
// nvcc compiles it for the device as well, where it cannot throw, hence the check above
void* operator new(std::size_t size)
{
  if (fail_next_allocation)
  {
    // Consume the flag before throwing so error reporting and the next poll can allocate.
    fail_next_allocation = false;
    throw std::bad_alloc{};
  }

  return ::operator new(size, std::align_val_t{alignof(std::max_align_t)});
}

void operator delete(void* memory) noexcept
{
  ::operator delete(memory, std::align_val_t{alignof(std::max_align_t)});
}
void operator delete(void* memory, std::size_t) noexcept
{
  ::operator delete(memory, std::align_val_t{alignof(std::max_align_t)});
}
  #endif
#endif

TEST_CASE("backend_decode_failure_drops_the_record")
{
#if defined(QUILL_NO_EXCEPTIONS) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#elif defined(_ITERATOR_DEBUG_LEVEL) && (_ITERATOR_DEBUG_LEVEL > 0)
  // The MSVC debug STL allocates container proxies inside noexcept moves, where an injected
  // bad_alloc terminates the process before it can reach the backend's error handling
  return;
#else
  class CapturingSink : public quill::Sink
  {
  public:
    void write_log(quill::LogRecord const& record) override
    {
      messages.emplace_back(record.log_message);
      mdcs.emplace_back(record.mdc);

      if (record.named_args)
      {
        for (auto const& named_arg : *record.named_args)
        {
          named_args.emplace_back(named_arg.first + "=" + named_arg.second);
        }
      }
    }
    void flush_sink(quill::SinkFlushReason) override {}
    std::vector<std::string> messages;
    std::vector<std::string> mdcs;
    std::vector<std::string> named_args;
  };

  size_t errors{0};
  quill::BackendOptions options;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  // A buffer of four events, so that the named arguments below reuse the ones of earlier events
  options.transit_event_buffer_initial_capacity = 4;
  options.error_notifier = [&errors](std::string const&) { ++errors; };
  auto* worker = quill::Backend::acquire_manual_backend_worker();
  worker->init(options);

  auto sink = quill::Frontend::create_or_get_sink<CapturingSink>("decode_allocation_failure_sink");
  auto* logger = quill::Frontend::create_or_get_logger("decode_allocation_failure_logger", sink);
  // Logs through the slow path of log_statement()
  auto* system_clock_logger = quill::Frontend::create_or_get_logger(
    "decode_allocation_failure_system_clock_logger", sink, quill::PatternFormatterOptions{},
    quill::ClockSource::system());

  // Discover this thread's context and grow the backend's scratch buffers
  LOG_INFO(logger, "warmup {} {}", 1, 2);
  worker->poll();
  sink->messages.clear();

  // poll() discovering a new frontend thread must report an allocation failure instead of
  // letting it escape to the caller
  std::thread producer([logger]() { LOG_INFO(logger, "from another thread"); });
  producer.join();
  fail_next_allocation = true;
  worker->poll();
  CHECK_EQ(errors, 1u);
  worker->poll();
  REQUIRE_EQ(sink->messages.size(), 1u);
  CHECK_EQ(sink->messages[0], "from another thread");
  sink->messages.clear();

  // A record whose decoding fails, here to grow the argument store for more arguments than any
  // earlier record, is skipped and reported, and the records around it are written. A record of
  // built-in arguments stores no size: the decoder steps over its arguments again, here also over
  // the strings after the argument that failed
  std::string const text{"text"};
  LOG_INFO(logger, "before failure");
  LOG_INFO(logger, "{} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {}", 1, 2, 3, 4, 5, 6, 7,
           8, 9, 10, 11, 12, 13, 14, 15, 16, 17, quill::utility::StringRef{"ref"}, text, "c string");
  LOG_INFO(logger, "after failure {}", 42);
  fail_next_allocation = true;
  worker->poll();

  REQUIRE_FALSE(fail_next_allocation);
  REQUIRE_EQ(sink->messages.size(), 2u);
  CHECK_EQ(sink->messages[0], "before failure");
  CHECK_EQ(sink->messages[1], "after failure 42");
  sink->messages.clear();

  // The record of a vector stores its size and is skipped the same way
  std::vector<int> const values{7, 8, 9};
  LOG_INFO(logger, "before failure");
  LOG_INFO(logger, "id={} values={}", 42, values);
  LOG_INFO(logger, "after failure {}", 43);
  fail_next_allocation = true;
  worker->poll();

  REQUIRE_EQ(sink->messages.size(), 2u);
  CHECK_EQ(sink->messages[0], "before failure");
  CHECK_EQ(sink->messages[1], "after failure 43");
  sink->messages.clear();

  // A failure before the arguments of a record are decoded, here to copy its runtime metadata,
  // leaves the record to be read again on the next poll. Its metadata and arguments share the
  // size cache, which the C string reads after the size of the vector's arguments
  std::string const function(64, 'f');
  LOG_RUNTIME_METADATA_DEEP(logger, quill::LogLevel::Info, "parse.cpp", 1u, function.data(), "",
                            "values={} {}", values, "c string");
  fail_next_allocation = true;
  worker->poll_one();
  REQUIRE_FALSE(fail_next_allocation);
  REQUIRE(sink->messages.empty());
  worker->poll();

  REQUIRE_EQ(sink->messages.size(), 1u);
  CHECK_EQ(sink->messages[0], "values=[7, 8, 9] c string");
  sink->messages.clear();

  // A decoder that always throws does not stop the thread's logging, also with runtime metadata.
  // The notifier suppresses the repeated error
  size_t const errors_before_decode_failure = errors;
  LOG_INFO(logger, "bad {}", DecodeFailure{});
  LOG_RUNTIME_METADATA_HYBRID(logger, quill::LogLevel::Info, "parse.cpp", 1u, "parse", "",
                              "bad {} {}", values, DecodeFailure{});
  LOG_RUNTIME_METADATA_DEEP(logger, quill::LogLevel::Info, "parse.cpp", 1u, function.data(), "",
                            "bad {} {}", values, DecodeFailure{});
  LOG_RUNTIME_METADATA_SHALLOW(logger, quill::LogLevel::Info, "parse.cpp", 1u, "parse", "",
                               "bad {} {}", values, DecodeFailure{});
  quill::info(logger, "bad {} {}", values, DecodeFailure{});
  quill::info(logger, quill::Tags{"tag"}, "bad {} {}", values, DecodeFailure{});
  LOG_INFO(system_clock_logger, "bad {} {}", values, DecodeFailure{});
  logger->set_mdc("request", DecodeFailure{});
  LOG_INFO(logger, "after decode failure");
  worker->poll();

  CHECK_EQ(errors, errors_before_decode_failure + 1u);
  REQUIRE_EQ(sink->messages.size(), 1u);
  CHECK_EQ(sink->messages[0], "after decode failure");
  sink->messages.clear();

  // Give each transit event of the buffer its named arguments, with values that need no allocation
  auto const log_order = [logger](int id, std::string const& user)
  { LOG_INFO(logger, "order {id} from {user}", id, user); };

  for (int id = 0; id < 4; ++id)
  {
    log_order(id, "short");
    worker->poll();
  }

  sink->messages.clear();
  sink->named_args.clear();

  // The value of `user` now needs an allocation. A failure leaves that value empty and the message
  // is formatted from the arguments. The record is not decoded again: a value that never gets its
  // memory would hold up the records behind it
  std::string const user(40, 'u');
  log_order(51, user);
  log_order(52, "short");
  fail_next_allocation = true;
  worker->poll();

  REQUIRE_FALSE(fail_next_allocation);
  REQUIRE_EQ(sink->messages.size(), 2u);
  CHECK_EQ(sink->messages[0], "order 51 from " + user);
  CHECK_EQ(sink->messages[1], "order 52 from short");
  REQUIRE_EQ(sink->named_args.size(), 4u);
  CHECK_EQ(sink->named_args[0], "id=51");
  CHECK_EQ(sink->named_args[1], "user=");
  CHECK_EQ(sink->named_args[2], "id=52");
  CHECK_EQ(sink->named_args[3], "user=short");
  sink->messages.clear();
  sink->named_args.clear();

  // A value with non-printable characters is sanitized into a longer string. That is the first
  // allocation of the poll below, as the short message and value need none before they are
  // sanitized. A failure leaves the value empty, and the record is not decoded again
  auto const log_tag = [logger](std::string const& tag) { LOG_INFO(logger, "{tag}", tag); };
  log_tag("warmup");
  worker->poll();
  sink->messages.clear();
  sink->named_args.clear();

  std::string const control_characters(10, '\x01');
  log_tag(control_characters);
  log_order(53, "short");
  fail_next_allocation = true;
  worker->poll();

  REQUIRE_FALSE(fail_next_allocation);
  REQUIRE_EQ(sink->messages.size(), 2u);
  CHECK_EQ(sink->messages[0], R"(\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01)");
  CHECK_EQ(sink->messages[1], "order 53 from short");
  REQUIRE_EQ(sink->named_args.size(), 3u);
  CHECK_EQ(sink->named_args[0], "tag=");
  CHECK_EQ(sink->named_args[1], "id=53");
  CHECK_EQ(sink->named_args[2], "user=short");
  sink->messages.clear();

  // A statement that is new to the backend needs memory for the template of its named arguments.
  // When there is none, the record is written with the error in place of its message, and
  // without the named arguments that its transit event has kept from an earlier record
  auto const log_thing = [logger](std::string const& thing)
  { LOG_INFO(logger, "one {thing}", thing); };
  sink->named_args.clear();
  log_thing("x");
  fail_next_allocation = true;
  worker->poll();

  REQUIRE_FALSE(fail_next_allocation);
  REQUIRE_EQ(sink->messages.size(), 1u);
  CHECK_EQ(sink->messages[0].rfind("[Could not format log statement. message: \"one {thing}\"", 0), 0u);
  CHECK(sink->named_args.empty());
  sink->messages.clear();

  // Named arguments already allocated ExtraData in every slot of this thread's buffer.
  // On a fresh thread, attaching the shared MDC snapshot needs that allocation after
  // formatting the payload. A failure must not decode or destroy the payload twice.
  sink->mdcs.clear();
  std::thread mdc_producer(
    [logger]()
    {
      logger->set_mdc("request", 42);
      CopyOnlyPayload const payload{std::string(64, 'p')};
      LOG_INFO(logger, "payload {}", payload);
      LOG_INFO(logger, "after payload");
    });
  mdc_producer.join();
  REQUIRE_EQ(CopyOnlyPayload::live_count, 1);

  fail_allocation_after_payload_format = true;
  worker->poll();

  REQUIRE_FALSE(fail_allocation_after_payload_format);
  REQUIRE_FALSE(fail_next_allocation);
  REQUIRE_EQ(sink->messages.size(), 2u);
  CHECK_EQ(sink->messages[0].rfind("[Could not format log statement. message: \"payload {}\"", 0), 0u);
  CHECK_EQ(sink->messages[1], "after payload");
  REQUIRE_EQ(sink->mdcs.size(), 2u);
  CHECK(sink->mdcs[0].empty());
  CHECK_EQ(sink->mdcs[1], " [request: 42]");
  CHECK_EQ(CopyOnlyPayload::live_count, 0);
  sink->messages.clear();

  // The decoder of the vector throws after the decoder of the CopyOnlyPayload. The record is
  // skipped and the payload, already decoded, is destroyed in the queue
  {
    CopyOnlyPayload const payload{std::string(64, 'q')};
    std::vector<int, FailingAllocator<int>> const numbers{1, 2, 3};
    LOG_INFO(logger, "payload {} numbers {}", payload, numbers);
    LOG_INFO(logger, "after payload");
    fail_next_failing_allocator_allocation = true;
    worker->poll();
    REQUIRE_FALSE(fail_next_failing_allocator_allocation);
    CHECK_EQ(CopyOnlyPayload::live_count, 1);
  }

  REQUIRE_EQ(sink->messages.size(), 1u);
  CHECK_EQ(sink->messages[0], "after payload");
  CHECK_EQ(CopyOnlyPayload::live_count, 0);
  sink->messages.clear();

  // Objects without a formatter of their own are destroyed as well: one that is formatted
  // through its conversion to std::string, and one that format_as() maps to a number
  {
    std::vector<int, FailingAllocator<int>> const numbers{1, 2, 3};
    LOG_INFO(logger, "payload {} text {} number {} numbers {}", MovablePayload{std::string(64, 'm')},
             TextPayload{std::string(64, 't')}, NumberPayload{42}, numbers);
    fail_next_failing_allocator_allocation = true;
    worker->poll();
    REQUIRE_FALSE(fail_next_failing_allocator_allocation);
  }

  CHECK(sink->messages.empty());
  CHECK_EQ(MovablePayload::live_count, 0);
  CHECK_EQ(TextPayload::live_count, 0);
  CHECK_EQ(NumberPayload::live_count, 0);
  sink->mdcs.clear();

  // Keeping an MDC field allocates after its value was decoded. When that fails the request is
  // skipped, and the payload is destroyed
  logger->set_mdc("payload", MovablePayload{"mdc value"});
  fail_allocation_after_payload_format = true;
  worker->poll();
  REQUIRE_FALSE(fail_allocation_after_payload_format);
  REQUIRE_FALSE(fail_next_allocation);

  LOG_INFO(logger, "with mdc");
  worker->poll();

  REQUIRE_EQ(sink->mdcs.size(), 1u);
  CHECK_EQ(sink->mdcs[0].find("payload: mdc value"), std::string::npos);
  CHECK_EQ(MovablePayload::live_count, 0);

  // shutdown() reports an allocation failure of its final drain, here while it discovers a new
  // frontend thread, and still stops the worker
  std::thread late_producer([logger]() { LOG_INFO(logger, "from a late thread"); });
  late_producer.join();

  fail_next_allocation = true;
  worker->shutdown();

  REQUIRE_FALSE(fail_next_allocation);
  REQUIRE_FALSE(quill::detail::LoggerBase::is_backend_running());

  quill::Frontend::remove_logger(logger);
  quill::Frontend::remove_logger(system_clock_logger);
#endif
}
