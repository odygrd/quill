// GCC/libstdc++ needs these declarations before the module import.
#include <new>
#include <string>
#include <typeinfo>
#include <utility>

#include <fmt/format.h>

import quill;

#ifndef QUILL_USE_MODULE
  #define QUILL_USE_MODULE
#endif
#include "quill/LogMacros.h"

struct Endpoint
{
  std::string host;
  int port{0};
};

template <>
struct fmt::formatter<Endpoint> : fmt::formatter<std::string>
{
  auto format(Endpoint const& endpoint, fmt::format_context& ctx) const
  {
    return fmt::formatter<std::string>::format(fmt::format("{}:{}", endpoint.host, endpoint.port), ctx);
  }
};

template <>
struct quill::Codec<Endpoint> : quill::DeferredFormatCodec<Endpoint>
{
};

/** The module and the {fmt} headers of this file use the same external {fmt} */
int main()
{
  Endpoint const endpoint{"localhost", 8080};
  fmt::print("Connecting to {}\n", endpoint);

  quill::Logger* logger = quill::simple_logger();
  LOG_INFO(logger, "Connected through the Quill module to {:>16}", endpoint);
}
