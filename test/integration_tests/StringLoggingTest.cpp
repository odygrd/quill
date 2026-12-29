#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/bundled/fmt/format.h"
#include "quill/sinks/FileSink.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Arrays of unknown bound, as a C header declares them, are defined at the end of this file
extern char unknown_bound_file_name[];
extern char const unknown_bound_version[];

template <typename T>
class CustomAllocator : public std::allocator<T>
{
public:
  using value_type = T;

  CustomAllocator() noexcept : std::allocator<T>() {}

  template <typename U>
  explicit CustomAllocator(CustomAllocator<U> const& other) noexcept : std::allocator<T>(other)
  {
  }

  [[nodiscard]] T* allocate(std::size_t n) { return std::allocator<T>::allocate(n); }

  void deallocate(T* p, std::size_t n) noexcept { std::allocator<T>::deallocate(p, n); }

  template <typename U>
  struct rebind
  {
    using other = CustomAllocator<U>;
  };
};

template <typename T, typename U>
bool operator==(CustomAllocator<T> const&, CustomAllocator<U> const&)
{
  return true;
}

template <typename T, typename U>
bool operator!=(CustomAllocator<T> const&, CustomAllocator<U> const&)
{
  return false;
}

/** A user-defined type whose formatter writes a non-printable character */
struct Bell
{
};

template <>
struct fmtquill::formatter<Bell>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(Bell const&, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "bell\a");
  }
};

template <>
struct quill::Codec<Bell> : quill::DeferredFormatCodec<Bell>
{
};

/** A string with static storage, which the backend formats as a C string from its pointer */
struct StaticText
{
  char const* text;
};

template <>
struct quill::Codec<StaticText>
{
  static size_t compute_encoded_size(SizeCacheVector&, StaticText const&) noexcept
  {
    return sizeof(char const*);
  }

  static void encode(std::byte*& buffer, SizeCacheVector const&, uint32_t&, StaticText const& arg) noexcept
  {
    std::memcpy(buffer, &arg.text, sizeof(arg.text));
    buffer += sizeof(arg.text);
  }

  static char const* decode_arg(std::byte*& buffer)
  {
    char const* text;
    std::memcpy(&text, buffer, sizeof(text));
    buffer += sizeof(text);
    return text;
  }

  static void decode_and_store_arg(std::byte*& buffer, DynamicFormatArgStore* args_store)
  {
    args_store->push_back(decode_arg(buffer));
  }
};

/***/
TEST_CASE("string_logging")
{
  using namespace quill;

  static constexpr char const* filename = "string_logging.log";
  static std::string const logger_name = "logger";
  static constexpr size_t number_of_messages = 10000;

  // Start the logging backend thread
  Backend::start();

  Frontend::preallocate();

  // Set writing logging to a file
  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(logger_name, std::move(file_sink));

  {
    std::basic_string<char, std::char_traits<char>, CustomAllocator<char>> cas =
      "custom allocator string";
    std::string s = "adipiscing";
    std::string const& scr = s;
    std::string& sr = s;
    std::string const empty_s{};

    std::string st{"testzeroterm"};
    st[4] = '\0';
#if !defined(__clang__) && defined(__GNUC__)
  #pragma GCC diagnostic push
  #pragma GCC diagnostic ignored "-Wunused-value"
#endif
    std::string_view begin_s{"begin_s"};
#if !defined(__clang__) && defined(__GNUC__)
  #pragma GCC diagnostic pop
#endif
    std::string_view const end_s{"end_s"};
    std::string_view empty_sv{};

    char const* c_style_string_empty = "";
    char const* c_style_string = "Lorem ipsum";
    char const* csn = nullptr;

    char c_style_char_array_empty[] = "";
    char const c_style_char_array[] = "dolor";

    char c_style_string_array_non_terminated[3];
    c_style_string_array_non_terminated[0] = 'A';
    c_style_string_array_non_terminated[1] = 'B';
    c_style_string_array_non_terminated[2] = 'C';

    LOG_INFO(logger, "{:>30}", "right aligned");

    char const* npcs = "Example\u0003String\u0004";
    LOG_INFO(logger, "non printable cs [{}]", npcs);

    std::string const utf8{"\xE4\xB8\xAD\xE6\x96\x87"};
    LOG_INFO(logger, "utf8 [{}]", utf8);

    // The bytes after the last whole word are checked in one word: the first and the last 4 bytes
    // of a message shorter than 8 bytes, and the last 8 bytes of a longer one. A message shorter
    // than 4 bytes is checked byte by byte
    LOG_INFO(logger, "{}", std::string_view{"ab\001cd"});
    LOG_INFO(logger, "{}", std::string_view{"abcdef\001"});
    LOG_INFO(logger, "{}", std::string_view{"12345678\001"});
    LOG_INFO(logger, "{}", std::string_view{"z\002"});

    // A message is not checked as a whole when its format string has only printable ASCII and
    // "{}" fields and its string and character arguments are printable. These are checked
    LOG_INFO(logger, "caf\xC3\xA9 [{}]", std::string_view{"ok"});
    LOG_INFO(logger, "ctl\001 [{}]", std::string_view{"ok"});
    LOG_INFO(logger, "char [{}] [{}]", 'a', '\033');
    LOG_INFO(logger, "spec [{}] [{:c}]", std::string_view{"ok"}, 27);
    LOG_INFO(logger, "custom [{}]", Bell{});
    LOG_INFO(logger, "static [{}]", StaticText{"bell\a"});

    static constexpr std::string_view view_format{"view [{}]"};
    LOG_INFO(logger, view_format, "ok");

    // U+009B starts a terminal escape sequence, as ESC [ does, and U+00B0 is printable. The two
    // bytes of U+009B can also come from two arguments
    LOG_INFO(logger, "c1 [{}]", std::string_view{"\xC2\x9Bm 20 \xC2\xB0"});
    LOG_INFO(logger, "c1 [{}{}]", std::string_view{"split \xC2"}, std::string_view{"\x9Bm"});
    LOG_INFO(logger, "c1 [{}{}]", '\xC2', '\x9B');

    LOG_INFO(logger, "csn [{}]", csn);
    LOG_INFO(logger, "st [{}]", st);
    LOG_INFO(logger, "cas [{}]", cas);
    LOG_INFO(logger, "s [{}]", s);
    LOG_INFO(logger, "scr [{}]", scr);
    LOG_INFO(logger, "sr [{}]", sr);
    LOG_INFO(logger, "empty_s [{}]", empty_s);
    LOG_INFO(logger, "empty_rs [{}]", std::string{});
    LOG_INFO(logger, "begin_s [{}]", begin_s);
    LOG_INFO(logger, "end_s [{}]", end_s);
    LOG_INFO(logger, "empty_sv [{}]", empty_sv);
    LOG_INFO(logger, "empty_rsv [{}]", std::string_view{});
    LOG_INFO(logger, "mixed [{}] [{}] [{}] [{}]", s.size(), s, begin_s, std::string_view{st}.substr(2, 5));
    LOG_INFO(logger, "c_style_string_empty [{}]", c_style_string_empty);
    LOG_INFO(logger, "c_style_string [{}]", c_style_string);
    LOG_INFO(logger, "c_style_char_array_empty [{}]", c_style_char_array_empty);
    LOG_INFO(logger, "c_style_char_array [{}]", c_style_char_array);
    LOG_INFO(logger, "c_style_string_array_non_terminated [{}]", c_style_string_array_non_terminated);

    LOG_INFO(
      logger,
      "Lorem ipsum dolor sit amet, consectetur [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] "
      "[{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}]",
      s, "elit", 1, 3.14, empty_s, begin_s, end_s, empty_sv, c_style_string_empty, c_style_string,
      c_style_char_array_empty, c_style_char_array, c_style_string_array_non_terminated, s, "elit",
      1, 3.14, empty_s, begin_s, end_s, empty_sv, c_style_string_empty, c_style_string,
      c_style_char_array_empty, c_style_char_array, c_style_string_array_non_terminated, csn);

    LOG_ERROR(logger,
              "Nulla tempus, libero at dignissim viverra, lectus libero finibus ante [{}] [{}] "
              "[{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] [{}] "
              "[{}] [{}] [{}] [{}]",
              2, true, begin_s, empty_sv, empty_s, c_style_string_array_non_terminated, c_style_string_empty,
              c_style_string, end_s, c_style_char_array_empty, c_style_char_array, 2, true, begin_s,
              empty_sv, empty_s, c_style_string_array_non_terminated, c_style_string_empty,
              c_style_string, end_s, c_style_char_array_empty, c_style_char_array);
  }

  // Log a string
  for (size_t i = 0; i < number_of_messages; ++i)
  {
    std::string v{"Lorem ipsum dolor sit amet, consectetur "};
    v += std::to_string(i);

    LOG_INFO(logger, "Logging int: {}, int: {}, string: {}, char: {}", i, i * 10, v, v.c_str());
  }

  // Log 12+ char arrays to catch any compiler warnings in InlinedVector
  LOG_INFO(logger, "{} {} {} {} {} {} {} {} {} {} {} {} {} {}", "abc", "def", "ghi", "abc", "def",
           "ghi", "abc", "def", "ghi", "abc", "def", "ghi", "abc", "def");

  // A 32-byte array is encoded whole and a 33-byte array by its string length
  char buffer_32[32] = "short";
  char buffer_33[33] = "text";
  LOG_INFO(logger, "char buffers [{}] [{}] [{}]", buffer_32, buffer_33, std::string_view{"after"});

  // A char array of unknown bound is logged as a C string
  LOG_INFO(logger, "unknown bound LOG_INFO [{}] [{}]", unknown_bound_file_name, unknown_bound_version);
  LOG_DYNAMIC(logger, LogLevel::Info, "unknown bound LOG_DYNAMIC [{}] [{}]",
              unknown_bound_file_name, unknown_bound_version);
  quill::info(logger, "unknown bound quill::info [{}] [{}]", unknown_bound_file_name, unknown_bound_version);

  logger->flush_log();
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Read file and check
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), number_of_messages + 42);

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       csn []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "                        right aligned"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       st [test\\x00eroterm]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       cas [custom allocator string]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       non printable cs [Example\\x03String\\x04]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       utf8 [\xE4\xB8\xAD\xE6\x96\x87]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       ab\\x01cd"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       abcdef\\x01"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       12345678\\x01"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       z\\x02"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       caf\xC3\xA9 [ok]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       ctl\\x01 [ok]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       char [a] [\\x1B]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       spec [ok] [\\x1B]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       custom [bell\\x07]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       static [bell\\x07]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       view [ok]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c1 [\\xC2\\x9Bm 20 \xC2\xB0]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c1 [split \\xC2\\x9Bm]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c1 [\\xC2\\x9B]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       s [adipiscing]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       s [adipiscing]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       scr [adipiscing]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       sr [adipiscing]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       empty_s []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       empty_rs []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       begin_s [begin_s]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       end_s [end_s]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       empty_sv []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       empty_rsv []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       mixed [10] [adipiscing] [begin_s] [st\\x00er]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c_style_string_empty []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c_style_string [Lorem ipsum]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c_style_char_array_empty []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c_style_char_array [dolor]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       c_style_string_array_non_terminated [ABC]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       char buffers [short] [text] [after]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       unknown bound LOG_INFO [parse.cpp] [1.2.3]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       unknown bound LOG_DYNAMIC [parse.cpp] [1.2.3]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       unknown bound quill::info [parse.cpp] [1.2.3]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       Lorem ipsum dolor sit amet, consectetur [adipiscing] [elit] [1] [3.14] [] [begin_s] [end_s] [] [] [Lorem ipsum] [] [dolor] [ABC] [adipiscing] [elit] [1] [3.14] [] [begin_s] [end_s] [] [] [Lorem ipsum] [] [dolor] [ABC] []"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_ERROR     " + logger_name + "       Nulla tempus, libero at dignissim viverra, lectus libero finibus ante [2] [true] [begin_s] [] [] [ABC] [] [Lorem ipsum] [end_s] [] [dolor] [2] [true] [begin_s] [] [] [ABC] [] [Lorem ipsum] [end_s] [] [dolor]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       Logging int: 0, int: 0, string: Lorem ipsum dolor sit amet, consectetur 0, char: Lorem ipsum dolor sit amet, consectetur 0"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       Logging int: 9999, int: 99990, string: Lorem ipsum dolor sit amet, consectetur 9999, char: Lorem ipsum dolor sit amet, consectetur 9999"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       abc def ghi abc def ghi abc def ghi abc def ghi abc def"}));

  testing::remove_file(filename);
}

char unknown_bound_file_name[] = "parse.cpp";
char const unknown_bound_version[] = "1.2.3";
