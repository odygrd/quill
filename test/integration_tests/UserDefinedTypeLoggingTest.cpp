#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/MemberwiseCodec.h"
#include "quill/sinks/FileSink.h"

#include "quill/bundled/fmt/format.h"
#include "quill/core/Codec.h"
#include "quill/core/DynamicFormatArgStore.h"
#include "quill/core/InlinedVector.h"
#include "quill/std/Array.h"
#include "quill/std/Pair.h"
#include "quill/std/Variant.h"
#include "quill/std/Vector.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using namespace quill;

enum class Gender : uint8_t
{
  Male,
  Female
};

/***/
struct CustomType
{
  std::string name;
  std::string surname;
  uint32_t age;
  std::array<std::string, 3> favorite_colors;
  std::pair<std::string, int> nickname_and_score{};
  std::pair<int, std::string> rank_and_title{};
  Gender gender{Gender::Male}; // This should not require a fmtquill::formatter
};

/***/
template <>
struct fmtquill::formatter<CustomType>
{
  template <typename FormatContext>
  constexpr auto parse(FormatContext& ctx)
  {
    return ctx.begin();
  }

  template <typename FormatContext>
  auto format(::CustomType const& custom_type, FormatContext& ctx) const
  {
    return fmtquill::format_to(
      ctx.out(), "Name: {}, Surname: {}, Age: {}, Favorite Colors: {}, Nickname: {}, Rank: {}",
      custom_type.name, custom_type.surname, custom_type.age, custom_type.favorite_colors,
      custom_type.nickname_and_score, custom_type.rank_and_title);
  }
};

/***/
template <>
struct quill::Codec<CustomType>
{
  static size_t compute_encoded_size(SizeCacheVector& conditional_arg_size_cache, ::CustomType const& custom_type) noexcept
  {
    // pass as arguments the class members you want to serialize
    return compute_total_encoded_size(conditional_arg_size_cache, custom_type.name, custom_type.surname,
                                      custom_type.age, custom_type.favorite_colors, custom_type.nickname_and_score,
                                      custom_type.rank_and_title, custom_type.gender);
  }

  static void encode(std::byte*& buffer, SizeCacheVector const& conditional_arg_size_cache,
                     uint32_t& conditional_arg_size_cache_index, ::CustomType const& custom_type) noexcept
  {
    // You must encode the same members and in the same order as in compute_total_encoded_size
    encode_members(buffer, conditional_arg_size_cache, conditional_arg_size_cache_index,
                   custom_type.name, custom_type.surname, custom_type.age, custom_type.favorite_colors,
                   custom_type.nickname_and_score, custom_type.rank_and_title, custom_type.gender);
  }

  static ::CustomType decode_arg(std::byte*& buffer)
  {
    // You must decode the same members and in the same order as in encode
    ::CustomType custom_type;
    decode_members(buffer, custom_type, custom_type.name, custom_type.surname, custom_type.age,
                   custom_type.favorite_colors, custom_type.nickname_and_score,
                   custom_type.rank_and_title, custom_type.gender);
    return custom_type;
  }

  static void decode_and_store_arg(std::byte*& buffer, DynamicFormatArgStore* args_store)
  {
    args_store->push_back(decode_arg(buffer));
  }
};

/***/
// Has no formatter of its own: the formatter of the type that holds it reads its member
struct Venue
{
  uint32_t id{0};
};

/***/
template <>
struct quill::Codec<Venue> : quill::MemberwiseCodec<Venue, &Venue::id>
{
};

/***/
// Its codec has no decode_arg(), which only a type nested in another codec needs
struct RequestId
{
  uint32_t value{0};
};

/***/
template <>
struct quill::Codec<RequestId>
{
  static size_t compute_encoded_size(SizeCacheVector&, RequestId) noexcept
  {
    return sizeof(uint32_t);
  }

  static void encode(std::byte*& buffer, SizeCacheVector const&, uint32_t&, RequestId request_id) noexcept
  {
    std::memcpy(buffer, &request_id.value, sizeof(request_id.value));
    buffer += sizeof(request_id.value);
  }

  static void decode_and_store_arg(std::byte*& buffer, DynamicFormatArgStore* args_store)
  {
    uint32_t value;
    std::memcpy(&value, buffer, sizeof(value));
    buffer += sizeof(value);
    args_store->push_back(value);
  }
};

/***/
// A std::variant member decodes to DecodedVariant, which must convert to the member type
struct TaggedType
{
  std::vector<std::string> tags;
  std::variant<int, double> value;
  std::variant<int, Venue> venue;
};

/***/
template <>
struct fmtquill::formatter<TaggedType>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::TaggedType const& tagged, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "Tags: {}, Value: {}, Venue: {}", tagged.tags,
                               std::get<double>(tagged.value), std::get<::Venue>(tagged.venue).id);
  }
};

/***/
template <>
struct quill::Codec<TaggedType>
{
  static size_t compute_encoded_size(SizeCacheVector& conditional_arg_size_cache, ::TaggedType const& tagged)
  {
    return compute_total_encoded_size(conditional_arg_size_cache, tagged.tags, tagged.value, tagged.venue);
  }

  static void encode(std::byte*& buffer, SizeCacheVector const& conditional_arg_size_cache,
                     uint32_t& conditional_arg_size_cache_index, ::TaggedType const& tagged)
  {
    encode_members(buffer, conditional_arg_size_cache, conditional_arg_size_cache_index,
                   tagged.tags, tagged.value, tagged.venue);
  }

  static ::TaggedType decode_arg(std::byte*& buffer)
  {
    ::TaggedType tagged;

    // std::vector<std::string> decodes as std::vector<std::string_view>, which decode_members()
    // cannot assign to the member, so decode it separately, in the encoded order
    for (std::string_view const tag : Codec<std::vector<std::string>>::decode_arg(buffer))
    {
      tagged.tags.emplace_back(tag);
    }

    decode_members(buffer, tagged, tagged.value, tagged.venue);
    return tagged;
  }

  static void decode_and_store_arg(std::byte*& buffer, DynamicFormatArgStore* args_store)
  {
    args_store->push_back(decode_arg(buffer));
  }
};

/***/
struct MemberwiseType
{
  std::string symbol;
  double price{0};
  std::vector<uint32_t> venue_ids;
};

/***/
template <>
struct fmtquill::formatter<MemberwiseType>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::MemberwiseType const& value, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "{} @ {} on {}", value.symbol, value.price, value.venue_ids);
  }
};

/***/
template <>
struct quill::Codec<MemberwiseType>
  : quill::MemberwiseCodec<MemberwiseType, &MemberwiseType::symbol, &MemberwiseType::price, &MemberwiseType::venue_ids>
{
};

/***/
TEST_CASE("custom_type_defined_type_logging")
{
  static constexpr char const* filename = "custom_type_defined_type_logging.log";
  static std::string const logger_name = "logger";

  // Start the logging backend thread
  Backend::start();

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

  Logger* logger = Frontend::create_or_get_logger(
    logger_name, std::move(file_sink),
    PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location:<28) LOG_%(log_level:<9) "
      "%(logger:<12) %(message)"});

  logger->set_log_level(quill::LogLevel::TraceL3);

  CustomType custom_type;
  custom_type.name = "Quill";
  custom_type.surname = "Library";
  custom_type.age = 4;
  custom_type.favorite_colors[0] = "red";
  custom_type.favorite_colors[1] = "green";
  custom_type.favorite_colors[2] = "blue";
  custom_type.nickname_and_score = {"Q", 42};
  custom_type.rank_and_title = {1, "Captain"};
  LOG_INFO(logger, "The answer is {}", custom_type);

  std::vector<CustomType> const custom_types = {
    {"Alice", "Doe", 25, {"red", "green"}, {"Al", 10}, {2, "Lieutenant"}},
    {"Bob", "Smith", 30, {"blue", "yellow"}, {"Bo", 20}, {3, "Sergeant"}},
    {"Charlie", "Johnson", 35, {"green", "orange"}, {"Chuck", 30}, {4, "Corporal"}},
    {"David", "Brown", 40, {"red", "blue", "yellow"}, {"Dave", 40}, {5, "Private"}}};
  LOG_INFO(logger, "The answers are {}", custom_types);

  TaggedType const tagged{{"fast", "safe"}, 1.5, Venue{7}};
  LOG_INFO(logger, "Tagged {}", tagged);

  MemberwiseType const memberwise{"AAPL", 1.5, {7, 9}};
  LOG_INFO(logger, "Memberwise {}", memberwise);

  LOG_INFO(logger, "Request {}", RequestId{42});

  logger->flush_log();
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Read file and check
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 5);

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       Request 42"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       Memberwise AAPL @ 1.5 on [7, 9]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       Tagged Tags: [\"fast\", \"safe\"], Value: 1.5, Venue: 7"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       The answer is Name: Quill, Surname: Library, Age: 4, Favorite Colors: [\"red\", \"green\", \"blue\"], Nickname: (\"Q\", 42), Rank: (1, \"Captain\")"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       The answers are [Name: Alice, Surname: Doe, Age: 25, Favorite Colors: [\"red\", \"green\", \"\"], Nickname: (\"Al\", 10), Rank: (2, \"Lieutenant\"), Name: Bob, Surname: Smith, Age: 30, Favorite Colors: [\"blue\", \"yellow\", \"\"], Nickname: (\"Bo\", 20), Rank: (3, \"Sergeant\"), Name: Charlie, Surname: Johnson, Age: 35, Favorite Colors: [\"green\", \"orange\", \"\"], Nickname: (\"Chuck\", 30), Rank: (4, \"Corporal\"), Name: David, Surname: Brown, Age: 40, Favorite Colors: [\"red\", \"blue\", \"yellow\"], Nickname: (\"Dave\", 40), Rank: (5, \"Private\")]"}));

  testing::remove_file(filename);
}