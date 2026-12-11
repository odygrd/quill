#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/Codec.h"
#include "quill/core/DynamicFormatArgStore.h"
#include "quill/core/InlinedVector.h"
#include "quill/core/LoggerBase.h"
#include "quill/sinks/NullSink.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

using namespace quill;

#if !defined(QUILL_NO_EXCEPTIONS)
namespace
{
/** Its decoder throws, so the final drain reports the error and skips the record */
struct ThrowsOnDecode
{
};
} // namespace

template <>
struct quill::Codec<ThrowsOnDecode>
{
  static size_t compute_encoded_size(SizeCacheVector&, ThrowsOnDecode const&) noexcept { return 0; }

  static void encode(std::byte*&, SizeCacheVector const&, uint32_t&, ThrowsOnDecode const&) noexcept
  {
  }

  static void decode_and_store_arg(std::byte*&, DynamicFormatArgStore*)
  {
    throw std::runtime_error{"decode failed"};
  }
};
#endif

/**
 * shutdown() reports the error of a record that its final drain cannot decode, skips the record and
 * stops the worker, so flush_log() and remove_logger_blocking() return at once
 */
TEST_CASE("manual_backend_worker_shutdown_error")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  std::string error;
  BackendOptions backend_options;
  backend_options.error_notifier = [&error](std::string const& message) { error = message; };

  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();
  manual_backend_worker->init(backend_options);

  Logger* logger = Frontend::create_or_get_logger(
    "logger", Frontend::create_or_get_sink<NullSink>("manual_backend_worker_shutdown_error_sink"));
  LOG_INFO(logger, "{}", ThrowsOnDecode{});

  manual_backend_worker->shutdown();
  CHECK_EQ(error, "Quill ERROR: Dropped a record that failed to decode: decode failed");
  REQUIRE_FALSE(detail::LoggerBase::is_backend_running());
  REQUIRE_FALSE(detail::LoggerBase::is_current_thread_backend_thread());
  REQUIRE_EQ(Backend::get_thread_id(), 0);

  logger->flush_log();
  Frontend::remove_logger_blocking(logger);
#endif
}
