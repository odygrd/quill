// SynchronousBackendFuzzer - Checks that BackendOptions::synchronous writes each message before its log call returns
//
// The input chooses what is logged, and what happens meanwhile:
// - messages that make the small queue grow
// - a sink that logs or throws
// - several threads that log at the same time
// - changes to a backend thread and back, also while other threads log
//
// The backend thread writes the same messages: those of a thread before its flush_log() returns, and all of them
// before Backend::stop() returns.

#include "FuzzDataExtractor.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/backend/BackendOptions.h"
#include "quill/core/FrontendOptions.h"
#include "quill/core/LogLevel.h"
#include "quill/sinks/Sink.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace
{
struct SmallQueueOptions : quill::FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 256;
};

using SmallQueueFrontend = quill::FrontendImpl<SmallQueueOptions>;

constexpr size_t max_threads{5}; // with the main thread, which is thread 0
constexpr size_t max_steps{64};  // thousands of backend starts in one input would look like a hang

/** Keeps what was written and flushed. Each message starts with the number of the thread that logged it */
class CheckedSink final : public quill::Sink
{
public:
  void write_log(quill::LogRecord const& record) override { _write(record.log_message); }

  void write_binary(quill::BinaryRecord const& record) override
  {
    _write(std::string_view{reinterpret_cast<char const*>(record.data), record.size});
  }

  void flush_sink(quill::SinkFlushReason) override
  {
    // Only the new messages: threads that do not wait for one can read theirs at the same time
    for (std::string const& message : _written)
    {
      _flushed[static_cast<size_t>(message.front() - '0')] += message;
    }

    _written.clear();
  }

  /** @return the messages of a thread that were written and flushed since the last call */
  std::string take_flushed(size_t thread_index)
  {
    return std::exchange(_flushed[thread_index], std::string{});
  }

  quill::LoggerImpl<SmallQueueOptions>* logger{nullptr};
  uint32_t repetitions{0}; /**< How often the sink logs the next message again */
  bool throws{false};      /**< If the sink throws after the next message */

private:
  void _write(std::string_view message)
  {
    _written.emplace_back(message);

    for (; repetitions != 0; --repetitions)
    {
      LOG_INFO(logger, "{}", message);
    }

    if (std::exchange(throws, false))
    {
      throw std::runtime_error{"CheckedSink"};
    }
  }

  std::vector<std::string> _written;
  std::array<std::string, max_threads> _flushed;
};

CheckedSink* g_sink{nullptr};
bool g_is_synchronous{false};

void start_backend(bool synchronous)
{
  quill::BackendOptions backend_options;
  backend_options.transit_event_buffer_initial_capacity = 2;
  backend_options.check_printable_char = {};
  backend_options.error_notifier = [](std::string const&) {}; // the sink throws on purpose
  backend_options.sleep_duration = std::chrono::nanoseconds{0};
  backend_options.enable_yield_when_idle = true;
  backend_options.synchronous = synchronous;

  quill::Backend::stop();
  quill::Backend::start(backend_options);
  g_is_synchronous = synchronous;
}

void require_flushed(size_t thread_index, std::string const& expected)
{
  if (g_sink->take_flushed(thread_index) != expected)
  {
    std::fprintf(stderr, "SynchronousBackendFuzzer: wrong messages of thread %zu\n", thread_index);
    std::abort();
  }
}

/** Called by the thread that logged. Waits for the backend thread, if there is one */
void require_logged(size_t thread_index, std::string const& expected)
{
  if (!g_is_synchronous)
  {
    g_sink->logger->flush_log();
  }

  require_flushed(thread_index, expected);
}

void log_message(FuzzDataExtractor& extractor)
{
  auto* const logger = g_sink->logger;
  uint8_t const kind = extractor.get_byte();
  uint32_t const repetitions =
    g_is_synchronous ? extractor.get_byte() % 8u : 0u; // flush_log() does not wait for them
  g_sink->repetitions = repetitions;
  g_sink->throws = extractor.get_bool();
  std::string const message = "0" + extractor.get_bytes(extractor.get_uint16() % 2048u);

  switch (kind % 5u)
  {
  case 0:
    LOG_INFO(logger, "{}", message);
    break;
  case 1:
    quill::info(logger, "{}", message);
    break;
  case 2:
    LOG_DYNAMIC(logger, quill::LogLevel::Warning, "{}", message);
    break;
  case 3:
    LOG_BINARY(logger, message.data(), message.size());
    break;
  case 4:
    LOG_BACKTRACE(logger, "{}", message);
    logger->flush_backtrace();
    break;
  }

  std::string expected;

  for (uint32_t i = 0; i <= repetitions; ++i)
  {
    expected += message;
  }

  require_logged(0, expected);
}

void log_from_threads(FuzzDataExtractor& extractor)
{
  size_t const number_of_threads = (extractor.get_byte() % (max_threads - 1u)) + 1u;
  bool const changes_mode = extractor.get_bool();
  std::vector<std::string> texts(extractor.get_byte() % 16u + 1u);

  for (std::string& text : texts)
  {
    text = extractor.get_string();
  }

  std::vector<std::thread> threads;

  for (size_t i = 1; i <= number_of_threads; ++i)
  {
    threads.emplace_back(
      [i, changes_mode, &texts]()
      {
        for (std::string const& text : texts)
        {
          LOG_INFO(g_sink->logger, "{}{}", i, text);

          if (!changes_mode)
          {
            require_logged(i, std::to_string(i) + text);
          }
        }
      });
  }

  if (changes_mode)
  {
    start_backend(!g_is_synchronous);
  }

  for (std::thread& thread : threads)
  {
    thread.join();
  }

  if (changes_mode)
  {
    // Writes everything that the threads have logged. Checked before the next start, which would write what is left
    quill::Backend::stop();

    for (size_t i = 1; i <= number_of_threads; ++i)
    {
      std::string expected;

      for (std::string const& text : texts)
      {
        expected += std::to_string(i) + text;
      }

      require_flushed(i, expected);
    }

    start_backend(!g_is_synchronous);
  }
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
  if (!g_sink)
  {
    auto sink = SmallQueueFrontend::create_or_get_sink<CheckedSink>("checked_sink");
    g_sink = sink.get();
    g_sink->logger = SmallQueueFrontend::create_or_get_logger("root", std::move(sink));
    g_sink->logger->init_backtrace(1, quill::LogLevel::None);
    start_backend(true);
  }

  FuzzDataExtractor extractor{data, size};

  for (size_t step = 0; step < max_steps && extractor.has_data(); ++step)
  {
    switch (extractor.get_byte() % 4u)
    {
    case 0:
    case 1:
      log_message(extractor);
      break;
    case 2:
      log_from_threads(extractor);
      break;
    case 3:
      start_backend(!g_is_synchronous);
      break;
    }
  }

  // Each input starts in the same mode
  if (!g_is_synchronous)
  {
    start_backend(true);
  }

  return 0;
}
