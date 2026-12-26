#include "doctest/doctest.h"

#include "quill/backend/NamedArgsFormat.h"

#include <string>
#include <utility>
#include <vector>

TEST_SUITE_BEGIN("NamedArgsFormat");

using namespace quill::detail;

using NamedArgs = std::vector<std::pair<std::string, std::string>>;

/***/
TEST_CASE("process_named_args_format_message_replaces_names")
{
  auto const [fmt_str, keys] =
    process_named_args_format_message("Hello {name}, {value:.2f} and {{escaped}}");

  REQUIRE_EQ(fmt_str, "Hello {}, {:.2f} and {{escaped}}");
  REQUIRE_EQ(keys, NamedArgs{{"name", ""}, {"value", ":.2f"}});
}

/***/
TEST_CASE("process_named_args_format_message_makes_duplicate_names_unique")
{
  auto const [fmt_str, keys] = process_named_args_format_message("{x} {x} {x}");

  REQUIRE_EQ(fmt_str, "{} {} {}");
  REQUIRE_EQ(keys, NamedArgs{{"x", ""}, {"x_1", ""}, {"x_2", ""}});
}

/***/
TEST_CASE("process_named_args_format_message_names_other_fields_by_position")
{
  auto const [fmt_str, keys] = process_named_args_format_message("{} {name} {:.1f}");

  REQUIRE_EQ(fmt_str, "{} {} {:.1f}");
  REQUIRE_EQ(keys, NamedArgs{{"_0", ""}, {"name", ""}, {"_2", ":.1f"}});
}

/***/
TEST_CASE("process_named_args_format_message_counts_nested_fields")
{
  // The nested width consumes an argument, which gets a generated name
  auto const [fmt_str, keys] = process_named_args_format_message("{value:>{width}} end");

  REQUIRE_EQ(fmt_str, "{:>{}} end");
  REQUIRE_EQ(keys, NamedArgs{{"value", ":>{}"}, {"_1", ""}});
}

/***/
TEST_CASE("process_named_args_format_message_keeps_unterminated_placeholder")
{
  auto const [fmt_str, keys] = process_named_args_format_message("text {unterminated");

  REQUIRE_EQ(fmt_str, "text {unterminated");
  REQUIRE(keys.empty());
}

/***/
TEST_CASE("process_named_args_format_message_keeps_malformed_name")
{
  // A name with a brace is kept as it is, so that formatting reports the error
  auto const [fmt_str, keys] =
    process_named_args_format_message("name={name, id={id}} {a{b{c:-}}} {x}");

  REQUIRE_EQ(fmt_str, "name={name, id={id}} {a{b{c:-}}} {}");
  REQUIRE_EQ(keys, NamedArgs{{"x", ""}});
}

/***/
TEST_CASE("process_named_args_format_message_keeps_malformed_nested_name")
{
  // A nested field of a format spec whose name has a brace is kept the same way
  auto const [fmt_str, keys] = process_named_args_format_message("bad v={v:{w{x}}} {v:{width}}");

  REQUIRE_EQ(fmt_str, "bad v={v:{w{x}}} {:{}}");
  REQUIRE_EQ(keys, NamedArgs{{"v", ":{}"}, {"_1", ""}});
}

/***/
TEST_CASE("process_named_args_format_message_skips_escaped_braces_inside_fields")
{
  // An escaped brace does not open a nested field: in a name it is malformed and kept, in a
  // format spec it is kept as it is
  auto const [fmt_str, keys] = process_named_args_format_message("{a{{b} {v:{{x} {y}");

  REQUIRE_EQ(fmt_str, "{a{{b} {:{{x} {}");
  REQUIRE_EQ(keys, NamedArgs{{"v", ":{{x"}, {"y", ""}});
}

/***/
TEST_CASE("process_named_args_format_message_reuses_its_outputs")
{
  // The backend passes the same string and vector for every record; a second, shorter format
  // leaves nothing of the first
  std::string fmt_str;
  NamedArgs keys;

  process_named_args_format_message("first {a} {b:>4} {c}", fmt_str, keys);
  REQUIRE_EQ(fmt_str, "first {} {:>4} {}");
  REQUIRE_EQ(keys, NamedArgs{{"a", ""}, {"b", ":>4"}, {"c", ""}});

  process_named_args_format_message("{d}!", fmt_str, keys);
  REQUIRE_EQ(fmt_str, "{}!");
  REQUIRE_EQ(keys, NamedArgs{{"d", ""}});
}

TEST_SUITE_END();
