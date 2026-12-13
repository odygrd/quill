#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/Logger.h"
#include "quill/sinks/metrics/PrometheusSink.h"

#include <prometheus/counter.h>
#include <prometheus/histogram.h>
#include <prometheus/registry.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>

namespace
{
/** @return the number of samples of the histogram series `family_name` with the given label */
uint64_t histogram_sample_count(quill::PrometheusSink& prometheus_sink, std::string const& family_name,
                                std::string const& label_name, std::string const& label_value)
{
  for (auto const& family : prometheus_sink.registry().Collect())
  {
    if (family.name != family_name)
    {
      continue;
    }

    for (auto const& metric : family.metric)
    {
      for (auto const& label : metric.label)
      {
        if ((label.name == label_name) && (label.value == label_value))
        {
          return metric.histogram.sample_count;
        }
      }
    }
  }

  return 0;
}

/** @return the value of the gauge series `family_name` with the given label, or NaN if it has none */
double gauge_value(quill::PrometheusSink& prometheus_sink, std::string const& family_name,
                   std::string const& label_name, std::string const& label_value)
{
  for (auto const& family : prometheus_sink.registry().Collect())
  {
    if (family.name != family_name)
    {
      continue;
    }

    for (auto const& metric : family.metric)
    {
      for (auto const& label : metric.label)
      {
        if ((label.name == label_name) && (label.value == label_value))
        {
          return metric.gauge.value;
        }
      }
    }
  }

  return std::numeric_limits<double>::quiet_NaN();
}

/** @return true if the family `family_name` has a series with the given label */
bool has_series(prometheus::Registry const& registry, std::string const& family_name,
                std::string const& label_name, std::string const& label_value)
{
  for (auto const& family : registry.Collect())
  {
    if (family.name != family_name)
    {
      continue;
    }

    for (auto const& metric : family.metric)
    {
      for (auto const& label : metric.label)
      {
        if ((label.name == label_name) && (label.value == label_value))
        {
          return true;
        }
      }
    }
  }

  return false;
}
} // namespace

int main()
{
  quill::Backend::start();

  quill::MetricMetadata const* requests_total =
    quill::Frontend::create_metric("requests_total", "requests_total", {{"method", "GET"}});

  // No exposer: the registry is only updated in process
  auto prometheus_sink =
    quill::Frontend::create_or_get_sink<quill::PrometheusSink>("prometheus_sink");
  prometheus_sink->register_counter(requests_total, "Total number of handled requests");

  // A rejected registration must not stop the samples of its labels once the family is registered
  quill::MetricMetadata const* route_a_latency = quill::Frontend::create_metric(
    "request_latency_seconds_a", "request_latency_seconds", {{"route", "a"}});

  try
  {
    prometheus_sink->register_histogram(route_a_latency, "Request latency", {0.5, 0.1});
  }
  catch (std::exception const&)
  {
    // prometheus-cpp rejects unsorted bucket boundaries
  }

  prometheus_sink->register_histogram_family("request_latency_seconds", "Request latency", {0.1, 0.5});

  // A rejected registration must not keep the help text of the family it created, so a retry that
  // also corrects the help text succeeds
  quill::MetricMetadata const* queue_latency = quill::Frontend::create_metric(
    "queue_latency_seconds", "queue_latency_seconds", {{"queue", "orders"}});

  try
  {
    prometheus_sink->register_histogram(queue_latency, "Queue latncy", {0.5, 0.1});
  }
  catch (std::exception const&)
  {
    // prometheus-cpp rejects unsorted bucket boundaries
  }

  prometheus_sink->register_histogram(queue_latency, "Queue latency", {0.1, 0.5});

  // A rejected registration must leave a family the application registered directly untouched
  prometheus::BuildHistogram()
    .Name("app_latency_seconds")
    .Help("Application latency")
    .Register(prometheus_sink->registry())
    .Add({{"source", "app"}}, prometheus::Histogram::BucketBoundaries{0.1, 0.5})
    .Observe(0.2);

  quill::MetricMetadata const* app_latency = quill::Frontend::create_metric(
    "app_latency_seconds", "app_latency_seconds", {{"source", "quill"}});

  try
  {
    prometheus_sink->register_histogram(app_latency, "Application latency", {0.5, 0.1});
  }
  catch (std::exception const&)
  {
    // prometheus-cpp rejects unsorted bucket boundaries
  }

  // The series of the sink joins the family that the application registered. Unregistering it
  // must leave that family, which still has the series of the application, in the registry
  prometheus_sink->register_histogram(app_latency, "Application latency", {0.1, 0.5});
  prometheus_sink->unregister_metric(app_latency);

  // The application registers a family and keeps it, without a series yet. The series of the
  // sink joins it and is unregistered, which leaves the family without series. It is still the
  // family of the application, which adds its series to it afterwards
  auto& app_owned_family = prometheus::BuildHistogram()
                             .Name("app_owned_seconds")
                             .Help("Application owned")
                             .Register(prometheus_sink->registry());

  quill::MetricMetadata const* app_owned =
    quill::Frontend::create_metric("app_owned_seconds", "app_owned_seconds", {{"source", "quill"}});

  prometheus_sink->register_histogram(app_owned, "Application owned", {0.1, 0.5});
  prometheus_sink->unregister_metric(app_owned);

  app_owned_family.Add({{"source", "app"}}, prometheus::Histogram::BucketBoundaries{0.1, 0.5}).Observe(0.2);

  // A family registration with invalid buckets must be rejected, because a later registration of
  // the family does not replace the buckets its runtime series are created with
  try
  {
    prometheus_sink->register_histogram_family("batch_size", "Batch size", {10.0, 1.0});
  }
  catch (std::exception const&)
  {
    // prometheus-cpp rejects unsorted bucket boundaries
  }

  prometheus_sink->register_histogram_family("batch_size", "Batch size", {1.0, 10.0});

  // The samples of labels whose metric was unregistered reach the family registered afterwards
  quill::MetricMetadata const* job_duration = quill::Frontend::create_metric(
    "job_duration_seconds_a", "job_duration_seconds", {{"queue", "a"}});

  prometheus_sink->register_histogram(job_duration, "Job duration", {0.1, 0.5});
  prometheus_sink->unregister_metric(job_duration);
  prometheus_sink->register_histogram_family("job_duration_seconds", "Job duration", {0.1, 0.5});

  // A summary window that prometheus-cpp would divide by zero for, or rotate without end, is
  // rejected before anything is registered, so the corrected registration succeeds
  quill::MetricMetadata const* response_size =
    quill::Frontend::create_metric("response_size_bytes", "response_size_bytes", {{"route", "a"}});

  struct SummaryWindow
  {
    std::chrono::milliseconds max_age;
    int age_buckets;
  };

  // The last two cannot be converted to the duration that prometheus-cpp keeps the window in
  SummaryWindow const invalid_summary_windows[] = {{std::chrono::seconds{60}, 0},
                                                   {std::chrono::seconds{60}, -1},
                                                   {std::chrono::milliseconds{0}, 5},
                                                   {(std::chrono::milliseconds::max)(), 5},
                                                   {(std::chrono::milliseconds::min)(), 5}};

  size_t accepted_invalid_summaries{0};
  for (SummaryWindow const& window : invalid_summary_windows)
  {
    try
    {
      prometheus_sink->register_summary(response_size, "Response size", {{0.5, 0.05}},
                                        window.max_age, window.age_buckets);
      ++accepted_invalid_summaries;
    }
    catch (std::exception const&)
    {
    }

    try
    {
      prometheus_sink->register_summary_family("request_size_bytes", "Request size", {{0.5, 0.05}},
                                               window.max_age, window.age_buckets);
      ++accepted_invalid_summaries;
    }
    catch (std::exception const&)
    {
    }
  }

  prometheus_sink->register_summary(response_size, "Response size", {{0.5, 0.05}});
  prometheus_sink->register_summary_family("request_size_bytes", "Request size", {{0.5, 0.05}});

  // The bucket helpers reject NaN and infinite arguments, e.g. a width that was computed from a
  // division by zero. prometheus-cpp takes boundaries that are NaN for sorted
  double const not_a_number = std::numeric_limits<double>::quiet_NaN();
  double const infinity = std::numeric_limits<double>::infinity();

  struct BucketArguments
  {
    double first;
    double second;
  };

  BucketArguments const invalid_bucket_arguments[] = {
    {not_a_number, 1.0}, {infinity, 1.0}, {1.0, not_a_number}, {1.0, infinity}};

  size_t accepted_invalid_buckets{0};
  for (BucketArguments const& arguments : invalid_bucket_arguments)
  {
    try
    {
      (void)quill::PrometheusSink::linear_buckets(arguments.first, arguments.second, 3);
      ++accepted_invalid_buckets;
    }
    catch (std::exception const&)
    {
    }

    try
    {
      (void)quill::PrometheusSink::exponential_buckets(arguments.first, arguments.second + 1.0, 3);
      ++accepted_invalid_buckets;
    }
    catch (std::exception const&)
    {
    }
  }

  if (quill::PrometheusSink::linear_buckets(-1.0, 0.5, 3) !=
      quill::PrometheusSink::HistogramBuckets{-1.0, -0.5, 0.0})
  {
    ++accepted_invalid_buckets;
  }

  if (quill::PrometheusSink::exponential_buckets(1.0, 2.0, 4) !=
      quill::PrometheusSink::HistogramBuckets{1.0, 2.0, 4.0, 8.0})
  {
    ++accepted_invalid_buckets;
  }

  // Each gauge applies its samples in its own update mode
  using GaugeUpdateMode = quill::PrometheusSink::GaugeUpdateMode;

  quill::MetricMetadata const* temperature =
    quill::Frontend::create_metric("temperature_celsius", "temperature_celsius", {{"room", "a"}});
  quill::MetricMetadata const* connections_open =
    quill::Frontend::create_metric("connections_open", "connections", {{"state", "open"}});
  quill::MetricMetadata const* connections_closed =
    quill::Frontend::create_metric("connections_closed", "connections", {{"state", "closed"}});

  prometheus_sink->register_gauge(temperature, "Temperature", GaugeUpdateMode::Set);
  prometheus_sink->register_gauge(connections_open, "Connections", GaugeUpdateMode::Add);
  prometheus_sink->register_gauge(connections_closed, "Connections", GaugeUpdateMode::Sub);
  prometheus_sink->register_gauge_family("queue_depth", "Queue depth", GaugeUpdateMode::Add);

  // A family registered after a metric of its name sets the update mode of its runtime labels,
  // and a later family registration keeps it
  quill::MetricMetadata const* pool_size =
    quill::Frontend::create_metric("pool_size_static", "pool_size", {{"pool", "static"}});
  prometheus_sink->register_gauge(pool_size, "Pool size", GaugeUpdateMode::Set);
  prometheus_sink->register_gauge_family("pool_size", "Pool size", GaugeUpdateMode::Add);
  prometheus_sink->register_gauge_family("pool_size", "Pool size", GaugeUpdateMode::Set);

  // Every registration below is invalid and must throw
  quill::MetricMetadata const* rejected_total =
    quill::Frontend::create_metric("rejected_total", "rejected_total", {{"method", "GET"}});
  quill::MetricMetadata const* invalid_metric_name =
    quill::Frontend::create_metric("invalid_metric_name", "invalid-name", {});
  quill::MetricMetadata const* invalid_label_name =
    quill::Frontend::create_metric("invalid_label_name", "rejected_total", {{"invalid-label", "x"}});
  quill::MetricMetadata const* duplicate_label_key = quill::Frontend::create_metric(
    "duplicate_label_key", "rejected_total", {{"method", "GET"}, {"method", "POST"}});
  quill::MetricMetadata const* requests_total_post =
    quill::Frontend::create_metric("requests_total_post", "requests_total", {{"method", "POST"}});

  struct InvalidRegistration
  {
    quill::MetricMetadata const* metric_metadata;
    char const* help;
    quill::PrometheusSink::Labels constant_labels;
  };

  InvalidRegistration const invalid_registrations[] = {
    {nullptr, "Null metadata", {}},
    {invalid_metric_name, "Invalid metric name", {}},
    {rejected_total, "Invalid constant label name", {{"invalid-label", "x"}}},
    {invalid_label_name, "Invalid metric label name", {}},
    {rejected_total, "Label defined twice", {{"method", "POST"}}},
    {duplicate_label_key, "Duplicate label key", {}},
    {requests_total_post, "Different help text", {}},
    {requests_total, "Total number of handled requests", {}}};

  size_t accepted_invalid_registrations{0};
  for (InvalidRegistration const& registration : invalid_registrations)
  {
    try
    {
      prometheus_sink->register_counter(registration.metric_metadata, registration.help,
                                        registration.constant_labels);
      std::fprintf(stderr, "registration \"%s\" was accepted\n", registration.help);
      ++accepted_invalid_registrations;
    }
    catch (std::exception const&)
    {
    }
  }

  quill::Logger* logger = quill::Frontend::create_or_get_logger("prometheus_logger", prometheus_sink);

  logger->publish_metric(requests_total, 1.0);
  logger->publish_dynamic_metric("dynamic_requests_total", {{"method", "POST"}}, 1.0);
  logger->publish_metric(route_a_latency, 0.2);
  logger->publish_metric(queue_latency, 0.2);
  logger->publish_dynamic_metric("batch_size", {{"stage", "decode"}}, 5.0);
  logger->publish_dynamic_metric("job_duration_seconds", {{"queue", "a"}}, 0.2);
  logger->publish_metric(response_size, 512.0);
  logger->publish_dynamic_metric("request_size_bytes", {{"route", "a"}}, 256.0);

  for (double const value : {2.0, 3.0})
  {
    logger->publish_metric(temperature, value * 10.0);
    logger->publish_metric(connections_open, value);
    logger->publish_metric(connections_closed, value);
    logger->publish_dynamic_metric("queue_depth", {{"queue", "a"}}, value);
    logger->publish_metric(pool_size, value);
    logger->publish_dynamic_metric("pool_size", {{"pool", "dynamic"}}, value);
  }

  logger->flush_log();

  struct ExpectedSample
  {
    char const* family_name;
    char const* label_name;
    char const* label_value;
  };

  ExpectedSample const expected_samples[] = {
    {"request_latency_seconds", "route", "a"}, {"queue_latency_seconds", "queue", "orders"},
    {"app_latency_seconds", "source", "app"},  {"app_owned_seconds", "source", "app"},
    {"batch_size", "stage", "decode"},         {"job_duration_seconds", "queue", "a"}};

  size_t missing_samples{0};
  for (ExpectedSample const& expected : expected_samples)
  {
    uint64_t const sample_count = histogram_sample_count(*prometheus_sink, expected.family_name,
                                                         expected.label_name, expected.label_value);

    if (sample_count != 1)
    {
      std::fprintf(stderr, "expected 1 sample for %s{%s=\"%s\"}, got %llu\n", expected.family_name,
                   expected.label_name, expected.label_value, static_cast<unsigned long long>(sample_count));
      ++missing_samples;
    }
  }

  struct ExpectedGauge
  {
    char const* family_name;
    char const* label_name;
    char const* label_value;
    double value;
  };

  ExpectedGauge const expected_gauges[] = {
    {"temperature_celsius", "room", "a", 30.0}, {"connections", "state", "open", 5.0},
    {"connections", "state", "closed", -5.0},   {"queue_depth", "queue", "a", 5.0},
    {"pool_size", "pool", "static", 3.0},       {"pool_size", "pool", "dynamic", 5.0}};

  size_t wrong_gauges{0};
  for (ExpectedGauge const& expected : expected_gauges)
  {
    double const value =
      gauge_value(*prometheus_sink, expected.family_name, expected.label_name, expected.label_value);

    // Also true for NaN, which gauge_value() returns for a missing series
    if (!(std::fabs(value - expected.value) < 1e-9))
    {
      std::fprintf(stderr, "expected %s{%s=\"%s\"} to be %g, got %g\n", expected.family_name,
                   expected.label_name, expected.label_value, expected.value, value);
      ++wrong_gauges;
    }
  }

  // Unregistering removes the series of a counter, a gauge and a summary. A second unregistration
  // finds nothing to remove
  size_t wrong_unregistrations{0};
  for (quill::MetricMetadata const* metric : {requests_total, connections_open, response_size})
  {
    if (!prometheus_sink->unregister_metric(metric) || prometheus_sink->unregister_metric(metric))
    {
      std::fprintf(stderr, "unregistering %s did not remove it exactly once\n",
                   std::string{metric->metric_key()}.c_str());
      ++wrong_unregistrations;
    }
  }

  // A sample of an unregistered series is ignored, while its family keeps its other series
  logger->publish_metric(connections_open, 7.0);
  logger->flush_log();

  prometheus::Registry const& registry = prometheus_sink->registry();
  if (has_series(registry, "requests_total", "method", "GET") ||
      has_series(registry, "response_size_bytes", "route", "a") ||
      !std::isnan(gauge_value(*prometheus_sink, "connections", "state", "open")) ||
      !(std::fabs(gauge_value(*prometheus_sink, "connections", "state", "closed") + 5.0) < 1e-9))
  {
    std::fprintf(stderr, "unregistered series were not removed, or other series were\n");
    ++wrong_unregistrations;
  }

  // A registry that throws for a second family of a name has no other owner of the family, so
  // unregistering its last series removes the family too, and the name can be registered again
  auto throwing_registry_sink = quill::Frontend::create_or_get_sink<quill::PrometheusSink>(
    "prometheus_throwing_registry_sink", prometheus::Registry::InsertBehavior::Throw);

  quill::MetricMetadata const* throwing_registry_total = quill::Frontend::create_metric(
    "throwing_registry_total", "throwing_registry_total", {{"method", "GET"}});
  throwing_registry_sink->register_counter(throwing_registry_total, "Requests");
  throwing_registry_sink->unregister_metric(throwing_registry_total);

  try
  {
    prometheus::BuildCounter()
      .Name("throwing_registry_total")
      .Help("Requests")
      .Register(throwing_registry_sink->registry());
  }
  catch (std::exception const&)
  {
    std::fprintf(stderr, "unregistering the last series did not remove its family\n");
    ++wrong_unregistrations;
  }

  if (accepted_invalid_summaries != 0)
  {
    std::fprintf(stderr, "%zu summaries with an invalid window were registered\n", accepted_invalid_summaries);
  }

  if (accepted_invalid_buckets != 0)
  {
    std::fprintf(stderr, "%zu calls of the bucket helpers had an unexpected result\n", accepted_invalid_buckets);
  }

  quill::Frontend::remove_logger(logger);
  quill::Backend::stop();

  bool const passed = (missing_samples == 0) && (wrong_gauges == 0) &&
    (accepted_invalid_summaries == 0) && (accepted_invalid_buckets == 0) &&
    (accepted_invalid_registrations == 0) && (wrong_unregistrations == 0);

  return passed ? 0 : 1;
}
