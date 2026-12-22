#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/core/MacroMetadata.h"
#include "quill/sinks/BinaryRecord.h"
#include "quill/sinks/LogRecord.h"
#include "quill/sinks/LogfmtSink.h"
#include "quill/sinks/RotatingSink.h"

#include "quill/bundled/fmt/format.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

TEST_SUITE_BEGIN("LogfmtSink");

using namespace quill;

namespace
{
std::string logfmt_value(std::string_view value)
{
  fmtquill::memory_buffer buffer;
  detail::append_logfmt_value(buffer, value);
  return std::string{buffer.data(), buffer.size()};
}

std::string logfmt_key(std::string_view key) { return detail::sanitize_logfmt_key(key); }

/** A byte that a key cannot have and that makes a value quoted */
bool is_quoted_byte(unsigned char c)
{
  return (c <= ' ') || (c == '=') || (c == '"') || (c == 0x7F);
}

/** Quotes and escapes one byte at a time */
std::string reference_value(std::string_view value)
{
  bool quoted = value.empty();

  for (char const c : value)
  {
    quoted = quoted || is_quoted_byte(static_cast<unsigned char>(c));
  }

  if (!quoted)
  {
    return std::string{value};
  }

  std::string escaped{"\""};

  for (char const c : value)
  {
    auto const byte = static_cast<unsigned char>(c);

    if ((c == '"') || (c == '\\'))
    {
      escaped += '\\';
      escaped += c;
    }
    else if (c == '\n')
    {
      escaped += "\\n";
    }
    else if (c == '\r')
    {
      escaped += "\\r";
    }
    else if (c == '\t')
    {
      escaped += "\\t";
    }
    else if ((byte < 0x20) || (byte == 0x7F))
    {
      escaped += fmtquill::format("\\u{:04x}", byte);
    }
    else
    {
      escaped += c;
    }
  }

  escaped += '"';
  return escaped;
}

/** Replaces the bytes that a key cannot have one at a time */
std::string reference_key(std::string_view key)
{
  std::string sanitized{key.empty() ? "_" : key};

  for (char& c : sanitized)
  {
    if (is_quoted_byte(static_cast<unsigned char>(c)))
    {
      c = '_';
    }
  }

  return sanitized;
}

LogRecord make_record(MacroMetadata const& macro_metadata, uint64_t timestamp, std::string_view log_message,
                      std::vector<std::pair<std::string, std::string>> const* named_args)
{
  return LogRecord{&macro_metadata,
                   timestamp,
                   "4127",
                   "worker",
                   "1",
                   "request handler",
                   LogLevel::Info,
                   "INFO",
                   "I",
                   named_args,
                   log_message,
                   "ignored statement\n",
                   {}};
}
} // namespace

/***/
TEST_CASE("logfmt_value_quotes_and_escapes_each_byte_value")
{
  for (size_t c = 0; c < 256; ++c)
  {
    // Without a space the byte alone decides whether the value is quoted
    std::string value{"text"};
    value += static_cast<char>(c);
    value += "more";

    REQUIRE_EQ(logfmt_value(value), reference_value(value));

    value.insert(0, "a ");
    REQUIRE_EQ(logfmt_value(value), reference_value(value));
  }

  REQUIRE_EQ(logfmt_value(""), "\"\"");
  REQUIRE_EQ(logfmt_value("alice"), "alice");
  REQUIRE_EQ(logfmt_value("C:\\dir"), "C:\\dir");
  REQUIRE_EQ(logfmt_value("say \"hi\"\n"), "\"say \\\"hi\\\"\\n\"");
  REQUIRE_EQ(logfmt_value("a=b"), "\"a=b\"");
  REQUIRE_EQ(logfmt_value("\xC3\xBC"), "\xC3\xBC");
}

/***/
TEST_CASE("logfmt_value_finds_bytes_at_each_position")
{
  // At each position of values shorter and longer than the bytes that are checked together
  std::vector<std::string> const specials{" ",  "=",    "\"",   "\\",   "\n",
                                          "\t", "\x01", "\x1f", "\x7f", "\xC3\xBC"};

  for (size_t size = 0; size <= 40; ++size)
  {
    for (size_t pos = 0; pos <= size; ++pos)
    {
      for (std::string const& special : specials)
      {
        std::string value(size, 'x');
        value.insert(pos, special);

        REQUIRE_EQ(logfmt_value(value), reference_value(value));
        REQUIRE_EQ(logfmt_key(value), reference_key(value));
      }
    }
  }
}

/***/
TEST_CASE("logfmt_value_and_key_match_the_reference_on_random_strings")
{
  std::mt19937 rng{42};
  std::string const alphabet{"ab {}:=\"\\\n\t\r\x01\x1f\x7f\x80\xC3\xBC\xFF"};

  for (size_t round = 0; round < 20000; ++round)
  {
    std::string value;
    size_t const size = rng() % 64;

    for (size_t i = 0; i < size; ++i)
    {
      // Mostly plain text, as in log messages
      value += ((rng() % 4) == 0) ? alphabet[rng() % alphabet.size()]
                                  : static_cast<char>('a' + (rng() % 26));
    }

    REQUIRE_EQ(logfmt_value(value), reference_value(value));
    REQUIRE_EQ(logfmt_key(value), reference_key(value));
  }
}

/***/
TEST_CASE("logfmt_key_replaces_the_bytes_a_key_cannot_have")
{
  REQUIRE_EQ(logfmt_key("request_id"), "request_id");
  REQUIRE_EQ(logfmt_key("obj.size()"), "obj.size()");
  REQUIRE_EQ(logfmt_key("f(a, b)"), "f(a,_b)");
  REQUIRE_EQ(logfmt_key("\"text\""), "_text_");
  REQUIRE_EQ(logfmt_key("a=b"), "a_b");
  REQUIRE_EQ(logfmt_key(""), "_");
}

/***/
TEST_CASE("logfmt_file_sink_writes_one_line_per_record")
{
  fs::path const filename = "logfmt_file_sink_writes_one_line_per_record.log";

  static constexpr MacroMetadata macro_metadata{
    "src/request.cpp:42", "handle", "unused", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  static constexpr MacroMetadata spaced_file_metadata{
    "src/my request.cpp:7", "handle", "unused", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  // As QUILL_DISABLE_FILE_INFO and a QUILL_FILE_INFO without a line give them
  static constexpr MacroMetadata no_file_metadata{
    "", "handle", "unused", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  static constexpr MacroMetadata no_line_metadata{
    "src/request.cpp", "handle", "unused", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  // 2023-01-01 00:30:00 UTC and 1 ns
  uint64_t const timestamp = 1'672'533'000'000'000'001ull;

  // A named argument named as a field of the line gets a suffix that no other argument has
  std::vector<std::pair<std::string, std::string>> const named_args{
    {"user", "alice"}, {"msg", "hello"}, {"msg_1", "taken"}, {"note", "two words"}, {"f(a, b)", ""}};

  {
    FileSinkConfig cfg;
    cfg.set_open_mode('w');

    LogfmtFileSink sink{filename, cfg};
    sink.write_log(make_record(macro_metadata, timestamp, "Request 7 done", &named_args));
    sink.write_log(make_record(spaced_file_metadata, timestamp + 1'000'000'000, "First\nsecond", nullptr));
    sink.write_log(make_record(no_file_metadata, timestamp, "Request 8 done", nullptr));
    sink.write_log(make_record(no_line_metadata, timestamp, "Request 9 done", nullptr));

    // A binary record is not text, so the sink ignores it
    std::string const binary_bytes{"binary"};
    sink.write_binary(BinaryRecord{
      nullptr, timestamp, std::string_view{}, std::string_view{}, std::string_view{}, std::string_view{},
      reinterpret_cast<std::byte const*>(binary_bytes.data()), binary_bytes.size()});
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 4);

  REQUIRE_EQ(file_contents[0],
             "time=2023-01-01T00:30:00.000000001Z level=INFO logger=\"request handler\" "
             "caller=request.cpp:42 thread=4127 msg=\"Request 7 done\" user=alice msg_2=hello "
             "msg_1=taken note=\"two words\" f(a,_b)=\"\"");

  REQUIRE_EQ(file_contents[1],
             "time=2023-01-01T00:30:01.000000001Z level=INFO logger=\"request handler\" "
             "caller=\"my request.cpp:7\" thread=4127 msg=\"First\\nsecond\"");

  REQUIRE_EQ(file_contents[2],
             "time=2023-01-01T00:30:00.000000001Z level=INFO logger=\"request handler\" "
             "caller=\"\" thread=4127 msg=\"Request 8 done\"");

  REQUIRE_EQ(file_contents[3],
             "time=2023-01-01T00:30:00.000000001Z level=INFO logger=\"request handler\" "
             "caller=request.cpp thread=4127 msg=\"Request 9 done\"");

  testing::remove_file(filename);
}

/***/
TEST_CASE("logfmt_file_sink_writes_each_argument_with_a_key_of_its_own")
{
  fs::path const filename = "logfmt_file_sink_writes_each_argument_with_a_key_of_its_own.log";

  static constexpr MacroMetadata macro_metadata{
    "request.cpp:42", "handle", "unused", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  // Keys that are the same once a space becomes '_', the key of a field, a key that the suffix of
  // another one would give and an empty key. A valid key that is not the key of a field keeps its
  // name
  std::vector<std::pair<std::string, std::string>> const named_args{
    {"user id", "1"}, {"user_id", "2"}, {"msg", "3"},    {"msg 1", "4"},
    {"f(a, b)", "5"}, {"f(a,_b)", "6"}, {"time_1", "7"}, {"", "8"}};

  {
    FileSinkConfig cfg;
    cfg.set_open_mode('w');

    LogfmtFileSink sink{filename, cfg};
    sink.write_log(make_record(macro_metadata, 1'672'533'000'000'000'000ull, "Request 7 done", &named_args));
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1);

  REQUIRE_EQ(
    file_contents[0],
    "time=2023-01-01T00:30:00.000000000Z level=INFO logger=\"request handler\" "
    "caller=request.cpp:42 thread=4127 msg=\"Request 7 done\" user_id_1=1 user_id=2 msg_1=3 "
    "msg_1_1=4 f(a,_b)_1=5 f(a,_b)=6 time_1=7 _=8");

  testing::remove_file(filename);
}

/***/
TEST_CASE("logfmt_file_sink_writes_the_mdc_fields_after_the_arguments")
{
  fs::path const filename = "logfmt_file_sink_writes_the_mdc_fields_after_the_arguments.log";

  static constexpr MacroMetadata macro_metadata{
    "request.cpp:42", "handle", "unused", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  std::vector<std::pair<std::string, std::string>> const named_args{{"user", "alice"},
                                                                    {"user id", "1"}};

  // The name of an argument, the key that a space of another name would give, the key of a field
  // and an empty name
  std::vector<std::pair<std::string, std::string>> const mdc_fields{
    {"request", "7 a"}, {"user", "bob"}, {"user_id", "2"},
    {"user id", "3"},   {"thread", "4"}, {"", "5"}};

  {
    FileSinkConfig cfg;
    cfg.set_open_mode('w');

    LogfmtFileSink sink{filename, cfg};
    LogRecord record = make_record(macro_metadata, 1'672'533'000'000'000'000ull, "done", &named_args);
    record.mdc_fields = &mdc_fields;
    sink.write_log(record);

    record.named_args = nullptr;
    sink.write_log(record);

    record.mdc_fields = nullptr;
    sink.write_log(record);
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  std::string const prefix =
    "time=2023-01-01T00:30:00.000000000Z level=INFO logger=\"request handler\" "
    "caller=request.cpp:42 thread=4127 msg=done";

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 3);

  REQUIRE_EQ(
    file_contents[0],
    prefix +
      " user=alice user_id_1=1 request=\"7 a\" user_1=bob user_id=2 user_id_2=3 thread_1=4 _=5");
  REQUIRE_EQ(file_contents[1],
             prefix + " request=\"7 a\" user=bob user_id=2 user_id_1=3 thread_1=4 _=5");
  REQUIRE_EQ(file_contents[2], prefix);

  testing::remove_file(filename);
}

/***/
TEST_CASE("rotating_logfmt_file_sink_rotates_on_the_size_of_the_line")
{
  fs::path const filename = "rotating_logfmt_file_sink_rotates_on_the_size_of_the_line.log";
  fs::path const filename_1 = "rotating_logfmt_file_sink_rotates_on_the_size_of_the_line.1.log";

  static constexpr MacroMetadata macro_metadata{
    "request.cpp:42", "handle", "unused", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  // A rotation needs a limit of 512 bytes at least
  std::vector<std::pair<std::string, std::string>> named_args{{"payload", std::string(512, 'a')}};

  // The size of the statement that the pattern formatted would not rotate the file before the
  // second record, only the size of the line does
  LogRecord record = make_record(macro_metadata, 1'672'533'000'000'000'000ull, "Request 7 done", &named_args);
  record.log_statement = "x";

  std::string const prefix =
    "time=2023-01-01T00:30:00.000000000Z level=INFO logger=\"request handler\" "
    "caller=request.cpp:42 thread=4127 msg=\"Request 7 done\" payload=";

  {
    RotatingFileSinkConfig cfg;
    cfg.set_open_mode('w');
    cfg.set_rotation_max_file_size(prefix.size() + named_args[0].second.size() + 2);

    RotatingSink<LogfmtFileSink> sink{filename, cfg};
    sink.write_log(record);

    // A binary record is ignored and adds nothing to the size of the file, so it does not rotate
    // it even when it is larger than the limit
    std::string const binary_bytes(1024, 'x');
    sink.write_binary(BinaryRecord{
      nullptr, record.log_timestamp, std::string_view{}, std::string_view{}, std::string_view{},
      std::string_view{}, reinterpret_cast<std::byte const*>(binary_bytes.data()), binary_bytes.size()});

    named_args[0].second.assign(512, 'b');
    sink.write_log(record);
    sink.flush_sink(SinkFlushReason::Explicit);
  }

  // The first record is in the file that was rotated, the second in the new one
  std::vector<std::string> const file_contents = testing::file_contents(filename);
  std::vector<std::string> const file_contents_1 = testing::file_contents(filename_1);

  REQUIRE_EQ(file_contents_1.size(), 1);
  REQUIRE_EQ(file_contents_1[0], prefix + std::string(512, 'a'));
  REQUIRE_EQ(file_contents.size(), 1);
  REQUIRE_EQ(file_contents[0], prefix + std::string(512, 'b'));

  testing::remove_file(filename);
  testing::remove_file(filename_1);
}

TEST_SUITE_END();
