#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/bundled/fmt/format.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"

#include <string>
#include <vector>

using namespace quill;

class CustomJsonFileSink : public JsonFileSink
{
public:
  using JsonFileSink::JsonFileSink;

  void write_log(LogRecord const& record) override
  {
    _json_message.clear();

    _json_message.append(fmtquill::format(R"({{"logger":"{}","log_level":"{}","message":"{}")",
                                          record.logger_name, record.log_level_description,
                                          record.log_metadata->message_format()));

    if (record.named_args)
    {
      for (auto const& [key, value] : *record.named_args)
      {
        _json_message.append(std::string_view{",\""});
        _json_message.append(key);
        _json_message.append(std::string_view{"\":\""});
        _json_message.append(value);
        _json_message.append(std::string_view{"\""});
      }
    }

    _json_message.append(std::string_view{"}\n"});

    LogRecord json_record = record;
    json_record.log_message = std::string_view{};
    json_record.log_statement = std::string_view{_json_message.data(), _json_message.size()};
    FileSink::write_log(json_record);
  }

private:
  fmtquill::memory_buffer _json_message;
};

/***/
TEST_CASE("named_args_edge_cases")
{
  static constexpr char const* json_filename = "named_args_edge_cases.json";
  static constexpr char const* text_filename = "named_args_edge_cases.log";

  std::vector<std::string> error_messages;

  BackendOptions bo;
  bo.error_notifier = [&error_messages](std::string const& error_message)
  { error_messages.push_back(error_message); };
  Backend::start(bo);

  auto json_file_sink = Frontend::create_or_get_sink<CustomJsonFileSink>(
    json_filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    text_filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(
    "root_named_args_edge_cases",
    std::initializer_list<std::shared_ptr<Sink>>{std::move(json_file_sink), std::move(file_sink)},
    quill::PatternFormatterOptions{"LOG_%(log_level:<9) %(logger:<12) %(message) [%(named_args)]"});

  char const separator_payload_bytes[] = {'A', '\x01', '\x02', '\x03', 'B'};
  std::string const separator_payload{separator_payload_bytes, sizeof(separator_payload_bytes)};

#if !defined(QUILL_NO_EXCEPTIONS)
  // 1. Malformed: unclosed brace — no named arg extracted, format error
  LOG_WARNING(logger, "Malformed named arg {param_1", 42);
  // 3. Named arg followed by }} — unmatched } in output format string, format error
  LOG_INFO(logger, "{name}} text", "value");
  // 21. Rate-limited, with fewer arguments than named args — format error. The macros reject it at
  // compile time, so pass the metadata and the occurrence count as LOG_INFO_LIMIT does
  static constexpr quill::MacroMetadata missing_argument_metadata{"NamedArgsEdgeCasesTest.cpp:1",
                                                                  "",
                                                                  "{first_field} {second_field}",
                                                                  nullptr,
                                                                  quill::LogLevel::Info,
                                                                  quill::MacroMetadata::Event::Log,
                                                                  true};
  logger->log_statement(&missing_argument_metadata, 7, 1ull);
  // 22. Rate-limited, without the argument of a nested width — format error
  LOG_INFO_LIMIT(std::chrono::milliseconds{1}, logger, "{padded_field:{field_width}}", 123);
#endif
  // 2. Named arg followed by literal } via }}} — should work
  LOG_INFO(logger, "{name}}} text", "value");
  // 4. Escaped {{ and }} around literal text, then a named arg — should work
  LOG_INFO(logger, "text {{literal}} {name}", "value");
  // 5. Named arg with format specifier — should work
  LOG_INFO(logger, "{name:.2f} done", 3.14159);
  // 6. Multiple named args — should work
  LOG_INFO(logger, "{first} and {second}", "aaa", "bbb");
  // 7. Escaped {{ at start, named arg, escaped }} at end — should work
  LOG_INFO(logger, "{{prefix {name} suffix}}", "val");
  // 8. Named arg with dynamic width from a following arg — should work
  LOG_INFO(logger, ">{name:{width}}<", 12, 5);
  // 9. Named arg value containing Quill's old separator bytes — should remain intact
  LOG_INFO(logger, "{name}", separator_payload);
  // 10. Adjacent named args with no text in between
  LOG_INFO(logger, "{a}{b}{c}", 1, 2, 3);
  // 11. Named arg with fill, align, and width format spec
  LOG_INFO(logger, "[{name:*>10}]", "hi");
  // 12. Three named args with mixed types
  LOG_INFO(logger, "{s} {i} {d}", std::string_view{"text"}, 42, 3.14);
  // 13. Named arg with dynamic width and precision (two nested replacement fields)
  LOG_INFO(logger, "|{val:{width}.{precision}}|", 3.14159, 10, 4);
  // 14. Only escaped braces, no real named args — parser should produce no keys
  LOG_INFO(logger, "nothing {{here}} at all");
  // 15. Single named arg alone, no surrounding text
  LOG_INFO(logger, "{x}", 99);
  // 16. Named arg with hex format specifier
  LOG_INFO(logger, "{val:#x}", 255);
  // 17. Named arg beginning with underscore, matching fmt's identifier rules
  LOG_INFO(logger, "{_trace_id} underscore", "abc123");
  // 18. Duplicate labels should remain distinct in structured output
  LOG_INFO(logger, "{dup} {dup}", "first", "second");

  LOG_INFO(logger, "{amount:.{precision}f} {currency}", 12.345, 2, "USD");
  LOG_INFO(logger, "|{val:{width}.{precision}f}| {unit}", 1.234, 6, 2, "ms");
  LOG_INFO_LIMIT(std::chrono::milliseconds{1}, logger, "{value:{width}} {unit}", 7, 3, "ms");
  // 19. A named field after an unnamed field with a dynamic width
  LOG_INFO(logger, "{:{}} {unit}", 7, 3, "ms");
  // 20. An extra argument whose index placeholder matches a named field
  LOG_INFO(logger, "{_1}", 31, 42);

  logger->flush_log();
  Frontend::remove_logger_blocking(logger);
  Backend::stop();

  std::vector<std::string> const json_file_contents = quill::testing::file_contents(json_filename);
  std::vector<std::string> const text_file_contents = quill::testing::file_contents(text_filename);

#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_EQ(json_file_contents.size(), 25u);
  REQUIRE_EQ(text_file_contents.size(), 25u);
  REQUIRE_EQ(error_messages.size(), 4u);

  // Check the malformed case (1)
  std::string const expected_json_statement =
    R"({"logger":"root_named_args_edge_cases","log_level":"WARNING","message":"Malformed named arg {param_1"})";
  REQUIRE_EQ(json_file_contents[0], expected_json_statement);

  REQUIRE(quill::testing::file_contains(error_messages, R"(message: "Malformed named arg {param_1")"));
  REQUIRE(quill::testing::file_contains(error_messages, R"(message: "{name}} text")"));

  // Error cases appear in text output as [Could not format ...]
  REQUIRE(quill::testing::file_contains(
    text_file_contents, R"([Could not format log statement. message: "Malformed named arg {param_1")"));
  REQUIRE(quill::testing::file_contains(
    text_file_contents, R"([Could not format log statement. message: "{name}} text")"));

  // The occurrence count of the rate-limited case (21) is not the value of a named arg
  REQUIRE(quill::testing::file_contains(json_file_contents, R"("first_field":"7","second_field":"","occurred":"1")"));

  // The occurrence count is kept when a value of the rate-limited case (22) cannot be formatted
  REQUIRE(quill::testing::file_contains(json_file_contents, R"("padded_field":"","_1":"","occurred":"1")"));
#else
  REQUIRE_EQ(json_file_contents.size(), 21u);
  REQUIRE_EQ(text_file_contents.size(), 21u);
#endif

  // Successful cases (2, 4, 5, 6, 7, 8, 9)
  REQUIRE(quill::testing::file_contains(text_file_contents, "value} text [name: value]"));
  REQUIRE(quill::testing::file_contains(text_file_contents, "text {literal} value [name: value]"));
  REQUIRE(quill::testing::file_contains(text_file_contents, "3.14 done [name: 3.14]"));
  REQUIRE(
    quill::testing::file_contains(text_file_contents, "aaa and bbb [first: aaa, second: bbb]"));
  REQUIRE(quill::testing::file_contains(text_file_contents, "{prefix val suffix} [name: val]"));
  REQUIRE(quill::testing::file_contains(text_file_contents, ">   12< [name:    12, _1: 5]"));
  REQUIRE(quill::testing::file_contains(text_file_contents, R"(A\x01\x02\x03B [name: A\x01\x02\x03B])"));

  // Adjacent named args (10)
  REQUIRE(quill::testing::file_contains(text_file_contents, "123 [a: 1, b: 2, c: 3]"));

  // Fill/align/width format spec (11)
  REQUIRE(quill::testing::file_contains(text_file_contents, "[********hi] [name: ********hi]"));

  // Three args with mixed types (12)
  REQUIRE(
    quill::testing::file_contains(text_file_contents, "text 42 3.14 [s: text, i: 42, d: 3.14]"));

  // Dynamic width and precision with two nested replacement fields (13)
  REQUIRE(quill::testing::file_contains(text_file_contents,
                                        "|     3.142| [val:      3.142, _1: 10, _2: 4]"));

  CHECK(
    testing::file_contains(text_file_contents, "12.35 USD [amount: 12.35, _1: 2, currency: USD]"));
  CHECK(testing::file_contains(json_file_contents, R"("_1":"6","_2":"2","unit":"ms")"));
  CHECK(testing::file_contains(json_file_contents, R"("_1":"3","unit":"ms","occurred":"1")"));

  // Only escaped braces, no named args (14)
  REQUIRE(quill::testing::file_contains(text_file_contents, "nothing {here} at all []"));

  // Single named arg alone (15)
  REQUIRE(quill::testing::file_contains(text_file_contents, "99 [x: 99]"));

  // Hex format specifier (16)
  REQUIRE(quill::testing::file_contains(text_file_contents, "0xff [val: 0xff]"));

  // Underscore-start named arg (17)
  REQUIRE(
    quill::testing::file_contains(text_file_contents, "abc123 underscore [_trace_id: abc123]"));

  // Duplicate labels get suffixed to keep structured keys unique (18)
  REQUIRE(
    quill::testing::file_contains(text_file_contents, "first second [dup: first, dup_1: second]"));
  REQUIRE(quill::testing::file_contains(json_file_contents, R"("dup":"first","dup_1":"second")"));

  // A named field after an unnamed field with a dynamic width (19)
  REQUIRE(quill::testing::file_contains(text_file_contents, "  7 ms [_0:   7, _1: 3, unit: ms]"));
  REQUIRE(quill::testing::file_contains(json_file_contents, R"("_0":"  7","_1":"3","unit":"ms")"));

  // Extra arguments get a suffixed key instead of repeating a named field's key (20)
  REQUIRE(quill::testing::file_contains(text_file_contents, "31 [_1: 31, _1_1: 42]"));
  REQUIRE(quill::testing::file_contains(json_file_contents, R"("message":"{_1}","_1":"31","_1_1":"42")"));

  testing::remove_file(json_filename);
  testing::remove_file(text_filename);
}
