#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"

#include <atomic>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

using namespace quill;

struct MetricSinkFrontendOptions : quill::FrontendOptions
{
  static constexpr size_t initial_queue_capacity = 1024;
};

struct CapturedMetric
{
  MetricMetadata const* metric_metadata{nullptr};
  double value{0.0};
  std::string thread_id;
  std::string process_id;
  std::string logger_name;
  uint64_t timestamp{0};
};

struct MetricCapturingSink final : public quill::Sink
{
  void write_log(LogRecord const& /* record */) override
  {
    log_writes.fetch_add(1, std::memory_order_relaxed);
  }

  void write_metric(MetricRecord const& record) override
  {
    std::lock_guard<std::mutex> const lock{mutex};
    metrics.push_back(CapturedMetric{record.metric_metadata, record.value,
                                     std::string{record.thread_id}, std::string{record.process_id},
                                     std::string{record.logger_name}, record.timestamp});
  }

  void flush_sink(SinkFlushReason) noexcept override {}

  std::mutex mutex;
  std::vector<CapturedMetric> metrics;
  std::atomic<size_t> log_writes{0};
};

struct ThrowingFanoutSink final : public quill::Sink
{
  void write_log(LogRecord const& /* record */) override
  {
#if !defined(QUILL_NO_EXCEPTIONS)
    throw std::runtime_error{"simulated log sink failure"};
#endif
  }

  void write_metric(MetricRecord const& /* record */) override
  {
#if !defined(QUILL_NO_EXCEPTIONS)
    throw std::runtime_error{"simulated metric sink failure"};
#endif
  }

  void flush_sink(SinkFlushReason) noexcept override {}
};

TEST_CASE("metric_sink")
{
  using MetricFrontend = FrontendImpl<MetricSinkFrontendOptions>;
  using MetricLogger = LoggerImpl<MetricSinkFrontendOptions>;
  static std::string const throwing_sink_name = "metric_sink_test_throwing_sink";
  static std::string const sink_name = "metric_sink_test_sink";
  static std::string const logger_name = "metric_sink_test_logger";
  static std::string const metric_key = "metric_sink_test_requests_total_01";

  // The backend does not repeat the message it has just reported, but a queue growth notice in
  // between resets that, so the metric failure can be reported more than once depending on where
  // the queue grows
  std::atomic<size_t> log_failure_notifications{0};
  std::atomic<size_t> metric_failure_notifications{0};
  BackendOptions backend_options;
  backend_options.error_notifier =
    [&log_failure_notifications, &metric_failure_notifications](std::string const& message)
  {
    if (message.find("simulated log sink failure") != std::string::npos)
    {
      log_failure_notifications.fetch_add(1, std::memory_order_relaxed);
    }
    else if (message.find("simulated metric sink failure") != std::string::npos)
    {
      metric_failure_notifications.fetch_add(1, std::memory_order_relaxed);
    }
  };

  auto throwing_sink = MetricFrontend::create_or_get_sink<ThrowingFanoutSink>(throwing_sink_name);
  auto metric_sink = MetricFrontend::create_or_get_sink<MetricCapturingSink>(sink_name);
  MetricLogger* logger = MetricFrontend::create_or_get_logger(
    logger_name, std::initializer_list<std::shared_ptr<Sink>>{throwing_sink, metric_sink});

  MetricMetadata const* metric_metadata = MetricFrontend::create_metric(
    metric_key, "requests_total", {{"method", "POST"}, {"status", "200"}});

  LOG_INFO(logger, "sink fan-out remains isolated");
  METRIC(logger, metric_metadata, 12.5);
  logger->publish_metric(metric_metadata, 3.25);

  // Change and destroy the caller's strings before the backend can read them.
  {
    std::string name{"metric_sink_test_dynamic"};
    std::vector<MetricLabel> labels{{"status", "200"}, {"method", std::string(64, 'x')}};
    REQUIRE(logger->publish_dynamic_metric(name, labels, 1.0));
    name.assign("changed");
    labels[0].value = "500";
    DYNAMIC_METRIC(logger, "metric_sink_test_dynamic", labels, 2.0);
    std::swap(labels[0], labels[1]);
    labels[1].value = "200";
    std::initializer_list<MetricLabelView> const label_views{{"method", labels[0].value},
                                                             {"status", labels[1].value}};
    QUILL_DYNAMIC_METRIC(logger, "metric_sink_test_dynamic", label_views, 3.0);

    // Smaller records reuse storage without including stale labels from earlier samples.
    DYNAMIC_METRIC(logger, "metric_sink_test_dynamic", {}, 4.0);
    DYNAMIC_METRIC(logger, "metric_sink_test_dynamic", {{"method", labels[0].value}}, 5.0);
    DYNAMIC_METRIC(logger, "metric_sink_test_dynamic", labels, 6.0);

    // Length-prefixed identities distinguish separators and embedded nulls.
    DYNAMIC_METRIC(logger, "metric_sink_test_identity", {{"a", "b:c"}, {"d", "e"}}, 7.0);
    DYNAMIC_METRIC(logger, "metric_sink_test_identity", {{"a:b", "c"}, {"d", "e"}}, 8.0);
    DYNAMIC_METRIC(logger, "metric_sink_test_identity", {{"a", std::string{"b\0c", 3}}, {"d", "e"}}, 9.0);

#if !defined(QUILL_NO_EXCEPTIONS)
    // Rejected before anything is queued
    REQUIRE_THROWS_AS((void)logger->publish_dynamic_metric("", labels, 10.0), QuillError);
#endif
  }

  MetricLogger* recovery_logger = MetricFrontend::create_or_get_logger(
    "metric_sink_recovery_logger", metric_sink, PatternFormatterOptions{}, ClockSource::system());
  static constexpr size_t recovery_samples = 128;

  // These samples exceed the small queue capacity and exercise metric reservation after growth.
  for (size_t i = 0; i < recovery_samples; ++i)
  {
    REQUIRE(recovery_logger->publish_metric(metric_metadata, static_cast<double>(i)));
  }

  // A dynamic metric that is the first log call of its thread
  bool first_call_published{false};
  std::thread first_call_thread(
    [logger, &first_call_published]()
    {
      first_call_published = logger->publish_dynamic_metric("metric_sink_test_first_call", {}, 11.0);
    });
  first_call_thread.join();
  REQUIRE(first_call_published);

  Backend::start(backend_options);
  logger->flush_log();

  Backend::stop();
  MetricFrontend::remove_logger(logger);
  MetricFrontend::remove_logger(recovery_logger);

  auto* sink_ptr = static_cast<MetricCapturingSink*>(metric_sink.get());
  REQUIRE_EQ(sink_ptr->log_writes.load(std::memory_order_relaxed), 1);
#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_EQ(log_failure_notifications.load(std::memory_order_relaxed), 1);
  REQUIRE_GE(metric_failure_notifications.load(std::memory_order_relaxed), 1);
#else
  REQUIRE_EQ(log_failure_notifications.load(std::memory_order_relaxed), 0);
  REQUIRE_EQ(metric_failure_notifications.load(std::memory_order_relaxed), 0);
#endif

  std::lock_guard<std::mutex> const lock{sink_ptr->mutex};
  REQUIRE_EQ(sink_ptr->metrics.size(), 12 + recovery_samples);

  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata, metric_metadata);
  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata->metric_key(), metric_key);
  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata->metric_name(), "requests_total");
  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata->labels().size(), 2);
  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata->labels()[0].key, "method");
  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata->labels()[0].value, "POST");
  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata->labels()[1].key, "status");
  REQUIRE_EQ(sink_ptr->metrics[0].metric_metadata->labels()[1].value, "200");
  REQUIRE_EQ(sink_ptr->metrics[0].logger_name, logger_name);
  REQUIRE_FALSE(sink_ptr->metrics[0].thread_id.empty());
  REQUIRE_FALSE(sink_ptr->metrics[0].process_id.empty());
  REQUIRE_GT(sink_ptr->metrics[0].timestamp, 0);
  REQUIRE_EQ(sink_ptr->metrics[0].value, doctest::Approx{12.5});

  REQUIRE_EQ(sink_ptr->metrics[1].metric_metadata, metric_metadata);
  REQUIRE_EQ(sink_ptr->metrics[1].logger_name, logger_name);
  REQUIRE_FALSE(sink_ptr->metrics[1].thread_id.empty());
  REQUIRE_FALSE(sink_ptr->metrics[1].process_id.empty());
  REQUIRE_GT(sink_ptr->metrics[1].timestamp, 0);
  REQUIRE_EQ(sink_ptr->metrics[1].value, doctest::Approx{3.25});

  auto const* dynamic_metric = sink_ptr->metrics[2].metric_metadata;
  REQUIRE_EQ(dynamic_metric->metric_name(), "metric_sink_test_dynamic");
  REQUIRE_EQ(dynamic_metric->labels().size(), 2);
  REQUIRE_EQ(dynamic_metric->labels()[0].key, "method");
  REQUIRE_EQ(dynamic_metric->labels()[0].value, std::string(64, 'x'));
  REQUIRE_EQ(dynamic_metric->labels()[1].value, "200");
  REQUIRE_EQ(sink_ptr->metrics[2].value, doctest::Approx{1.0});
  REQUIRE_NE(sink_ptr->metrics[3].metric_metadata, dynamic_metric);
  REQUIRE_EQ(sink_ptr->metrics[3].metric_metadata->labels()[1].value, "500");
  REQUIRE_EQ(sink_ptr->metrics[3].value, doctest::Approx{2.0});
  REQUIRE_EQ(sink_ptr->metrics[4].metric_metadata, dynamic_metric);
  REQUIRE_EQ(sink_ptr->metrics[4].value, doctest::Approx{3.0});

  REQUIRE(sink_ptr->metrics[5].metric_metadata->labels().empty());
  REQUIRE_EQ(sink_ptr->metrics[5].value, doctest::Approx{4.0});
  REQUIRE_EQ(sink_ptr->metrics[6].metric_metadata->labels().size(), 1);
  REQUIRE_EQ(sink_ptr->metrics[6].metric_metadata->labels()[0].key, "method");
  REQUIRE_EQ(sink_ptr->metrics[6].value, doctest::Approx{5.0});
  REQUIRE_EQ(sink_ptr->metrics[7].metric_metadata, dynamic_metric);
  REQUIRE_EQ(sink_ptr->metrics[7].value, doctest::Approx{6.0});

  auto const* separator_metric = sink_ptr->metrics[8].metric_metadata;
  REQUIRE_EQ(separator_metric->labels()[0].value, "b:c");
  REQUIRE_NE(sink_ptr->metrics[9].metric_metadata, separator_metric);
  REQUIRE_NE(sink_ptr->metrics[9].metric_metadata->metric_key(), separator_metric->metric_key());
  REQUIRE_NE(sink_ptr->metrics[10].metric_metadata, separator_metric);
  REQUIRE_EQ(sink_ptr->metrics[10].metric_metadata->labels()[0].value, std::string("b\0c", 3));

  for (size_t i = 0; i < recovery_samples; ++i)
  {
    CapturedMetric const& sample = sink_ptr->metrics[11 + i];
    REQUIRE_EQ(sample.metric_metadata, metric_metadata);
    REQUIRE_EQ(sample.logger_name, "metric_sink_recovery_logger");
    REQUIRE_EQ(sample.value, doctest::Approx{static_cast<double>(i)});
  }

  CapturedMetric const& first_call_sample = sink_ptr->metrics.back();
  REQUIRE_EQ(first_call_sample.metric_metadata->metric_name(), "metric_sink_test_first_call");
  REQUIRE_NE(first_call_sample.thread_id, sink_ptr->metrics[0].thread_id);
  REQUIRE_EQ(first_call_sample.value, doctest::Approx{11.0});
}
