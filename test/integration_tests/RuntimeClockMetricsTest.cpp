#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/sinks/Sink.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
struct RuntimeMetricClock final : quill::UserClockSource
{
  uint64_t now() const noexcept override
  {
    reads.fetch_add(1, std::memory_order_relaxed);
    return timestamp.load(std::memory_order_relaxed);
  }

  std::atomic<uint64_t> timestamp{0};
  mutable std::atomic<size_t> reads{0};
};

struct CapturedMetric
{
  uint64_t timestamp;
  double value;
};

struct MetricClockSink final : quill::Sink
{
  void write_log(quill::LogRecord const& /* record */) override {}

  void write_metric(quill::MetricRecord const& record) override
  {
    metrics.push_back({record.timestamp, record.value});
  }

  void flush_sink(quill::SinkFlushReason) override {}

  std::vector<CapturedMetric> metrics;
};
} // namespace

TEST_CASE("runtime_clock_metrics")
{
  RuntimeMetricClock clock;
  auto sink = quill::Frontend::create_sink<MetricClockSink>("runtime_clock_metric_sink");
  MetricClockSink* capture = static_cast<MetricClockSink*>(sink.get());
  quill::Logger* logger = quill::Frontend::create_logger(
    "runtime_clock_metric_logger", sink, quill::PatternFormatterOptions{}, quill::ClockSource::custom(clock));
  quill::MetricMetadata const* metadata =
    quill::Frontend::create_metric("runtime_clock_metric", "runtime_clock_metric");

  REQUIRE(logger->publish_metric(metadata, 0.5));
  CHECK_EQ(clock.reads.load(), 1);

  clock.timestamp.store(1'000'000'000, std::memory_order_relaxed);
  REQUIRE(logger->publish_dynamic_metric("runtime_clock_dynamic_metric", {}, 1.5));
  CHECK_EQ(clock.reads.load(), 2);

  quill::Backend::start();
  logger->flush_log();
  quill::Frontend::remove_logger_blocking(logger);
  quill::Backend::stop();

  REQUIRE_EQ(capture->metrics.size(), 2);
  CHECK_EQ(capture->metrics[0].timestamp, 0);
  CHECK_EQ(capture->metrics[0].value, doctest::Approx{0.5});
  CHECK_EQ(capture->metrics[1].timestamp, 1'000'000'000);
  CHECK_EQ(capture->metrics[1].value, doctest::Approx{1.5});
}
