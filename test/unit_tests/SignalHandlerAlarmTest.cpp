#include "doctest/doctest.h"

#include "quill/backend/SignalHandler.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <thread>

#if !defined(_WIN32)
  #include <sys/resource.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

TEST_CASE("signal_alarm_unblocks_original_signal")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#else
  for (int const original_signal : {SIGTERM, SIGABRT, SIGSEGV})
  {
    pid_t const child = fork();
    REQUIRE_NE(child, -1);
    if (child == 0)
    {
      // Avoid leaving core files in the test directory. Termination must still use the
      // original default signal action, rather than an exit code or a different signal.
      rlimit const core_limit{0, 0};
      setrlimit(RLIMIT_CORE, &core_limit);
      sigset_t blocked_signals;
      sigemptyset(&blocked_signals);
      sigaddset(&blocked_signals, original_signal);
      pthread_sigmask(SIG_BLOCK, &blocked_signals, nullptr);
      quill::detail::SignalHandlerContext::instance().signal_number.store(original_signal);
      quill::detail::on_alarm(SIGALRM);
      std::_Exit(1);
    }

    int status{0};
    REQUIRE_EQ(waitpid(child, &status, 0), child);
    CHECK(WIFSIGNALED(status));
    CHECK_EQ(WTERMSIG(status), original_signal);
  }
#endif
}

TEST_CASE("signal_handler_without_timeout_keeps_application_alarm")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#else
  pid_t const child = fork();
  REQUIRE_NE(child, -1);
  if (child == 0)
  {
    // The handler returns after SIGWINCH, whose default action is to ignore it
    quill::detail::SignalHandlerContext::instance().signal_handler_timeout_seconds.store(0);
    alarm(100);
    quill::detail::on_signal<quill::FrontendOptions>(SIGWINCH);
    std::_Exit(alarm(0) != 0 ? 0 : 1);
  }

  int status{0};
  REQUIRE_EQ(waitpid(child, &status, 0), child);
  REQUIRE(WIFEXITED(status));
  CHECK_EQ(WEXITSTATUS(status), 0);
#endif
}

TEST_CASE("signal_handler_return_cancels_alarm_and_releases_handler")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#else
  // Both ways the handler returns after SIGWINCH: re-raised, and handled without re-raising
  for (bool const should_reraise_signal : {true, false})
  {
    pid_t const child = fork();
    REQUIRE_NE(child, -1);
    if (child == 0)
    {
      auto& context = quill::detail::SignalHandlerContext::instance();
      context.signal_handler_timeout_seconds.store(100);
      context.should_reraise_signal.store(should_reraise_signal);
      quill::detail::on_signal<quill::FrontendOptions>(SIGWINCH);

      bool const released =
        (alarm(0) == 0) && (context.lock.load() == 0) && (context.signal_number.load() == 0);
      std::_Exit(released ? 0 : 1);
    }

    int status{0};
    REQUIRE_EQ(waitpid(child, &status, 0), child);
    REQUIRE(WIFEXITED(status));
    CHECK_EQ(WEXITSTATUS(status), 0);
  }
#endif
}

TEST_CASE("signal_alarm_after_a_handled_signal_takes_its_own_default_action")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#else
  pid_t const child = fork();
  REQUIRE_NE(child, -1);
  if (child == 0)
  {
    // The handler returns after SIGWINCH, whose default action is to ignore it. A SIGALRM that
    // arrives later is not the alarm of that handler, and ends the process as SIGALRM. Before, the
    // alarm handler raised SIGWINCH again, which was ignored, and exited with a status
    quill::detail::SignalHandlerContext::instance().signal_handler_timeout_seconds.store(100);
    quill::detail::init_signal_handler<quill::FrontendOptions>({SIGWINCH});

    std::raise(SIGWINCH);
    std::raise(SIGALRM);
    std::_Exit(1);
  }

  int status{0};
  REQUIRE_EQ(waitpid(child, &status, 0), child);
  REQUIRE(WIFSIGNALED(status));
  CHECK_EQ(WTERMSIG(status), SIGALRM);
#endif
}

TEST_CASE("signal_handler_lets_a_waiting_thread_in_when_it_returns")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#else
  pid_t const child = fork();
  REQUIRE_NE(child, -1);
  if (child == 0)
  {
    // Another thread is running the handler while a second signal arrives on this thread
    auto& context = quill::detail::SignalHandlerContext::instance();
    context.signal_handler_timeout_seconds.store(0);
    context.lock.store(quill::detail::get_thread_id());

    std::atomic<bool> returned{false};
    std::thread second_thread{[&returned]()
                              {
                                quill::detail::on_signal<quill::FrontendOptions>(SIGWINCH);
                                returned.store(true);
                              }};

    std::this_thread::sleep_for(std::chrono::milliseconds{50});
    bool const waited = !returned.load();

    // The first handler returns
    quill::detail::release_signal_handler();

    for (int i = 0; (i < 2000) && !returned.load(); ++i)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }

    if (!returned.load())
    {
      std::_Exit(2);
    }

    second_thread.join();
    std::_Exit((waited && (context.lock.load() == 0)) ? 0 : 1);
  }

  int status{0};
  REQUIRE_EQ(waitpid(child, &status, 0), child);
  REQUIRE(WIFEXITED(status));
  CHECK_EQ(WEXITSTATUS(status), 0);
#endif
}

TEST_CASE("signal_handler_returns_for_a_second_signal_on_the_thread_running_it")
{
#if defined(_WIN32) || QUILL_HAS_FEATURE(thread_sanitizer) || defined(__SANITIZE_THREAD__)
  return;
#else
  pid_t const child = fork();
  REQUIRE_NE(child, -1);
  if (child == 0)
  {
    // This thread is running the handler, at any point up to its release, when a second signal
    // arrives on it. The handler returns instead of waiting for itself
    auto& context = quill::detail::SignalHandlerContext::instance();
    context.signal_handler_timeout_seconds.store(0);
    context.lock.store(quill::detail::get_thread_id());

    quill::detail::on_signal<quill::FrontendOptions>(SIGWINCH);

    std::_Exit((context.lock.load() == quill::detail::get_thread_id()) ? 0 : 1);
  }

  int status{0};
  REQUIRE_EQ(waitpid(child, &status, 0), child);
  REQUIRE(WIFEXITED(status));
  CHECK_EQ(WEXITSTATUS(status), 0);
#endif
}
