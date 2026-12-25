#include "quill/Backend.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/bundled/fmt/format.h" // IWYU pragma: keep
#include "quill/sinks/ConsoleSink.h"

#include <format>
#include <string>
#include <utility>

struct Point
{
  int x;
  int y;
};

template <>
struct std::formatter<Point>
{
  constexpr auto parse(std::format_parse_context& ctx) { return ctx.begin(); }

  auto format(Point const& point, std::format_context& ctx) const
  {
    return std::format_to(ctx.out(), "({}, {})", point.x, point.y);
  }
};

// Quill logs the text that this returns
inline std::string format_as(Point const& point) { return std::format("{}", point); }

template <>
struct quill::Codec<Point> : quill::DeferredFormatCodec<Point>
{
};

int main()
{
  quill::Backend::start();

  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("sink_id_1");
  quill::Logger* logger = quill::Frontend::create_or_get_logger("root", std::move(console_sink));

  LOG_INFO(logger, "Moved to {}", Point{3, 4});
}
