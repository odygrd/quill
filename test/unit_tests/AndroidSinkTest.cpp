#include "doctest/doctest.h"

#include "quill/core/LogLevel.h"
#include "quill/sinks/AndroidSink.h"
#include "quill/sinks/LogRecord.h"

#include <android/log.h>

#include <string>
#include <string_view>

TEST_SUITE_BEGIN("AndroidSink");

using namespace quill;

namespace
{
int written_priority{ANDROID_LOG_UNKNOWN};
std::string written_tag;
std::string written_text;
} // namespace

/** Replaces the function of the Android log library */
extern "C" int __android_log_write(int priority, char const* tag, char const* text)
{
  written_priority = priority;
  written_tag = tag;
  written_text = text;
  return 1;
}

/***/
TEST_CASE("write_long_message")
{
  AndroidSinkConfig config;
  config.set_tag("app");
  AndroidSink sink{config};

  // The message is a part of a longer buffer, so the sink has to terminate it
  std::string const buffer(4000, 'x');
  std::string_view const message{buffer.data(), 3000};

  LogRecord record;
  record.log_level = LogLevel::Warning;
  record.log_message = message;
  sink.write_log(record);

  REQUIRE_EQ(written_priority, static_cast<int>(ANDROID_LOG_WARN));
  REQUIRE_EQ(written_tag, "app");
  REQUIRE_EQ(written_text.size(), message.size());

  // A shorter message has nothing left of the previous one
  record.log_message = "short";
  sink.write_log(record);
  REQUIRE_EQ(written_text, "short");
}

/***/
TEST_CASE("write_formatted_message")
{
  AndroidSinkConfig config;
  config.set_format_message(true);
  AndroidSink sink{config};

  LogRecord record;
  record.log_level = LogLevel::Info;
  record.log_message = "message";
  record.log_statement = "12:00:00 message";
  sink.write_log(record);

  REQUIRE_EQ(written_priority, static_cast<int>(ANDROID_LOG_INFO));
  REQUIRE_EQ(written_tag, "quill");
  REQUIRE_EQ(written_text, "12:00:00 message");
}

TEST_SUITE_END();
