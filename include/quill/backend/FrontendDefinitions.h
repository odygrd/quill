/**
 * @page copyright
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

#include "quill/core/Attributes.h"
#include "quill/core/Common.h"
#include "quill/core/QuillError.h"
#include "quill/core/ThreadContextManager.h"

#ifndef QUILL_MODULE
  #include <atomic>
  #include <memory>
#endif

/**
 * Definitions of frontend functions that quill/core declares, and the classes only they use. They
 * run rarely on the logging threads, and are compiled here with the backend instead of in every
 * file that logs. Reached through ThreadUtilities.h, which defines get_thread_name() that
 * they need: include that header, not this one alone
 */

QUILL_BEGIN_NAMESPACE

namespace detail
{
/** @return the context of the calling thread, nullptr when it has none. For fork(), see BackendWorker */
QUILL_NODISCARD QUILL_EXPORT QUILL_ATTRIBUTE_USED QUILL_MODULE_INLINE ThreadContext*& current_thread_context() noexcept
{
  static QUILL_THREAD_LOCAL ThreadContext* thread_context{nullptr};
  return thread_context;
}

class ScopedThreadContext
{
public:
  /***/
  explicit ScopedThreadContext(FrontendOptionsValues const& frontend_options)
    : _thread_context(std::make_shared<ThreadContext>(
        frontend_options.queue_type, frontend_options.initial_queue_capacity,
        frontend_options.unbounded_queue_max_capacity, frontend_options.huge_pages_policy)),
      _frontend_options(frontend_options)
  {
    // One thread context per thread: get_scoped_thread_context_impl() owns the only thread_local.
    ThreadContextManager::instance().register_thread_context(_thread_context);
    current_thread_context() = _thread_context.get();
  }

  /***/
  ScopedThreadContext(ScopedThreadContext const&) = delete;
  ScopedThreadContext& operator=(ScopedThreadContext const&) = delete;

  /***/
  ~ScopedThreadContext() noexcept
  {
    // This destructor will get called when the thread that created this wrapper stops
    // we will only invalidate the thread context
    // The backend thread will empty an invalidated ThreadContext and then remove it from
    // the ThreadContextManager
    // There is only exception for the thread who owns the ThreadContextManager the
    // main thread. The thread context of the main thread can get deleted before getting invalidated
    // Count retirement before publishing invalidity: the backend may remove it immediately.
    current_thread_context() = nullptr;
    ThreadContextManager::instance().add_invalid_thread_context();
    _thread_context->mark_invalid();
  }

  /***/
  QUILL_NODISCARD QUILL_ATTRIBUTE_HOT ThreadContext* get_thread_context() const noexcept
  {
    QUILL_ASSERT(_thread_context,
                 "_thread_context cannot be null in ScopedThreadContext::get_thread_context()");
    return _thread_context.get();
  }

  /** @return the FrontendOptions values that the queue of this thread was created with */
  QUILL_NODISCARD FrontendOptionsValues const& frontend_options() const noexcept
  {
    return _frontend_options;
  }

private:
  /**<
   * This could be unique_ptr but the thread context of main thread that owns
   * ThreadContextManager can be destructed last even after the logger singleton destruction
   * so we use shared_ptr */
  std::shared_ptr<ThreadContext> _thread_context;
  FrontendOptionsValues _frontend_options; /**< The values the queue was created with */
};

// Inline definitions let an executable and a startup-linked shared library share the local
// statics. MSVC cannot link an exported inline function with a class-type thread_local.

/** Declared in quill/core/ThreadContextManager.h */
QUILL_NODISCARD QUILL_EXPORT QUILL_ATTRIBUTE_USED QUILL_MODULE_INLINE ThreadContext* get_scoped_thread_context_impl(
  FrontendOptionsValues const& frontend_options)
{
  thread_local ScopedThreadContext scoped_thread_context{frontend_options};

  // Every logger a thread uses writes to its one queue, created with the options of the first use
  bool const same_frontend_options = scoped_thread_context.frontend_options() == frontend_options;

  if (QUILL_UNLIKELY(!same_frontend_options))
  {
    QUILL_THROW(
      QuillError{"This thread already uses other FrontendOptions values. Each thread "
                 "must use one FrontendOptions specialization."});
  }

  return scoped_thread_context.get_thread_context();
}

/** Declared in quill/core/ThreadContextManager.h */
QUILL_NODISCARD QUILL_EXPORT QUILL_ATTRIBUTE_USED QUILL_MODULE_INLINE bool& backend_thread_flag() noexcept
{
  static QUILL_THREAD_LOCAL bool is_backend_thread{false};
  return is_backend_thread;
}

/** Declared in quill/core/ThreadContextManager.h */
QUILL_NODISCARD QUILL_EXPORT QUILL_ATTRIBUTE_USED QUILL_MODULE_INLINE std::atomic<bool>& backend_running_flag() noexcept
{
  static std::atomic<bool> is_backend_running{false};
  return is_backend_running;
}
} // namespace detail

QUILL_END_NAMESPACE
