#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/Sink.h"

#include <memory>
#include <string>
#include <vector>

/** Keeps the messages in memory */
class MemorySink final : public quill::Sink
{
public:
  void write_log(quill::LogRecord const& record) override
  {
    messages.emplace_back(record.log_message);
  }

  void flush_sink(quill::SinkFlushReason) override {}

  std::vector<std::string> messages;
};

/** The code to test */
void reconnect(quill::Logger* logger, int attempt)
{
  LOG_WARNING(logger, "Connection lost, attempt {}", attempt);
}

int main()
{
  // Once for all tests. In this mode a message is in the sink when the log call returns
  quill::BackendOptions backend_options;
  backend_options.synchronous = true;
  quill::Backend::start(backend_options);

  auto sink = std::make_shared<MemorySink>();
  quill::Logger* logger = quill::Frontend::create_or_get_logger("reconnect_test", sink);

  reconnect(logger, 3);

  bool const passed = (sink->messages == std::vector<std::string>{"Connection lost, attempt 3"});
  return passed ? 0 : 1;
}
