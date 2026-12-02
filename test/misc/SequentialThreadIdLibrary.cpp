#include "quill/backend/ThreadUtilities.h"

#include <cstdint>

/** Built with hidden visibility, get_thread_id() still uses the variables the executable defines */
QUILL_EXPORT uint32_t sequential_thread_id_library_get_thread_id()
{
  return quill::detail::get_thread_id();
}
