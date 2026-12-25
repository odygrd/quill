#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/Expected.h"
#include "quill/std/SystemError.h"
#include "quill/std/Vector.h"

#include "quill/bundled/fmt/format.h"

#include <cstdio>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(__cpp_lib_expected)
  #include <expected>
#endif

using namespace quill;

struct ExpectedCopyOnlyType
{
  explicit ExpectedCopyOnlyType(int in_value) : value(in_value) {}
  ExpectedCopyOnlyType(ExpectedCopyOnlyType const&) = default;
  ExpectedCopyOnlyType(ExpectedCopyOnlyType&&) = delete;
  ExpectedCopyOnlyType& operator=(ExpectedCopyOnlyType const&) = default;
  ExpectedCopyOnlyType& operator=(ExpectedCopyOnlyType&&) = delete;

  int value;
};

inline int format_as(ExpectedCopyOnlyType const& copy_only) { return copy_only.value; }

template <>
struct quill::Codec<ExpectedCopyOnlyType> : quill::DeferredFormatCodec<ExpectedCopyOnlyType>
{
};

/***/
TEST_CASE("std_expected_logging")
{
#if defined(__cpp_lib_expected)
  static constexpr char const* filename = "std_expected_logging.log";
  static std::string const logger_name = "std_expected_logger";

  Backend::start();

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

  std::expected<int, std::string> const value{5};
  std::expected<int, std::string> const error{std::unexpect, "timeout"};
  std::expected<int const, std::string> const const_value{6};
  std::expected<void, std::error_code> const done{};
  std::expected<void, std::error_code> const failed{std::unexpect, std::make_error_code(std::errc::timed_out)};
  std::expected<std::vector<std::string>, int> const words{std::vector<std::string>{"one", "two"}};
  std::vector<std::expected<std::string, int>> const results{"ok", std::unexpected{404}};
  std::expected<ExpectedCopyOnlyType, int> const copy_only_value{std::in_place, 7};
  std::expected<int, ExpectedCopyOnlyType> const copy_only_error{std::unexpect, 8};

  LOG_INFO(logger, "value {} error {} const {}", value, error, const_value);
  LOG_INFO(logger, "done {} failed {}", done, failed);
  LOG_INFO(logger, "words {}", words);
  LOG_INFO(logger, "results {}", results);
  LOG_INFO(logger, "temporary {} {}", std::expected<std::string, int>{"text"},
           std::expected<int, std::string>{std::unexpect, "text"});
  LOG_INFO(logger, "copy only {} {}", copy_only_value, copy_only_error);

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " value expected(5) error unexpected(\"timeout\") const expected(6)"));
  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + fmtquill::format(" done expected() failed {}", failed)));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " words expected([one, two])"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " results [expected(\"ok\"), unexpected(404)]"));
  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " temporary expected(\"text\") unexpected(\"text\")"));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " copy only expected(7) unexpected(8)"));

  testing::remove_file(filename);
#endif
}
