#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/Sink.h"

#include <memory>
#include <string>
#include <vector>

using namespace quill;

/** Keeps the messages and the flushes after a record in their order */
class FlushLevelSink final : public Sink
{
public:
  void write_log(LogRecord const& record) override { events.emplace_back(record.log_message); }

  void flush_sink(SinkFlushReason flush_reason) override
  {
    if (flush_reason == SinkFlushReason::AfterRecord)
    {
      events.emplace_back("flush");
    }
  }

  std::vector<std::string> events;
};

/***/
TEST_CASE("sink_flush_level")
{
  auto error_sink = std::make_shared<FlushLevelSink>();
  auto default_sink = std::make_shared<FlushLevelSink>();
  error_sink->set_flush_level(LogLevel::Error);

  Logger* logger = Frontend::create_or_get_logger("sink_flush_level_logger", {error_sink, default_sink});

  Backend::start();
  LOG_INFO(logger, "info");
  LOG_ERROR(logger, "error");
  LOG_CRITICAL(logger, "critical");
  Backend::stop();

  // Flushed right after each record at or above the level, before the next one is written
  REQUIRE(error_sink->events ==
          std::vector<std::string>{"info", "error", "flush", "critical", "flush"});
  REQUIRE(default_sink->events == std::vector<std::string>{"info", "error", "critical"});

  error_sink->set_flush_level(LogLevel::None);
  error_sink->events.clear();

  Backend::start();
  LOG_CRITICAL(logger, "critical");
  Backend::stop();

  REQUIRE(error_sink->events == std::vector<std::string>{"critical"});
}
