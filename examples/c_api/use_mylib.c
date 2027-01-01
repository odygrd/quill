#include "quill/c/c_api.h"

/**
 * This example logs from C through the logger of a shared library, mylib.cpp. Only the callers of
 * such a library log in this way: for a program of your own, see simple_logger.c.
 */

// The functions of the library, which are usually in a header of it
void mylib_init(void);
void mylib_run(int job);

int main(void)
{
  mylib_init();

  quill_logger* logger = quill_get_logger("mylib");
  QUILL_LOG_INFO(logger, "Starting {} jobs", 2);

  mylib_run(1);
  mylib_run(2);

  quill_stop();
  return 0;
}
