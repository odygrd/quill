/**
 * @page copyright
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

#ifndef QUILL_MODULE
  #include <cstddef>
  #include <map>
  #include <string>
  #include <string_view>
#endif

#include "quill/core/Attributes.h"
#include "quill/core/QuillError.h"

QUILL_BEGIN_NAMESPACE

namespace detail
{
class BackendMdcState
{
public:
  explicit BackendMdcState(std::string const& pattern) : _format_parts(pattern) {}

  void set_format_pattern(std::string const& pattern)
  {
    _format_parts = FormatParts{pattern};
    rebuild_formatted_mdc();
  }

  void set(std::string_view key, std::string_view value)
  {
    _fields[std::string{key}] = std::string{value};
  }

  // C++17 std::map::erase requires an owning key here.
  void erase(std::string_view key) { _fields.erase(std::string{key}); }

  QUILL_NODISCARD std::string_view formatted_mdc() const noexcept { return _formatted_mdc; }

  QUILL_NODISCARD bool empty() const noexcept { return _fields.empty(); }

  void rebuild_formatted_mdc()
  {
    if (_fields.empty())
    {
      _formatted_mdc.clear();
      return;
    }

    // Publish only a complete rendering if an append needs to allocate.
    _format_buffer.clear();
    _format_buffer.append(_format_parts.prefix);

    size_t i = 0;
    for (auto const& [key, value] : _fields)
    {
      _format_buffer.append(key);
      _format_buffer.append(_format_parts.kv_sep);
      _format_buffer.append(value);

      if (++i != _fields.size())
      {
        _format_buffer.append(_format_parts.field_sep);
      }
    }

    _format_buffer.append(_format_parts.suffix);
    _formatted_mdc.swap(_format_buffer);
  }

private:
  struct FormatParts
  {
    std::string prefix;
    std::string kv_sep;
    std::string field_sep;
    std::string suffix;

    explicit FormatParts(std::string const& pattern)
    {
      if (!_set_from_pattern(pattern))
      {
        QUILL_THROW(QuillError{
          "Invalid BackendOptions::mdc_format_pattern. Expected exactly two \"{}\" placeholders "
          "and at least one trailing character after the second placeholder."});
      }
    }

  private:
    bool _set_from_pattern(std::string_view pattern)
    {
      static constexpr std::string_view placeholder{"{}"};

      size_t const first = pattern.find(placeholder);
      if (first == std::string_view::npos)
      {
        return false;
      }

      size_t const second = pattern.find(placeholder, first + placeholder.size());
      if (second == std::string_view::npos)
      {
        return false;
      }

      size_t const third = pattern.find(placeholder, second + placeholder.size());
      if (third != std::string_view::npos)
      {
        return false;
      }

      size_t const after_second = second + placeholder.size();
      if (after_second >= pattern.size())
      {
        return false;
      }

      // The suffix is the last character: all bytes of a UTF-8 sequence, e.g. a closing guillemet,
      // and otherwise the last byte, e.g. of a pattern in another encoding
      size_t suffix_pos{pattern.size() - 1u};
      size_t lead_pos{suffix_pos};
      while ((lead_pos > after_second) && ((pattern.size() - lead_pos) < 4u) &&
             ((static_cast<unsigned char>(pattern[lead_pos]) & 0xC0u) == 0x80u))
      {
        --lead_pos;
      }

      // The lead byte of a sequence of 2, 3 or 4 bytes is 110xxxxx, 1110xxxx or 11110xxx
      static constexpr unsigned char lead_masks[] = {0x00u, 0x00u, 0xE0u, 0xF0u, 0xF8u};
      static constexpr unsigned char lead_bits[] = {0x00u, 0x00u, 0xC0u, 0xE0u, 0xF0u};
      size_t const sequence_size{pattern.size() - lead_pos};
      auto const lead = static_cast<unsigned char>(pattern[lead_pos]);

      if ((sequence_size > 1u) && ((lead & lead_masks[sequence_size]) == lead_bits[sequence_size]))
      {
        suffix_pos = lead_pos;
      }

      prefix.assign(pattern.data(), first);
      kv_sep.assign(pattern.data() + first + placeholder.size(), second - first - placeholder.size());
      field_sep.assign(pattern.data() + after_second, suffix_pos - after_second);
      suffix.assign(pattern.data() + suffix_pos, pattern.size() - suffix_pos);
      return true;
    }
  };

  FormatParts _format_parts;
  std::map<std::string, std::string> _fields;
  std::string _formatted_mdc;
  std::string _format_buffer;
};
} // namespace detail

QUILL_END_NAMESPACE
