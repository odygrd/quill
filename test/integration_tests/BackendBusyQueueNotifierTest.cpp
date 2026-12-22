#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/Sink.h"

#include <chrono>
#include <cstddef>
#include <string>

using namespace quill;

namespace
{
struct BusyQueueOptions : FrontendOptions
{
  static constexpr QueueType queue_type = QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 16u * 1024u;
};

class BusyQueueSink final : public Sink
{
public:
  void write_log(LogRecord const&) override { ++writes; }
  void flush_sink(SinkFlushReason) override {}

  size_t writes{0};
};
} // namespace

TEST_CASE("backend_busy_queue_notifier")
{
  using AppFrontend = FrontendImpl<BusyQueueOptions>;
  auto sink = AppFrontend::create_or_get_sink<BusyQueueSink>("backend_busy_queue_notifier_sink");
  auto* logger = AppFrontend::create_or_get_logger("backend_busy_queue_notifier_logger", sink);

  size_t drops{0};
  BackendOptions options;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  options.error_notifier = [&drops](std::string const& message)
  {
    auto const pos = message.find("Dropped ");
    if (pos != std::string::npos)
    {
      drops += std::stoul(message.substr(pos + 8));
    }
  };

  // Overflow a queue that holds several hundred records. Keep its owner alive and poll
  // one record at a time, stopping well before the first idle poll.
  static constexpr size_t attempts = 1024;
  auto const overflow_queue = [logger]()
  {
    for (size_t i = 0; i < attempts; ++i)
    {
      LOG_INFO(logger, "record {}", i);
    }
  };

  auto* worker = Backend::acquire_manual_backend_worker();
  worker->init(options);
  overflow_queue();
  for (size_t i = 0; i < 128; ++i)
  {
    worker->poll_one();
  }

  size_t const writes_while_busy = sink->writes;
  size_t const drops_while_busy = drops;

  // The first read freed the queue. Drop the same number again, then drain. Both
  // counts must arrive even when their notification strings are identical.
  overflow_queue();
  worker->poll();
  worker->shutdown();

  REQUIRE_EQ(writes_while_busy, 128u);
  REQUIRE_GT(drops_while_busy, 0u);
  REQUIRE_EQ(drops, 2 * drops_while_busy);
  REQUIRE_EQ(sink->writes + drops, 2 * attempts);

  // Restart with batch processing. One poll can write the entire backlog.
  options.transit_events_soft_limit = 1;
  worker->init(options);
  overflow_queue();
  worker->poll_one();
  size_t const drops_after_batch = drops;
  worker->shutdown();

  REQUIRE_EQ(drops_after_batch, 3 * drops_while_busy);
  REQUIRE_EQ(sink->writes + drops, 3 * attempts);

  // The worker becomes idle after each burst. The bursts drop the same number of events within a
  // second, and each number must arrive. The first one arrives at once: the idle poll before it had
  // nothing to report
  worker->init(options);
  worker->poll();
  for (size_t i = 0; i < 3; ++i)
  {
    overflow_queue();
    worker->poll();
  }
  size_t const drops_after_polls = drops;
  worker->shutdown();

  REQUIRE_GE(drops_after_polls, 4 * drops_while_busy);
  REQUIRE_EQ(drops, 6 * drops_while_busy);
  REQUIRE_EQ(sink->writes + drops, 6 * attempts);

  AppFrontend::remove_logger(logger);
}
