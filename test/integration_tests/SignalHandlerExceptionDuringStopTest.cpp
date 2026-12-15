#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/Logger.h"
#include "quill/backend/SignalHandler.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <thread>

using namespace quill;

#if defined(_WIN32)
namespace
{
std::atomic<int> application_filter_calls{0};

/** The filter that the application installed before Quill's, e.g. a crash reporter */
LONG WINAPI application_filter(EXCEPTION_POINTERS* /* exception_p */)
{
  application_filter_calls.fetch_add(1);
  return EXCEPTION_CONTINUE_SEARCH;
}

/** Holds the flush that the backend thread runs before it writes the message of an exception */
class SignalHandlerExceptionDuringStopSink final : public Sink
{
public:
  void write_log(LogRecord const& /* record */) override {}

  void flush_sink(SinkFlushReason reason) override
  {
    if (reason != SinkFlushReason::Explicit)
    {
      return;
    }

    flushing.store(true);

    while (hold.load())
    {
      std::this_thread::yield();
    }
  }

  std::atomic<bool> hold{true};
  std::atomic<bool> flushing{false};
};
} // namespace
#endif

/**
 * Backend::stop() can restore the exception filters while Quill's filter waits for the backend
 * thread to write the message of an exception. The exception is still passed on to the filter that
 * was installed before Quill's.
 */
TEST_CASE("signal_handler_exception_during_stop")
{
#if defined(_WIN32)
  LPTOP_LEVEL_EXCEPTION_FILTER const original_filter = SetUnhandledExceptionFilter(application_filter);
  Backend::start(BackendOptions{}, SignalHandlerOptions{});

  auto sink = Frontend::create_or_get_sink<SignalHandlerExceptionDuringStopSink>(
    "signal_handler_exception_during_stop_sink");
  Logger* logger = Frontend::create_or_get_logger("signal_handler_exception_during_stop_logger", sink);

  LONG filter_result{0};
  std::thread exception_thread{[&filter_result]()
                               {
                                 EXCEPTION_RECORD exception_record{};
                                 exception_record.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
                                 EXCEPTION_POINTERS exception_pointers{&exception_record, nullptr};

                                 // What Windows calls for an unhandled exception of this thread
                                 filter_result = detail::on_exception(&exception_pointers);
                               }};

  while (!sink->flushing.load())
  {
    std::this_thread::yield();
  }

  // While the backend thread serves the exception, forget the filter before Quill's, as stop()
  // does when it restores the filters
  auto& previous_exception_filter = detail::SignalHandlerContext::instance().previous_exception_filter;
  previous_exception_filter.store(nullptr);
  sink->hold.store(false);
  exception_thread.join();

  REQUIRE_EQ(filter_result, EXCEPTION_CONTINUE_SEARCH);
  REQUIRE_EQ(application_filter_calls.load(), 1);

  // For stop() to restore the filter of the application
  previous_exception_filter.store(&application_filter);
  Frontend::remove_logger(logger);
  Backend::stop();

  SetUnhandledExceptionFilter(original_filter);
#else
  return;
#endif
}
