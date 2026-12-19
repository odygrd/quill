#include "doctest/doctest.h"

#include "misc/DocTestExtensions.h"
#include "quill/backend/TimestampFormatter.h"
#include "quill/core/QuillError.h"

TEST_SUITE_BEGIN("TimestampFormatter");

using namespace quill::detail;

/***/
TEST_CASE("simple_format_string")
{
  // invalid format strings
#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE_THROWS_AS(TimestampFormatter ts_formatter{"%I:%M%p%Qms%S%Qus z"}, quill::QuillError);
  REQUIRE_THROWS_AS(TimestampFormatter ts_formatter{"%I:%M%p%Qms%S%Qus%Qns z"}, quill::QuillError);
  REQUIRE_THROWS_AS(TimestampFormatter ts_formatter{"%I:%M%p%S%Qus%Qns z"}, quill::QuillError);

  // The one that is used can appear once
  REQUIRE_THROWS_AS(TimestampFormatter ts_formatter{"%I:%M%p%S.%Qms %Qms"}, quill::QuillError);
  REQUIRE_THROWS_AS(TimestampFormatter ts_formatter{"%Qns%Qns"}, quill::QuillError);
  REQUIRE_NOTHROW(TimestampFormatter{"%I:%M%p%S.%Qms %%Qms"});
#endif

  // valid simple string
  REQUIRE_NOTHROW(TimestampFormatter ts_formatter{"%I:%M%p%S%Qns z"});
}

/***/
TEST_CASE("format_string_no_additional_specifier")
{
  std::chrono::nanoseconds constexpr timestamp{1587161887987654321};

  // simple formats without any ms/us/ns specifiers
  {
    TimestampFormatter ts_formatter{"%H:%M:%S", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07"});
  }

#if !defined(__MINGW32__) || defined(_UCRT)
  // msvcrt lacks the C99 directives %D, %F and %G
  {
    TimestampFormatter ts_formatter{"%F %H:%M:%S", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"2020-04-17 22:18:07"});
  }

  // large simple string to cause reallocation
  {
    TimestampFormatter ts_formatter{"%A %B %d %T %Y %F", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"Friday April 17 22:18:07 2020 2020-04-17"});
  }
#endif
}

/***/
TEST_CASE("format_string_with_millisecond_precision")
{
  // simple
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887987654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qms", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.987"});
  }

#if !defined(__MINGW32__) || defined(_UCRT)
  // with double formatting
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887803654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qms %D", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.803 04/17/20"});
  }

  // with double formatting 2
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887023654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qms-%G", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.023-2020"});
  }
#endif

  // with zeros
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887009654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qms", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.009"});
  }
}

/***/
TEST_CASE("format_string_with_microsecond_precision")
{
  // simple
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887987654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qus", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.987654"});
  }

#if !defined(__MINGW32__) || defined(_UCRT)
  // with double formatting
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887803654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qus %D", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.803654 04/17/20"});
  }

  // with double formatting 2
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887010654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qus-%G", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.010654-2020"});
  }
#endif

  // with zeros
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887000004321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qus", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.000004"});
  }
}

/***/
TEST_CASE("format_string_with_nanosecond_precision")
{
  // simple
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887987654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qns", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.987654321"});
  }

#if !defined(__MINGW32__) || defined(_UCRT)
  // with double formatting
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887803654320};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qns %D", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.803654320 04/17/20"});
  }

  // with double formatting 2
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887000654321};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qns-%G", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.000654321-2020"});
  }
#endif

  // with zeros
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887000000009};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qns", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.000000009"});
  }

  // with max
  {
    std::chrono::nanoseconds constexpr timestamp{1587161887999999999};
    TimestampFormatter ts_formatter{"%H:%M:%S.%Qns", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"22:18:07.999999999"});
  }
}

/***/
TEST_CASE("escaped_fractional_specifiers_are_literals")
{
  std::chrono::nanoseconds constexpr timestamp{1587161887987654321};

  {
    TimestampFormatter ts_formatter{"%%Qms %%Qus %%Qns %H:%M:%S", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"%Qms %Qus %Qns 22:18:07"});
  }

  {
    TimestampFormatter ts_formatter{"%%%Qms", quill::Timezone::GmtTime};

    auto const& result = ts_formatter.format_timestamp(timestamp);
    REQUIRE_EQ(result, std::string_view{"%987"});
  }
}

TEST_CASE("windows_log_gmt_timestamp_has_utc_offset_and_zone")
{
#if defined(_WIN32)
  TimestampFormatter formatter{"%H:%M:%S %z %Z %%z %%Z", quill::Timezone::GmtTime};
  REQUIRE_EQ(formatter.format_timestamp(std::chrono::nanoseconds{1'750'000'000'000'000'000ll}),
             "15:06:40 +0000 UTC %z %Z");
  #if defined(_MSC_VER)
  TimestampFormatter modified{"%Ez %#OZ", quill::Timezone::GmtTime};
  REQUIRE_EQ(modified.format_timestamp(std::chrono::nanoseconds{1'750'000'000'000'000'000ll}),
             "+0000 UTC");
  #endif
#endif
}

TEST_CASE("windows_unsupported_log_timestamp_directive_throws")
{
#if defined(_WIN32) && !defined(QUILL_NO_EXCEPTIONS)
  TimestampFormatter formatter{"%-H", quill::Timezone::GmtTime};
  REQUIRE_THROWS_AS((void)formatter.format_timestamp(std::chrono::nanoseconds{1'750'000'000'000'000'000ll}),
                    quill::QuillError);
#endif
}

TEST_CASE("msvcrt_unsupported_c99_timestamp_directive_throws")
{
#if defined(__MINGW32__) && !defined(_UCRT) && !defined(QUILL_NO_EXCEPTIONS)
  // msvcrt.dll, the C runtime of MinGW before the Universal one, has neither the C99 directives
  // nor the E and O modifiers
  for (char const* pattern : {"%e", "%F", "%Ey"})
  {
    REQUIRE_THROWS_AS((void)TimestampFormatter(pattern, quill::Timezone::GmtTime)
                        .format_timestamp(std::chrono::nanoseconds{1'750'000'000'000'000'000ll}),
                      quill::QuillError);
  }
#endif
}

TEST_CASE("fractional_seconds_keep_leading_zeroes_across_second_boundaries")
{
  TimestampFormatter formatter{"%H:%M:%S.%Qns", quill::Timezone::GmtTime};
  using std::chrono::nanoseconds;
  REQUIRE_EQ(formatter.format_timestamp(nanoseconds{1587161887999999999}), "22:18:07.999999999");
  REQUIRE_EQ(formatter.format_timestamp(nanoseconds{1587161888000000000}), "22:18:08.000000000");
  REQUIRE_EQ(formatter.format_timestamp(nanoseconds{1587161888001002003}), "22:18:08.001002003");
  REQUIRE_EQ(formatter.format_timestamp(nanoseconds{1587161887000000007}), "22:18:07.000000007");
}

TEST_SUITE_END();
