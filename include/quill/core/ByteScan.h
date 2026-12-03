/**
 * @page copyright
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

#include "quill/core/Attributes.h"

#ifndef QUILL_MODULE
  #include <algorithm>
  #include <array>
  #include <cstddef>
  #include <cstdint>
  #include <cstring>
  #include <string_view>
  #if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
    #include <emmintrin.h>
    #if defined(_MSC_VER) && !defined(__clang__)
      #include <intrin.h>
    #endif
  #endif
#endif

QUILL_BEGIN_NAMESPACE

namespace detail
{
inline constexpr uint64_t byte_ones{0x0101010101010101ull};
inline constexpr uint64_t byte_high_bits{0x8080808080808080ull};

template <typename T>
QUILL_NODISCARD inline T load_unaligned(char const* data) noexcept
{
  T value;
  std::memcpy(&value, data, sizeof(value));
  return value;
}

/**
 * Loads the last eight bytes, or packs the first and last four bytes of a shorter input.
 * Requires size >= 4. The loads may overlap, so the result is only used to test for a match.
 */
QUILL_NODISCARD inline uint64_t load_byte_scan_tail(char const* data, size_t size) noexcept
{
  if (size >= sizeof(uint64_t))
  {
    return load_unaligned<uint64_t>(data + size - sizeof(uint64_t));
  }

  uint32_t const first = load_unaligned<uint32_t>(data);
  uint32_t const last = load_unaligned<uint32_t>(data + size - sizeof(uint32_t));
  return (static_cast<uint64_t>(last) << 32u) | first;
}

template <typename TMatches>
QUILL_NODISCARD inline size_t find_byte_if(char const* data, size_t pos, size_t size, TMatches matches) noexcept
{
  for (; pos < size; ++pos)
  {
    if (matches(static_cast<unsigned char>(data[pos])))
    {
      break;
    }
  }
  return pos;
}

#if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
/** @return the position of the lowest set bit of a nonzero mask */
QUILL_NODISCARD inline size_t lowest_set_bit(int mask) noexcept
{
  #if defined(_MSC_VER) && !defined(__clang__)
  unsigned long index;
  _BitScanForward(&index, static_cast<unsigned long>(mask));
  return index;
  #else
  return static_cast<size_t>(__builtin_ctz(static_cast<unsigned>(mask)));
  #endif
}

/** Matches bytes <= Last, equal to A or B, or with their high bit set in extra. */
template <unsigned char Last, unsigned char A, unsigned char B>
QUILL_NODISCARD inline int byte_match_mask(__m128i bytes, __m128i extra) noexcept
{
  __m128i const last = _mm_cmpeq_epi8(_mm_min_epu8(bytes, _mm_set1_epi8(static_cast<char>(Last))), bytes);
  __m128i const a = _mm_cmpeq_epi8(bytes, _mm_set1_epi8(static_cast<char>(A)));
  __m128i const b = _mm_cmpeq_epi8(bytes, _mm_set1_epi8(static_cast<char>(B)));
  return _mm_movemask_epi8(_mm_or_si128(_mm_or_si128(last, a), _mm_or_si128(b, extra)));
}

// Checking 16 bytes per mask and using overlapping loads for short fields reduced JSON backend
// cycles in mixed-call-site benchmarks compared with the portable eight-byte scan.
template <typename TMask, typename TMatches>
QUILL_NODISCARD QUILL_ATTRIBUTE_HOT inline size_t find_byte_sse2(char const* data, size_t pos, size_t size,
                                                                 TMask mask, TMatches matches) noexcept
{
  size_t const left = size - pos;
  if (left >= 16)
  {
    size_t const last = size - 16;
    for (;;)
    {
      int const found = mask(load_unaligned<__m128i>(data + pos));
      if (found != 0)
      {
        return pos + lowest_set_bit(found);
      }
      if (pos == last)
      {
        return size;
      }
      pos += (std::min)(size_t{16}, last - pos);
    }
  }

  // Pack two possibly overlapping loads. The mask can rule out a match, but its lane numbers
  // need not be offsets in the input.
  if (left >= 8)
  {
    __m128i first = _mm_setzero_si128();
    __m128i last = _mm_setzero_si128();
    std::memcpy(&first, data + pos, 8);
    std::memcpy(&last, data + size - 8, 8);
    if (mask(_mm_unpacklo_epi64(first, last)) == 0)
    {
      return size;
    }
  }
  else if (left >= 4)
  {
    __m128i const first = _mm_cvtsi32_si128(load_unaligned<int>(data + pos));
    __m128i const last = _mm_cvtsi32_si128(load_unaligned<int>(data + size - 4));
    if ((mask(_mm_unpacklo_epi32(first, last)) & 0xff) == 0)
    {
      return size;
    }
  }

  return find_byte_if(data, pos, size, matches);
}
#endif

/**
 * The XORs turn quotes and backslashes into zero bytes, which subtracting one flags in their high
 * bits. A borrow can also flag an adjacent byte, so the scalar scan locates the exact match.
 */
QUILL_NODISCARD inline bool has_json_escape_candidate(uint64_t word) noexcept
{
  uint64_t const quote = word ^ (byte_ones * '"');
  uint64_t const backslash = word ^ (byte_ones * '\\');
  uint64_t const candidates = (word - (byte_ones * 0x20u)) | word | ((quote - byte_ones) & ~quote) |
    ((backslash - byte_ones) & ~backslash);
  return (candidates & byte_high_bits) != 0;
}

/**
 * @return the position of the first byte below 0x20, quote, backslash or non-ASCII byte in
 * [pos, size), or size if there is none.
 * A non-ASCII byte starts a possible UTF-8 sequence for the JSON writer to check.
 */
QUILL_NODISCARD inline size_t find_json_escape_candidate(char const* data, size_t pos, size_t size) noexcept
{
  auto const matches = [](unsigned char c)
  { return (c < 0x20) || (c == '"') || (c == '\\') || (c >= 0x80); };
#if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
  // The original high bits of the bytes select non-ASCII.
  auto const mask = [](__m128i bytes) { return byte_match_mask<0x1f, '"', '\\'>(bytes, bytes); };
  return find_byte_sse2(data, pos, size, mask, matches);
#else
  for (; size - pos >= sizeof(uint64_t); pos += sizeof(uint64_t))
  {
    if (has_json_escape_candidate(load_unaligned<uint64_t>(data + pos)))
    {
      // Share the scalar loop with the tail so the JSON writer can inline this scan.
      break;
    }
  }

  // A candidate before pos in the overlapping tail only triggers the scalar check.
  size_t const remaining = size - pos;
  if ((remaining != 0) && (remaining < sizeof(uint64_t)) && (size >= sizeof(uint32_t)) &&
      !has_json_escape_candidate(load_byte_scan_tail(data, size)))
  {
    return size;
  }
  return find_byte_if(data, pos, size, matches);
#endif
}

/** @return the position of the first byte <= Last or equal to A, B or C in [pos, size), or size */
template <unsigned char Last, unsigned char A, unsigned char B, unsigned char C>
QUILL_NODISCARD QUILL_ATTRIBUTE_HOT inline size_t find_logfmt_byte(char const* data, size_t pos, size_t size) noexcept
{
  auto const matches = [](unsigned char byte)
  { return (byte <= Last) || (byte == A) || (byte == B) || (byte == C); };
#if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
  auto const mask = [](__m128i bytes)
  {
    return byte_match_mask<Last, A, B>(bytes, _mm_cmpeq_epi8(bytes, _mm_set1_epi8(static_cast<char>(C))));
  };
  return find_byte_sse2(data, pos, size, mask, matches);
#else
  return find_byte_if(data, pos, size, matches);
#endif
}

/** @return the position of the first byte forbidden in a logfmt key or an unquoted value, or size */
QUILL_NODISCARD QUILL_ATTRIBUTE_HOT inline size_t find_logfmt_quoted_byte(char const* data, size_t pos,
                                                                          size_t size) noexcept
{
  return find_logfmt_byte<0x20, '=', '"', 0x7f>(data, pos, size);
}

/** @return the position of the first byte to escape inside a quoted logfmt value, or size */
QUILL_NODISCARD QUILL_ATTRIBUTE_HOT inline size_t find_logfmt_escape_byte(char const* data, size_t pos,
                                                                          size_t size) noexcept
{
  return find_logfmt_byte<0x1f, '"', '\\', 0x7f>(data, pos, size);
}

/** @return true if a byte of word is outside ' ' to '~'. Only such a byte can cause a carry or borrow. */
QUILL_NODISCARD inline bool has_byte_outside_printable_ascii(uint64_t word) noexcept
{
  uint64_t const outside = ((word - (byte_ones * ' ')) & ~word) | (word + byte_ones) | word;
  return (outside & byte_high_bits) != 0;
}

/** The backend's printable-character predicate evaluated once for each byte value. */
struct PrintableChars
{
  QUILL_NODISCARD bool contains_non_printable(std::string_view text) const noexcept
  {
    char const* const data = text.data();
    size_t const size = text.size();
    auto const contains_rejected_byte = [this, data](size_t first, size_t last)
    {
      for (size_t i = first; i < last; ++i)
      {
        if (!printable[static_cast<unsigned char>(data[i])])
        {
          return true;
        }
      }
      return false;
    };

    size_t pos{0};
    if (printable_ascii)
    {
      // Only words with a byte outside ' ' to '~' need table lookups. The table can accept
      // those bytes too, e.g. newlines or bytes of UTF-8.
      size_t const word_end = size - (size % sizeof(uint64_t));
      for (; pos < word_end; pos += sizeof(uint64_t))
      {
        if (QUILL_UNLIKELY(has_byte_outside_printable_ascii(load_unaligned<uint64_t>(data + pos))) &&
            contains_rejected_byte(pos, pos + sizeof(uint64_t)))
        {
          return true;
        }
      }

      if ((pos != size) && (size >= sizeof(uint32_t)) &&
          !has_byte_outside_printable_ascii(load_byte_scan_tail(data, size)))
      {
        return false;
      }
    }

    return contains_rejected_byte(pos, size);
  }

  std::array<bool, 256> printable{};
  bool printable_ascii{false}; /**< every byte from ' ' to '~' is printable */
};

/** @return true if every byte is in [0x00, 0x7f] */
QUILL_NODISCARD inline bool is_ascii(std::string_view text) noexcept
{
  char const* const data = text.data();
  size_t const size = text.size();
  uint64_t bits{0};

  if (size >= sizeof(uint64_t))
  {
    for (size_t pos = 0; size - pos > sizeof(uint64_t); pos += sizeof(uint64_t))
    {
      bits |= load_unaligned<uint64_t>(data + pos);
    }
    // One possibly overlapping load covers the tail, including an exact last word.
    bits |= load_unaligned<uint64_t>(data + size - sizeof(uint64_t));
  }
  else if (size >= sizeof(uint32_t))
  {
    bits = load_unaligned<uint32_t>(data) | load_unaligned<uint32_t>(data + size - sizeof(uint32_t));
  }
  else if (size != 0)
  {
    bits = static_cast<unsigned char>(data[0]) | static_cast<unsigned char>(data[size / 2]) |
      static_cast<unsigned char>(data[size - 1]);
  }

  return (bits & byte_high_bits) == 0;
}
} // namespace detail

QUILL_END_NAMESPACE
