/**
 * @page copyright
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

// IWYU pragma: always_keep

#if !defined(QUILL_MODULE) && (__cplusplus > 202002L || (defined(_MSVC_LANG) && _MSVC_LANG > 202002L))
  #if __has_include(<stacktrace>)
    #include <stacktrace>
  #endif
#endif

#if defined(__cpp_lib_stacktrace)
  #include "quill/HelperMacros.h"

// Capture on the calling thread and let the backend format the saved frames.
QUILL_LOGGABLE_DEFERRED_FORMAT(std::stacktrace)
#endif
