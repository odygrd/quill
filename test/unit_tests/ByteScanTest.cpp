#include "doctest/doctest.h"

#include "quill/core/ByteScan.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

TEST_SUITE_BEGIN("ByteScan");

using namespace quill::detail;

TEST_CASE("byte_scan_classifies_all_byte_values")
{
  // Exercise the scalar, packed short, whole vector, and overlapping last vector paths.
  for (size_t const size : {1u, 4u, 7u, 8u, 15u, 16u, 33u})
  {
    CAPTURE(size);
    std::vector<char> bytes(size, 'x');
    for (unsigned int c = 0; c < 256; ++c)
    {
      CAPTURE(c);
      bytes.back() = static_cast<char>(c);
      bool const json = (c < 0x20) || (c == '"') || (c == '\\') || (c >= 0x80);
      bool const quote = (c <= 0x20) || (c == '=') || (c == '"') || (c == 0x7f);
      bool const escape = (c < 0x20) || (c == '"') || (c == '\\') || (c == 0x7f);

      REQUIRE_EQ(find_json_escape_candidate(bytes.data(), 0, size), json ? size - 1 : size);
      REQUIRE_EQ(find_logfmt_quoted_byte(bytes.data(), 0, size), quote ? size - 1 : size);
      REQUIRE_EQ(find_logfmt_escape_byte(bytes.data(), 0, size), escape ? size - 1 : size);
      REQUIRE_EQ(is_ascii(std::string_view{bytes.data(), size}), c < 0x80);
    }
  }
}

TEST_CASE("byte_scan_finds_the_first_match_from_each_offset")
{
  for (size_t size = 0; size <= 40; ++size)
  {
    CAPTURE(size);
    for (size_t first = 0; first <= size; ++first)
    {
      CAPTURE(first);
      std::vector<char> bytes(size, 'x');
      if (first < size)
      {
        bytes[first] = '"';
      }
      if (first + 3 < size)
      {
        bytes[first + 3] = '\n';
      }

      for (size_t pos = 0; pos <= size; ++pos)
      {
        CAPTURE(pos);
        size_t expected = pos;
        while ((expected < size) && (bytes[expected] == 'x'))
        {
          ++expected;
        }

        REQUIRE_EQ(find_json_escape_candidate(bytes.data(), pos, size), expected);
        REQUIRE_EQ(find_logfmt_quoted_byte(bytes.data(), pos, size), expected);
        REQUIRE_EQ(find_logfmt_escape_byte(bytes.data(), pos, size), expected);
      }
    }
  }
}

TEST_CASE("byte_scan_ascii_checks_every_position")
{
  for (size_t size = 0; size <= 40; ++size)
  {
    std::string text(size, '\x7f');
    REQUIRE(is_ascii(text));

    for (char& byte : text)
    {
      byte = static_cast<char>(0x80);
      REQUIRE_FALSE(is_ascii(text));
      byte = '\x7f';
    }
  }
}

TEST_CASE("byte_scan_checks_non_ascii_and_control_bytes_against_the_printable_table")
{
  PrintableChars chars;
  for (size_t i = ' '; i <= '~'; ++i)
  {
    chars.printable[i] = true;
  }
  chars.printable['\n'] = true;
  chars.printable[0xff] = true;
  chars.printable_ascii = true;

  std::string word(8, 'x');
  for (size_t c = 0; c < chars.printable.size(); ++c)
  {
    CAPTURE(c);
    word.back() = static_cast<char>(c);
    REQUIRE_EQ(chars.contains_non_printable(word), !chars.printable[c]);
  }

  for (size_t size = 0; size <= 40; ++size)
  {
    std::string text(size, 'x');
    REQUIRE_FALSE(chars.contains_non_printable(text));

    for (size_t i = 0; i < size; i += 8)
    {
      text[i] = (i % 16 == 0) ? '\n' : static_cast<char>(0xff);
    }
    REQUIRE_FALSE(chars.contains_non_printable(text));

    for (size_t i = 0; i < size; ++i)
    {
      char const saved = text[i];
      text[i] = '\x7f';
      REQUIRE(chars.contains_non_printable(text));
      text[i] = saved;
    }
  }
}

TEST_CASE("byte_scan_printable_table_can_reject_visible_ascii")
{
  PrintableChars chars;
  chars.printable.fill(true);
  chars.printable['x'] = false;

  REQUIRE(chars.contains_non_printable("aaaaxaaa"));

  std::string text(32, static_cast<char>(0xff));
  REQUIRE_FALSE(chars.contains_non_printable(text));

  for (char& byte : text)
  {
    byte = 'x';
    REQUIRE(chars.contains_non_printable(text));
    byte = static_cast<char>(0xff);
  }
}

TEST_SUITE_END();
