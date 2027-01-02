#include "quill/c/c_api.h"

#include <stdint.h>

enum state
{
  STATE_IDLE,
  STATE_BUSY = 7
};

struct flags
{
  unsigned int priority : 3;
  int offset : 4;
};

/** The log statements of CApiTest.cpp. Returns the line of the first one */
int quill_test_log_from_c(quill_logger* logger);

int quill_test_log_from_c(quill_logger* logger)
{
  int const first_line = __LINE__ + 1;
  QUILL_LOG_INFO(logger, "no arguments");

  QUILL_LOG_INFO(logger, "bool {} char {}", (bool)true, (char)'c');
#if defined(_MSC_VER) && (_MSC_VER < 1944)
  short const smallest_type = -1; // This compiler does not tell a signed char from a char
#else
  signed char const smallest_type = -1;
#endif
  QUILL_LOG_INFO(logger, "signed {} {} {} {} {}", smallest_type, (short)-2, -3, -4L, -5LL);
  QUILL_LOG_INFO(logger, "unsigned {} {} {} {} {}", (unsigned char)1, (unsigned short)2, 3U, 4UL, 5ULL);

  enum state const state = STATE_BUSY;
  struct flags const flags = {5, -2};
  QUILL_LOG_INFO(logger, "enumerations {} {} bit-fields {} {}", state, STATE_IDLE, flags.priority,
                 flags.offset);

  QUILL_LOG_INFO(logger, "floating point {} {} {}", 0.1F, 0.2, 0.3L);
  QUILL_LOG_INFO(logger, "pointers {} {}", (void*)(uintptr_t)0x12, (void const*)(uintptr_t)0x34);
  QUILL_LOG_INFO(logger, "format {:>4} {:.2f} {:#x} {:?}", 1, 2.0, 255, "text");
  QUILL_LOG_INFO(logger, "named {user} {action}", "user_1", "login");

  char text[] = "text";
  char* const null_text = NULL;
  QUILL_LOG_INFO(logger, "strings {} {} [{}]", "literal", text, null_text);
  text[0] = 'n';

  QUILL_LOG_INFO(logger, "maximum {} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {}", "a", "b", "c",
                 "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p");

  // An argument is evaluated once, and only when the message is logged
  int count = 0;
  QUILL_LOG_DEBUG(logger, "disabled {}", ++count);
  QUILL_LOG_INFO(NULL, "no logger {}", ++count);
  QUILL_LOG_INFO(logger, "evaluated {}", ++count);

  quill_set_log_level(logger, QUILL_LOG_LEVEL_TRACE_L3);
  QUILL_LOG_TRACE_L3(logger, "level 0");
  QUILL_LOG_TRACE_L2(logger, "level 1");
  QUILL_LOG_TRACE_L1(logger, "level 2");
  QUILL_LOG_DEBUG(logger, "level 3");
  QUILL_LOG_INFO(logger, "level 4");
  QUILL_LOG_NOTICE(logger, "level 5");
  QUILL_LOG_WARNING(logger, "level 6");
  QUILL_LOG_ERROR(logger, "level 7");
  QUILL_LOG_CRITICAL(logger, "level 8");
  QUILL_LOG_DYNAMIC(logger, QUILL_LOG_LEVEL_ERROR, "dynamic level");

  return first_line;
}
