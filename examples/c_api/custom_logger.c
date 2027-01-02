#include "quill/c/c_api.h"

/**
 * This example logs from C with a logger that has more than one sink. Its C++ file is
 * init_logging.cpp, as the sinks and options of a logger are chosen in C++.
 */

void init_logging(char const* json_file);

int main(void)
{
  init_logging("example_c_api.json");

  quill_logger* logger = quill_get_logger("app");
  QUILL_LOG_INFO(logger, "User {user} logged in from {address}", "alice", "10.0.0.5");

  quill_stop();
  return 0;
}
