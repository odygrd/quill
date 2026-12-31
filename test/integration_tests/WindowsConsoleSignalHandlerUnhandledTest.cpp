#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/backend/ThreadUtilities.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <thread>

using namespace quill;

/***/
TEST_CASE("windows_console_signal_handler_returns_false_when_unhandled")
{
#if defined(_WIN32)
  // Stores how many records it had written when it was last flushed explicitly
  class PendingConsoleSink final : public Sink
  {
  public:
    void write_log(LogRecord const&) override { ++write_count; }
    void flush_sink(SinkFlushReason reason) override
    {
      if (reason == SinkFlushReason::Explicit)
      {
        flushed_write_count.store(write_count);
      }
    }

    std::atomic<size_t> flushed_write_count{0};
    size_t write_count{0};
  };

  // The backend thread does not poll before the first flush request, so the record of the logger
  // being removed is still queued when the handler runs
  auto& flush_context = detail::SignalHandlerFlushContext::instance();
  uint64_t const requests_before_start = flush_context.flush_requests.load();
  std::atomic<bool> hold_poll{true};

  BackendOptions options;
  options.signal_handler_excluded_logger_substrings = {"excluded"};
  options.backend_worker_on_poll_begin = [&]()
  {
    while (hold_poll.load() && (flush_context.flush_requests.load() == requests_before_start))
    {
      std::this_thread::yield();
    }
  };
  Backend::start(options, SignalHandlerOptions{});

  // With only a logger being removed, the backend writes its last record and flushes, and the
  // event passes on to the next console handler: no logger is left for the message
  auto removed_sink =
    Frontend::create_or_get_sink<PendingConsoleSink>("windows_console_signal_removed_sink");
  auto* removed_logger = Frontend::create_or_get_logger("windows_console_signal_removed_logger", removed_sink);
  LOG_ERROR(removed_logger, "Queued before removal");
  Frontend::remove_logger(removed_logger);

  CHECK_EQ(detail::on_console_signal(CTRL_BREAK_EVENT), FALSE);
  CHECK_EQ(removed_sink->flushed_write_count.load(), 1u);
  hold_poll.store(false);

  // With only an excluded logger, the backend writes its record and flushes, and the event passes on
  auto excluded_sink =
    Frontend::create_or_get_sink<PendingConsoleSink>("windows_console_signal_excluded_sink");
  auto* excluded_logger =
    Frontend::create_or_get_logger("windows_console_signal_excluded_logger", excluded_sink);
  LOG_ERROR(excluded_logger, "Queued with an excluded logger");

  CHECK_EQ(detail::on_console_signal(CTRL_C_EVENT), FALSE);
  CHECK_EQ(excluded_sink->flushed_write_count.load(), 1u);

  // The console window is closed
  LOG_ERROR(excluded_logger, "Queued before the window is closed");

  CHECK_EQ(detail::on_console_signal(CTRL_CLOSE_EVENT), FALSE);
  CHECK_EQ(excluded_sink->flushed_write_count.load(), 2u);

  Backend::stop();
  CHECK_FALSE(Backend::is_running());

  // A backend thread that is not running does not serve the request, and the event passes on
  auto& ctx = detail::SignalHandlerContext::instance();
  uint32_t const previous_backend_thread_id = ctx.backend_thread_id.load();
  uint32_t const current_thread_id = detail::get_thread_id();
  uint32_t const different_backend_thread_id =
    (current_thread_id == std::numeric_limits<uint32_t>::max()) ? (current_thread_id - 1u)
                                                                : (current_thread_id + 1u);

  ctx.backend_thread_id.store(different_backend_thread_id);

  CHECK_EQ(detail::on_console_signal(CTRL_C_EVENT), FALSE);
  CHECK_EQ(detail::on_console_signal(CTRL_CLOSE_EVENT), FALSE);

  ctx.backend_thread_id.store(previous_backend_thread_id);
#else
  return;
#endif
}
