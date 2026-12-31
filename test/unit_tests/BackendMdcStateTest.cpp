#include "doctest/doctest.h"

#include "quill/backend/BackendMdcState.h"
#include "quill/backend/BackendOptions.h"

#include <cstddef>
#include <new>

// ThreadSanitizer supplies its own global new/delete definitions, which cannot be replaced.
#if !defined(QUILL_NO_EXCEPTIONS) && !QUILL_HAS_FEATURE(thread_sanitizer) && !defined(__SANITIZE_THREAD__)
namespace
{
thread_local bool fail_next_allocation{false};
}

  #if !defined(__CUDA_ARCH__)
// This executable replaces global operator new to simulate a single allocation failure
// without exhausting memory. Other test executables use their normal allocator.
// nvcc compiles it for the device as well, where it cannot throw, hence the check above
void* operator new(std::size_t size)
{
  if (fail_next_allocation)
  {
    fail_next_allocation = false;
    throw std::bad_alloc{};
  }

  return ::operator new(size, std::align_val_t{alignof(std::max_align_t)});
}

void operator delete(void* memory) noexcept
{
  ::operator delete(memory, std::align_val_t{alignof(std::max_align_t)});
}
void operator delete(void* memory, std::size_t) noexcept
{
  ::operator delete(memory, std::align_val_t{alignof(std::max_align_t)});
}
  #endif
#endif

TEST_SUITE_BEGIN("BackendMdcState");

using namespace quill;
using namespace quill::detail;

TEST_CASE("backend_mdc_state_empty_rebuild_keeps_empty_output")
{
  MdcFormat const format{"[", "=", ";", "]"};
  BackendMdcState mdc_state;

  REQUIRE(mdc_state.empty());
  REQUIRE(!mdc_state.snapshot());

  mdc_state.rebuild_formatted_mdc(format);

  REQUIRE(mdc_state.empty());
  REQUIRE(!mdc_state.snapshot());
}

TEST_CASE("backend_mdc_state_formats_fields_in_key_order")
{
  MdcFormat const format{"[", "=", ";", "]"};
  BackendMdcState mdc_state;

  mdc_state.set("b", "2");
  mdc_state.set("a", "1");
  mdc_state.rebuild_formatted_mdc(format);

  REQUIRE_FALSE(mdc_state.empty());
  REQUIRE_EQ(mdc_state.snapshot()->formatted, "[a=1;b=2]");
}

TEST_CASE("backend_mdc_state_overwrite_and_erase_update_output")
{
  MdcFormat const format{"[", "=", ";", "]"};
  BackendMdcState mdc_state;

  mdc_state.set("a", "1");
  mdc_state.set("a", "2");
  mdc_state.set("b", "3");
  mdc_state.rebuild_formatted_mdc(format);
  REQUIRE_EQ(mdc_state.snapshot()->formatted, "[a=2;b=3]");

  mdc_state.erase("a");
  mdc_state.rebuild_formatted_mdc(format);
  REQUIRE_EQ(mdc_state.snapshot()->formatted, "[b=3]");

  mdc_state.erase("missing");
  mdc_state.rebuild_formatted_mdc(format);
  REQUIRE_EQ(mdc_state.snapshot()->formatted, "[b=3]");

  mdc_state.erase("b");
  mdc_state.rebuild_formatted_mdc(format);
  REQUIRE(mdc_state.empty());
  REQUIRE(!mdc_state.snapshot());
}

TEST_CASE("backend_mdc_state_default_format")
{
  MdcFormat const format{};
  BackendMdcState mdc_state;

  mdc_state.set("a", "1");
  mdc_state.set("b", "2");
  mdc_state.set("c", "3");
  mdc_state.rebuild_formatted_mdc(format);

  REQUIRE_EQ(mdc_state.snapshot()->formatted, " [a: 1, b: 2, c: 3]");
}

TEST_CASE("backend_mdc_state_single_field_no_trailing_separator")
{
  // A single field must not emit the field separator at all.
  MdcFormat const format{};
  BackendMdcState mdc_state;

  mdc_state.set("only", "value");
  mdc_state.rebuild_formatted_mdc(format);

  REQUIRE_EQ(mdc_state.snapshot()->formatted, " [only: value]");
}

TEST_CASE("backend_mdc_state_line_break_in_value_stays_on_the_line")
{
  MdcFormat const format{"\n[", "=", ";", "]"};
  BackendMdcState mdc_state;

  mdc_state.set("a", "\nx\r\ny\n");
  mdc_state.set("b", "2");
  mdc_state.rebuild_formatted_mdc(format);

  // Only the text is escaped: the JSON sinks and custom sinks get the value itself
  REQUIRE_EQ(mdc_state.snapshot()->formatted, "\n[a=\\nx\\r\\ny\\n;b=2]");
  REQUIRE_EQ(mdc_state.snapshot()->fields[0].second, "\nx\r\ny\n");
}

TEST_CASE("backend_mdc_state_empty_and_multi_char_suffix")
{
  BackendMdcState mdc_state;
  mdc_state.set("id", "1");
  mdc_state.set("user", "a");

  mdc_state.rebuild_formatted_mdc({" ", "=", " ", ""});
  REQUIRE_EQ(mdc_state.snapshot()->formatted, " id=1 user=a");

  mdc_state.rebuild_formatted_mdc({" \xC2\xAB", " = ", " | ", "\xC2\xBB "});
  REQUIRE_EQ(mdc_state.snapshot()->formatted, " \xC2\xABid = 1 | user = a\xC2\xBB ");
}

TEST_CASE("backend_mdc_state_preserves_last_rendering_when_rebuild_fails")
{
#if !defined(QUILL_NO_EXCEPTIONS) && !QUILL_HAS_FEATURE(thread_sanitizer) && !defined(__SANITIZE_THREAD__)
  MdcFormat const format{"[", "=", ";", "]"};
  BackendMdcState state;
  state.set("a", "before");
  state.rebuild_formatted_mdc(format);
  REQUIRE_EQ(state.snapshot()->formatted, "[a=before]");

  // Too long for the small string buffer, so rendering it has to allocate
  std::string const long_value(256, 'x');
  state.set("b", long_value);

  bool failed{false};
  fail_next_allocation = true;

  try
  {
    state.rebuild_formatted_mdc(format);
  }
  catch (std::bad_alloc const&)
  {
    failed = true;
  }

  fail_next_allocation = false;

  // The rendering used to be rebuilt in place, which left it truncated after the failure
  REQUIRE(failed);
  REQUIRE_EQ(state.snapshot()->formatted, "[a=before]");

  state.rebuild_formatted_mdc(format);
  REQUIRE_EQ(state.snapshot()->formatted, "[a=before;b=" + long_value + "]");
#endif
}

TEST_SUITE_END();
