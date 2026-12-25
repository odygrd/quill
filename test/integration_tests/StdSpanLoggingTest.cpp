#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/Array.h"
#include "quill/std/Span.h"

#include "quill/bundled/fmt/format.h"

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#if defined(__cpp_lib_span)
  #include <span>

namespace
{
struct Request
{
  std::string name;
};
} // namespace

template <>
struct fmtquill::formatter<Request>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(Request const& request, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "request {}", request.name);
  }
};

template <>
struct quill::Codec<Request> : quill::DeferredFormatCodec<Request>
{
};
#endif

using namespace quill;

/***/
TEST_CASE("std_span_logging")
{
#if defined(__cpp_lib_span)
  static constexpr char const* filename = "std_span_logging.log";
  static std::string const logger_name = "std_span_logger";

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

  std::vector<int> numbers{1, 2, 3, 4};
  std::vector<int> const const_numbers{5, 6};
  std::array<double, 3> ratios{1.5, 2.25, 3.125};
  std::array<std::byte, 2> const bytes{std::byte{0x0f}, std::byte{0xa0}};
  std::array<bool, 2> const flags{true, false};
  std::vector<std::string> words{"one", "a string that does not fit the small string optimisation"};
  std::vector<Request> requests{Request{"a name that does not fit the small string optimisation"}};

  LOG_INFO(logger, "numbers {}", std::span{numbers});
  LOG_INFO(logger, "part {}", std::span<int const>{numbers}.subspan(1, 2));
  LOG_INFO(logger, "const {}", std::span{const_numbers});
  LOG_INFO(logger, "fixed {::.2f}", std::span<double, 3>{ratios});
  LOG_INFO(logger, "bytes {::02x}", std::span<std::byte const>{bytes});
  LOG_INFO(logger, "flags {}", std::span{flags});
  LOG_INFO(logger, "empty {}", std::span<int>{});
  LOG_INFO(logger, "words {}", std::span<std::string const>{words});
  LOG_INFO(logger, "requests {}", std::span{requests});

  // The elements of the spans live in the queue, not in a container that the backend destroys
  std::array<std::span<int const>, 2> const both{std::span<int const>{numbers},
                                                 std::span<int const>{const_numbers}};
  LOG_INFO(logger, "both {}", both);

  // Logging a temporary span does not move the elements it refers to
  REQUIRE_EQ(requests[0].name, "a name that does not fit the small string optimisation");

  // The backend starts after these changes and still writes the elements that were logged
  numbers.assign(4, 0);
  words.clear();
  requests.clear();

  Backend::start();
  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " numbers [1, 2, 3, 4]"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " part [2, 3]"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " const [5, 6]"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " fixed [1.50, 2.25, 3.12]"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " bytes [0f, a0]"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " flags [true, false]"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " empty []"));
  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " words [\"one\", \"a string that does not fit the small string optimisation\"]"));
  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " requests [request a name that does not fit the small string optimisation]"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " both [[1, 2, 3, 4], [5, 6]]"));

  testing::remove_file(filename);
#endif
}
