#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/CompactLogReader.h"
#include "quill/DeferredFormatCodec.h"
#include "quill/Frontend.h"
#include "quill/LogFunctions.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/UserClockSource.h"
#include "quill/backend/PatternFormatter.h"
#include "quill/core/Attributes.h"
#include "quill/sinks/CompactFileSink.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/JsonSink.h"
#include "quill/std/Chrono.h"
#include "quill/std/Map.h"
#include "quill/std/Vector.h"

#include "quill/bundled/fmt/format.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace compact_file_sink_logging_test
{
using namespace quill;

struct Request
{
  std::string name;
  int id{0};
  std::vector<std::string> tags;
};

/** The spec "*" takes the number of digits from the next argument, and "{}" writes braces around it */
struct Amount
{
  double value{0};
};

struct Unformattable
{
  int value{0};
};

/** Each record gets the next time, and every fifth one a time that is before the last one */
class StepClock : public UserClockSource
{
public:
  uint64_t now() const noexcept override
  {
    uint64_t const count = _count.fetch_add(1);
    return 1'700'000'000'000'000'000u + (count * 1'234'567u) - ((count % 5u == 4u) ? 2'000'000u : 0u);
  }

  void reset() noexcept { _count.store(0); }

private:
  mutable std::atomic<uint64_t> _count{0};
};
} // namespace compact_file_sink_logging_test

using compact_file_sink_logging_test::Amount;
using compact_file_sink_logging_test::Request;
using compact_file_sink_logging_test::StepClock;
using compact_file_sink_logging_test::Unformattable;

template <>
struct fmtquill::formatter<Request>
{
  constexpr auto parse(format_parse_context& ctx)
  {
    auto it = ctx.begin();
    if (it != ctx.end() && *it == 'b')
    {
      is_brief = true;
      ++it;
    }
    return it;
  }

  auto format(Request const& request, format_context& ctx) const
  {
    return is_brief ? fmtquill::format_to(ctx.out(), "#{}", request.id)
                    : fmtquill::format_to(ctx.out(), "{}#{} {}", request.name, request.id, request.tags);
  }

  bool is_brief{false};
};

template <>
struct fmtquill::formatter<Amount>
{
  constexpr auto parse(format_parse_context& ctx)
  {
    auto it = ctx.begin();
    if (it != ctx.end() && *it == '*')
    {
      digits_arg_id = ctx.next_arg_id();
      ++it;
    }
    else if (it != ctx.end() && *it == '{')
    {
      has_braces = true;
      it += 2;
    }
    return it;
  }

  auto format(Amount const& amount, format_context& ctx) const
  {
    int const digits = (digits_arg_id < 0) ? 1 : ctx.arg(digits_arg_id).visit(DigitsVisitor{});
    return has_braces ? fmtquill::format_to(ctx.out(), "{{{:.{}f}}}", amount.value, digits)
                      : fmtquill::format_to(ctx.out(), "{:.{}f}", amount.value, digits);
  }

  struct DigitsVisitor
  {
    int operator()(int value) const noexcept { return value; }

    template <typename T>
    int operator()(T const&) const noexcept
    {
      return 0;
    }
  };

  int digits_arg_id{-1};
  bool has_braces{false};
};

template <>
struct fmtquill::formatter<Unformattable>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  format_context::iterator format(Unformattable const&, QUILL_MAYBE_UNUSED format_context& ctx) const
  {
#if !defined(QUILL_NO_EXCEPTIONS)
    throw std::runtime_error{"a formatter failed"};
#else
    return ctx.out();
#endif
  }
};

template <>
struct quill::Codec<Request> : quill::DeferredFormatCodec<Request>
{
};

template <>
struct quill::Codec<Amount> : quill::DeferredFormatCodec<Amount>
{
};

template <>
struct quill::Codec<Unformattable> : quill::DeferredFormatCodec<Unformattable>
{
};

namespace compact_file_sink_logging_test
{
/** Logs the same statements, from the same source lines, to any logger */
void log_statements(Logger* logger)
{
  std::string const text{"dynamic text"};
  std::string const long_text(300, 'x');

  for (int i = 0; i < 3; ++i)
  {
    LOG_INFO(logger, "no arguments");
    LOG_INFO(logger, "escaped {{braces}}");
    LOG_INFO(logger, "empty [{}] [{}]", "", std::string{});
    LOG_WARNING(logger, "strings {} {} {:>14} {:?} {}", text, "literal", std::string_view{"view"}, text, long_text);

    // Numbers, the values at the ends of each way to write them, and format specs
    LOG_INFO(logger, "{} {} {} {} {}", i, -i, 7, 8, -4);
    LOG_INFO(logger, "{} {} {} {}", (std::numeric_limits<int64_t>::min)(),
             (std::numeric_limits<int64_t>::max)(), (std::numeric_limits<uint64_t>::max)(),
             (std::numeric_limits<int32_t>::min)());
    LOG_INFO(logger, "{:#x} {:08b} {:+} {:c} {:>{}} {}", 255u, 5, 42, 65, 3, 8, uint8_t{200});
    LOG_INFO(logger, "{} {} {} {} {} {} {}", 0.0, -0.0, 1.5, 101.37, -0.001, 123456.78912, 1e300);
    LOG_INFO(logger, "{:.3f} {} {} {} {}", 3.14159, 0.1f, 2.5L,
             std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN());
    LOG_INFO(logger, "{} {} {} {:d} {}", true, false, 'q', 'q', static_cast<void const*>(nullptr));

    // The backend formats these for the file
    LOG_ERROR(logger, "{} {:b} then {} width {:{}}", Request{"get", i, {"a", "b"}},
              Request{"put", i, {}}, i, 7, 6);
    LOG_INFO(logger, "{:*} then {} and {}", Amount{2.12345}, 3, Amount{1.25}, i);
    LOG_INFO(logger, "{:{}} then {} and {}", Amount{2.12345}, i, 4);
    LOG_INFO(logger, "{1} then {0:{}}", Amount{2.12345}, i);
    LOG_INFO(logger, "{} {::#x} {}", std::vector<int>{1, 2, 3}, std::vector<int>{10, 11},
             std::map<std::string, int>{{"k", 1}});
    LOG_INFO(logger, "{1} {0} {1:>5} {2}", 1, 2, std::chrono::milliseconds{15});

    // Used twice with two formats, and one that no field uses
    LOG_INFO(logger, "{0} {0:b}", Request{"twice", i, {}});
    LOG_INFO(logger, "{} unused", 1, Request{"unused", i, {}});

    // More arguments than the file has types for
    LOG_INFO(logger, "{} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {} {}", 1, 2, 3, 4, 5, 6, 7, 8,
             9, 10, 11, 12, 13, 14, 15, 16, "last");

    // Named arguments
    LOG_INFO(logger, "{user} took {ms:.2f} ms ok {ok}", text, 1.23456, true);
    LOG_INFO(logger, "{request} {brief:b} {items} {wide:>{width}}", Request{"named", i, {}},
             Request{"named", i, {}}, std::vector<int>{1, 2}, 5, 9);
    LOG_INFO(logger, "{decimal} {hex:x} {missing_name}", 2.5L, 255, "text", "unnamed");

    // Characters that are not printable
    LOG_INFO(logger, "raw {} {name}", "\x1b[31m", "tab\tbell\a");
    LOG_INFO(logger, "raw {} {}", "\x1b[31m", '\x01');

    LOG_INFO_TAGS(logger, TAGS("net", "tls"), "with tags {}", i);
    LOG_INFO_LIMIT(std::chrono::nanoseconds{0}, logger, "limited {}", i);
    LOG_INFO_LIMIT(std::chrono::nanoseconds{0}, logger, "limited without arguments");
    LOG_INFO_LIMIT(std::chrono::nanoseconds{0}, logger, "limited {name}", i);

    // Metadata that is created at run time
    LOG_DYNAMIC(logger, (i == 1) ? LogLevel::Error : LogLevel::Debug, "dynamic level {}", i);
    LOG_DYNAMIC(logger, (i == 1) ? LogLevel::Error : LogLevel::Debug, "dynamic level");
    info(logger, "function {} {}", i, text);
    info(logger, "function {name}", Request{"function", i, {}});
    error(logger, "function without arguments");

    std::string const runtime_format = "runtime " + std::to_string(i) + " {} {name}";
    QUILL_LOG_RUNTIME_METADATA_DEEP(logger, LogLevel::Info, "runtime.cpp",
                                    static_cast<uint32_t>(10 + i), "function", (i == 1) ? "#one " : "",
                                    runtime_format.c_str(), i, Request{"runtime", i, {}});

#if !defined(QUILL_NO_EXCEPTIONS)
    LOG_INFO(logger, "fails {}", Unformattable{i});
    LOG_INFO(logger, "fails {name}", Unformattable{i});
    QUILL_LOG_RUNTIME_METADATA_DEEP(logger, LogLevel::Info, "runtime.cpp", 5u, "function", "",
                                    "too few {} {}", i);
#endif

    // The context of the thread
    logger->set_mdc("request", i);
    logger->set_mdc("user", text);
    LOG_INFO(logger, "with context");
    LOG_INFO(logger, "with context {}", i);
    logger->clear_mdc();

    // Stored and written later
    LOG_BACKTRACE(logger, "backtrace {} {}", i, Request{"stored", i, {}});
    LOG_BACKTRACE(logger, "backtrace without arguments");
    backtrace(logger, "function backtrace {}", i);
    backtrace(logger, "function backtrace without arguments");
    logger->flush_backtrace();
  }

  logger->flush_log();
}

std::vector<std::string> read_as_text(std::string const& filename, PatternFormatterOptions const& options)
{
  std::vector<std::string> lines;
  PatternFormatter formatter{options};
  CompactLogReader reader{filename};

  while (LogRecord const* record = reader.next())
  {
    std::string line{formatter.format(*record)};
    line.pop_back();
    lines.push_back(line);
  }

  REQUIRE_EQ(reader.skipped_bytes(), 0);
  REQUIRE_EQ(reader.incomplete_bytes(), 0);
  return lines;
}

void require_equal(std::vector<std::string> const& lines, std::vector<std::string> const& expected_lines)
{
  for (size_t i = 0; i < lines.size() && i < expected_lines.size(); ++i)
  {
    REQUIRE_EQ(lines[i], expected_lines[i]);
  }
  REQUIRE_EQ(lines.size(), expected_lines.size());
}
} // namespace compact_file_sink_logging_test

/***/
TEST_CASE("compact_file_sink_logging")
{
  using namespace compact_file_sink_logging_test;

  static constexpr char const* text_filename = "compact_file_sink_logging.log";
  static constexpr char const* json_filename = "compact_file_sink_logging.json";
  static constexpr char const* mixed_filename = "compact_file_sink_logging_mixed.qlog";
  static constexpr char const* compact_filename = "compact_file_sink_logging.qlog";
  static constexpr char const* read_json_filename = "compact_file_sink_logging_read.json";

  BackendOptions backend_options;
  backend_options.error_notifier = [](std::string const&) {};
  backend_options.log_timestamp_ordering_grace_period = std::chrono::microseconds{0};
  Backend::start(backend_options);

  FileSinkConfig file_config;
  file_config.set_open_mode('w');

  PatternFormatterOptions const pattern{
    "%(time) [%(thread_id)] %(short_source_location) %(caller_function) %(log_level) "
    "%(log_level_short_code) %(tags)%(message)%(mdc) %(named_args)",
    "%H:%M:%S.%Qns", Timezone::GmtTime};

  auto text_sink = Frontend::create_or_get_sink<FileSink>(text_filename, file_config);
  auto json_sink = Frontend::create_or_get_sink<JsonFileSink>(json_filename, file_config);
  auto mixed_sink = Frontend::create_or_get_sink<CompactFileSink>(mixed_filename, file_config);
  auto compact_sink = Frontend::create_or_get_sink<CompactFileSink>(compact_filename, file_config);

  StepClock clock;
  Logger* mixed_logger = Frontend::create_or_get_logger(
    "compact_file_sink_logging", {mixed_sink, text_sink, json_sink}, pattern, ClockSource::custom(clock));
  Logger* compact_logger = Frontend::create_or_get_logger(
    "compact_file_sink_logging_compact", compact_sink, pattern, ClockSource::custom(clock));

  for (Logger* logger : {mixed_logger, compact_logger})
  {
    logger->set_log_level(LogLevel::TraceL3);
    logger->init_backtrace(4);
  }

  // After the time of init_backtrace()
  clock.reset();
  log_statements(mixed_logger);
  clock.reset();
  log_statements(compact_logger);

  Backend::stop();

  std::vector<std::string> const text = testing::file_contents(text_filename);
  REQUIRE_GT(text.size(), 100);
  require_equal(read_as_text(mixed_filename, pattern), text);
  require_equal(read_as_text(compact_filename, pattern), text);

  // A sink writes the records of a reader as the ones of the backend
  {
    JsonFileSink read_json_sink{read_json_filename, file_config};
    CompactLogReader reader{mixed_filename};

    while (LogRecord const* record = reader.next())
    {
      read_json_sink.write_log(*record);
    }
    read_json_sink.flush_sink(SinkFlushReason::Final);
  }

  require_equal(testing::file_contents(read_json_filename), testing::file_contents(json_filename));

  Frontend::remove_logger(mixed_logger);
  Frontend::remove_logger(compact_logger);

  for (char const* filename : {text_filename, json_filename, mixed_filename, compact_filename, read_json_filename})
  {
    testing::remove_file(filename);
  }
}
