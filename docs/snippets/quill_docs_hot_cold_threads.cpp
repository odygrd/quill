#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"

#include <cstddef>
#include <thread>
#include <utility>

// Configure large initial capacity to avoid hot path allocations
struct HotFrontendOptions : quill::FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 64 * 1024 * 1024; // 64MB
  // Other FrontendOptions values are inherited unchanged
};

using HotFrontend = quill::FrontendImpl<HotFrontendOptions>;
using HotLogger = quill::LoggerImpl<HotFrontendOptions>;

int main()
{
  quill::Backend::start();

  // Both loggers write to the same sink
  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("sink_id_1");
  HotLogger* hot_logger = HotFrontend::create_or_get_logger("hot", console_sink);
  quill::Logger* logger = quill::Frontend::create_or_get_logger("root", std::move(console_sink));

  // Hot path threads: log through the logger with the large queue
  std::thread hot_path_thread{[hot_logger]() { LOG_INFO(hot_logger, "High frequency logging..."); }};

  // Cold path threads: log through quill::Logger, whose queue starts at the default 128KB
  std::thread cold_path_thread{[logger]() { LOG_INFO(logger, "Infrequent logging..."); }};

  hot_path_thread.join();
  cold_path_thread.join();
}
