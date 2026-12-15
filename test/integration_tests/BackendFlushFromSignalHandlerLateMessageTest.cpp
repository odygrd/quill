#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/backend/ThreadUtilities.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

using namespace quill;

namespace
{
constexpr uint32_t first_handler_thread_id{1001};
constexpr uint32_t later_handler_thread_id{1002};

/**
 * Keeps "<thread id> <message>" of each record. While the backend thread serves the first handler,
 * that handler stops waiting and a later handler logs a record and stores its message.
 */
class BackendFlushFromSignalHandlerLateMessageSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override
  {
    messages.push_back(std::string{record.thread_id} + " " + std::string{record.log_message});
  }

  void flush_sink(SinkFlushReason reason) override
  {
    if ((reason != SinkFlushReason::Explicit) || later_handler_started)
    {
      return;
    }

    later_handler_started = true;
    std::atomic<uint64_t>& entry = detail::SignalHandlerFlushContext::instance().signal_messages[0];

    // The first handler sees the backend stop and clears its message, as flush_through_backend() does
    detail::clear_signal_handler_message(
      entry, detail::make_signal_message(SIGABRT, first_handler_thread_id, true));

    // A later handler takes the entry that is free again, as flush_with_message() does
    std::thread later_handler{
      [this, &entry]()
      {
        later_record = std::to_string(detail::get_thread_id()) + " Logged before the later request";
        LOG_INFO(logger, "Logged before the later request");
        entry.store(detail::make_signal_message(SIGTERM, later_handler_thread_id, true));
        detail::SignalHandlerFlushContext::instance().flush_requests.fetch_add(1);
      }};
    later_handler.join();
  }

  /** @return the position of `message` in the written messages, or the number of messages */
  size_t position(std::string const& message) const
  {
    size_t i{0};
    while ((i < messages.size()) && (messages[i] != message))
    {
      ++i;
    }

    return i;
  }

  Logger* logger{nullptr};
  std::string later_record;
  std::vector<std::string> messages;
  bool later_handler_started{false};
};
} // namespace

/**
 * The backend thread writes the message that it read when it started to serve the request, and
 * leaves a message that a later handler stores meanwhile for the next flush, after the records
 * that handler logged before.
 */
TEST_CASE("backend_flush_from_signal_handler_late_message")
{
  ManualBackendWorker* worker = Backend::acquire_manual_backend_worker();
  worker->init(BackendOptions{});

  auto sink = Frontend::create_or_get_sink<BackendFlushFromSignalHandlerLateMessageSink>(
    "backend_flush_from_signal_handler_late_message_sink");
  sink->logger =
    Frontend::create_or_get_logger("backend_flush_from_signal_handler_late_message_logger", sink);

  std::string const first_message = std::to_string(first_handler_thread_id) +
    " Received signal: SIGABRT (signum: " + std::to_string(SIGABRT) + ")";
  std::string const later_message = std::to_string(later_handler_thread_id) +
    " Received signal: SIGTERM (signum: " + std::to_string(SIGTERM) + ")";

  // A handler that waits for its message, as flush_with_message() leaves it
  detail::SignalHandlerFlushContext& context = detail::SignalHandlerFlushContext::instance();
  context.signal_messages[0].store(detail::make_signal_message(SIGABRT, first_handler_thread_id, true));
  context.flush_requests.fetch_add(1);

  worker->poll_one();

  REQUIRE(sink->later_handler_started);
  CHECK_EQ(sink->position(first_message), 0u);
  CHECK_EQ(sink->position(later_message), sink->messages.size());
  CHECK_EQ(context.signal_messages[0].load(),
           detail::make_signal_message(SIGTERM, later_handler_thread_id, true));
  CHECK_EQ(context.flush_requests_served.load(), 1u);

  worker->poll_one();

  CHECK_EQ(context.signal_messages[0].load(), 0u);
  CHECK_EQ(context.flush_requests_served.load(), 2u);
  worker->shutdown();

  REQUIRE_LT(sink->position(later_message), sink->messages.size());
  REQUIRE_EQ(sink->position(later_message), sink->messages.size() - 1);
  REQUIRE_LT(sink->position(sink->later_record), sink->position(later_message));
  REQUIRE_LT(sink->position(first_message), sink->position(sink->later_record));
}
