#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/core/Attributes.h"
#include "quill/core/LogLevel.h"
#include "quill/core/MacroMetadata.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogRecord.h"
#include "quill/sinks/RotatingJsonFileSink.h"
#include "quill/sinks/StreamSink.h"

#include "quill/bundled/fmt/format.h"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(_WIN32)
  #include <fcntl.h>
  #include <sys/wait.h>
  #include <unistd.h>
#endif

TEST_SUITE_BEGIN("JsonSink");

namespace
{
/** Makes the helper functions of the JSON sinks callable */
class JsonSinkHelpers : public quill::detail::JsonSink<quill::StreamSink>
{
public:
  using JsonSink::_find_json_escape_candidate;
  using JsonSink::_has_json_escape_candidate;

  static std::string escape(std::string_view value)
  {
    fmtquill::memory_buffer buffer;
    append_json_escaped(buffer, value);
    return std::string{buffer.data(), buffer.size()};
  }

  static std::string decimal(uint64_t value)
  {
    fmtquill::memory_buffer buffer;
    _append_decimal(buffer, value);
    return std::string{buffer.data(), buffer.size()};
  }

  static bool is_reserved(std::string_view key) { return _is_reserved_json_key(key); }
};

/** Returns a sink as code written before JsonSinkConfig does */
quill::JsonConsoleSink make_json_console_sink() { return {}; }

/**
 * Writes one record, a statement at request.cpp:42 of the "request handler" logger, to a JSON file,
 * in the layout of `json_config`, or of generate_json_message() when it is nullptr
 */
std::string json_line(quill::fs::path const& filename, quill::JsonSinkConfig const* json_config,
                      quill::LogLevel log_level, std::string_view log_level_description,
                      std::vector<std::pair<std::string, std::string>> const* named_args)
{
  static constexpr quill::MacroMetadata macro_metadata{
    "src/request.cpp:42",  "handle",
    "Request {id} done",   nullptr,
    quill::LogLevel::Info, quill::MacroMetadata::Event::Log};

  auto const write_record = [log_level, log_level_description, named_args](quill::JsonFileSink& sink)
  {
    // 2023-01-01 00:30:00 UTC and 1 ns
    sink.write_log(quill::LogRecord{&macro_metadata,
                                    1'672'533'000'000'000'001ull,
                                    "4127",
                                    "worker",
                                    "1",
                                    "request handler",
                                    log_level,
                                    log_level_description,
                                    "W",
                                    named_args,
                                    "Request 7 done",
                                    "ignored statement\n",
                                    {}});
    sink.flush_sink(quill::SinkFlushReason::Explicit);
  };

  quill::FileSinkConfig file_config;
  file_config.set_open_mode('w');

  if (json_config)
  {
    quill::JsonFileSink sink{filename, file_config, *json_config};
    write_record(sink);
  }
  else
  {
    quill::JsonFileSink sink{filename, file_config};
    write_record(sink);
  }

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  quill::testing::remove_file(filename);
  REQUIRE_EQ(file_contents.size(), 1);
  return file_contents.front();
}

/***/
std::string json_line(quill::fs::path const& filename, quill::JsonSinkConfig const& json_config,
                      quill::LogLevel log_level, std::string_view log_level_description,
                      std::vector<std::pair<std::string, std::string>> const* named_args)
{
  return json_line(filename, &json_config, log_level, log_level_description, named_args);
}

std::string to_chars(uint64_t value)
{
  char buffer[std::numeric_limits<uint64_t>::digits10 + 1u];
  auto const result = std::to_chars(buffer, buffer + sizeof(buffer), value);
  return std::string{buffer, result.ptr};
}

/** The size of the UTF-8 sequence at `pos` from the code point it decodes to, 0 if it is not valid */
size_t reference_utf8_size(std::string_view value, size_t pos)
{
  unsigned char const lead = static_cast<unsigned char>(value[pos]);
  size_t const size = (lead >= 0xF0) ? 4 : (lead >= 0xE0) ? 3 : (lead >= 0xC0) ? 2 : 0;

  if ((size == 0) || ((pos + size) > value.size()))
  {
    return 0;
  }

  uint32_t code_point = lead & (0x7Fu >> size);

  for (size_t i = 1; i < size; ++i)
  {
    unsigned char const next = static_cast<unsigned char>(value[pos + i]);

    if ((next & 0xC0u) != 0x80u)
    {
      return 0;
    }

    code_point = (code_point << 6u) | (next & 0x3Fu);
  }

  // The shortest form, no surrogate and at most U+10FFFF
  uint32_t const min_code_point = (size == 2) ? 0x80u : (size == 3) ? 0x800u : 0x10000u;
  bool const valid = (code_point >= min_code_point) && (code_point <= 0x10FFFFu) &&
    ((code_point < 0xD800u) || (code_point > 0xDFFFu));

  return valid ? size : 0;
}

/** Escapes one character at a time */
std::string reference_escape(std::string_view value)
{
  std::string escaped;

  for (size_t i = 0; i < value.size(); ++i)
  {
    unsigned char const c = static_cast<unsigned char>(value[i]);
    bool const is_separator = (c == 0xE2) && ((i + 2) < value.size()) && (value[i + 1] == '\x80') &&
      ((value[i + 2] == '\xA8') || (value[i + 2] == '\xA9'));
    size_t const utf8_size = (c >= 0x80) ? reference_utf8_size(value, i) : 0;

    if (c == '"')
    {
      escaped += "\\\"";
    }
    else if (c == '\\')
    {
      escaped += "\\\\";
    }
    else if (c == '\b')
    {
      escaped += "\\b";
    }
    else if (c == '\f')
    {
      escaped += "\\f";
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
    else if (c < 0x20)
    {
      escaped += fmtquill::format("\\u{:04X}", c);
    }
    else if (is_separator)
    {
      escaped += (value[i + 2] == '\xA8') ? "\\u2028" : "\\u2029";
      i += 2;
    }
    else if (c < 0x80)
    {
      escaped += static_cast<char>(c);
    }
    else if (utf8_size != 0)
    {
      escaped.append(value.data() + i, utf8_size);
      i += utf8_size - 1;
    }
    else
    {
      escaped += "\\uFFFD";
    }
  }

  return escaped;
}
} // namespace

TEST_CASE("json_sink_protected_scans_classify_each_byte_in_a_word")
{
  for (size_t lane = 0; lane < sizeof(uint64_t); ++lane)
  {
    CAPTURE(lane);
    // The other lanes contain clean bytes at or near the escape boundaries.
    char bytes[sizeof(uint64_t)]{' ', '!', '#', '[', ']', '~', '\x7f', ' '};
    for (unsigned int byte = 0; byte < 256; ++byte)
    {
      CAPTURE(byte);
      bytes[lane] = static_cast<char>(byte);
      uint64_t word;
      std::memcpy(&word, bytes, sizeof(word));

      bool const candidate = (byte < 0x20) || (byte == '"') || (byte == '\\') || (byte >= 0x80);
      REQUIRE_EQ(JsonSinkHelpers::_has_json_escape_candidate(word), candidate);
      REQUIRE_EQ(JsonSinkHelpers::_find_json_escape_candidate(bytes, 0, sizeof(bytes)),
                 candidate ? lane : sizeof(bytes));
    }
  }
}

/***/
TEST_CASE("json_escape_escapes_each_byte_value")
{
  for (size_t c = 0; c < 256; ++c)
  {
    std::string value{"text "};
    value += static_cast<char>(c);
    value += " more text";

    REQUIRE_EQ(JsonSinkHelpers::escape(value), reference_escape(value));
  }
}

TEST_CASE("json_escape_preserves_a_long_plain_prefix")
{
  std::string value(1024, 'x');
  REQUIRE_EQ(JsonSinkHelpers::escape(value), value);

  value += "\"quoted\"\n";
  REQUIRE_EQ(JsonSinkHelpers::escape(value), reference_escape(value));
}

/***/
TEST_CASE("json_escape_keeps_valid_utf8_and_replaces_other_bytes")
{
  // Text that is not UTF-8, e.g. Latin-1, does not make the record invalid JSON
  REQUIRE_EQ(JsonSinkHelpers::escape("caf\xE9"), std::string{"caf\\uFFFD"});
  REQUIRE_EQ(JsonSinkHelpers::escape("caf\xC3\xA9 \xF0\x9F\x98\x80"), std::string{"caf\xC3\xA9 \xF0\x9F\x98\x80"});

  // Overlong forms, surrogates, code points above U+10FFFF and cut sequences, byte by byte
  REQUIRE_EQ(JsonSinkHelpers::escape("\xC0\xAF"), std::string{"\\uFFFD\\uFFFD"});
  REQUIRE_EQ(JsonSinkHelpers::escape("\xED\xA0\x80"), std::string{"\\uFFFD\\uFFFD\\uFFFD"});
  REQUIRE_EQ(JsonSinkHelpers::escape("\xF4\x90\x80\x80"), std::string{"\\uFFFD\\uFFFD\\uFFFD\\uFFFD"});
  REQUIRE_EQ(JsonSinkHelpers::escape("a\xE2\x80"), std::string{"a\\uFFFD\\uFFFD"});
}

/***/
TEST_CASE("json_escape_finds_escapes_at_each_position")
{
  // At each position of strings shorter and longer than the 8 bytes that are checked together
  std::vector<std::string> const specials{"\"",
                                          "\\",
                                          "\n",
                                          "\x01",
                                          "\x1f",
                                          "\xE2\x80\xA8",
                                          "\xE2\x80\xA9",
                                          "\xE2",
                                          "\xE2\x80",
                                          "\xE2\x80\x41",
                                          "\xC3\xBC",
                                          "\xE9",
                                          "\xC0\xAF",
                                          "\xED\xA0\x80",
                                          "\xF0\x9F\x98\x80",
                                          "\xF4\x90\x80\x80",
                                          "\xBC"};

  for (size_t size = 0; size <= 40; ++size)
  {
    for (size_t pos = 0; pos <= size; ++pos)
    {
      for (std::string const& special : specials)
      {
        std::string value(size, 'x');
        value.insert(pos, special);

        REQUIRE_EQ(JsonSinkHelpers::escape(value), reference_escape(value));
      }
    }
  }
}

/***/
TEST_CASE("json_escape_matches_the_reference_on_random_strings")
{
  std::mt19937 rng{42};
  std::string const alphabet{
    "ab {}:\"\\\n\t\x01\x1f\x7f\x80\x9F\xA8\xA9\xBC\xC3\xE2\xED\xF0\xF4\xFF"};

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

    REQUIRE_EQ(JsonSinkHelpers::escape(value), reference_escape(value));
  }
}

/***/
TEST_CASE("json_sink_formats_decimals_as_to_chars")
{
  std::vector<uint64_t> values{0, (std::numeric_limits<uint64_t>::max)()};

  // Each power of ten and its neighbours, where the number of digits changes
  for (uint64_t power = 1; power <= 1'000'000'000'000'000'000ull; power *= 10)
  {
    values.push_back(power - 1);
    values.push_back(power);
    values.push_back(power + 1);
  }

  std::mt19937_64 rng{7};
  for (size_t i = 0; i < 20000; ++i)
  {
    // Random values of each length
    values.push_back(rng() >> (rng() % 64));
  }

  for (uint64_t const value : values)
  {
    REQUIRE_EQ(JsonSinkHelpers::decimal(value), to_chars(value));
  }
}

/***/
TEST_CASE("json_sink_repairs_keys_before_resolving_name_collisions")
{
  std::string const repaired_key{"key\xEF\xBF\xBD"};
  quill::JsonSinkConfig config;
  config.set_logger_key("key\xFF");

  std::vector<std::pair<std::string, std::string>> const named_args{
    {repaired_key, "valid"},
    {"key\xFE", "invalid"},
    {repaired_key + "_1", "reserved suffix"},
    {"key\xFD", "another invalid"}};

  std::string const line =
    json_line("json_sink_repaired_keys.log", config, quill::LogLevel::Info, "INFO", &named_args);

  CHECK(line.find("\"key\\uFFFD\":\"request handler\"") != std::string::npos);
  CHECK(line.find("\"" + repaired_key + "_1\":\"reserved suffix\"") != std::string::npos);
  CHECK(line.find("\"" + repaired_key + "_2\":\"valid\"") != std::string::npos);
  CHECK(line.find("\"" + repaired_key + "_3\":\"invalid\"") != std::string::npos);
  CHECK(line.find("\"" + repaired_key + "_4\":\"another invalid\"") != std::string::npos);
}

TEST_CASE("json_sink_rejects_configured_keys_that_match_after_repair")
{
#if defined(QUILL_NO_EXCEPTIONS)
  return;
#else
  quill::JsonSinkConfig config;
  config.set_logger_key("key\xFF");
  config.set_message_key("key\xFE");
  CHECK_THROWS_AS((quill::JsonConsoleSink{config}), quill::QuillError);
#endif
}

TEST_CASE("json_sink_config_default_layout")
{
  // The suffix of the argument named `message` skips the key of another argument
  std::vector<std::pair<std::string, std::string>> const named_args{
    {"id", "7"}, {"message", "taken"}, {"message_1", "also taken"}};

  std::string const expected =
    R"({"timestamp":"2023-01-01T00:30:00.000000001Z","file_name":"request.cpp","line":"42",)"
    R"("thread_id":"4127","logger":"request handler","level":"INFO","message":"Request 7 done",)"
    R"("id":"7",)"
    R"("message_2":"taken","message_1":"also taken"})";

  REQUIRE_EQ(json_line("json_sink_config_default_layout.log", nullptr, quill::LogLevel::Info, "INFO", &named_args),
             expected);

  REQUIRE_EQ(json_line("json_sink_config_default_layout.log", quill::JsonSinkConfig{},
                       quill::LogLevel::Info, "INFO", &named_args),
             expected);

  // A sink with a JsonSinkConfig writes the same keys, from its layout rather than as literals
  quill::JsonSinkConfig json_config;
  json_config.set_log_level_description(quill::LogLevel::Error, "error");

  REQUIRE_EQ(json_line("json_sink_config_default_layout.log", json_config, quill::LogLevel::Info,
                       "INFO", &named_args),
             expected);
}

/***/
TEST_CASE("json_sink_config_renames_keys_and_levels")
{
  // Renamed keys, fields left out and a level named for the sink
  quill::JsonSinkConfig json_config;
  json_config.set_timestamp_key("ts");
  json_config.set_file_name_key("");
  json_config.set_line_key("");
  json_config.set_thread_id_key("");
  json_config.set_log_level_key("severity");
  json_config.set_log_level_description(quill::LogLevel::Warning, "WARN");

  // A named argument with a key of the record gets a suffix, one with a default key that the
  // configuration does not use keeps it
  std::vector<std::pair<std::string, std::string>> const named_args{
    {"severity", "high"}, {"timestamp", "t"}, {"say \"hi\"", "x"}};

  // Raw strings with escaped quotes stay out of the assertion macros, which MSVC's preprocessor misreads
  std::string const expected_named =
    R"({"ts":"2023-01-01T00:30:00.000000001Z","logger":"request handler","severity":"WARN",)"
    R"("message":"Request 7 done","severity_1":"high","timestamp":"t","say \"hi\"":"x"})";
  REQUIRE_EQ(json_line("json_sink_config_renames_keys_and_levels.log", json_config,
                       quill::LogLevel::Warning, "WARNING", &named_args),
             expected_named);

  // A level without a name of its own keeps the one of the backend
  REQUIRE_EQ(json_line("json_sink_config_renames_keys_and_levels.log", json_config,
                       quill::LogLevel::Error, "ERROR", nullptr),
             R"({"ts":"2023-01-01T00:30:00.000000001Z","logger":"request handler","severity":"ERROR",)"
             R"("message":"Request 7 done"})");
}

/***/
TEST_CASE("json_sink_config_leaves_out_the_first_field")
{
  // Keys with dots, and a key and a level name to escape
  quill::JsonSinkConfig json_config;
  json_config.set_timestamp_key("");
  json_config.set_logger_key("source.logger");
  json_config.set_log_level_key("source.level");
  json_config.set_message_key("msg\ttext");
  json_config.set_log_level_description(quill::LogLevel::Info, "in\"fo");

  std::string const expected =
    R"({"file_name":"request.cpp","line":"42","thread_id":"4127","source.logger":"request handler",)"
    R"("source.level":"in\"fo","msg\ttext":"Request 7 done"})";
  REQUIRE_EQ(json_line("json_sink_config_leaves_out_the_first_field.log", json_config,
                       quill::LogLevel::Info, "INFO", nullptr),
             expected);
}

/***/
TEST_CASE("json_sink_config_rejects_an_empty_message_key")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  // Every record has a message: the key is checked when the sink is created
  quill::JsonSinkConfig json_config;
  json_config.set_message_key("");
  REQUIRE_THROWS_AS(quill::JsonConsoleSink{json_config}, quill::QuillError);
#endif
}

/***/
TEST_CASE("json_sink_config_rejects_two_fields_with_the_same_key")
{
  static constexpr char const* filename =
    "json_sink_config_rejects_two_fields_with_the_same_key.log";

#if !defined(QUILL_NO_EXCEPTIONS)
  // The log of a previous run, which a sink that throws leaves as it is in open mode 'w'
  quill::testing::create_file(filename, "previous run\n");

  quill::FileSinkConfig file_config;
  file_config.set_open_mode('w');

  // A JSON reader would keep only one of the two values
  quill::JsonSinkConfig json_config;
  json_config.set_logger_key("message");
  REQUIRE_THROWS_AS(quill::JsonFileSink(filename, file_config, json_config), quill::QuillError);
  REQUIRE_THROWS_AS(quill::JsonConsoleSink{json_config}, quill::QuillError);

  json_config.set_logger_key("logger");
  json_config.set_template_key("context");
  json_config.set_mdc_key("context");
  REQUIRE_THROWS_AS(quill::JsonConsoleSink{json_config}, quill::QuillError);

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 1);
  REQUIRE_EQ(file_contents.front(), "previous run");
  quill::testing::remove_file(filename);
#endif

  // The keys are checked once all of them are set, so two can be swapped
  quill::JsonSinkConfig swapped_config;
  swapped_config.set_logger_key("message");
  swapped_config.set_message_key("logger");

  REQUIRE_EQ(json_line(filename, swapped_config, quill::LogLevel::Info, "INFO", nullptr),
             R"({"timestamp":"2023-01-01T00:30:00.000000001Z","file_name":"request.cpp","line":"42",)"
             R"("thread_id":"4127","message":"request handler","level":"INFO","logger":"Request 7 done"})");
}

/***/
TEST_CASE("json_file_sink_that_throws_leaves_stdout_and_stderr_open")
{
#if defined(_WIN32) || defined(QUILL_NO_EXCEPTIONS) || QUILL_HAS_FEATURE(thread_sanitizer) ||      \
  defined(__SANITIZE_THREAD__)
  // The check needs POSIX file descriptors and a fork, which is unsupported under TSan
  return;
#else
  // StreamSink gives the file names stdout and stderr the streams of the process. The sinks are
  // created in a child, so that a stream that they close does not hide the output of the test.
  // What is buffered is written first, so that the child does not write it again
  std::fflush(nullptr);
  pid_t const child = fork();
  REQUIRE_NE(child, -1);

  if (child == 0)
  {
    // A JSON reader would keep only one of the two values
    quill::JsonSinkConfig rejected_config;
    rejected_config.set_logger_key("message");

    // A valid layout, for a file that fails to open
    quill::FileEventNotifier failing_open;
    failing_open.before_open = [](quill::fs::path const&)
    { throw quill::QuillError{"before_open failed"}; };

    int thrown{0};

    try
    {
      quill::JsonFileSink sink{"stdout", quill::FileSinkConfig{}, rejected_config};
    }
    catch (quill::QuillError const&)
    {
      ++thrown;
    }

    try
    {
      quill::JsonFileSink sink{"stderr", quill::FileSinkConfig{}, quill::JsonSinkConfig{}, failing_open};
    }
    catch (quill::QuillError const&)
    {
      ++thrown;
    }

    bool const streams_open = (fcntl(STDOUT_FILENO, F_GETFD) != -1) && (fcntl(STDERR_FILENO, F_GETFD) != -1);
    std::_Exit(((thrown == 2) && streams_open) ? EXIT_SUCCESS : EXIT_FAILURE);
  }

  int status{0};
  REQUIRE_EQ(waitpid(child, &status, 0), child);
  REQUIRE(WIFEXITED(status));
  REQUIRE_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
#endif
}

/***/
TEST_CASE("json_sink_config_gives_a_named_argument_a_key_of_its_own")
{
  // The suffix of `src` skips the keys of the message, of its format string and of another argument
  quill::JsonSinkConfig json_config;
  json_config.set_timestamp_format(quill::JsonSinkConfig::TimestampFormat::EpochNanoseconds);
  json_config.set_file_name_key("");
  json_config.set_line_key("");
  json_config.set_thread_id_key("");
  json_config.set_logger_key("src");
  json_config.set_message_key("src_1");
  json_config.set_template_key("src_3");

  std::vector<std::pair<std::string, std::string>> const named_args{
    {"src", "42"}, {"src_2", "taken"}, {"timestamp", "t"}};

  REQUIRE_EQ(json_line("json_sink_config_gives_a_named_argument_a_key_of_its_own.log", json_config,
                       quill::LogLevel::Info, "INFO", &named_args),
             R"({"timestamp":"1672533000000000001","src":"request handler","level":"INFO",)"
             R"("src_1":"Request 7 done","src_3":"Request {id} done","src_4":"42","src_2":"taken","timestamp_1":"t"})");
}

/***/
TEST_CASE("json_sinks_construct_as_before_json_sink_config")
{
  // `{}` after the file configuration is still the FileEventNotifier
  quill::FileSinkConfig file_config;
  file_config.set_open_mode('w');
  quill::RotatingFileSinkConfig rotating_config;
  rotating_config.set_open_mode('w');

  {
    quill::JsonFileSink file_sink{"json_sinks_construct_as_before_json_sink_config.log", file_config, {}};
    quill::RotatingJsonFileSink rotating_sink{
      "json_sinks_construct_as_before_json_sink_config_rotating.log", rotating_config, {}};
    quill::JsonConsoleSink console_sink = make_json_console_sink();
  }

  // RotatingJsonFileSink is the same type as RotatingSink<JsonFileSink>
  static_assert(std::is_same_v<quill::RotatingJsonFileSink, quill::RotatingSink<quill::JsonFileSink>>);

  // The default keys for a sink derived from a JSON sink
  REQUIRE(JsonSinkHelpers::is_reserved("message"));
  REQUIRE(JsonSinkHelpers::is_reserved("mdc"));
  REQUIRE(JsonSinkHelpers::is_reserved("tags"));
  REQUIRE_FALSE(JsonSinkHelpers::is_reserved("request_id"));

  quill::testing::remove_file("json_sinks_construct_as_before_json_sink_config.log");
  quill::testing::remove_file("json_sinks_construct_as_before_json_sink_config_rotating.log");
}

TEST_CASE("json_message_format_keeps_embedded_nul")
{
  quill::fs::path const filename = "json_message_format_keeps_embedded_nul.log";
  quill::MacroMetadata const metadata{
    "file.cpp:1", "function", "payload={}", nullptr, quill::LogLevel::Info, quill::MacroMetadata::Event::Log, true};

  // A format with a newline is rewritten on one line, and keeps what follows its NUL byte
  std::string_view const multiline_format{"A\nB\0{id}", 8};
  std::vector<std::pair<std::string, std::string>> const named_args{{"id", "7"}};
  quill::MacroMetadata const multiline_metadata{
    "file.cpp:2",          "function",
    multiline_format,      nullptr,
    quill::LogLevel::Info, quill::MacroMetadata::Event::Log};

  std::string const rate_limited_message{R"json("message":"payload=A\u0000B (2x)")json"};
  std::string const multiline_message{R"json("message":"A\nB\u00007","id":"7")json"};

  quill::FileSinkConfig config;
  config.set_open_mode('w');

  auto const write_lines = [&](quill::JsonFileSink& sink)
  {
    quill::LogRecord record{};
    record.log_metadata = &metadata;
    record.log_level = quill::LogLevel::Info;
    record.log_message = std::string_view{"payload=A\0B (2x)", 16};
    sink.write_log(record);

    record.log_metadata = &multiline_metadata;
    record.log_message = std::string_view{
      "A\nB\0"
      "7",
      5};
    record.named_args = &named_args;
    sink.write_log(record);

    sink.flush_sink(quill::SinkFlushReason::Explicit);
  };

  {
    quill::JsonFileSink sink{filename, config};
    write_lines(sink);
  }
  std::vector<std::string> lines = quill::testing::file_contents(filename);
  CHECK(quill::testing::file_contains(lines, rate_limited_message));
  CHECK(quill::testing::file_contains(lines, multiline_message));

  {
    quill::JsonSinkConfig json_config;
    json_config.set_template_key("template");
    quill::JsonFileSink sink{filename, config, json_config};
    write_lines(sink);
  }
  std::string const multiline_template{R"json("message":"A\nB\u00007","template":"A B\u0000{id}","id":"7")json"};
  lines = quill::testing::file_contents(filename);
  CHECK(quill::testing::file_contains(lines, rate_limited_message));
  CHECK(quill::testing::file_contains(lines, multiline_template));

  quill::testing::remove_file(filename);
}

TEST_SUITE_END();
