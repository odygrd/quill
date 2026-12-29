#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/core/Codec.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/SystemError.h"
#include "quill/std/UnorderedMap.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <vector>

using namespace quill;

struct RetryCount
{
  operator int() const noexcept { return value; }

  int value;
};

using RetryCountMap = std::unordered_map<int, RetryCount const>;

/** An application collection whose codec derives from the map codec before the value codec is declared */
struct RetryCountCollection : RetryCountMap
{
  using RetryCountMap::RetryCountMap;
};

template <>
struct quill::Codec<RetryCountCollection> : quill::Codec<RetryCountMap>
{
};

template <>
struct quill::Codec<RetryCount const> : quill::Codec<int>
{
};

/***/
TEST_CASE("std_unordered_map_logging")
{
  static constexpr char const* filename = "std_unordered_map_logging.log";
  static std::string const logger_name = "logger";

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
    std::unordered_map<int, double> idm = {{111, 3213.21}};
    LOG_INFO(logger, "idm {}", idm);

    std::unordered_map<int, std::string> loopv;
    for (int iter = 0; iter < 25; ++iter)
    {
      loopv.emplace(iter, std::to_string(iter));
    }
    LOG_INFO(logger, "loopv {}", loopv);

    std::unordered_map<std::string, std::string> loopsv;
    for (int iter = 0; iter < 25; ++iter)
    {
      loopsv.emplace(std::to_string(iter), std::to_string(iter * 2));
    }
    LOG_INFO(logger, "loopsv {}", loopsv);

    std::unordered_map<char const*, char const*> ccm = {{"4", "400"}};
    LOG_INFO(logger, "ccm {}", ccm);

    std::unordered_map<char const*, int> cim = {{"4", 4}};
    LOG_INFO(logger, "cim {}", cim);

    std::unordered_map<std::error_code, int> ecm = {
      {std::make_error_code(std::errc::invalid_argument), 1},
      {std::make_error_code(std::errc::no_such_file_or_directory), 2}};
    LOG_INFO(logger, "ecm {}", ecm);

    // Test rvalue references with unordered_map
    std::unordered_map<int, std::string> rvalue_unordered_map = {
      {1, "one"}, {2, "two"}, {3, "three"}};
    LOG_INFO(logger, "rvalue_unordered_map {}", std::move(rvalue_unordered_map));

    // Test with temporary unordered_map
    LOG_INFO(logger, "temp_unordered_map {}",
             std::unordered_map<int, std::string>{{10, "ten"}, {20, "twenty"}, {30, "thirty"}});

    std::unordered_map<int, int const> const_value_map{{1, 2}};
    LOG_INFO(logger, "const_value_map {}", const_value_map);

    std::unordered_map<int, std::string const> const_string_value_map{{1, "one"}};
    LOG_INFO(logger, "const_string_value_map {}", const_string_value_map);

    // A const key type takes the hash of the non-const type
    std::unordered_map<std::string const, int, std::hash<std::string>> const_string_key_map{{"one", 1}};
    LOG_INFO(logger, "const_string_key_map {}", const_string_key_map);

    RetryCountCollection const retry_count_collection{{503, RetryCount{2}}};
    LOG_INFO(logger, "retry_count_collection {}", retry_count_collection);
  }

  logger->flush_log();
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Read file and check
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       idm {111: 3213.21}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       loopv {"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       loopsv {"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       ccm {\"4\": \"400\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       cim {\"4\": 4}"}));

  // The values of the errors differ in WebAssembly
  std::string const invalid_argument = "\"generic:" + std::to_string(EINVAL) + "\"";
  std::string const no_such_file = "\"generic:" + std::to_string(ENOENT) + "\"";

  REQUIRE((quill::testing::file_contains(file_contents,
                                         "LOG_INFO      " + logger_name + "       ecm {" +
                                           invalid_argument + ": 1, " + no_such_file + ": 2}") ||
           quill::testing::file_contains(file_contents,
                                         "LOG_INFO      " + logger_name + "       ecm {" +
                                           no_such_file + ": 2, " + invalid_argument + ": 1}")));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       rvalue_unordered_map {"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       temp_unordered_map {"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       const_value_map {1: 2}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       const_string_value_map {1: \"one\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       const_string_key_map {\"one\": 1}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       retry_count_collection {503: 2}"}));

  testing::remove_file(filename);
}