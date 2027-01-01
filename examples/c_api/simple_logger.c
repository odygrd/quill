#include "quill/c/c_api.h"

/**
 * This example logs from C. Its C++ file is quill_c_api.cpp.
 */

int main(void)
{
  quill_logger* logger = quill_simple_logger("stdout");

  QUILL_LOG_INFO(logger, "Hello from {}!", "C");
  QUILL_LOG_WARNING(logger, "Request {} took {:.2f} ms", 42, 12.5);

  quill_stop();
  return 0;
}
