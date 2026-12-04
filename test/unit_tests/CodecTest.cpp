#include "doctest/doctest.h"

#include "quill/core/Codec.h"
#include "quill/std/Variant.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <variant>

namespace
{
struct ByValueAssignedMember
{
  explicit ByValueAssignedMember(int in_value) : value{in_value} {}

  ByValueAssignedMember(ByValueAssignedMember const&) = default;
  ByValueAssignedMember(ByValueAssignedMember&&) = delete;

  ByValueAssignedMember& operator=(ByValueAssignedMember other)
  {
    value = other.value;
    return *this;
  }

  // An application method with the same name as the variant's assignment helper.
  void assign_to_member(int index) { value = index; }

  int value;
};

struct VariantReceiver
{
  VariantReceiver& operator=(std::variant<int, double> decoded)
  {
    value = decoded;
    return *this;
  }

  std::variant<int, double> value;
};
} // namespace

template <>
struct quill::Codec<VariantReceiver> : quill::Codec<std::variant<int, double>>
{
};

template <>
struct quill::Codec<ByValueAssignedMember>
{
  static ByValueAssignedMember decode_arg(std::byte*& buffer)
  {
    return ByValueAssignedMember{quill::Codec<int>::decode_arg(buffer)};
  }
};

TEST_SUITE_BEGIN("Codec");

using namespace quill::detail;

TEST_CASE("copy_string_bytes_copies_every_length_without_writing_past_it")
{
  std::array<char, 160> source{};

  for (size_t i = 0; i < source.size(); ++i)
  {
    source[i] = static_cast<char>('A' + (i % 26u));
  }

  // Every branch: 0, 1-3, 4-7, 8-16, 17-32, 33-64 and the memcpy fallback above 64 bytes
  for (size_t len = 0; len <= 130u; ++len)
  {
    std::array<std::byte, 192> destination{};
    std::memset(destination.data(), 0x5A, destination.size());

    // Copy to an odd offset so the fixed-size copies are not aligned
    std::byte* const dst = destination.data() + 3u;
    copy_string_bytes(dst, source.data() + 1u, len);

    REQUIRE_EQ(std::memcmp(dst, source.data() + 1u, len), 0);

    // The bytes before and after the copy are untouched
    for (size_t i = 0; i < 3u; ++i)
    {
      REQUIRE_EQ(destination[i], std::byte{0x5A});
    }

    for (size_t i = 3u + len; i < destination.size(); ++i)
    {
      REQUIRE_EQ(destination[i], std::byte{0x5A});
    }
  }
}

TEST_CASE("decode_members_assigns_an_ordinary_copy_only_member_by_value")
{
  std::array<std::byte, sizeof(int)> buffer{};
  quill::SizeCacheVector conditional_arg_size_cache;
  uint32_t conditional_arg_size_cache_index{0};
  std::byte* write_pos = buffer.data();
  quill::Codec<int>::encode(write_pos, conditional_arg_size_cache, conditional_arg_size_cache_index, 42);

  ByValueAssignedMember member{0};
  std::byte* read_pos = buffer.data();
  quill::decode_members(read_pos, member, member);

  REQUIRE_EQ(member.value, 42);
}

TEST_CASE("decode_members_assigns_a_variant_to_a_wrapper")
{
  using Variant = std::variant<int, double>;

  // A record of a non-built-in argument stores its size in every build, with or without exceptions,
  // so that files and libraries built both ways write the same layout
  static_assert(quill::detail::args_size_prefix_v<Variant> == sizeof(size_t));

  Variant const value{42};
  quill::SizeCacheVector conditional_arg_size_cache;
  // Allow room for the full variant representation that the valueless branch can decode.
  std::array<std::byte, sizeof(size_t) + sizeof(Variant) + alignof(Variant) - 1> buffer{};
  uint32_t conditional_arg_size_cache_index{0};
  std::byte* write_pos = buffer.data();
  quill::Codec<Variant>::encode(write_pos, conditional_arg_size_cache, conditional_arg_size_cache_index, value);

  VariantReceiver member;
  std::byte* read_pos = buffer.data();
  quill::decode_members(read_pos, member, member);

  REQUIRE_EQ(std::get<int>(member.value), 42);
  REQUIRE_EQ(read_pos, write_pos);
}

TEST_SUITE_END();
