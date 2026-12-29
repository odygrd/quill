#include "quill/Utility.h"

QUILL_DEFINE_SEQUENTIAL_THREAD_ID

#include "quill/backend/ThreadUtilities.h"
#include "quill/core/Attributes.h"

#include <cstdint>

QUILL_EXPORT uint32_t sequential_thread_id_library_get_thread_id()
{
  return quill::detail::get_thread_id();
}
