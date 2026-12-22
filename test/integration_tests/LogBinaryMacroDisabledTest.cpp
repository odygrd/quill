#define QUILL_DISABLE_LOG_BINARY 1

#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/BinaryWriter.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/Sink.h"

#include <cstddef>

namespace
{
struct CountingSink final : quill::Sink
{
  void write_log(quill::LogRecord const&) override {}
  void write_binary(quill::BinaryRecord const&) override { ++records; }
  void flush_sink(quill::SinkFlushReason) override {}
  size_t records{0};
};
} // namespace

TEST_CASE("log_binary_macro_disabled")
{
  auto sink = quill::Frontend::create_sink<CountingSink>("log_binary_macro_disabled_sink");
  auto const* capture = static_cast<CountingSink const*>(sink.get());
  quill::BinaryWriter<quill::FrontendOptions> writer{"log_binary_macro_disabled_writer", sink};

  unsigned logger_reads{0};
  unsigned data_reads{0};
  unsigned size_reads{0};
  LOG_BINARY((++logger_reads, quill::Frontend::get_valid_logger()), (++data_reads, "x"), ++size_reads);
  QUILL_LOG_BINARY((++logger_reads, quill::Frontend::get_valid_logger()), (++data_reads, "x"), ++size_reads);
  CHECK_EQ(logger_reads, 0u);
  CHECK_EQ(data_reads, 0u);
  CHECK_EQ(size_reads, 0u);

  REQUIRE(writer.write("explicit", 8));
  quill::Backend::start();
  writer.close();
  quill::Backend::stop();
  CHECK_EQ(capture->records, 1u);
}
