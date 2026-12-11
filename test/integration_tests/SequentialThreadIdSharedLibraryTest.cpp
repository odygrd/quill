#include "quill/Utility.h"

QUILL_DEFINE_SEQUENTIAL_THREAD_ID

#include "doctest/doctest.h"

#include "quill/backend/ThreadUtilities.h"
#include "quill/core/Attributes.h"

#include <cstdint>

QUILL_EXPORT uint32_t sequential_thread_id_library_get_thread_id();

TEST_CASE("sequential_thread_id_shared_library")
{
  // This executable and the shared library are built with hidden visibility. The library links
  // only if it can use the thread id variables this executable defines
  REQUIRE_EQ(sequential_thread_id_library_get_thread_id(), quill::detail::get_thread_id());
}
