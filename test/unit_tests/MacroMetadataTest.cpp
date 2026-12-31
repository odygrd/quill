#include "doctest/doctest.h"

#include "misc/DocTestExtensions.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/core/MacroMetadata.h"

TEST_SUITE_BEGIN("MacroMetadata");

using quill::LogLevel;
using quill::MacroMetadata;
using quill::SourceLocation;
using quill::detail::FormatString;
using quill::detail::StaticRuntimeMetadata;

TEST_CASE("construct")
{
  {
    constexpr MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                                           __FUNCTION__,
                                           "Test fmt {}",
                                           nullptr,
                                           quill::LogLevel::Debug,
                                           MacroMetadata::Event::Log};

    REQUIRE_STREQ(macro_metadata.message_format(), "Test fmt {}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Debug);
    REQUIRE_STREQ(macro_metadata.line(), "19");
    REQUIRE_EQ(macro_metadata.has_named_args(), false);
  }

  {
    constexpr MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                                           __FUNCTION__,
                                           "Test another fmt {name}",
                                           nullptr,
                                           quill::LogLevel::Info,
                                           MacroMetadata::Event::Flush};

    REQUIRE_STREQ(macro_metadata.message_format(), "Test another fmt {name}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Info);
    REQUIRE_STREQ(macro_metadata.line(), "33");
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"MacroMetadataTest.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "MacroMetadataTest.cpp:33");
    REQUIRE_STREQ(macro_metadata.caller_function(), __FUNCTION__);
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::Flush);
    REQUIRE_EQ(macro_metadata.has_named_args(), true);
    REQUIRE_NE(std::string_view{macro_metadata.source_location()}.find("MacroMetadataTest.cpp"),
               std::string_view::npos);
    REQUIRE_NE(std::string_view{macro_metadata.full_path()}.find("MacroMetadataTest.cpp"),
               std::string_view::npos);
  }

  {
    constexpr MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                                           __FUNCTION__,
                                           "Test another fmt {name} and {surname} and {{age}}",
                                           nullptr,
                                           quill::LogLevel::Info,
                                           MacroMetadata::Event::Flush};

    REQUIRE_STREQ(macro_metadata.message_format(),
                  "Test another fmt {name} and {surname} and {{age}}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Info);
    REQUIRE_STREQ(macro_metadata.line(), "55");
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"MacroMetadataTest.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "MacroMetadataTest.cpp:55");
    REQUIRE_STREQ(macro_metadata.caller_function(), __FUNCTION__);
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::Flush);
    REQUIRE_EQ(macro_metadata.has_named_args(), true);
  }

  {
    constexpr MacroMetadata macro_metadata{__FILE__ ":" QUILL_STRINGIFY(__LINE__),
                                           __FUNCTION__,
                                           "Test another fmt {0} and {1} and {2}",
                                           nullptr,
                                           quill::LogLevel::Info,
                                           MacroMetadata::Event::Flush};

    REQUIRE_STREQ(macro_metadata.message_format(), "Test another fmt {0} and {1} and {2}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Info);
    REQUIRE_STREQ(macro_metadata.line(), "74");
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"MacroMetadataTest.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "MacroMetadataTest.cpp:74");
    REQUIRE_STREQ(macro_metadata.caller_function(), __FUNCTION__);
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::Flush);
    REQUIRE_EQ(macro_metadata.has_named_args(), false);
  }

  // Test block for a case with no named arguments (escaped braces only)
  {
    constexpr MacroMetadata macro_metadata{
      "src/NoNamed.cpp:100",               // source_location
      "NoNamedFunc",                       // caller_function
      "Test with no named args {{value}}", // message_format (escaped, so no named arg)
      "unit_test_tag",                     // tags
      quill::LogLevel::Debug,              // log_level
      MacroMetadata::Event::Log            // event
    };

    REQUIRE_STREQ(macro_metadata.message_format(), "Test with no named args {{value}}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Debug);
    REQUIRE_STREQ(macro_metadata.line(), "100");
    REQUIRE_EQ(macro_metadata.full_path(), std::string_view{"src/NoNamed.cpp"});
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"NoNamed.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "NoNamed.cpp:100");
    REQUIRE_STREQ(macro_metadata.caller_function(), "NoNamedFunc");
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::Log);
    REQUIRE_EQ(macro_metadata.has_named_args(), false);
  }

  // Test block for a case with multiple named arguments
  {
    constexpr MacroMetadata macro_metadata{
      "MacroMetadataTest.cpp:51",                          // source_location
      "TestCallerFunction",                                // caller_function
      "Test another fmt {name} and {surname} and {{age}}", // message_format with named args {name} and {surname}
      nullptr,                                             // tags
      quill::LogLevel::Info,                               // log_level
      MacroMetadata::Event::Flush                          // event
    };

    REQUIRE_STREQ(macro_metadata.message_format(),
                  "Test another fmt {name} and {surname} and {{age}}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Info);
    REQUIRE_STREQ(macro_metadata.line(), "51");
    REQUIRE_EQ(macro_metadata.full_path(), std::string_view{"MacroMetadataTest.cpp"});
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"MacroMetadataTest.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "MacroMetadataTest.cpp:51");
    REQUIRE_STREQ(macro_metadata.caller_function(), "TestCallerFunction");
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::Flush);
    REQUIRE_EQ(macro_metadata.has_named_args(), true);
  }

  // Test block for a case with empty braces (which should not count as named args)
  {
    constexpr MacroMetadata macro_metadata{
      "folder/EmptyBraces.cpp:77",                   // source_location
      "EmptyArgsFunc",                               // caller_function
      "Curly braces with no name: {} and also {{}}", // message_format with empty {}
      "tag_empty",                                   // tags
      quill::LogLevel::Warning,                      // log_level
      MacroMetadata::Event::FlushBacktrace           // event
    };

    REQUIRE_STREQ(macro_metadata.message_format(), "Curly braces with no name: {} and also {{}}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Warning);
    REQUIRE_STREQ(macro_metadata.line(), "77");
    REQUIRE_EQ(macro_metadata.full_path(), std::string_view{"folder/EmptyBraces.cpp"});
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"EmptyBraces.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "EmptyBraces.cpp:77");
    REQUIRE_STREQ(macro_metadata.caller_function(), "EmptyArgsFunc");
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::FlushBacktrace);
    // Since {} does not contain a valid letter and {{}} is escaped, no named arg should be detected.
    REQUIRE_EQ(macro_metadata.has_named_args(), false);
  }

  // Test block for a case with a single valid named argument
  {
    constexpr MacroMetadata macro_metadata{
      "lib/SingleArg.cpp:300", // source_location
      "SingleArgFunc",         // caller_function
      "Value is {x}",          // message_format with a single named argument {x}
      "tag_single",            // tags
      quill::LogLevel::Error,  // log_level
      MacroMetadata::Event::LogWithRuntimeMetadataDeepCopy // event
    };

    REQUIRE_STREQ(macro_metadata.message_format(), "Value is {x}");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Error);
    REQUIRE_STREQ(macro_metadata.line(), "300");
    REQUIRE_EQ(macro_metadata.full_path(), std::string_view{"lib/SingleArg.cpp"});
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"SingleArg.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "SingleArg.cpp:300");
    REQUIRE_STREQ(macro_metadata.caller_function(), "SingleArgFunc");
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::LogWithRuntimeMetadataDeepCopy);
    REQUIRE_EQ(macro_metadata.has_named_args(), true);
  }

  // Test block for an edge case with a deep path
  {
    constexpr MacroMetadata macro_metadata{
      "a/b/c/directory/DeepFile.cpp:999", // source_location with a deep path
      "DeepFunc",                         // caller_function
      "No named args here",               // message_format with no named arguments
      "deep_tag",                         // tags
      quill::LogLevel::Info,              // log_level
      MacroMetadata::Event::InitBacktrace // event
    };

    REQUIRE_STREQ(macro_metadata.message_format(), "No named args here");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::Info);
    REQUIRE_STREQ(macro_metadata.line(), "999");
    REQUIRE_EQ(macro_metadata.full_path(), std::string_view{"a/b/c/directory/DeepFile.cpp"});
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"DeepFile.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "DeepFile.cpp:999");
    REQUIRE_STREQ(macro_metadata.caller_function(), "DeepFunc");
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::InitBacktrace);
    REQUIRE_EQ(macro_metadata.has_named_args(), false);
  }

  {
    constexpr MacroMetadata macro_metadata{
      "metrics/Emitter.cpp:12",    "emit_metric", "", nullptr, quill::LogLevel::None,
      MacroMetadata::Event::Metric};

    REQUIRE_STREQ(macro_metadata.message_format(), "");
    REQUIRE_EQ(macro_metadata.log_level(), quill::LogLevel::None);
    REQUIRE_STREQ(macro_metadata.line(), "12");
    REQUIRE_EQ(macro_metadata.file_name(), std::string_view{"Emitter.cpp"});
    REQUIRE_STREQ(macro_metadata.short_source_location(), "Emitter.cpp:12");
    REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::Metric);
    REQUIRE_EQ(macro_metadata.has_named_args(), false);
  }
}

// A format composed at compile time, as code that builds its format strings in constexpr functions
struct GeneratedFormat
{
  char text[16];
};

constexpr GeneratedFormat make_generated_format()
{
  GeneratedFormat format{};
  constexpr char text[] = "result {}";
  for (size_t i = 0; i < sizeof(text) - 1; ++i)
  {
    format.text[i] = text[i];
  }
  return format;
}

TEST_CASE("message_format_size")
{
  constexpr MacroMetadata macro_metadata{
    "file.cpp:1", "", "Test fmt {}", nullptr, quill::LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_EQ(macro_metadata.message_format_size(), 11u);

  constexpr MacroMetadata empty_format{
    "file.cpp:1", "", "", nullptr, quill::LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_EQ(empty_format.message_format_size(), 0u);

  // A format held in an array is measured in the constant evaluation like a literal
  static constexpr char array_format[] = "Test {} fmt {}";
  constexpr MacroMetadata from_array{
    "file.cpp:1", "", array_format, nullptr, quill::LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_EQ(from_array.message_format_size(), sizeof(array_format) - 1);

  // A format generated by a constexpr function
  static constexpr GeneratedFormat generated_format = make_generated_format();
  constexpr MacroMetadata from_generated{"file.cpp:1",          "",
                                         generated_format.text, nullptr,
                                         quill::LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_EQ(from_generated.message_format_size(), 9u);
  REQUIRE(from_generated.has_only_empty_fields());

  // The macro-free functions construct the metadata of each record from a runtime format string
  std::string const runtime_format(300, 'x');
  MacroMetadata const runtime_metadata{"file.cpp:1",          "",
                                       runtime_format.data(), nullptr,
                                       quill::LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_EQ(runtime_metadata.message_format_size(), runtime_format.size());

  REQUIRE_EQ(MacroMetadata{}.message_format_size(), 0u);
}

TEST_CASE("construct_from_strings_with_their_lengths")
{
  // The macro-free functions keep the strings of the metadata in std::string, whose lengths are known
  std::string const source_location{"/project/src/order_gateway.cpp:42"};
  std::string const message_format{"Order {} filled at {}"};

  MacroMetadata const from_strings{std::string_view{source_location},
                                   "on_fill",
                                   std::string_view{message_format},
                                   nullptr,
                                   quill::LogLevel::Info,
                                   MacroMetadata::Event::Log};
  MacroMetadata const from_c_strings{source_location.data(), "on_fill",
                                     message_format.data(),  nullptr,
                                     quill::LogLevel::Info,  MacroMetadata::Event::Log};

  REQUIRE_EQ(from_strings.message_format_size(), message_format.size());
  REQUIRE_EQ(from_strings.message_format_size(), from_c_strings.message_format_size());
  REQUIRE_EQ(from_strings.full_path(), from_c_strings.full_path());
  REQUIRE_EQ(from_strings.file_name(), std::string_view{"order_gateway.cpp"});
  REQUIRE_STREQ(from_strings.short_source_location(), "order_gateway.cpp:42");
  REQUIRE_STREQ(from_strings.line(), "42");
  REQUIRE_EQ(from_strings.has_named_args(), false);
  REQUIRE_EQ(from_strings.has_only_empty_fields(), true);
  REQUIRE_EQ(from_strings.is_rate_limited(), false);
}

TEST_CASE("source_location_accepts_both_separators")
{
  // MinGW and builds hosted on Windows can spell __FILE__ with either separator
  constexpr MacroMetadata mixed{
    "C:\\src\\nested/example.cpp:12", "", "", nullptr, quill::LogLevel::Info,
    MacroMetadata::Event::Log};
  REQUIRE_EQ(mixed.file_name(), "example.cpp");

  constexpr MacroMetadata backslashes{
    "C:\\src\\nested\\example.cpp:12", "", "", nullptr, quill::LogLevel::Info,
    MacroMetadata::Event::Log};
  REQUIRE_EQ(backslashes.file_name(), "example.cpp");
  REQUIRE_STREQ(backslashes.short_source_location(), "example.cpp:12");
}

TEST_CASE("source_location_ignores_a_colon_before_the_file_name")
{
  // The colon of a Windows drive, in a source location without a line, e.g. one of a
  // MacroMetadata that an application builds for Logger::log_statement()
  constexpr MacroMetadata drive_path{
    "C:\\src\\nested\\example.cpp", "", "", nullptr, quill::LogLevel::Info,
    MacroMetadata::Event::Log};
  REQUIRE_EQ(drive_path.full_path(), "C:\\src\\nested\\example.cpp");
  REQUIRE_EQ(drive_path.file_name(), "example.cpp");
  REQUIRE_STREQ(drive_path.line(), "");
  REQUIRE_STREQ(drive_path.short_source_location(), "example.cpp");
}

namespace
{
constexpr bool has_named_args(char const* fmt)
{
  return MacroMetadata{"f.cpp:1", "", fmt, nullptr, LogLevel::Info, MacroMetadata::Event::Log}.has_named_args();
}
} // namespace

TEST_CASE("has_named_args_accepts_fmt_identifier_start")
{
  static_assert(has_named_args("{name}"), "letter-start name should be detected");
  static_assert(has_named_args("{_name}"), "underscore-start name should be detected");
  static_assert(has_named_args("{_name:.2f}"),
                "underscore-start name with format spec should be detected");
  static_assert(has_named_args("{\xc3\xa9tage}"), "UTF-8 label");
  static_assert(!has_named_args("{{\xc3\xa9tage}}"), "escaped UTF-8 label");
  static_assert(!has_named_args("{}"), "positional placeholder is not named");
  static_assert(!has_named_args("{0}"), "indexed placeholder is not named");
  static_assert(!has_named_args("{{_name}}"), "escaped braces should not be detected as named args");
}

TEST_CASE("has_named_args_looks_past_nested_replacement_fields")
{
  static_assert(has_named_args("{:{}} {unit}"),
                "a named field after a dynamic width should be detected");
  static_assert(has_named_args("{:.{}f} {unit}"),
                "a named field after a dynamic precision should be detected");
  static_assert(has_named_args("{:{width}}"), "a named dynamic width should be detected");
  static_assert(!has_named_args("{:{}} {}"), "positional fields with a dynamic width are not named");
  static_assert(!has_named_args("{}}}{{name}}"),
                "escaped braces around a name should not be detected as named args");
}

TEST_CASE("empty_source_location_is_handled")
{
  constexpr MacroMetadata macro_metadata{"",               // source_location
                                         "NoFileInfoFunc", // caller_function
                                         "Test fmt {}",    // message_format
                                         nullptr,          // tags
                                         quill::LogLevel::Info,
                                         MacroMetadata::Event::Log};

  REQUIRE_EQ(macro_metadata.full_path(), std::string_view{});
  REQUIRE_EQ(macro_metadata.file_name(), std::string_view{});
  REQUIRE_STREQ(macro_metadata.short_source_location(), "");
}

TEST_CASE("source_location_is_scanned_from_its_end")
{
  // The file name and the line are found from the end of the source location. The macro-free
  // functions construct the metadata at run time, usually from a long path
  std::string const long_location = std::string(300, 'd') + "/nested\\file.cpp:1234";
  MacroMetadata const runtime_metadata{
    long_location.data(), "", "", nullptr, quill::LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_EQ(runtime_metadata.file_name(), "file.cpp");
  REQUIRE_STREQ(runtime_metadata.line(), "1234");
  REQUIRE_STREQ(runtime_metadata.short_source_location(), "file.cpp:1234");
  REQUIRE_EQ(runtime_metadata.full_path().size(), long_location.size() - 5);

  // Without a line the path ends the source location
  constexpr MacroMetadata no_line{"nested/example.cpp",     "", "", nullptr, quill::LogLevel::Info,
                                  MacroMetadata::Event::Log};
  REQUIRE_EQ(no_line.full_path(), "nested/example.cpp");
  REQUIRE_EQ(no_line.file_name(), "example.cpp");
  REQUIRE_STREQ(no_line.line(), "");

  // A separator can be the last character of the path
  constexpr MacroMetadata no_file_name{
    "nested/:7", "", "", nullptr, quill::LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_EQ(no_file_name.full_path(), "nested/");
  REQUIRE_EQ(no_file_name.file_name(), "");
  REQUIRE_STREQ(no_file_name.line(), "7");
}

TEST_CASE("has_no_braces")
{
  auto const plain = [](char const* fmt)
  {
    return MacroMetadata{"f.cpp:1", "", fmt, nullptr, LogLevel::Info, MacroMetadata::Event::Log}.has_no_braces();
  };

  REQUIRE(plain(""));
  REQUIRE(plain("line one\nline two"));
  REQUIRE_FALSE(plain("{}"));
  REQUIRE_FALSE(plain("{{escaped}}"));
  REQUIRE_FALSE(plain("{name}"));
  REQUIRE_FALSE(plain("}"));
  REQUIRE_FALSE(plain("{"));
}

TEST_CASE("has_only_empty_fields")
{
  auto const has_only_empty_fields = [](char const* fmt)
  {
    MacroMetadata const macro_metadata{
      __FILE__ ":" QUILL_STRINGIFY(__LINE__), __FUNCTION__, fmt, nullptr, LogLevel::Info, MacroMetadata::Event::Log};
    return macro_metadata.has_only_empty_fields();
  };

  REQUIRE(has_only_empty_fields(""));
  REQUIRE(has_only_empty_fields("no fields"));
  REQUIRE(has_only_empty_fields("{}"));
  REQUIRE(has_only_empty_fields("price: {} qty: {}{}"));

  REQUIRE_FALSE(has_only_empty_fields("{0}"));
  REQUIRE_FALSE(has_only_empty_fields("{:.2f}"));
  REQUIRE_FALSE(has_only_empty_fields("{name}"));
  REQUIRE_FALSE(has_only_empty_fields("{} {{escaped}}"));
  REQUIRE_FALSE(has_only_empty_fields("{} }} escaped"));
  REQUIRE_FALSE(has_only_empty_fields("unmatched } brace"));
  REQUIRE_FALSE(has_only_empty_fields("{}}"));
  REQUIRE_FALSE(has_only_empty_fields("unclosed {"));
  REQUIRE_FALSE(has_only_empty_fields("{:{}}"));

  // Named args are found as before
  REQUIRE(has_named_args("{:{}} {name}"));
  REQUIRE(has_named_args("{} {_id}"));
  REQUIRE_FALSE(has_named_args("{} {0} {{name}}"));
}

namespace
{
/** Constructs the metadata in a constant evaluation, as a logging macro does */
constexpr bool has_json_safe_format(char const* fmt)
{
  return MacroMetadata{"f.cpp:1", "", fmt, nullptr, LogLevel::Info, MacroMetadata::Event::Log}.has_json_safe_format();
}

/** Compilers without __builtin_is_constant_evaluated(), e.g. GCC 8, do not find the flag */
constexpr bool finds_json_safe_format = has_json_safe_format("{}");
} // namespace

TEST_CASE("has_printable_ascii_format")
{
  auto const has_printable_ascii_format = [](char const* fmt)
  {
    MacroMetadata const macro_metadata{
      __FILE__ ":" QUILL_STRINGIFY(__LINE__), __FUNCTION__, fmt, nullptr, LogLevel::Info, MacroMetadata::Event::Log};
    return macro_metadata.has_printable_ascii_format();
  };

  REQUIRE(has_printable_ascii_format(""));
  REQUIRE(has_printable_ascii_format(" request {} | done ~"));
  REQUIRE(has_printable_ascii_format("{:.2f} {{escaped}}"));

  REQUIRE_FALSE(has_printable_ascii_format("first line\nsecond line {}"));
  REQUIRE_FALSE(has_printable_ascii_format("\t{}"));
  REQUIRE_FALSE(has_printable_ascii_format("{} \x1F"));
  REQUIRE_FALSE(has_printable_ascii_format("{} \x7F"));
  REQUIRE_FALSE(has_printable_ascii_format("{\x01}"));
  REQUIRE_FALSE(has_printable_ascii_format("caf\xC3\xA9 {}"));

  // The record of a macro-free call with a literal format string keeps the flags in 2 bits,
  // without has_json_safe_format(): the JSON sinks escape its format string
  constexpr MacroMetadata printable_metadata{
    "f.cpp:1", "", "{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE(printable_metadata.has_printable_ascii_format());
  REQUIRE_EQ(printable_metadata.has_json_safe_format(), finds_json_safe_format);
  StaticRuntimeMetadata const record{
    "{}", "f.cpp", "", StaticRuntimeMetadata::pack(1, 2, 5, 0, printable_metadata.format_flags())};
  MacroMetadata const unpacked{
    "f.cpp:1", 5, 0, "", "{}", 2, record.format_flags(), nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE(unpacked.has_only_empty_fields());
  REQUIRE(unpacked.has_printable_ascii_format());
  REQUIRE_FALSE(unpacked.has_json_safe_format());

  constexpr MacroMetadata other_metadata{
    "f.cpp:1", "", "\t{}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE_FALSE(other_metadata.has_printable_ascii_format());
  StaticRuntimeMetadata const other_record{
    "\t{}", "f.cpp", "", StaticRuntimeMetadata::pack(1, 3, 5, 0, other_metadata.format_flags())};
  REQUIRE_EQ(other_record.format_flags(), other_metadata.format_flags());
}

TEST_CASE("has_json_safe_format")
{
#if defined(QUILL_DETAIL_HAS_IS_CONSTANT_EVALUATED)
  static_assert(finds_json_safe_format, "found at compile time");
#endif

  static_assert(has_json_safe_format("") == finds_json_safe_format, "empty");
  static_assert(has_json_safe_format("request {} done in {:.2f} ms | ~ {{escaped}}") == finds_json_safe_format,
                "printable ASCII");
  static_assert(has_json_safe_format("request {id} done in {ms:.2f} ms") == finds_json_safe_format,
                "named fields");

  static_assert(!has_json_safe_format("a \"quoted\" {}"), "quote");
  static_assert(!has_json_safe_format("C:\\temp {}"), "backslash");
  static_assert(!has_json_safe_format("{name} then a \"quote\""), "quote after a named field");
  static_assert(!has_json_safe_format("a \"quote\" then {name}"), "quote before a named field");
  static_assert(!has_json_safe_format("first line\nsecond line {}"), "control character");
  static_assert(!has_json_safe_format("{} \x7F"), "DEL");
  static_assert(!has_json_safe_format("caf\xC3\xA9 {}"), "UTF-8");
  static_assert(!has_json_safe_format("{name} {"), "unmatched brace after a named field");

  // The scan goes on after a named field, which is still found, also when it stops at one
  static_assert(has_named_args("{name} {"), "named");
  static_assert(has_named_args("a \"quote\" then {name}"), "named after a quote");

  // Metadata constructed at run time, e.g. by the macro-free functions, does not look for it
  std::string const fmt{"request {}"};
  MacroMetadata const runtime_metadata{
    "f.cpp:1", "", std::string_view{fmt}, nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  REQUIRE(runtime_metadata.has_printable_ascii_format());
  REQUIRE_FALSE(runtime_metadata.has_json_safe_format());
}

namespace
{
constexpr uint8_t num_fields(char const* fmt)
{
  return MacroMetadata{"f.cpp:1", "", fmt, nullptr, LogLevel::Info, MacroMetadata::Event::Log}.num_fields();
}
} // namespace

TEST_CASE("num_fields")
{
  // A compiler that cannot tell a constant evaluation finds 0, which accepts any log statement
#if defined(QUILL_DETAIL_HAS_IS_CONSTANT_EVALUATED)
  static_assert(num_fields("") == 0, "empty");
  static_assert(num_fields("{} {:.2f} {:%H:%M} {name} {name:>8}") == 5, "each kind of field");
  static_assert(num_fields("\"{}\" {name} \\ {}") == 3, "characters that JSON escapes");
  static_assert(num_fields("caf\xC3\xA9 {} \n {\xC3\xA9}") == 2,
                "characters that are not printable ASCII");

  static_assert(num_fields("{{}} {{name}} }}") == 0, "escaped braces");
  static_assert(num_fields("{{{}}} {{{name}}}") == 2, "fields in escaped braces");

  // Each of these can need more arguments than counted, and never fewer
  static_assert(num_fields("{0} {1} {0}") == 0, "indexes");
  static_assert(num_fields("{:{}} {:>{}.{}f} {:{width}} {}") == 4, "dynamic width and precision");
  static_assert(num_fields("{:{{}}} {:{a}-{b}} {:{{x}{}}} {}") == 4,
                "braces in the specs of a user's formatter");
  static_assert(num_fields("{:{{ {} {}") == 1, "unmatched braces in the specs");

  static_assert(num_fields("{} {") == 1, "unmatched opening brace");
  static_assert(num_fields("{} } {}") == 2, "unmatched closing brace");
#endif

  // Not found at run time
  std::string const runtime_format{"{}"};
  REQUIRE_EQ(num_fields(runtime_format.c_str()), 0);
}

TEST_CASE("static_runtime_metadata_packs_the_facts_of_a_call")
{
  StaticRuntimeMetadata const largest{
    "fmt", "file", "function",
    StaticRuntimeMetadata::pack(StaticRuntimeMetadata::max_line, StaticRuntimeMetadata::max_fmt_len,
                                StaticRuntimeMetadata::max_file_len,
                                StaticRuntimeMetadata::max_file_name_pos, 6u)};

  REQUIRE_EQ(largest.line(), StaticRuntimeMetadata::max_line);
  REQUIRE_EQ(largest.fmt_len(), StaticRuntimeMetadata::max_fmt_len);
  REQUIRE_EQ(largest.file_len(), StaticRuntimeMetadata::max_file_len);
  REQUIRE_EQ(largest.file_name_pos(), StaticRuntimeMetadata::max_file_name_pos);
  REQUIRE_EQ(largest.format_flags(), 6u);

  StaticRuntimeMetadata const small{"fmt", "file", "function", StaticRuntimeMetadata::pack(42, 9, 18, 9, 2u)};

  REQUIRE_EQ(small.line(), 42u);
  REQUIRE_EQ(small.fmt_len(), 9u);
  REQUIRE_EQ(small.file_len(), 18u);
  REQUIRE_EQ(small.file_name_pos(), 9u);
  REQUIRE_EQ(small.format_flags(), 2u);

  // Even without source information, an empty format and a format with specs are both literals.
  StaticRuntimeMetadata const empty{"", "", "", StaticRuntimeMetadata::pack(0, 0, 0, 0, 2u)};
  StaticRuntimeMetadata const specs{"{:x}", "", "", StaticRuntimeMetadata::pack(0, 4, 0, 0, 0u)};
  REQUIRE(empty.has_literal_metadata());
  REQUIRE(specs.has_literal_metadata());
}

TEST_CASE("static_runtime_metadata_does_not_pack_a_fact_above_its_maximum")
{
  // The call then copies its format string and source location
  REQUIRE_EQ(StaticRuntimeMetadata::pack(StaticRuntimeMetadata::max_line + 1u, 9, 18, 9, 2u).source,
             StaticRuntimeMetadata::max_line + 1u);
  REQUIRE_EQ(StaticRuntimeMetadata::pack(42, StaticRuntimeMetadata::max_fmt_len + 1u, 18, 9, 2u).source, 42u);
  REQUIRE_EQ(StaticRuntimeMetadata::pack(42, 9, StaticRuntimeMetadata::max_file_len + 1u, 9, 2u).source, 42u);
  REQUIRE_EQ(
    StaticRuntimeMetadata::pack(42, 9, 18, StaticRuntimeMetadata::max_file_name_pos + 1u, 2u).source, 42u);
}

#define QUILL_TEST_DIR_10 "directory/"
#define QUILL_TEST_DIR_100                                                                         \
  QUILL_TEST_DIR_10 QUILL_TEST_DIR_10 QUILL_TEST_DIR_10 QUILL_TEST_DIR_10 QUILL_TEST_DIR_10        \
    QUILL_TEST_DIR_10 QUILL_TEST_DIR_10 QUILL_TEST_DIR_10 QUILL_TEST_DIR_10 QUILL_TEST_DIR_10
#define QUILL_TEST_DIR_1000                                                                        \
  QUILL_TEST_DIR_100 QUILL_TEST_DIR_100 QUILL_TEST_DIR_100 QUILL_TEST_DIR_100 QUILL_TEST_DIR_100   \
    QUILL_TEST_DIR_100 QUILL_TEST_DIR_100 QUILL_TEST_DIR_100 QUILL_TEST_DIR_100 QUILL_TEST_DIR_100

TEST_CASE("literal_format_string_facts")
{
#if defined(__cpp_consteval) && (__cpp_consteval >= 201811L)
  static constexpr FormatString literal{"Request {} done",
                                        SourceLocation{"/src/app/parse.cpp", "on_read", 42}};
  REQUIRE_STREQ(literal.metadata.fmt, "Request {} done");
  REQUIRE_STREQ(literal.metadata.file, "/src/app/parse.cpp");
  REQUIRE_STREQ(literal.metadata.function, "on_read");
  REQUIRE(literal.metadata.has_literal_metadata());
  REQUIRE_EQ(literal.metadata.line(), 42u);
  REQUIRE_EQ(literal.metadata.fmt_len(), 15u);
  REQUIRE_EQ(literal.metadata.file_len(), 18u);
  REQUIRE_EQ(literal.metadata.file_name_pos(), 9u);

  // The flags are the ones of the metadata of a macro, without has_json_safe_format()
  static constexpr MacroMetadata named_args_metadata{
    "f.cpp:1", "", "{name} {}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};
  static constexpr FormatString named_args{"{name} {}", SourceLocation{"f.cpp", "", 1}};
  REQUIRE(named_args_metadata.has_named_args());
  REQUIRE_EQ(named_args_metadata.has_json_safe_format(), finds_json_safe_format);
  REQUIRE_EQ(named_args.metadata.format_flags(), 1u);
  REQUIRE_EQ(FormatString{"{} {}", SourceLocation{"f.cpp", "", 1}}.metadata.format_flags(),
             literal.metadata.format_flags());
  REQUIRE_EQ(FormatString{"{:>5}", SourceLocation{"f.cpp", "", 1}}.metadata.format_flags(), 0u);

  // A constexpr array is measured to its null character
  static constexpr char array_format[32]{"Array {}"};
  REQUIRE_EQ(FormatString{array_format, SourceLocation{"f.cpp", "", 1}}.metadata.fmt_len(), 8u);

  // Windows paths
  REQUIRE_EQ(FormatString{"x", SourceLocation{"C:\\src\\parse.cpp", "", 1}}.metadata.file_name_pos(), 7u);

  // Without file info
  static constexpr FormatString no_file_info{"", SourceLocation{"", "", 0}};
  REQUIRE(no_file_info.metadata.has_literal_metadata());
  REQUIRE_EQ(no_file_info.metadata.file_len(), 0u);
  REQUIRE_EQ(no_file_info.metadata.line(), 0u);
#endif
}

/** A text of N characters in an array of N + 1, for the limit on the length of a format string */
template <size_t N>
struct Text
{
  char data[N + 1];
};

template <size_t N>
constexpr Text<N> make_text() noexcept
{
  Text<N> text{};
  for (size_t i = 0; i < N; ++i)
  {
    text.data[i] = 'x';
  }
  return text;
}

TEST_CASE("literal_format_string_is_copied_when_its_call_site_does_not_fit")
{
#if defined(__cpp_consteval) && (__cpp_consteval >= 201811L)
  // The limits themselves fit
  REQUIRE(FormatString{"x", SourceLocation{"f.cpp", "", StaticRuntimeMetadata::max_line}}.metadata.has_literal_metadata());

  // The line of generated code, which is kept for the copy
  static constexpr FormatString large_line{
    "x", SourceLocation{"f.cpp", "", StaticRuntimeMetadata::max_line + 1u}};
  REQUIRE_FALSE(large_line.metadata.has_literal_metadata());
  REQUIRE_EQ(large_line.metadata.copied_line(), StaticRuntimeMetadata::max_line + 1u);

  // A file name that starts after more than 4,095 bytes of directories
  static constexpr char long_directory[] =
    QUILL_TEST_DIR_1000 QUILL_TEST_DIR_1000 QUILL_TEST_DIR_1000 QUILL_TEST_DIR_1000 QUILL_TEST_DIR_100
    "parse.cpp";
  REQUIRE_FALSE(FormatString{"x", SourceLocation{long_directory, "", 1}}.metadata.has_literal_metadata());

  // A ':' in the file name, which would end the path of the metadata before it
  REQUIRE_FALSE(FormatString{"x", SourceLocation{"src/parse:v2.cpp", "", 1}}.metadata.has_literal_metadata());

  // A format string longer than 65,535 bytes is copied. What counts is the length of the text, so a
  // short one in a larger array is packed
  static constexpr auto longest_packed = make_text<StaticRuntimeMetadata::max_fmt_len>();
  static constexpr auto too_long = make_text<StaticRuntimeMetadata::max_fmt_len + 1u>();
  static constexpr char short_in_large_array[StaticRuntimeMetadata::max_fmt_len + 2u]{"x"};
  REQUIRE(FormatString{longest_packed.data, SourceLocation{"f.cpp", "", 1}}.metadata.has_literal_metadata());
  REQUIRE_FALSE(FormatString{too_long.data, SourceLocation{"f.cpp", "", 1}}.metadata.has_literal_metadata());
  REQUIRE(FormatString{short_in_large_array, SourceLocation{"f.cpp", "", 1}}.metadata.has_literal_metadata());
#endif

  // A format string that is not a literal, and every one in C++17
  char const* const runtime_format = "x";
  REQUIRE_FALSE(FormatString{runtime_format, SourceLocation{"f.cpp", "", 1}}.metadata.has_literal_metadata());
  FormatString const last_line{runtime_format, SourceLocation{"f.cpp", "", UINT32_MAX}};
  REQUIRE_FALSE(last_line.metadata.has_literal_metadata());
  REQUIRE_EQ(last_line.metadata.copied_line(), UINT32_MAX);
}

struct ConvertsToStringView
{
  constexpr operator std::string_view() const noexcept { return "value {}"; }
};

TEST_CASE("std_string_format_string")
{
  // At run time it is accepted
  std::string const format{"value {}"};
  MacroMetadata const macro_metadata{"parse.cpp:12", "parse",        format,
                                     nullptr,        LogLevel::Info, MacroMetadata::Event::Log};

  REQUIRE_STREQ(macro_metadata.message_format(), "value {}");

  // A macro accepts a constexpr std::string_view
  static constexpr std::string_view view{"value {}"};
  static constexpr MacroMetadata view_metadata{
    "parse.cpp:12", "parse", view, nullptr, LogLevel::Info, MacroMetadata::RateLimitedMacroLog};

  REQUIRE_STREQ(view_metadata.message_format(), "value {}");
  REQUIRE_STREQ(view_metadata.line(), "12");
  REQUIRE(view_metadata.is_rate_limited());
  REQUIRE_EQ(macro_metadata.event(), MacroMetadata::Event::Log);

  // It also accepts a type that converts to one
  static constexpr MacroMetadata converted_metadata{
    "parse.cpp:12", "parse",        ConvertsToStringView{},
    nullptr,        LogLevel::Info, MacroMetadata::RateLimitedMacroLog};

  REQUIRE_STREQ(converted_metadata.message_format(), "value {}");

  // The one of a logging macro does not compile, so check only that it finds the constructor that
  // says what to write instead
  bool const has_explanation =
    std::is_constructible_v<MacroMetadata, char const*, char const*, std::string const&, char const*, LogLevel, MacroMetadata::MacroEvent>;
  REQUIRE(has_explanation);
}

TEST_SUITE_END();
