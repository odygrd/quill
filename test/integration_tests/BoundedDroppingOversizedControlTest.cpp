#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/sinks/NullSink.h"

#include <string>

struct BoundedControlOptions : quill::FrontendOptions
{
  static constexpr quill::QueueType queue_type = quill::QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 4096;
};

TEST_CASE("bounded_dropping_oversized_control")
{
  using Frontend = quill::FrontendImpl<BoundedControlOptions>;
  auto sink = Frontend::create_sink<quill::NullSink>("bounded_dropping_control_sink");
  auto* logger = Frontend::create_logger("bounded_dropping_control_logger", sink,
                                         quill::PatternFormatterOptions{}, quill::ClockSource::system());

  std::string const oversized(8192, 'x');
#if !defined(QUILL_NO_EXCEPTIONS)
  CHECK_THROWS_AS(logger->set_mdc("request", oversized), quill::QuillError);
  CHECK_THROWS_AS(logger->erase_mdc(oversized), quill::QuillError);
#endif
  CHECK_FALSE(logger->publish_dynamic_metric("oversized_metric", {{"label", oversized}}, 1.0));

  // Control events that fit, on a full queue. No backend runs to make space, so they are dropped
  // instead of waiting for it
  static constexpr quill::MacroMetadata metadata{
    "", "", "message", nullptr, quill::LogLevel::Info, quill::MacroMetadata::Event::Log};
  while (logger->log_statement(&metadata))
  {
  }

  logger->set_mdc("request", "small");
  logger->erase_mdc("request");
  logger->clear_mdc();
  logger->init_backtrace(2u);
  logger->flush_backtrace();

  // A metric on the full queue is dropped, with the default clock source too
  auto* tsc_logger = Frontend::create_logger("bounded_dropping_control_tsc_logger", sink);
  quill::MetricMetadata const* metric =
    Frontend::create_metric("bounded_dropping_control_metric", "bounded_dropping_control_total");
  CHECK_FALSE(tsc_logger->publish_metric(metric, 1.0));
  CHECK_FALSE(logger->publish_metric(metric, 1.0));

  // With a running backend, a control event on the full queue waits until there is space
  quill::BackendOptions options;
  options.error_notifier = {};
  quill::Backend::start(options);
  logger->set_mdc("request", "small");
  quill::Backend::stop();
}
