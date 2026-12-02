#include "doctest/doctest.h"

#include "quill/backend/SignalHandler.h"

#include <csignal>

TEST_CASE("signal_handler_returns_for_a_second_signal_on_the_thread_running_it_in_process")
{
  // This thread is running the handler when a second signal arrives on it, which on Windows is
  // also how the CRT runs the handler of a signal raised by the handler itself. The handler
  // returns instead of waiting for itself, without taking the lock or starting an alarm
  auto& context = quill::detail::SignalHandlerContext::instance();
  uint32_t const thread_id = quill::detail::get_thread_id();
  uint32_t const owner_id = (thread_id != 0) ? thread_id : 1;
  context.lock.store(owner_id);

  quill::detail::on_signal<quill::FrontendOptions>(SIGTERM);

  CHECK_EQ(context.lock.load(), owner_id);
  CHECK_EQ(context.signal_number.load(), 0);

  context.lock.store(0);
  std::signal(SIGTERM, SIG_DFL);
}
