#include "doctest/doctest.h"

#include "quill/Backend.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <thread>
#include <vector>

#if !defined(_WIN32)
  #include <signal.h>
#endif

using namespace quill;

namespace
{
#if !defined(_WIN32)
/** @return the signals that the backend thread blocks, read on that thread */
sigset_t read_backend_thread_blocked_signals(BackendOptions backend_options, bool with_signal_handler)
{
  std::atomic<bool> is_read{false};
  sigset_t blocked_signals;
  sigemptyset(&blocked_signals);

  backend_options.backend_worker_on_poll_begin = [&is_read, &blocked_signals]()
  {
    if (!is_read.load())
    {
      pthread_sigmask(SIG_BLOCK, nullptr, &blocked_signals);
      is_read.store(true);
    }
  };

  if (with_signal_handler)
  {
    // Without installing handlers or the alarm
    SignalHandlerOptions signal_handler_options;
    signal_handler_options.catchable_signals.clear();
    signal_handler_options.timeout_seconds = 0;
    Backend::start(backend_options, signal_handler_options);
  }
  else
  {
    Backend::start(backend_options);
  }

  while (!is_read.load())
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }

  Backend::stop();
  return blocked_signals;
}

/** Checks the signals that the default BackendOptions::blocked_signals blocks and leaves alone */
void check_default_blocked_signals(sigset_t const& blocked_signals)
{
  for (int const signal_number : {SIGTERM, SIGINT, SIGHUP, SIGQUIT, SIGUSR1, SIGUSR2, SIGALRM})
  {
    CHECK_EQ(sigismember(&blocked_signals, signal_number), 1);
  }

  for (int const signal_number : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGTRAP, SIGSYS, SIGPIPE, SIGXFSZ, SIGPROF})
  {
    CHECK_EQ(sigismember(&blocked_signals, signal_number), 0);
  }

  #if defined(SIGRTMIN)
  CHECK_EQ(sigismember(&blocked_signals, SIGRTMIN), 1);
  CHECK_EQ(sigismember(&blocked_signals, SIGRTMAX), 1);
  #endif
}
#endif
} // namespace

/**
 * The backend thread blocks BackendOptions::blocked_signals in addition to the signals of the
 * thread that starts it, with and without the built-in handler, and without changing the signal
 * mask of that thread. By default the signals sent to the process, whose handlers then run on
 * threads that can wait for it, but not the signals that it causes itself and SIGPROF.
 */
TEST_CASE("backend_thread_signal_mask")
{
#if defined(_WIN32)
  return;
#else
  sigset_t caller_mask_before;
  REQUIRE_EQ(pthread_sigmask(SIG_BLOCK, nullptr, &caller_mask_before), 0);
  REQUIRE_EQ(sigismember(&caller_mask_before, SIGTERM), 0);
  REQUIRE_EQ(sigismember(&caller_mask_before, SIGUSR2), 0);

  check_default_blocked_signals(read_backend_thread_blocked_signals(BackendOptions{}, false));
  check_default_blocked_signals(read_backend_thread_blocked_signals(BackendOptions{}, true));

  // Only the listed signals
  BackendOptions one_signal_options;
  one_signal_options.blocked_signals = std::vector<int>{SIGUSR1};
  sigset_t const one_signal_blocked = read_backend_thread_blocked_signals(one_signal_options, false);
  CHECK_EQ(sigismember(&one_signal_blocked, SIGUSR1), 1);
  CHECK_EQ(sigismember(&one_signal_blocked, SIGTERM), 0);

  // An empty list leaves the signals that the backend thread inherits from the thread that starts it
  sigset_t inherited_signals;
  sigemptyset(&inherited_signals);
  sigaddset(&inherited_signals, SIGUSR2);
  REQUIRE_EQ(pthread_sigmask(SIG_BLOCK, &inherited_signals, nullptr), 0);

  BackendOptions no_signal_options;
  no_signal_options.blocked_signals.clear();
  sigset_t const no_signal_blocked = read_backend_thread_blocked_signals(no_signal_options, true);

  sigset_t caller_mask_after;
  REQUIRE_EQ(pthread_sigmask(SIG_SETMASK, &caller_mask_before, &caller_mask_after), 0);

  CHECK_EQ(sigismember(&no_signal_blocked, SIGUSR2), 1);
  CHECK_EQ(sigismember(&no_signal_blocked, SIGTERM), 0);
  CHECK_EQ(sigismember(&no_signal_blocked, SIGINT), 0);

  // The starts left the signal mask of the calling thread unchanged
  CHECK_EQ(sigismember(&caller_mask_after, SIGUSR2), 1);
  CHECK_EQ(sigismember(&caller_mask_after, SIGTERM), 0);
  CHECK_EQ(sigismember(&caller_mask_after, SIGINT), sigismember(&caller_mask_before, SIGINT));
#endif
}
