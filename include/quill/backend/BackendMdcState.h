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
  #include <vector>
#endif

#include "quill/backend/BackendOptions.h"
#include "quill/core/Attributes.h"

QUILL_BEGIN_NAMESPACE

namespace detail
{
class BackendMdcState
{
public:
  void set(std::string_view key, std::string_view value)
  {
    _fields[std::string{key}] = std::string{value};
  }

  // C++17 std::map::erase requires an owning key here.
  void erase(std::string_view key) { _fields.erase(std::string{key}); }

  void push() { _scopes.push_back(_fields); }

  void pop()
  {
    _fields.swap(_scopes.back());
    _scopes.pop_back();
  }

  void clear() { _fields.clear(); }

  QUILL_NODISCARD bool scoped() const noexcept { return !_scopes.empty(); }

  QUILL_NODISCARD std::string_view formatted_mdc() const noexcept { return _formatted_mdc; }

  QUILL_NODISCARD bool empty() const noexcept { return _fields.empty(); }

  void rebuild_formatted_mdc(MdcFormat const& format)
  {
    if (_fields.empty())
    {
      _formatted_mdc.clear();
      return;
    }

    // Publish only a complete rendering if an append needs to allocate.
    _format_buffer.clear();
    _format_buffer.append(format.prefix);

    size_t i = 0;
    for (auto const& [key, value] : _fields)
    {
      _format_buffer.append(key);
      _format_buffer.append(format.key_value_separator);
      _format_buffer.append(value);

      if (++i != _fields.size())
      {
        _format_buffer.append(format.field_separator);
      }
    }

    _format_buffer.append(format.suffix);
    _formatted_mdc.swap(_format_buffer);
  }

private:
  std::map<std::string, std::string> _fields;
  std::vector<decltype(_fields)> _scopes;
  std::string _formatted_mdc;
  std::string _format_buffer;
};
} // namespace detail

QUILL_END_NAMESPACE
