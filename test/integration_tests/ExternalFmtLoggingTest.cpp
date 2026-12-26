#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/DirectFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/Vector.h"

#include <fmt/format.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace quill;

namespace
{
struct Endpoint
{
  std::string host;
  int port{0};
};

struct EndpointView
{
  std::string_view host;
};
} // namespace

template <>
struct fmt::formatter<Endpoint> : fmt::formatter<std::string>
{
  auto format(Endpoint const& endpoint, fmt::format_context& ctx) const
  {
    return fmt::formatter<std::string>::format(fmt::format("{}:{}", endpoint.host, endpoint.port), ctx);
  }
};

template <>
struct fmt::formatter<EndpointView> : fmt::formatter<fmt::string_view>
{
  auto format(EndpointView const& endpoint, fmt::format_context& ctx) const
  {
    return fmt::formatter<fmt::string_view>::format(endpoint.host, ctx);
  }
};

template <>
struct quill::Codec<Endpoint> : quill::DeferredFormatCodec<Endpoint>
{
};

template <>
struct quill::Codec<EndpointView> : quill::DirectFormatCodec<EndpointView>
{
};

/***/
TEST_CASE("external_fmt_logging")
{
  static constexpr char const* filename = "external_fmt_logging.log";
  static std::string const logger_name = "external_fmt_logger";

  Backend::start();

  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(logger_name, std::move(file_sink),
                                                  PatternFormatterOptions{"%(message)"});

  Endpoint const endpoint{"localhost", 8080};
  LOG_INFO(logger, "deferred [{}] [{:>16}]", endpoint, endpoint);
  LOG_INFO(logger, "direct [{:<10}]", EndpointView{endpoint.host});
  LOG_INFO(logger, "nested {}", std::vector<Endpoint>{endpoint, {"example.org", 443}});

  logger->flush_log();
  Frontend::remove_logger(logger);
  Backend::stop();

  std::vector<std::string> const file_contents = testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 3);
  REQUIRE_EQ(file_contents[0], "deferred [localhost:8080] [  localhost:8080]");
  REQUIRE_EQ(file_contents[1], "direct [localhost ]");
  REQUIRE_EQ(file_contents[2], R"(nested ["localhost:8080", "example.org:443"])");

  testing::remove_file(filename);
}
