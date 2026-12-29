#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#if defined(__APPLE__)
  #include <TargetConditionals.h>

  #if TARGET_OS_SIMULATOR
    #include <cstdlib>
    #include <unistd.h>

namespace
{
/**
 * The simulator does not start a program in the directory of the caller, where the tests write
 * their files. Set by run_on_ios_simulator.sh
 */
__attribute__((constructor)) void change_to_test_directory()
{
  char const* const directory = std::getenv("QUILL_TEST_DIRECTORY");

  if (directory && chdir(directory) != 0)
  {
    std::abort();
  }
}
} // namespace
  #endif
#endif
