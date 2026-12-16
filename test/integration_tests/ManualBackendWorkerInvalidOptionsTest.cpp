#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/core/QuillError.h"

#include <chrono>
#include <memory>
#include <string>

using namespace quill;

/***/
TEST_CASE("manual_backend_worker_invalid_options")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  ManualBackendWorker* manual_backend_worker = Backend::acquire_manual_backend_worker();

  std::weak_ptr<int> callback_state;

  {
    auto const state = std::make_shared<int>(0);
    callback_state = state;

    BackendOptions backend_options;
    backend_options.error_notifier = [state](std::string const&) {};

    // Rejected before its conversion to nanoseconds can overflow
    backend_options.rdtsc_resync_interval = (std::chrono::milliseconds::max)();

    REQUIRE_THROWS_AS(manual_backend_worker->init(backend_options), QuillError);
  }

  // The worker keeps nothing of the rejected options, e.g. an object that a callback owns
  REQUIRE(callback_state.expired());

  // A valid init() still works after the rejected one
  manual_backend_worker->init(BackendOptions{});
  manual_backend_worker->poll();
  manual_backend_worker->shutdown();
#endif
}
