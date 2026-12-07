#include "doctest/doctest.h"

#include "quill/backend/SignalHandler.h"

#include <csignal>
#include <string>

TEST_CASE("signal_description_names_each_signal")
{
  struct SignalName
  {
    int signal_number;
    char const* name;
  };

  SignalName const signal_names[] = {
    {SIGABRT, "SIGABRT"},
    {SIGFPE, "SIGFPE"},
    {SIGILL, "SIGILL"},
    {SIGINT, "SIGINT"},
    {SIGSEGV, "SIGSEGV"},
    {SIGTERM, "SIGTERM"},
#if defined(SIGBUS)
    {SIGBUS, "SIGBUS"},
#endif
#if defined(SIGHUP)
    {SIGHUP, "SIGHUP"},
#endif
#if defined(SIGQUIT)
    {SIGQUIT, "SIGQUIT"},
#endif
#if defined(SIGTRAP)
    {SIGTRAP, "SIGTRAP"},
#endif
#if defined(SIGPIPE)
    {SIGPIPE, "SIGPIPE"},
#endif
#if defined(SIGALRM)
    {SIGALRM, "SIGALRM"},
#endif
#if defined(SIGUSR1)
    {SIGUSR1, "SIGUSR1"},
#endif
#if defined(SIGUSR2)
    {SIGUSR2, "SIGUSR2"},
#endif
#if defined(SIGXCPU)
    {SIGXCPU, "SIGXCPU"},
#endif
#if defined(SIGXFSZ)
    {SIGXFSZ, "SIGXFSZ"},
#endif
#if defined(SIGVTALRM)
    {SIGVTALRM, "SIGVTALRM"},
#endif
#if defined(SIGPROF)
    {SIGPROF, "SIGPROF"},
#endif
  };

  for (SignalName const& signal_name : signal_names)
  {
    CHECK_EQ(std::string{quill::detail::get_signal_description(signal_name.signal_number)},
             std::string{signal_name.name});
  }

  CHECK_EQ(std::string{quill::detail::get_signal_description(-1)}, std::string{"UNKNOWN"});
}
