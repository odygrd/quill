// MdcStateFuzzer - Fuzzes MDC formatting and state transitions
//
// This target exercises:
// - arbitrary BackendOptions::mdc_format strings
// - repeated set/erase/clear sequences
// - delayed rebuild_formatted_mdc() calls after multiple mutations
//
// The fuzzer keeps a simple reference map and checks that rebuilt MDC output
// matches the expected rendered string.

#include "FuzzDataExtractor.h"
#include "quill/backend/BackendMdcState.h"
#include "quill/backend/BackendOptions.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>

namespace
{
std::string build_expected_mdc(std::map<std::string, std::string> const& fields, quill::MdcFormat const& format)
{
  if (fields.empty())
  {
    return {};
  }

  std::string result;
  result.append(format.prefix);

  size_t i = 0;
  for (auto const& [key, value] : fields)
  {
    result.append(key);
    result.append(format.key_value_separator);

    for (char const c : value)
    {
      if (c == '\n' || c == '\r')
      {
        result.append(c == '\n' ? "\\n" : "\\r");
      }
      else
      {
        result.push_back(c);
      }
    }

    if (++i != fields.size())
    {
      result.append(format.field_separator);
    }
  }

  result.append(format.suffix);
  return result;
}

void require(bool condition)
{
  if (!condition)
  {
    std::abort();
  }
}

std::string get_formatted_mdc(quill::detail::BackendMdcState const& state)
{
  return state.snapshot() ? state.snapshot()->formatted : std::string{};
}

void validate_state(quill::detail::BackendMdcState& state,
                    std::map<std::string, std::string> const& reference, quill::MdcFormat const& format)
{
  state.rebuild_formatted_mdc(format);

  std::string const expected = build_expected_mdc(reference, format);
  require(state.empty() == reference.empty());
  require(get_formatted_mdc(state) == expected);

  state.rebuild_formatted_mdc(format);
  require(get_formatted_mdc(state) == expected);
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
  if (size == 0)
  {
    return 0;
  }

  FuzzDataExtractor extractor{data, size};

  quill::MdcFormat format;
  format.prefix = extractor.get_string(16);
  format.key_value_separator = extractor.get_string(16);
  format.field_separator = extractor.get_string(16);
  format.suffix = extractor.get_string(16);

  quill::detail::BackendMdcState state;
  std::map<std::string, std::string> reference;

  while (extractor.has_data())
  {
    switch (extractor.get_byte() % 6u)
    {
    case 0:
    {
      std::string const key = extractor.get_string(24);
      std::string const value = extractor.get_string(32);
      state.set(key, value);
      reference[key] = value;
      break;
    }
    case 1:
    {
      std::string const key = extractor.get_string(24);
      state.erase(key);
      reference.erase(key);
      break;
    }
    case 2:
    {
      // The backend handles MdcClear by discarding the state; the next set builds a fresh one
      state = quill::detail::BackendMdcState{};
      reference.clear();
      require(state.empty());
      require(!state.snapshot());
      break;
    }
    case 3:
    {
      validate_state(state, reference, format);
      break;
    }
    case 4:
    {
      size_t const count = (extractor.get_byte() % 4u) + 1u;
      for (size_t i = 0; i < count && extractor.has_data(); ++i)
      {
        std::string const key = extractor.get_string(24);
        std::string const value = extractor.get_string(32);
        state.set(key, value);
        reference[key] = value;
      }
      break;
    }
    case 5:
    {
      size_t const count = (extractor.get_byte() % 4u) + 1u;
      for (size_t i = 0; i < count && extractor.has_data(); ++i)
      {
        std::string const key = extractor.get_string(24);
        state.erase(key);
        reference.erase(key);
      }
      break;
    }
    default:
      break;
    }
  }

  validate_state(state, reference, format);
  return 0;
}
