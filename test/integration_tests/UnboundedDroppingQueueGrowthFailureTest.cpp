#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/Attributes.h"
#include "quill/sinks/FileSink.h"

#include <chrono>
#include <cstddef>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <vector>

// ThreadSanitizer supplies its own global new/delete definitions, which cannot be replaced.
#if !QUILL_HAS_FEATURE(thread_sanitizer) && !defined(__SANITIZE_THREAD__)
namespace
{
// Only the calling thread's next nothrow allocation fails; backend allocations are unaffected.
thread_local bool fail_next_nothrow_allocation{false};
} // namespace

// An unbounded queue allocates the node it grows into with nothrow new. This executable replaces
// both nothrow forms, as the node is over-aligned on most platforms, to simulate a single failed
// growth without exhausting memory. Other test executables use their normal allocator.
void* operator new(std::size_t size, std::align_val_t alignment, std::nothrow_t const&) noexcept
{
  if (fail_next_nothrow_allocation)
  {
    fail_next_nothrow_allocation = false;
    return nullptr;
  }

  return ::operator new(size, alignment);
}

void* operator new(std::size_t size, std::nothrow_t const&) noexcept
{
  if (fail_next_nothrow_allocation)
  {
    fail_next_nothrow_allocation = false;
    return nullptr;
  }

  return ::operator new(size);
}

namespace
{
struct SmallQueueFrontendOptions : quill::FrontendOptions
{
  static constexpr quill::QueueType queue_type = quill::QueueType::UnboundedDropping;
  static constexpr size_t initial_queue_capacity = 4096;
};
} // namespace
#endif

TEST_CASE("unbounded_dropping_queue_growth_failure")
{
#if QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#else
  static constexpr char const* filename = "unbounded_dropping_queue_growth_failure.log";
  std::mutex notifications_mutex;
  std::vector<std::string> notifications;

  quill::BackendOptions backend_options;
  backend_options.error_notifier = [&notifications_mutex, &notifications](std::string const& message)
  {
    std::lock_guard<std::mutex> const lock{notifications_mutex};
    notifications.push_back(message);
  };

  quill::Backend::start(backend_options);

  using SmallQueueFrontend = quill::FrontendImpl<SmallQueueFrontendOptions>;
  quill::FileSinkConfig file_config;
  file_config.set_open_mode('w');
  auto sink = SmallQueueFrontend::create_or_get_sink<quill::FileSink>(filename, file_config);
  auto* logger =
    SmallQueueFrontend::create_or_get_logger("unbounded_dropping_queue_growth_failure_logger", sink,
                                             quill::PatternFormatterOptions{"%(message)%(mdc)"});

  // The first statement creates this thread's queue
  LOG_INFO(logger, "before the failed growth");
  logger->flush_log();

  // Larger than the whole queue, so it needs a bigger one, and allocating that one fails. The
  // event can then never be written to the current queue: it is dropped and
  // counted, and a control event must not be retried forever.
  std::string const oversized(3 * SmallQueueFrontendOptions::initial_queue_capacity, 'x');

  fail_next_nothrow_allocation = true;
  LOG_INFO(logger, "oversized {}", oversized);
  REQUIRE_FALSE(fail_next_nothrow_allocation);

  // An oversized MDC update also drops without changing the thread context.
  fail_next_nothrow_allocation = true;
  logger->set_mdc("key", oversized);
  REQUIRE_FALSE(fail_next_nothrow_allocation);

  // A dropped scope entry must not restore a context it never saved.
  logger->set_mdc("id", 7);
  {
    fail_next_nothrow_allocation = true;
    auto dropped = logger->scoped_mdc("key", oversized);
    REQUIRE_FALSE(fail_next_nothrow_allocation);
  }
  LOG_INFO(logger, "after the failed growth");
  logger->clear_mdc();
  logger->flush_log();

  auto const lines = quill::testing::file_contents(filename);
  REQUIRE_EQ(lines.size(), 2u);
  REQUIRE_EQ(lines.front(), "before the failed growth");
  REQUIRE_EQ(lines.back(), "after the failed growth [id: 7]");

  // The backend reports the drops while it is idle
  bool reported{false};

  for (int attempt = 0; (attempt < 500) && !reported; ++attempt)
  {
    {
      std::lock_guard<std::mutex> const lock{notifications_mutex};

      for (std::string const& notification : notifications)
      {
        if (notification.find("too large for the current queue") != std::string::npos)
        {
          reported = true;
        }
      }
    }

    if (!reported)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
  }

  REQUIRE(reported);

  #if !defined(QUILL_NO_EXCEPTIONS)
  // A long name needs no extra queue space. Fail the growth of a queue smaller than the flag record.
  auto* long_named_logger = SmallQueueFrontend::create_or_get_logger(oversized, sink);
  SmallQueueFrontend::shrink_thread_local_queue(32);
  fail_next_nothrow_allocation = true;
  REQUIRE_THROWS_AS(SmallQueueFrontend::remove_logger_blocking(long_named_logger), quill::QuillError);
  REQUIRE_FALSE(fail_next_nothrow_allocation);
  SmallQueueFrontend::remove_logger_blocking(long_named_logger);
  REQUIRE_EQ(SmallQueueFrontend::get_thread_local_queue_capacity(), 64u);
  #endif

  SmallQueueFrontend::remove_logger_blocking(logger);
  sink.reset();
  quill::Backend::stop();
  quill::testing::remove_file(filename);
#endif
}
