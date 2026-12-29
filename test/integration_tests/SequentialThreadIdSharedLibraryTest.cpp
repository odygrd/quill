#include "doctest/doctest.h"

#include "quill/backend/ThreadUtilities.h"
#include "quill/core/Attributes.h"

#include <cstdint>

QUILL_EXPORT uint32_t sequential_thread_id_library_get_thread_id();

TEST_CASE("sequential_thread_id_shared_library")
{
  // The shared library defines the thread id variables. Both are built with hidden visibility, so
  // this executable links only if the library still exports them
  REQUIRE_EQ(sequential_thread_id_library_get_thread_id(), quill::detail::get_thread_id());
}
