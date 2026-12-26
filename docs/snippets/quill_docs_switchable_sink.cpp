#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/Sink.h"

#include <memory>
#include <mutex>
#include <utility>

/** Passes each record on to another sink, which can be replaced while the program runs */
class SwitchableSink final : public quill::Sink
{
public:
  explicit SwitchableSink(std::shared_ptr<quill::Sink> sink) : _sink(std::move(sink)) {}

  /**
   * Any thread can call this while the backend runs, with a logger that has this sink. What the
   * thread has logged so far still goes to the previous sink
   */
  void set_sink(std::shared_ptr<quill::Sink> sink, quill::Logger* logger)
  {
    logger->flush_log();

    {
      std::lock_guard<std::mutex> const lock{_mutex};
      _next_sink.swap(sink); // The replaced sink, if any, is then destroyed without the lock
    }

    // The backend calls flush_sink(), which switches to the new sink
    logger->flush_log();
  }

  void write_log(quill::LogRecord const& record) override { _sink->write_log(record); }
  void write_metric(quill::MetricRecord const& record) override { _sink->write_metric(record); }
  void write_binary(quill::BinaryRecord const& record) override { _sink->write_binary(record); }

  void flush_sink(quill::SinkFlushReason flush_reason) override
  {
    std::shared_ptr<quill::Sink> const sink = _sink;

    {
      std::lock_guard<std::mutex> const lock{_mutex};
      if (_next_sink)
      {
        _sink = std::move(_next_sink);
      }
    }

    // Last, as it can throw, e.g. to leave a file on a full disk
    sink->flush_sink(flush_reason);
  }

  void run_periodic_tasks() override { _sink->run_periodic_tasks(); }

private:
  std::shared_ptr<quill::Sink> _sink; // Only the backend uses it, so writing needs no lock
  std::shared_ptr<quill::Sink> _next_sink;
  std::mutex _mutex; // Protects _next_sink
};

int main()
{
  quill::Backend::start();

  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console");
  auto output = quill::Frontend::create_or_get_sink<SwitchableSink>("output", console_sink);
  quill::Logger* logger = quill::Frontend::create_or_get_logger("root", output);

  LOG_INFO(logger, "This goes to the console");

  output->set_sink(quill::Frontend::create_or_get_sink<quill::FileSink>("session.log"), logger);
  LOG_INFO(logger, "This goes to session.log");

  output->set_sink(console_sink, logger);
  LOG_INFO(logger, "This goes to the console again");
}
