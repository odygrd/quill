#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/bundled/fmt/format.h"
#include "quill/core/Codec.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/Map.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

using namespace quill;

struct CStringComparator
{
  bool operator()(char const* a, char const* b) const { return std::strcmp(a, b) < 0; }
};

/**
 * A comparator that exists for std::string only. The codec leaves the comparator of an
 * application as it is, also when the keys are decoded as another type.
 */
template <typename T>
struct CaseInsensitiveLess;

template <>
struct CaseInsensitiveLess<std::string>
{
  bool operator()(std::string_view lhs, std::string_view rhs) const
  {
    return std::lexicographical_compare(lhs.begin(), lhs.end(), rhs.begin(), rhs.end(),
                                        [](unsigned char a, unsigned char b)
                                        { return std::tolower(a) < std::tolower(b); });
  }
};

/** Can be copied but not moved. Its codec decodes it as itself */
struct MapCopyOnlyKey
{
  explicit MapCopyOnlyKey(int in_value) : value(in_value) {}

  MapCopyOnlyKey(MapCopyOnlyKey const&) = default;
  MapCopyOnlyKey(MapCopyOnlyKey&&) = delete;

  friend bool operator<(MapCopyOnlyKey const& lhs, MapCopyOnlyKey const& rhs)
  {
    return lhs.value < rhs.value;
  }

  int value;
};

/** Can be moved but not copied, as a value or a key. Its codec decodes it as itself */
struct MapMoveOnlyValue
{
  explicit MapMoveOnlyValue(int in_value) : value(in_value) {}

  MapMoveOnlyValue(MapMoveOnlyValue const&) = delete;
  MapMoveOnlyValue(MapMoveOnlyValue&&) = default;

  friend bool operator<(MapMoveOnlyValue const& lhs, MapMoveOnlyValue const& rhs)
  {
    return lhs.value < rhs.value;
  }

  int value;
};

template <>
struct fmtquill::formatter<MapCopyOnlyKey> : fmtquill::formatter<int>
{
  auto format(MapCopyOnlyKey const& key, fmtquill::format_context& ctx) const
  {
    return fmtquill::formatter<int>::format(key.value, ctx);
  }
};

template <>
struct fmtquill::formatter<MapMoveOnlyValue> : fmtquill::formatter<int>
{
  auto format(MapMoveOnlyValue const& value, fmtquill::format_context& ctx) const
  {
    return fmtquill::formatter<int>::format(value.value, ctx);
  }
};

template <>
struct quill::Codec<MapCopyOnlyKey>
{
  static size_t compute_encoded_size(quill::SizeCacheVector& conditional_arg_size_cache,
                                     MapCopyOnlyKey const& key) noexcept
  {
    return quill::Codec<int>::compute_encoded_size(conditional_arg_size_cache, key.value);
  }

  static void encode(std::byte*& buffer, quill::SizeCacheVector const& conditional_arg_size_cache,
                     uint32_t& conditional_arg_size_cache_index, MapCopyOnlyKey const& key) noexcept
  {
    quill::Codec<int>::encode(buffer, conditional_arg_size_cache, conditional_arg_size_cache_index,
                              key.value);
  }

  static MapCopyOnlyKey decode_arg(std::byte*& buffer)
  {
    return MapCopyOnlyKey{quill::Codec<int>::decode_arg(buffer)};
  }
};

template <>
struct quill::Codec<MapMoveOnlyValue>
{
  static size_t compute_encoded_size(quill::SizeCacheVector& conditional_arg_size_cache,
                                     MapMoveOnlyValue const& value) noexcept
  {
    return quill::Codec<int>::compute_encoded_size(conditional_arg_size_cache, value.value);
  }

  static void encode(std::byte*& buffer, quill::SizeCacheVector const& conditional_arg_size_cache,
                     uint32_t& conditional_arg_size_cache_index, MapMoveOnlyValue const& value) noexcept
  {
    quill::Codec<int>::encode(buffer, conditional_arg_size_cache, conditional_arg_size_cache_index,
                              value.value);
  }

  static MapMoveOnlyValue decode_arg(std::byte*& buffer)
  {
    return MapMoveOnlyValue{quill::Codec<int>::decode_arg(buffer)};
  }
};

/** Orders the header names of RequestHeaders, which keeps its comparator when decoded */
struct HeaderNameLess
{
  bool operator()(std::string_view lhs, std::string_view rhs) const { return lhs < rhs; }
};

using RequestHeaders = std::map<std::string_view, std::string_view, HeaderNameLess>;

struct ImmutableHeaderValue
{
  operator std::string_view() const noexcept { return text; }

  std::string_view text;
};

using ImmutableHeaderMap = std::map<std::string_view, ImmutableHeaderValue const, HeaderNameLess>;

/** An application collection whose codec derives from the map codec before the value codec is declared */
struct ImmutableHeaderCollection : ImmutableHeaderMap
{
  using ImmutableHeaderMap::ImmutableHeaderMap;
};

template <>
struct quill::Codec<ImmutableHeaderCollection> : quill::Codec<ImmutableHeaderMap>
{
};

template <>
struct quill::Codec<ImmutableHeaderValue const> : quill::Codec<std::string_view>
{
};

/** An application formatter of a map type, which hides the header values */
template <>
struct fmtquill::formatter<RequestHeaders> : fmtquill::formatter<std::string_view>
{
  auto format(RequestHeaders const&, fmtquill::format_context& ctx) const
  {
    return fmtquill::formatter<std::string_view>::format("[redacted headers]", ctx);
  }
};

/***/
TEST_CASE("std_map_logging")
{
  static constexpr char const* filename = "std_map_logging.log";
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
    std::map<int, double> idm = {{111, 3213.21}, {222, 321.19}, {333, 5555.99}};
    LOG_INFO(logger, "idm {}", idm);

    std::map<MapCopyOnlyKey, MapMoveOnlyValue> copy_key_move_value_map;
    copy_key_move_value_map.emplace(std::piecewise_construct, std::forward_as_tuple(2),
                                    std::forward_as_tuple(20));
    copy_key_move_value_map.emplace(std::piecewise_construct, std::forward_as_tuple(1),
                                    std::forward_as_tuple(10));
    LOG_INFO(logger, "copy_key_move_value_map {}", copy_key_move_value_map);

    std::map<MapMoveOnlyValue, MapCopyOnlyKey> move_key_copy_value_map;
    move_key_copy_value_map.emplace(std::piecewise_construct, std::forward_as_tuple(4),
                                    std::forward_as_tuple(40));
    move_key_copy_value_map.emplace(std::piecewise_construct, std::forward_as_tuple(3),
                                    std::forward_as_tuple(30));
    LOG_INFO(logger, "move_key_copy_value_map {}", move_key_copy_value_map);

    std::map<int, int, std::greater<int>> greater_map = {{1, 1}, {2, 2}, {3, 3}};
    LOG_INFO(logger, "greater_map {}", greater_map);

    std::map<std::string, int, std::greater<std::string>> greater_string_map = {
      {"alpha", 1}, {"beta", 2}, {"gamma", 3}};
    LOG_INFO(logger, "greater_string_map {}", greater_string_map);

    std::map<std::string, int, std::less<>> transparent_string_map = {{"beta", 2}, {"alpha", 1}};
    LOG_INFO(logger, "transparent_string_map {}", transparent_string_map);

    std::map<std::string, int, CaseInsensitiveLess<std::string>> case_insensitive_map = {
      {"beta", 2}, {"Alpha", 1}, {"Gamma", 3}};
    LOG_INFO(logger, "case_insensitive_map {}", case_insensitive_map);

    std::map<int, std::string> loopv;
    for (int iter = 0; iter < 25; ++iter)
    {
      loopv.emplace(iter, std::to_string(iter));
    }
    LOG_INFO(logger, "loopv {}", loopv);

    std::map<std::string, std::string> loopsv;
    for (int iter = 0; iter < 25; ++iter)
    {
      loopsv.emplace(std::to_string(iter), std::to_string(iter * 2));
    }
    LOG_INFO(logger, "loopsv {}", loopsv);

    std::map<char const*, char const*, CStringComparator> ccm = {
      {"4", "400"}, {"3", "300"}, {"1", "100"}, {"2", "200"}};
    LOG_INFO(logger, "ccm {}", ccm);

    std::map<char const*, int, CStringComparator> cim = {{"4", 4}, {"3", 3}, {"1", 1}, {"2", 2}};
    LOG_INFO(logger, "cim {}", cim);

    // Test rvalue references with map
    std::map<int, std::string> rvalue_map = {{1, "one"}, {2, "two"}, {3, "three"}};
    LOG_INFO(logger, "rvalue_map {}", std::move(rvalue_map));

    // Test with temporary map
    LOG_INFO(logger, "temp_map {}",
             std::map<int, std::string>{{10, "ten"}, {20, "twenty"}, {30, "thirty"}});

    std::map<int, int const> const_value_map = {{1, 2}, {3, 4}};
    LOG_INFO(logger, "const_value_map {}", const_value_map);

    std::map<int, std::string const> const_string_value_map = {{1, "one"}, {2, "two"}};
    LOG_INFO(logger, "const_string_value_map {}", const_string_value_map);

    std::map<std::string const, int> const_string_key_map = {{"one", 1}, {"two", 2}};
    LOG_INFO(logger, "const_string_key_map {}", const_string_key_map);
    LOG_INFO(logger, "temp_const_string_key_map {}", std::map<std::string const, int>{{"three", 3}});

    RequestHeaders const request_headers{{"Authorization", "secret-token"}};
    LOG_INFO(logger, "request_headers {}", request_headers);

    ImmutableHeaderMap const immutable_headers{{"Authorization", ImmutableHeaderValue{"const-secret-token"}}};
    LOG_INFO(logger, "immutable_headers {}", immutable_headers);

    ImmutableHeaderCollection const immutable_header_collection{
      {"Authorization", ImmutableHeaderValue{"collection-secret-token"}}};
    LOG_INFO(logger, "immutable_header_collection {}", immutable_header_collection);
  }

  logger->flush_log();
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Read file and check
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       idm {111: 3213.21, 222: 321.19, 333: 5555.99}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       copy_key_move_value_map {1: 10, 2: 20}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       move_key_copy_value_map {3: 30, 4: 40}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       greater_map {3: 3, 2: 2, 1: 1}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       greater_string_map {\"gamma\": 3, \"beta\": 2, \"alpha\": 1}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       transparent_string_map {\"alpha\": 1, \"beta\": 2}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents,
    std::string{"LOG_INFO      " + logger_name +
                "       case_insensitive_map {\"Alpha\": 1, \"beta\": 2, \"Gamma\": 3}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       loopv {0: \"0\", 1: \"1\", 2: \"2\", 3: \"3\", 4: \"4\", 5: \"5\", 6: \"6\", 7: \"7\", 8: \"8\", 9: \"9\", 10: \"10\", 11: \"11\", 12: \"12\", 13: \"13\", 14: \"14\", 15: \"15\", 16: \"16\", 17: \"17\", 18: \"18\", 19: \"19\", 20: \"20\", 21: \"21\", 22: \"22\", 23: \"23\", 24: \"24\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       loopsv {\"0\": \"0\", \"1\": \"2\", \"10\": \"20\", \"11\": \"22\", \"12\": \"24\", \"13\": \"26\", \"14\": \"28\", \"15\": \"30\", \"16\": \"32\", \"17\": \"34\", \"18\": \"36\", \"19\": \"38\", \"2\": \"4\", \"20\": \"40\", \"21\": \"42\", \"22\": \"44\", \"23\": \"46\", \"24\": \"48\", \"3\": \"6\", \"4\": \"8\", \"5\": \"10\", \"6\": \"12\", \"7\": \"14\", \"8\": \"16\", \"9\": \"18\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents,
    std::string{"LOG_INFO      " + logger_name +
                "       ccm {\"1\": \"100\", \"2\": \"200\", \"3\": \"300\", \"4\": \"400\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       cim {\"1\": 1, \"2\": 2, \"3\": 3, \"4\": 4}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       rvalue_map {1: \"one\", 2: \"two\", 3: \"three\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       temp_map {10: \"ten\", 20: \"twenty\", 30: \"thirty\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       const_value_map {1: 2, 3: 4}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       const_string_value_map {1: \"one\", 2: \"two\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       const_string_key_map {\"one\": 1, \"two\": 2}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       temp_const_string_key_map {\"three\": 3}"}));

  // The backend formats the map with the application's formatter, which writes no header value
  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       request_headers [redacted headers]"}));
  REQUIRE(quill::testing::file_contains(file_contents, "immutable_headers [redacted headers]"));
  REQUIRE(
    quill::testing::file_contains(file_contents, "immutable_header_collection [redacted headers]"));

  for (std::string const& line : file_contents)
  {
    REQUIRE_EQ(line.find("secret-token"), std::string::npos);
  }

  testing::remove_file(filename);
}
