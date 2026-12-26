#include "quill/DeferredFormatCodec.h"
#include "quill/LogMacros.h"
#include "quill/SimpleSetup.h"

#include <fmt/format.h>

#include <string>

struct Endpoint
{
  std::string host;
  int port{0};
};

// The formatter that the application already has
template <>
struct fmt::formatter<Endpoint> : fmt::formatter<std::string>
{
  auto format(Endpoint const& endpoint, fmt::format_context& ctx) const
  {
    return fmt::formatter<std::string>::format(fmt::format("{}:{}", endpoint.host, endpoint.port), ctx);
  }
};

// All that Quill needs in addition
template <>
struct quill::Codec<Endpoint> : quill::DeferredFormatCodec<Endpoint>
{
};

int main()
{
  auto* logger = quill::simple_logger();

  Endpoint const endpoint{"localhost", 8080};
  fmt::print("Connecting to {}\n", endpoint);
  LOG_INFO(logger, "Connected to {}", endpoint);
}
