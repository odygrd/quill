#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/StreamSink.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>

#if defined(__GLIBC__) && !defined(QUILL_NO_EXCEPTIONS)
namespace
{
struct FileCloser
{
  void operator()(FILE* file) const noexcept { std::fclose(file); }
};

struct InterruptedFlushStream
{
  std::string received;
  bool interrupted{false};
};

ssize_t write_interrupted_flush_stream(void* cookie, char const* data, size_t count)
{
  auto& output = *static_cast<InterruptedFlushStream*>(cookie);
  if (!output.interrupted)
  {
    output.interrupted = true;
    errno = EINTR;
    return 0;
  }

  output.received.append(data, count);
  return static_cast<ssize_t>(count);
}
} // namespace
#endif

TEST_CASE("stream_sink_reports_interrupted_flush")
{
#if defined(__GLIBC__) && !defined(QUILL_NO_EXCEPTIONS)
  using namespace quill;

  InterruptedFlushStream output;
  char buffer[4096];
  cookie_io_functions_t functions{};
  functions.write = write_interrupted_flush_stream;
  std::unique_ptr<FILE, FileCloser> stream{fopencookie(&output, "w", functions)};
  REQUIRE_NE(stream.get(), nullptr);
  REQUIRE_EQ(std::setvbuf(stream.get(), buffer, _IOFBF, sizeof(buffer)), 0);

  auto sink = Frontend::create_or_get_sink<StreamSink>(
    "stream_sink_interrupted_flush_sink", "stream_sink_interrupted_flush_stream", stream.get());
  auto* logger = Frontend::create_or_get_logger("stream_sink_interrupted_flush_logger", sink,
                                                PatternFormatterOptions{"%(message)"});

  size_t error_count{0};
  std::string last_error;
  BackendOptions options;
  options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  options.error_notifier = [&](std::string const& error)
  {
    ++error_count;
    last_error = error;
  };

  ManualBackendWorker* backend = Backend::acquire_manual_backend_worker();
  backend->init(options);

  // The record stays in the stream's buffer until the flush, which glibc discards on EINTR.
  // The loss is reported instead of a second flush of the empty buffer reporting success.
  LOG_INFO(logger, "interrupted");
  backend->poll();

  REQUIRE(output.interrupted);
  REQUIRE_EQ(error_count, 1);
  REQUIRE_NE(last_error.find("fflush failed errno: " + std::to_string(EINTR)), std::string::npos);

  LOG_INFO(logger, "after interruption");
  backend->poll();

  Frontend::remove_logger(logger);
  backend->shutdown();
  stream.reset();

  REQUIRE_EQ(error_count, 1);
  REQUIRE_EQ(output.received, "after interruption\n");
#else
  return;
#endif
}
