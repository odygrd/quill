#include "doctest/doctest.h"

#include "quill/backend/SignalHandler.h"

#include <csignal>
#include <vector>

#if !defined(_WIN32)
  #include <pthread.h>

namespace
{
sig_atomic_t volatile handler_ran_on_alternate_stack{0};

void record_alternate_stack(int, siginfo_t*, void*)
{
  stack_t current{};
  sigaltstack(nullptr, &current);
  handler_ran_on_alternate_stack = ((current.ss_flags & SS_ONSTACK) != 0) ? 1 : 0;
}
} // namespace
#endif

TEST_CASE("signal_handler_runs_on_alternate_stack")
{
#if defined(_WIN32)
  return;
#else
  // A handler on the alternate stack of the thread can still run after a stack overflow
  std::vector<char> alternate_stack(64u * 1024u);
  stack_t stack{};
  stack.ss_sp = alternate_stack.data();
  stack.ss_size = alternate_stack.size();
  stack_t previous_stack{};
  REQUIRE_EQ(sigaltstack(&stack, &previous_stack), 0);

  quill::detail::SignalHandlerRestoreEntry previous{};
  REQUIRE(quill::detail::install_signal_handler(SIGUSR1, record_alternate_stack, previous));
  CHECK_EQ(pthread_kill(pthread_self(), SIGUSR1), 0);
  quill::detail::restore_signal_handler_entries({previous});
  sigaltstack(&previous_stack, nullptr);

  int const ran_on_alternate_stack = handler_ran_on_alternate_stack;
  CHECK_EQ(ran_on_alternate_stack, 1);
#endif
}
