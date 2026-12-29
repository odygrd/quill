#include "doctest/doctest.h"

#include "quill/backend/SignalHandler.h"
#include "quill/backend/SignalHandlerFlush.h"
#include "quill/backend/ThreadUtilities.h"

#include <csignal>
#include <cstdint>

#if !defined(_WIN32)
  #include <cerrno>
  #include <chrono>
  #include <pthread.h>
  #include <signal.h>
  #include <thread>
#endif

TEST_CASE("signal_handler_returns_for_a_second_signal_on_the_thread_running_it_in_process")
{
  // This thread is running the handler when a second signal arrives on it, which on Windows is
  // also how the CRT runs the handler of a signal raised by the handler itself. The handler
  // returns instead of waiting for itself, without taking the lock or starting an alarm
  auto& context = quill::detail::SignalHandlerContext::instance();
  uint32_t const thread_id = quill::detail::get_thread_id();
  uint32_t const owner_id = (thread_id != 0) ? thread_id : 1;
  context.lock.store(owner_id);

  quill::detail::on_signal(SIGTERM);

  CHECK_EQ(context.lock.load(), owner_id);
  CHECK_EQ(context.signal_number.load(), 0);

  context.lock.store(0);
  std::signal(SIGTERM, SIG_DFL);
}

TEST_CASE("signal_handler_on_the_backend_thread_takes_the_default_action_without_waiting")
{
#if defined(_WIN32)
  return;
#else
  // A fault on the backend thread while another thread runs the handler, which waits for the
  // backend thread to write its message. The handler takes the default action of the signal at
  // once instead of waiting for the other thread. The default action of SIGWINCH is to ignore it
  auto& context = quill::detail::SignalHandlerContext::instance();
  uint32_t const thread_id = quill::detail::get_thread_id();
  context.backend_thread_id.store(thread_id);
  context.lock.store(thread_id + 1);

  quill::detail::SignalHandlerRestoreEntry previous{};
  REQUIRE(quill::detail::install_signal_handler(SIGWINCH, quill::detail::on_signal, previous));

  std::raise(SIGWINCH);

  struct sigaction action_after_signal{};
  sigaction(SIGWINCH, nullptr, &action_after_signal);

  quill::detail::restore_signal_handler_entries({previous});
  CHECK_EQ(context.lock.load(), thread_id + 1);
  CHECK_EQ(context.signal_number.load(), 0);
  CHECK(action_after_signal.sa_handler == SIG_DFL);

  context.lock.store(0);
  context.backend_thread_id.store(0);
#endif
}

TEST_CASE("signal_handler_wait_preserves_errno_when_interrupted")
{
#if defined(_WIN32)
  return;
#else
  // An application can resume after a signal. A second signal during the wait must not replace
  // the error from the interrupted application with EINTR.
  quill::detail::SignalHandlerRestoreEntry previous{};
  REQUIRE(quill::detail::install_signal_handler(SIGUSR1, [](int, siginfo_t*, void*) {}, previous));

  pthread_t const caller = pthread_self();
  int result{-1};
  std::thread interrupt{[caller, &result]()
                        {
                          std::this_thread::sleep_for(std::chrono::milliseconds{10});
                          result = pthread_kill(caller, SIGUSR1);
                        }};

  errno = EDOM;
  quill::detail::sleep_in_signal_handler(100'000'000);
  int const error_after_wait = errno;

  interrupt.join();
  quill::detail::restore_signal_handler_entries({previous});
  CHECK_EQ(result, 0);
  CHECK_EQ(error_after_wait, EDOM);
#endif
}
