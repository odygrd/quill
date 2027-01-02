/**
 * @page copyright
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

#include "quill/core/Attributes.h" // IWYU pragma: export

#include <stdbool.h>
#include <stddef.h>

/**
 * @file
 * The C API: logs from C11 code through the same loggers, sinks and backend as C++.
 *
 * A C file only needs this header. It has its own C versions of the QUILL_LOG_ macros, which share
 * their names with the macros in quill/LogMacros.h but are separate code.
 *
 * Quill itself is C++, so one C++ file of the program includes quill/c/c_api_impl.h, which defines
 * the functions below.
 *
 * @code
 * quill_logger* logger = quill_simple_logger("stdout");
 * QUILL_LOG_INFO(logger, "Request {} took {:.2f} ms", 42, 12.5);
 * @endcode
 */

/** A logger. The functions and macros do nothing for a NULL logger */
typedef struct quill_logger quill_logger;

/** The levels of quill::LogLevel */
typedef enum
{
  QUILL_LOG_LEVEL_TRACE_L3 = 0,
  QUILL_LOG_LEVEL_TRACE_L2 = 1,
  QUILL_LOG_LEVEL_TRACE_L1 = 2,
  QUILL_LOG_LEVEL_DEBUG = 3,
  QUILL_LOG_LEVEL_INFO = 4,
  QUILL_LOG_LEVEL_NOTICE = 5,
  QUILL_LOG_LEVEL_WARNING = 6,
  QUILL_LOG_LEVEL_ERROR = 7,
  QUILL_LOG_LEVEL_CRITICAL = 8,
  QUILL_LOG_LEVEL_NONE = 10 /**< Turns a logger off. 9 is not a level */
} quill_log_level;

/** Tells which member of the value of a quill_arg is set */
typedef enum
{
  QUILL_ARG_BOOL = 0,
  QUILL_ARG_CHAR = 1,
  QUILL_ARG_INT = 2,
  QUILL_ARG_UINT = 3,
  QUILL_ARG_FLOAT = 4,
  QUILL_ARG_DOUBLE = 5,
  QUILL_ARG_STRING = 6,
  QUILL_ARG_POINTER = 7
} quill_arg_type;

/** An argument of quill_log() */
typedef struct
{
  quill_arg_type type;
  union
  {
    bool bool_value;
    char char_value;
    long long int_value;
    unsigned long long uint_value;
    float float_value;
    double double_value;
    char const* string_value;
    void const* pointer_value;
  } value;
} quill_arg;

#ifdef __cplusplus
extern "C"
{
#endif

  /**
   * Returns the logger of an output, which the first call for this output creates. It also starts
   * the backend, unless it already runs.
   * @param output "stdout", "stderr" or a file name. It is also the name of the logger
   * @return NULL when the logger cannot be created, e.g. for a file that cannot be opened. The
   * reason is printed to stderr. A build with QUILL_NO_EXCEPTIONS ends the program instead
   */
  QUILL_EXPORT quill_logger* quill_simple_logger(char const* output);

  /**
   * Returns a logger by its name, e.g. one that C++ code created with other sinks or options.
   * @param name the name of the logger
   * @return NULL when there is no such logger
   */
  QUILL_EXPORT quill_logger* quill_get_logger(char const* name);

  /** Discards the messages below a level. The default is QUILL_LOG_LEVEL_INFO */
  QUILL_EXPORT void quill_set_log_level(quill_logger* logger, quill_log_level log_level);

  /**
   * Waits until the messages that the calling thread has logged are written. It returns at once
   * when the backend does not run.
   */
  QUILL_EXPORT void quill_flush_log(quill_logger* logger);

  /**
   * Writes the queued messages and stops the backend. A program does this by itself when it exits,
   * but not when Quill is in a Windows DLL: call it before the exit then, and always before you
   * unload a library that contains Quill.
   */
  QUILL_EXPORT void quill_stop(void);

  /** Tells if a logger logs the messages of a level. The macros call it before each message */
  QUILL_EXPORT bool quill_should_log(quill_logger const* logger, quill_log_level log_level);

  /**
   * Logs a message. The macros call it, and so does code in other languages, which cannot use them.
   *
   * The arguments are copied, with the characters of each string. The file, function and format
   * strings are not: they must stay valid and unchanged until the message is written, as string
   * literals do.
   * @param logger the logger
   * @param log_level the level of the message
   * @param file the source file of the call, or NULL
   * @param line the line of the call, or 0
   * @param function the function of the call, or NULL
   * @param format the format string
   * @param args the arguments of the format string, or NULL when there are none
   * @param num_args the number of arguments
   */
  QUILL_EXPORT void quill_log(quill_logger* logger, quill_log_level log_level, char const* file,
                              int line, char const* function, char const* format,
                              quill_arg const* args, size_t num_args);

#ifdef __cplusplus
}
#endif

#ifndef __cplusplus

  #if !defined(__STDC_VERSION__) || (__STDC_VERSION__ < 201112L)
    #error "quill/c/c_api.h needs C11, e.g. -std=c11, or /std:c11 with MSVC"
  #endif

  /**
   * Logs a message with up to 16 arguments: numbers, enumerations, bool, char, strings and void
   * pointers. A long double is logged as a double.
   *
   * The format string is a string literal, in the same syntax as in C++. The arguments are copied,
   * and they are evaluated only when the logger logs the level.
   */
  #define QUILL_LOG_TRACE_L3(logger, ...)                                                          \
    QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_TRACE_L3, __VA_ARGS__)
  #define QUILL_LOG_TRACE_L2(logger, ...)                                                          \
    QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_TRACE_L2, __VA_ARGS__)
  #define QUILL_LOG_TRACE_L1(logger, ...)                                                          \
    QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_TRACE_L1, __VA_ARGS__)
  #define QUILL_LOG_DEBUG(logger, ...) QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_DEBUG, __VA_ARGS__)
  #define QUILL_LOG_INFO(logger, ...) QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_INFO, __VA_ARGS__)
  #define QUILL_LOG_NOTICE(logger, ...)                                                            \
    QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_NOTICE, __VA_ARGS__)
  #define QUILL_LOG_WARNING(logger, ...)                                                           \
    QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_WARNING, __VA_ARGS__)
  #define QUILL_LOG_ERROR(logger, ...) QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_ERROR, __VA_ARGS__)
  #define QUILL_LOG_CRITICAL(logger, ...)                                                          \
    QUILL_DETAIL_LOG(logger, QUILL_LOG_LEVEL_CRITICAL, __VA_ARGS__)

  /** Logs a message whose level is known only at run time */
  #define QUILL_LOG_DYNAMIC(logger, log_level, ...) QUILL_DETAIL_LOG(logger, log_level, __VA_ARGS__)

  // The rest of this file implements the macros

  // Counts the arguments. The comma at the end is for statements without arguments, as the `...` of
  // a macro cannot be left out in C11
  #define QUILL_DETAIL_LOG(logger, log_level, ...)                                                 \
    QUILL_DETAIL_LOG_N(logger, log_level, QUILL_DETAIL_COUNT(__VA_ARGS__), __VA_ARGS__, )

  // The "" before the format makes sure that it is a string literal
  #define QUILL_DETAIL_LOG_N(logger, log_level, num_args, format, ...)                             \
    do                                                                                             \
    {                                                                                              \
      quill_logger* const quill_macro_logger_ = (logger);                                          \
      quill_log_level const quill_macro_log_level_ = (log_level);                                  \
                                                                                                   \
      if (quill_should_log(quill_macro_logger_, quill_macro_log_level_))                           \
      {                                                                                            \
        QUILL_DETAIL_BEGIN_IGNORE_WARNINGS                                                         \
        quill_log(quill_macro_logger_, quill_macro_log_level_, __FILE__, __LINE__, __func__,       \
                  "" format, QUILL_DETAIL_ARGS(num_args, __VA_ARGS__), num_args);                  \
        QUILL_DETAIL_END_IGNORE_WARNINGS                                                           \
      }                                                                                            \
    } while (0)

  // Harmless warnings about QUILL_DETAIL_ARG. Clang: _Generic does not evaluate an argument such as
  // ++count, but the function call after it does. GCC: an argument of 0 makes both results of
  // `1 ? (x) : 0` the same
  #if defined(__clang__)
    #define QUILL_DETAIL_BEGIN_IGNORE_WARNINGS                                                     \
      _Pragma("clang diagnostic push")                                                             \
        _Pragma("clang diagnostic ignored \"-Wunevaluated-expression\"")
    #define QUILL_DETAIL_END_IGNORE_WARNINGS _Pragma("clang diagnostic pop")
  #elif defined(__GNUC__)
    #define QUILL_DETAIL_BEGIN_IGNORE_WARNINGS                                                     \
      _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Wduplicated-branches\"")
    #define QUILL_DETAIL_END_IGNORE_WARNINGS _Pragma("GCC diagnostic pop")
  #else
    #define QUILL_DETAIL_BEGIN_IGNORE_WARNINGS
    #define QUILL_DETAIL_END_IGNORE_WARNINGS
  #endif

  // The number of arguments after the format: each one moves the numbers a place to the right
  #define QUILL_DETAIL_COUNT(...)                                                                  \
    QUILL_DETAIL_SELECT(__VA_ARGS__, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, )
  #define QUILL_DETAIL_SELECT(_0, _1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14,     \
                              _15, _16, number, ...)                                               \
    number

  // An array with each argument as a quill_arg
  #define QUILL_DETAIL_ARGS(num_args, ...)                                                         \
    (quill_arg const[]) { QUILL_DETAIL_ARGS_##num_args(__VA_ARGS__) }
  #define QUILL_DETAIL_ARGS_0(end) quill_detail_int_arg(0) // C has no empty arrays
  #define QUILL_DETAIL_ARGS_1(x, end) QUILL_DETAIL_ARG(x)
  #define QUILL_DETAIL_ARGS_2(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_1(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_3(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_2(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_4(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_3(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_5(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_4(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_6(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_5(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_7(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_6(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_8(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_7(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_9(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_8(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_10(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_9(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_11(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_10(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_12(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_11(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_13(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_12(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_14(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_13(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_15(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_14(__VA_ARGS__)
  #define QUILL_DETAIL_ARGS_16(x, ...) QUILL_DETAIL_ARG(x), QUILL_DETAIL_ARGS_15(__VA_ARGS__)

  // An argument as a quill_arg, by its type. `1 ? (x) : 0` has the type after the integer promotions,
  // so a small integer, a bit-field and an enumeration are an int or an unsigned int there
  #define QUILL_DETAIL_ARG(x)                                                                      \
    _Generic((x),                                                                                  \
      bool: quill_detail_bool_arg,                                                                 \
      char: quill_detail_char_arg,                                                                 \
      default: _Generic((1 ? (x) : 0),                                                             \
        int: quill_detail_int_arg,                                                                 \
        long: quill_detail_int_arg,                                                                \
        long long: quill_detail_int_arg,                                                           \
        unsigned int: quill_detail_uint_arg,                                                       \
        unsigned long: quill_detail_uint_arg,                                                      \
        unsigned long long: quill_detail_uint_arg,                                                 \
        float: quill_detail_float_arg,                                                             \
        double: quill_detail_double_arg,                                                           \
        long double: quill_detail_long_double_arg,                                                 \
        char*: quill_detail_string_arg,                                                            \
        char const*: quill_detail_string_arg,                                                      \
        void*: quill_detail_pointer_arg,                                                           \
        void const*: quill_detail_pointer_arg,                                                     \
        default: quill_detail_unsupported_type))(x)

// Never defined: it takes no argument, so an argument of an unsupported type does not compile
void quill_detail_unsupported_type(void);

static inline quill_arg quill_detail_bool_arg(bool value)
{
  return (quill_arg){.type = QUILL_ARG_BOOL, .value.bool_value = value};
}

static inline quill_arg quill_detail_char_arg(char value)
{
  return (quill_arg){.type = QUILL_ARG_CHAR, .value.char_value = value};
}

static inline quill_arg quill_detail_int_arg(long long value)
{
  return (quill_arg){.type = QUILL_ARG_INT, .value.int_value = value};
}

static inline quill_arg quill_detail_uint_arg(unsigned long long value)
{
  return (quill_arg){.type = QUILL_ARG_UINT, .value.uint_value = value};
}

static inline quill_arg quill_detail_float_arg(float value)
{
  return (quill_arg){.type = QUILL_ARG_FLOAT, .value.float_value = value};
}

static inline quill_arg quill_detail_double_arg(double value)
{
  return (quill_arg){.type = QUILL_ARG_DOUBLE, .value.double_value = value};
}

static inline quill_arg quill_detail_long_double_arg(long double value)
{
  return quill_detail_double_arg((double)value);
}

static inline quill_arg quill_detail_string_arg(char const* value)
{
  return (quill_arg){.type = QUILL_ARG_STRING, .value.string_value = value};
}

static inline quill_arg quill_detail_pointer_arg(void const* value)
{
  return (quill_arg){.type = QUILL_ARG_POINTER, .value.pointer_value = value};
}

#endif
