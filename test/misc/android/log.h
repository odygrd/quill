#pragma once

/** Stands in for the header of the Android NDK in AndroidSinkTest, which defines the function */
enum android_LogPriority
{
  ANDROID_LOG_UNKNOWN,
  ANDROID_LOG_DEFAULT,
  ANDROID_LOG_VERBOSE,
  ANDROID_LOG_DEBUG,
  ANDROID_LOG_INFO,
  ANDROID_LOG_WARN,
  ANDROID_LOG_ERROR,
  ANDROID_LOG_FATAL,
  ANDROID_LOG_SILENT
};

extern "C" int __android_log_write(int priority, char const* tag, char const* text);
