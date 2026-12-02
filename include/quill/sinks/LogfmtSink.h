/**
 * @page copyright
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

#include "quill/backend/TimestampFormatter.h"
#include "quill/bundled/fmt/base.h"
#include "quill/core/Attributes.h"
#include "quill/core/BufferUtilities.h"
#include "quill/core/Common.h"
#include "quill/core/Filesystem.h"
#include "quill/core/MacroMetadata.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/StreamSink.h"

#ifndef QUILL_MODULE
  #include <algorithm>
  #include <chrono>
  #include <cstddef>
  #include <cstdint>
  #include <cstring>
  #include <string>
  #include <string_view>
  #include <utility>
  #include <vector>
  #if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
    #include <emmintrin.h>
    #if defined(_MSC_VER) && !defined(__clang__)
      #include <intrin.h>
    #endif
  #endif
#endif

QUILL_BEGIN_NAMESPACE

QUILL_BEGIN_EXPORT

namespace detail
{
#if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
/** @return the position of the lowest set bit of `mask`, which is not 0 */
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
#endif

/**
 * @return the position of the first byte from `pos` that is at most `Last` or equal to `A`, `B` or
 * `C`, or `size` if there is none
 */
template <unsigned char Last, unsigned char A, unsigned char B, unsigned char C>
QUILL_NODISCARD QUILL_ATTRIBUTE_HOT inline size_t find_logfmt_byte(char const* data, size_t pos, size_t size) noexcept
{
#if !defined(_M_ARM64EC) && (defined(__SSE2__) || defined(_M_X64))
  auto const mask = [](__m128i bytes)
  {
    __m128i const last = _mm_cmpeq_epi8(_mm_min_epu8(bytes, _mm_set1_epi8(static_cast<char>(Last))), bytes);
    __m128i const a = _mm_cmpeq_epi8(bytes, _mm_set1_epi8(static_cast<char>(A)));
    __m128i const b = _mm_cmpeq_epi8(bytes, _mm_set1_epi8(static_cast<char>(B)));
    __m128i const c = _mm_cmpeq_epi8(bytes, _mm_set1_epi8(static_cast<char>(C)));
    return _mm_movemask_epi8(_mm_or_si128(_mm_or_si128(last, a), _mm_or_si128(b, c)));
  };

  // As in JsonSink, 16 bytes at a time, the last 16 overlapping the ones before them, and a shorter
  // value in two overlapping loads, whose bytes are checked one by one below if they have a match.
  // A message is found to need quotes in its first 16 bytes, at its first space
  size_t const left = size - pos;
  if (left >= 16)
  {
    size_t const last = size - 16;
    for (;;)
    {
      __m128i bytes;
      std::memcpy(&bytes, data + pos, 16);
      int const found = mask(bytes);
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
  else if (left >= 8)
  {
    // memcpy rather than _mm_loadl_epi64() of a cast pointer, which -Wcast-align=strict rejects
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
    int first{0};
    int last{0};
    std::memcpy(&first, data + pos, 4);
    std::memcpy(&last, data + size - 4, 4);
    if ((mask(_mm_unpacklo_epi32(_mm_cvtsi32_si128(first), _mm_cvtsi32_si128(last))) & 255) == 0)
    {
      return size;
    }
  }
#endif

  for (; pos < size; ++pos)
  {
    auto const byte = static_cast<unsigned char>(data[pos]);

    if ((byte <= Last) || (byte == A) || (byte == B) || (byte == C))
    {
      return pos;
    }
  }

  return size;
}

/**
 * @return the position of the first byte from `pos` that a logfmt key cannot have and that makes a
 * value quoted: a space, a control character, '=' or '"'. `size` if there is none
 */
QUILL_NODISCARD QUILL_ATTRIBUTE_HOT inline size_t find_logfmt_quoted_byte(char const* data, size_t pos,
                                                                          size_t size) noexcept
{
  return find_logfmt_byte<0x20, '=', '"', 0x7F>(data, pos, size);
}

/** Appends `value` as the inside of a quoted value, see append_logfmt_value() */
QUILL_ATTRIBUTE_HOT inline void append_logfmt_escaped(fmtquill::memory_buffer& out, std::string_view value)
{
  char const* const data = value.data();
  size_t const size = value.size();
  size_t run_begin{0};

  for (size_t pos = find_logfmt_byte<0x1F, '"', '\\', 0x7F>(data, 0, size); pos < size;
       pos = find_logfmt_byte<0x1F, '"', '\\', 0x7F>(data, pos, size))
  {
    append_to_buffer(out, std::string_view{data + run_begin, pos - run_begin});

    char const byte = data[pos];

    if ((byte == '"') || (byte == '\\'))
    {
      char const escaped[2] = {'\\', byte};
      append_to_buffer(out, std::string_view{escaped, 2});
    }
    else if (byte == '\n')
    {
      append_to_buffer(out, std::string_view{"\\n"});
    }
    else if (byte == '\r')
    {
      append_to_buffer(out, std::string_view{"\\r"});
    }
    else if (byte == '\t')
    {
      append_to_buffer(out, std::string_view{"\\t"});
    }
    else
    {
      constexpr char hex_digits[] = "0123456789abcdef";
      auto const code = static_cast<unsigned char>(byte);
      char const escaped[6] = {
        '\\', 'u', '0', '0', hex_digits[code >> 4u], hex_digits[code & 0xFu]};
      append_to_buffer(out, std::string_view{escaped, 6});
    }

    run_begin = ++pos;
  }

  append_to_buffer(out, std::string_view{data + run_begin, size - run_begin});
}

/**
 * Appends `value` as a logfmt value: as it is, or in double quotes when it is empty or has a space,
 * '=', '"' or a control character. Within the quotes, double quotes, backslashes, new lines, tabs
 * and carriage returns are escaped with a backslash and the other control characters as \\u00XX.
 * The other bytes, e.g. of UTF-8, are written as they are.
 */
QUILL_ATTRIBUTE_HOT inline void append_logfmt_value(fmtquill::memory_buffer& out, std::string_view value)
{
  if (!value.empty() && (find_logfmt_quoted_byte(value.data(), 0, value.size()) == value.size()))
  {
    append_to_buffer(out, value);
    return;
  }

  out.push_back('"');
  append_logfmt_escaped(out, value);
  out.push_back('"');
}

/**
 * @return `key` with each byte that a logfmt key cannot have, a space, a control character, '='
 * or '"', replaced by '_', e.g. a LOGJ_ argument `f(a, b)` becomes `f(a,_b)`, and "_" for an empty
 * key
 */
QUILL_NODISCARD inline std::string sanitize_logfmt_key(std::string_view key)
{
  std::string sanitized{key.empty() ? std::string_view{"_"} : key};

  for (size_t pos = find_logfmt_quoted_byte(sanitized.data(), 0, sanitized.size());
       pos < sanitized.size(); pos = find_logfmt_quoted_byte(sanitized.data(), pos + 1, sanitized.size()))
  {
    sanitized[pos] = '_';
  }

  return sanitized;
}

/**
 * Writes each record as a logfmt line, e.g.
 * `time=2026-12-02T09:30:15.123456789Z level=INFO logger=app caller=main.cpp:42 thread=4127
 * msg="Request 7 done" request_id=7`
 */
template <typename TBase>
class LogfmtSink : public TBase
{
public:
  using base_type = TBase;

  /** Inherit base constructors **/
  using base_type::base_type;

  ~LogfmtSink() override = default;

  /**
   * @brief Writes the record as a logfmt line.
   * @param record the log record
   */
  QUILL_ATTRIBUTE_HOT void write_log(LogRecord const& record) override
  {
    if (!_logfmt_line_ready)
    {
      _format_logfmt_line(record);
    }

    _logfmt_line_ready = false;

    LogRecord logfmt_record = record;
    logfmt_record.log_statement = std::string_view{_logfmt_line.data(), _logfmt_line.size()};
    base_type::write_log(logfmt_record);
  }

  /**
   * @brief Ignores the record. The bytes of a binary record are not text, so a logger can have a
   * logfmt sink for its log statements next to a file sink for its binary records.
   */
  QUILL_ATTRIBUTE_HOT void write_binary(BinaryRecord const& /* record */) override {}

protected:
  QUILL_NODISCARD size_t estimate_write_size(LogRecord const& record) override
  {
    _format_logfmt_line(record);
    _logfmt_line_ready = true;
    return _logfmt_line.size();
  }

  void discard_write_estimate() noexcept { _logfmt_line_ready = false; }

private:
  QUILL_ATTRIBUTE_HOT void _format_logfmt_line(LogRecord const& record)
  {
    _logfmt_line.clear();

    append_to_buffer(_logfmt_line, std::string_view{"time="});
    size_t const timestamp_size = _timestamp_formatter.prepare_timestamp(
      std::chrono::nanoseconds{static_cast<int64_t>(record.log_timestamp)});
    size_t const timestamp_offset = _logfmt_line.size();
    _logfmt_line.try_resize(timestamp_offset + timestamp_size);
    _timestamp_formatter.write_timestamp(_logfmt_line.data() + timestamp_offset);

    // The Z of UTC is written with the next key rather than by the timestamp formatter, which saves
    // it a second part to update
    append_to_buffer(_logfmt_line, std::string_view{"Z level="});
    append_logfmt_value(_logfmt_line, record.log_level_description);
    append_to_buffer(_logfmt_line, std::string_view{" logger="});
    append_logfmt_value(_logfmt_line, record.logger_name);
    append_to_buffer(_logfmt_line, std::string_view{" caller="});
    append_logfmt_value(_logfmt_line, record.log_metadata->short_source_location());
    append_to_buffer(_logfmt_line, std::string_view{" thread="});
    append_logfmt_value(_logfmt_line, record.thread_id);
    append_to_buffer(_logfmt_line, std::string_view{" msg="});
    append_logfmt_value(_logfmt_line, record.log_message);

    if (record.named_args)
    {
      std::vector<std::pair<std::string, std::string>> const& named_args = *record.named_args;
      bool renamed{false};

      for (size_t i = 0; i < named_args.size(); ++i)
      {
        std::string_view key = named_args[i].first;

        if (QUILL_UNLIKELY(renamed || !_is_written_as_is(key)))
        {
          // The keys before this one are written as they are, which _rename_keys() keeps
          if (!renamed)
          {
            _rename_keys(named_args);
            renamed = true;
          }

          key = _renamed_keys[i];
        }

        _logfmt_line.push_back(' ');
        append_to_buffer(_logfmt_line, key);
        _logfmt_line.push_back('=');
        append_logfmt_value(_logfmt_line, named_args[i].second);
      }
    }

    _logfmt_line.push_back('\n');
  }

  /**
   * Stores in _renamed_keys the key that the line writes for each of `named_args`. A key that is
   * empty, has a byte that a key cannot have or is the key of a field of every line is written as
   * sanitize_logfmt_key() gives it, which gets the first of `_1`, `_2`, ... that no other key of
   * the line has when another key has it, so that each value keeps a key of its own. The other keys
   * are written as they are, see _is_written_as_is().
   */
  QUILL_ATTRIBUTE_COLD void _rename_keys(std::vector<std::pair<std::string, std::string>> const& named_args)
  {
    // The key of a field, the key of an argument, which covers each key written as it is, or a key
    // renamed before
    auto const is_taken = [this, &named_args](std::string_view key)
    {
      return _is_reserved_key(key) ||
        std::any_of(named_args.begin(), named_args.end(),
                    [key](auto const& named_arg) { return named_arg.first == key; }) ||
        (std::find(_renamed_keys.begin(), _renamed_keys.end(), key) != _renamed_keys.end());
    };

    _renamed_keys.clear();

    for (auto const& named_arg : named_args)
    {
      if (_is_written_as_is(named_arg.first))
      {
        _renamed_keys.push_back(named_arg.first);
      }
      else
      {
        // Keep suffixing here because logfmt also reserves keys from earlier renames.
        std::string unique_key{sanitize_logfmt_key(named_arg.first)};
        size_t const key_size{unique_key.size()};

        for (size_t suffix{1}; is_taken(unique_key); ++suffix)
        {
          unique_key.resize(key_size);
          unique_key += '_';
          unique_key += std::to_string(suffix);
        }

        _renamed_keys.push_back(std::move(unique_key));
      }
    }
  }

  /** @return true for a key that the line writes as it is, see _rename_keys() */
  QUILL_NODISCARD static bool _is_written_as_is(std::string_view key) noexcept
  {
    return !key.empty() && (find_logfmt_quoted_byte(key.data(), 0, key.size()) == key.size()) &&
      !_is_reserved_key(key);
  }

  /** @return true for the keys of the fields that every line has */
  QUILL_NODISCARD static bool _is_reserved_key(std::string_view key) noexcept
  {
    // memcmp() of a known size is compared inline, where string_view's operator== can be a call
    auto const equals = [key](std::string_view reserved_key)
    {
      return (key.size() == reserved_key.size()) &&
        (std::memcmp(key.data(), reserved_key.data(), reserved_key.size()) == 0);
    };

    return equals("time") || equals("level") || equals("logger") || equals("caller") ||
      equals("thread") || equals("msg");
  }

  /** RFC 3339 in UTC with nanoseconds, e.g. 2026-12-02T09:30:15.123456789, without the Z of UTC */
  TimestampFormatter _timestamp_formatter{"%Y-%m-%dT%H:%M:%S.%Qns", Timezone::GmtTime};
  fmtquill::memory_buffer _logfmt_line;
  std::vector<std::string> _renamed_keys;
  bool _logfmt_line_ready{false};
};
} // namespace detail

QUILL_END_EXPORT

QUILL_BEGIN_EXPORT

/**
 * Writes each record to a file as one logfmt line of space-separated key=value pairs: `time`,
 * `level`, `logger`, `caller`, `thread` and `msg`, the formatted message, then each named argument
 * as its own key. The pattern formatter does not apply.
 * `quill::RotatingSink<quill::LogfmtFileSink>` of quill/sinks/RotatingSink.h rotates the file.
 */
class LogfmtFileSink : public detail::LogfmtSink<FileSink>
{
public:
  explicit LogfmtFileSink(fs::path const& filename, FileSinkConfig const& config = FileSinkConfig{},
                          FileEventNotifier file_event_notifier = FileEventNotifier{}, bool do_fopen = true,
                          std::chrono::system_clock::time_point start_time = std::chrono::system_clock::now())
    : detail::LogfmtSink<FileSink>(filename, config, std::move(file_event_notifier), do_fopen, start_time)
  {
  }

  ~LogfmtFileSink() override = default;

protected:
  /** Binary records are ignored, so they contribute no bytes to size rotation. */
  QUILL_NODISCARD constexpr size_t binary_write_size(BinaryRecord const&) const noexcept
  {
    return 0;
  }
};

/**
 * Writes each record to stdout as one logfmt line, as LogfmtFileSink does
 */
class LogfmtConsoleSink : public detail::LogfmtSink<StreamSink>
{
public:
  LogfmtConsoleSink() : detail::LogfmtSink<StreamSink>("stdout", nullptr) {}
  ~LogfmtConsoleSink() override = default;
};

QUILL_END_EXPORT

QUILL_END_NAMESPACE
