/**
 * @page copyright
 * Copyright(c) 2020-present, Odysseas Georgoudis & quill contributors.
 * Distributed under the MIT License (http://opensource.org/licenses/MIT)
 */

#pragma once

// IWYU pragma: always_keep

#ifndef __cplusplus
  #error "Include quill/c/c_api_impl.h in a C++ file, and quill/c/c_api.h in the C files"
#endif

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/SimpleSetup.h"
#include "quill/c/c_api.h" // IWYU pragma: export
#include "quill/core/Attributes.h"
#include "quill/core/Codec.h"
#include "quill/core/DynamicFormatArgStore.h"
#include "quill/core/InlinedVector.h"
#include "quill/core/LogLevel.h"
#include "quill/core/QuillError.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>

/**
 * Defines the functions of quill/c/c_api.h. Include this header in exactly one C++ file of the
 * program, e.g. in the one that creates the loggers.
 */

static_assert(static_cast<int>(quill::LogLevel::TraceL3) == QUILL_LOG_LEVEL_TRACE_L3);
static_assert(static_cast<int>(quill::LogLevel::Critical) == QUILL_LOG_LEVEL_CRITICAL);
static_assert(static_cast<int>(quill::LogLevel::None) == QUILL_LOG_LEVEL_NONE);

QUILL_BEGIN_NAMESPACE

namespace detail
{
/** The arguments of a log statement in C */
struct CArgs
{
  quill_arg const* data;
  size_t size;

  quill_arg const* begin() const noexcept { return data; }
  quill_arg const* end() const noexcept { return data + size; }
};

/** Calls a function of Quill for C code. It prints an exception, as none may reach the C code */
template <typename Function>
void call_from_c(Function const& function) noexcept
{
  QUILL_TRY { function(); }
#if !defined(QUILL_NO_EXCEPTIONS)
  QUILL_CATCH(std::exception const& e) { std::fprintf(stderr, "Quill ERROR: %s\n", e.what()); }
#endif
}
} // namespace detail

/** Copies each quill_arg to the queue, and the characters of a string after it */
template <>
struct Codec<detail::CArgs>
{
  static size_t compute_encoded_size(SizeCacheVector& size_cache, detail::CArgs const& args)
  {
    size_t total_size{sizeof(args.size) + (args.size * sizeof(quill_arg))};

    for (quill_arg const& arg : args)
    {
      if (arg.type == QUILL_ARG_STRING)
      {
        total_size += Codec<char const*>::compute_encoded_size(size_cache, arg.value.string_value);
      }
    }

    return total_size;
  }

  static void encode(std::byte*& buffer, SizeCacheVector const& size_cache,
                     uint32_t& size_cache_index, detail::CArgs const& args) noexcept
  {
    Codec<size_t>::encode(buffer, size_cache, size_cache_index, args.size);

    for (quill_arg const& arg : args)
    {
      std::memcpy(buffer, &arg, sizeof(arg));
      buffer += sizeof(arg);

      if (arg.type == QUILL_ARG_STRING)
      {
        Codec<char const*>::encode(buffer, size_cache, size_cache_index, arg.value.string_value);
      }
    }
  }

  static void decode_and_store_arg(std::byte*& buffer, DynamicFormatArgStore* args_store)
  {
    size_t const size = Codec<size_t>::decode_arg(buffer);

    for (size_t i = 0; i < size; ++i)
    {
      quill_arg arg;
      std::memcpy(&arg, buffer, sizeof(arg));
      buffer += sizeof(arg);

      switch (arg.type)
      {
      case QUILL_ARG_BOOL:
        args_store->push_back(arg.value.bool_value);
        break;
      case QUILL_ARG_CHAR:
        args_store->push_back(arg.value.char_value);
        break;
      case QUILL_ARG_INT:
        args_store->push_back(arg.value.int_value);
        break;
      case QUILL_ARG_UINT:
        args_store->push_back(arg.value.uint_value);
        break;
      case QUILL_ARG_FLOAT:
        args_store->push_back(arg.value.float_value);
        break;
      case QUILL_ARG_DOUBLE:
        args_store->push_back(arg.value.double_value);
        break;
      case QUILL_ARG_STRING:
        // The characters follow in the queue. The pointer of the caller may not be valid anymore
        Codec<char const*>::decode_and_store_arg(buffer, args_store);
        break;
      case QUILL_ARG_POINTER:
        args_store->push_back(arg.value.pointer_value);
        break;
      }
    }
  }
};

QUILL_END_NAMESPACE

quill_logger* quill_simple_logger(char const* output)
{
  quill::Logger* logger{nullptr};
  quill::detail::call_from_c([&] { logger = quill::simple_logger(output ? output : ""); });
  return reinterpret_cast<quill_logger*>(logger);
}

quill_logger* quill_get_logger(char const* name)
{
  quill::Logger* logger{nullptr};
  quill::detail::call_from_c([&] { logger = quill::Frontend::get_logger(name ? name : ""); });
  return reinterpret_cast<quill_logger*>(logger);
}

void quill_set_log_level(quill_logger* logger, quill_log_level log_level)
{
  if (logger)
  {
    quill::detail::call_from_c(
      [&]
      {
        auto const level = static_cast<quill::LogLevel>(log_level);
        reinterpret_cast<quill::Logger*>(logger)->set_log_level(level);
      });
  }
}

void quill_flush_log(quill_logger* logger)
{
  if (logger)
  {
    quill::detail::call_from_c([&] { reinterpret_cast<quill::Logger*>(logger)->flush_log(); });
  }
}

void quill_stop()
{
  quill::detail::call_from_c([] { quill::Backend::stop(); });
}

bool quill_should_log(quill_logger const* logger, quill_log_level log_level)
{
  auto const level = static_cast<quill::LogLevel>(log_level);
  return logger && reinterpret_cast<quill::Logger const*>(logger)->should_log_statement(level);
}

void quill_log(quill_logger* logger, quill_log_level log_level, char const* file, int line,
               char const* function, char const* format, quill_arg const* args, size_t num_args)
{
  if (logger)
  {
    quill::detail::call_from_c(
      [&]
      {
        QUILL_LOG_RUNTIME_METADATA_SHALLOW(
          reinterpret_cast<quill::Logger*>(logger), static_cast<quill::LogLevel>(log_level), file,
          static_cast<uint32_t>(line), function, "", format, quill::detail::CArgs{args, num_args});
      });
  }
}
