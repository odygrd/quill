#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/MemberwiseCodec.h"
#include "quill/sinks/FileSink.h"

#include "quill/bundled/fmt/format.h"
#include "quill/std/Array.h"
#include "quill/std/Map.h"
#include "quill/std/Set.h"
#include "quill/std/UnorderedMap.h"
#include "quill/std/UnorderedSet.h"
#include "quill/std/Variant.h"
#include "quill/std/Vector.h"

#include <array>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

using namespace quill;

namespace
{
/** Can only be moved. MemberwiseCodec decodes it back into its own type */
struct VariantMoveOnly
{
  VariantMoveOnly() = default;
  explicit VariantMoveOnly(int in_value) : value(in_value) {}

  VariantMoveOnly(VariantMoveOnly const&) = delete;
  VariantMoveOnly(VariantMoveOnly&&) noexcept = default;

  VariantMoveOnly& operator=(VariantMoveOnly const&) = delete;
  VariantMoveOnly& operator=(VariantMoveOnly&&) noexcept = default;

  // Not trivially copyable, so a failed emplace() leaves a variant of it valueless with libstdc++
  ~VariantMoveOnly() {}

  int value{0};
};
} // namespace

template <>
struct fmtquill::formatter<VariantMoveOnly>
{
  template <typename FormatContext>
  constexpr auto parse(FormatContext& ctx)
  {
    return ctx.begin();
  }

  template <typename FormatContext>
  auto format(::VariantMoveOnly const& value, FormatContext& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "VariantMoveOnly({})", value.value);
  }
};

template <>
struct quill::Codec<VariantMoveOnly> : quill::MemberwiseCodec<VariantMoveOnly, &VariantMoveOnly::value>
{
};

namespace
{
/** Has no default constructor */
struct VariantStatus
{
  explicit VariantStatus(int in_value) : value(in_value) {}

  int value;
};
} // namespace

template <>
struct fmtquill::formatter<VariantStatus>
{
  template <typename FormatContext>
  constexpr auto parse(FormatContext& ctx)
  {
    return ctx.begin();
  }

  template <typename FormatContext>
  auto format(::VariantStatus const& status, FormatContext& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "VariantStatus({})", status.value);
  }
};

template <>
struct quill::Codec<VariantStatus>
{
  static size_t compute_encoded_size(quill::SizeCacheVector& conditional_arg_size_cache,
                                     VariantStatus const& status) noexcept
  {
    return quill::Codec<int>::compute_encoded_size(conditional_arg_size_cache, status.value);
  }

  static void encode(std::byte*& buffer, quill::SizeCacheVector const& conditional_arg_size_cache,
                     uint32_t& conditional_arg_size_cache_index, VariantStatus const& status) noexcept
  {
    quill::Codec<int>::encode(buffer, conditional_arg_size_cache, conditional_arg_size_cache_index,
                              status.value);
  }

  static VariantStatus decode_arg(std::byte*& buffer)
  {
    return VariantStatus{quill::Codec<int>::decode_arg(buffer)};
  }
};

/**
 * MemberwiseCodec decodes the variant member back into its own type. The variant cannot be
 * default constructed
 */
struct VariantMember
{
  int id{0};
  std::variant<VariantStatus, VariantMoveOnly> value{std::in_place_index<0>, 17};
  int trailer{0};
};

template <>
struct fmtquill::formatter<VariantMember>
{
  template <typename FormatContext>
  constexpr auto parse(FormatContext& ctx)
  {
    return ctx.begin();
  }

  template <typename FormatContext>
  auto format(::VariantMember const& member, FormatContext& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "VariantMember({}, {}, {})", member.id, member.value,
                               member.trailer);
  }
};

template <>
struct quill::Codec<VariantMember>
  : quill::MemberwiseCodec<VariantMember, &VariantMember::id, &VariantMember::value, &VariantMember::trailer>
{
};

#if !defined(QUILL_NO_EXCEPTIONS)
namespace
{
struct VariantThrowOnConstruction
{
  explicit VariantThrowOnConstruction(int in_value) : value(in_value) {}

  VariantThrowOnConstruction(VariantThrowOnConstruction const&) = default;

  VariantThrowOnConstruction(VariantThrowOnConstruction&&)
  {
    throw std::runtime_error{"variant move failure"};
  }

  VariantThrowOnConstruction& operator=(VariantThrowOnConstruction const&) = default;
  VariantThrowOnConstruction& operator=(VariantThrowOnConstruction&&) = default;

  int value;
};

/** Throws when converted, so that constructing a VariantMoveOnly from it fails */
struct VariantThrowingInt
{
  operator int() const { throw std::runtime_error{"variant int conversion failure"}; }
};
} // namespace

template <>
struct fmtquill::formatter<VariantThrowOnConstruction>
{
  template <typename FormatContext>
  constexpr auto parse(FormatContext& ctx)
  {
    return ctx.begin();
  }

  template <typename FormatContext>
  auto format(::VariantThrowOnConstruction const& value, FormatContext& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "VariantThrowOnConstruction({})", value.value);
  }
};

template <>
struct quill::Codec<VariantThrowOnConstruction> : quill::DeferredFormatCodec<VariantThrowOnConstruction>
{
};
#endif

namespace
{
/** An alternative whose codec is declared after a codec that uses the codec of its variant */
struct VariantReading
{
  operator int() const noexcept { return value; }

  int value;
};

using VariantReadingVariant = std::variant<int, VariantReading>;

struct VariantReadingHolder : VariantReadingVariant
{
  using VariantReadingVariant::VariantReadingVariant;
};
} // namespace

template <>
struct quill::Codec<VariantReadingHolder> : quill::Codec<VariantReadingVariant>
{
  // std::visit of a type derived from std::variant needs P2162, which older standard libraries lack
  static void encode(std::byte*& buffer, quill::SizeCacheVector const& conditional_arg_size_cache,
                     uint32_t& conditional_arg_size_cache_index, VariantReadingHolder const& holder)
  {
    quill::Codec<VariantReadingVariant>::encode(buffer, conditional_arg_size_cache, conditional_arg_size_cache_index,
                                                static_cast<VariantReadingVariant const&>(holder));
  }
};

template <>
struct quill::Codec<VariantReading> : quill::Codec<int>
{
};

/***/
TEST_CASE("std_variant_logging")
{
  static constexpr char const* filename = "std_variant_logging.log";
  static std::string const logger_name = "std_variant_logger";

  Backend::start();

  Frontend::preallocate();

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

  std::variant<int, std::string> int_variant{42};
  std::variant<int, std::string> string_variant{std::string{"variant_string"}};
  std::variant<int, std::string> zero_int_variant{0};
  std::variant<int, std::string> empty_string_variant{std::string{}};
  std::variant<std::monostate, int> monostate_variant{std::monostate{}};
  std::variant<std::monostate, int> monostate_with_int{123};
  std::vector<std::variant<int, std::string>> nested_variants;
  nested_variants.emplace_back(7);
  nested_variants.emplace_back(std::string{"nested"});

  LOG_INFO(logger, "int_variant {}", int_variant);
  LOG_INFO(logger, "string_variant {}", string_variant);
  LOG_INFO(logger, "zero_int_variant {}", zero_int_variant);
  LOG_INFO(logger, "empty_string_variant {}", empty_string_variant);
  LOG_INFO(logger, "monostate_variant {}", monostate_variant);
  LOG_INFO(logger, "monostate_with_int {}", monostate_with_int);
  LOG_INFO(logger, "temp_variant {}", std::variant<int, std::string>{std::string{"temporary_variant"}});
  LOG_INFO(logger, "nested_variants {}", nested_variants);

  std::variant<int const, std::string const> const_int_variant{std::in_place_index<0>, 77};
  std::variant<int const, std::string const> const_string_variant{std::in_place_index<1>,
                                                                  "const_string"};
  LOG_INFO(logger, "const_int_variant {}", const_int_variant);
  LOG_INFO(logger, "const_string_variant {}", const_string_variant);

  // Variant keys of ordered and unordered containers, kept in the order of the variant
  std::map<std::variant<int, std::string>, int> const variant_key_map{
    {std::string{"b"}, 1}, {std::string{"a"}, 2}, {3, 3}};
  std::set<std::variant<int, std::string>> const variant_key_set{std::string{"set"}, 5};
  std::set<std::variant<int, std::string>, std::greater<std::variant<int, std::string>>> const variant_key_descending_set{
    5, std::string{"set"}};
  std::unordered_map<std::variant<int, std::string>, int> const variant_key_unordered_map{
    {std::string{"key"}, 6}};
  std::unordered_set<std::variant<int, std::string>> const variant_key_unordered_set{8};
  LOG_INFO(logger, "variant_key_map {}", variant_key_map);
  LOG_INFO(logger, "variant_key_set {}", variant_key_set);
  LOG_INFO(logger, "variant_key_descending_set {}", variant_key_descending_set);
  LOG_INFO(logger, "variant_key_unordered_map {}", variant_key_unordered_map);
  LOG_INFO(logger, "variant_key_unordered_set {}", variant_key_unordered_set);

  // The variant cannot be copied, so it is logged without the copy that keeps a valueless variant
  std::variant<int, VariantMoveOnly> const move_only_variant{std::in_place_index<1>, 4};
  LOG_INFO(logger, "move_only_variant {}", move_only_variant);

  VariantReadingHolder const reading_holder{VariantReading{5}};
  LOG_INFO(logger, "reading_holder {}", reading_holder);

#if !defined(QUILL_NO_EXCEPTIONS)
  std::variant<int, VariantThrowOnConstruction> valueless_variant{123};
  std::variant<std::string, VariantThrowOnConstruction> valueless_string_variant{
    std::string{"before_exception"}};
  std::vector<std::variant<std::string, VariantThrowOnConstruction>> nested_valueless_variants;

  try
  {
    valueless_variant = VariantThrowOnConstruction{11};
  }
  catch (std::runtime_error const&)
  {
  }

  REQUIRE(valueless_variant.valueless_by_exception());
  LOG_INFO(logger, "valueless_variant {}", valueless_variant);

  try
  {
    valueless_string_variant = VariantThrowOnConstruction{22};
  }
  catch (std::runtime_error const&)
  {
  }

  REQUIRE(valueless_string_variant.valueless_by_exception());
  LOG_INFO(logger, "valueless_string_variant {}", valueless_string_variant);

  nested_valueless_variants.push_back(valueless_string_variant);
  LOG_INFO(logger, "nested_valueless_variants {}", nested_valueless_variants);

  // The variant cannot be copied, so its valueless state is not encoded
  std::array<std::variant<int, VariantMoveOnly>, 1> valueless_move_only_array;

  try
  {
    valueless_move_only_array[0].emplace<VariantMoveOnly>(VariantThrowingInt{});
  }
  catch (std::runtime_error const&)
  {
  }

  REQUIRE(valueless_move_only_array[0].valueless_by_exception());
  LOG_INFO(logger, "valueless_move_only_array {}", valueless_move_only_array);

  // The member keeps the value the backend initialized it with, and the member after it is decoded
  VariantMember valueless_member;
  valueless_member.id = 7;
  valueless_member.trailer = 9;

  try
  {
    valueless_member.value.emplace<VariantMoveOnly>(VariantThrowingInt{});
  }
  catch (std::runtime_error const&)
  {
  }

  REQUIRE(valueless_member.value.valueless_by_exception());
  LOG_INFO(logger, "valueless_member {}", valueless_member);
  LOG_INFO(logger, "after_valueless_member");
#endif

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " int_variant " + fmtquill::format("{}", int_variant)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " string_variant " + fmtquill::format("{}", string_variant)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " zero_int_variant " + fmtquill::format("{}", zero_int_variant)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " empty_string_variant " + fmtquill::format("{}", empty_string_variant)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " monostate_variant " + fmtquill::format("{}", monostate_variant)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " monostate_with_int " + fmtquill::format("{}", monostate_with_int)));

  REQUIRE(quill::testing::file_contains(
    file_contents,
    logger_name + " temp_variant " +
      fmtquill::format("{}", std::variant<int, std::string>{std::string{"temporary_variant"}})));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " nested_variants " + fmtquill::format("{}", nested_variants)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " variant_key_map " + fmtquill::format("{}", variant_key_map)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " variant_key_set " + fmtquill::format("{}", variant_key_set)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " variant_key_descending_set " + fmtquill::format("{}", variant_key_descending_set)));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " variant_key_unordered_map {variant(\"key\"): 6}"));

  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " variant_key_unordered_set {variant(8)}"));

  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " const_int_variant variant(77)"));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " const_string_variant variant(\"const_string\")"));

  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " move_only_variant variant(VariantMoveOnly(4))"));

  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " reading_holder variant(5)"));

#if !defined(QUILL_NO_EXCEPTIONS)
  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " valueless_variant variant(valueless by exception)"));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " valueless_string_variant variant(valueless by exception)"));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " nested_valueless_variants [variant(valueless by exception)]"));

  // The array is rebuilt with its declared element type, so the variant decoded without a value is
  // written as a default variant, and the record does not stay in the queue
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " valueless_move_only_array [variant(0)]"));

  REQUIRE(quill::testing::file_contains(
    file_contents, logger_name + " valueless_member VariantMember(7, variant(VariantStatus(17)), 9)"));

  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " after_valueless_member"));
#endif

  testing::remove_file(filename);
}
