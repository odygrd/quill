#include "doctest/doctest.h"

#include "misc/TestUtilities.h"

#include <cstdlib>

// Unreal Engine and Apple's <AssertMacros.h> define a function-like macro named check, Qt defines
// signals, slots and emit, cpprestsdk defines U and the C <complex.h> defines I, which can all be
// defined before an application includes Quill
#define check(expr) ((expr) ? static_cast<void>(0) : std::abort())
#define signals public
#define slots
#define emit
#define U(text) text
#if !defined(_WIN32)
  #define I (1.0f)
#endif

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"
#include "quill/std/Array.h"
#include "quill/std/Bitset.h"
#include "quill/std/Complex.h"
#include "quill/std/Deque.h"
#include "quill/std/Expected.h"
#include "quill/std/FilesystemPath.h"
#include "quill/std/ForwardList.h"
#include "quill/std/List.h"
#include "quill/std/Map.h"
#include "quill/std/Optional.h"
#include "quill/std/Pair.h"
#include "quill/std/Set.h"
#include "quill/std/Span.h"
#include "quill/std/SystemError.h"
#include "quill/std/ThreadId.h"
#include "quill/std/Tuple.h"
#include "quill/std/UnorderedMap.h"
#include "quill/std/UnorderedSet.h"
#include "quill/std/Variant.h"
#include "quill/std/Vector.h"

#include "quill/bundled/fmt/ranges.h"
#include "quill/bundled/fmt/std.h"

#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

// X11 defines macros with common names, which an application can include after Quill
#define None 0L
#define Always 2
#define Bool int
#define Status int
#define Success 0

using namespace quill;

/***/
TEST_CASE("check_macro_before_std_headers")
{
  static constexpr char const* filename = "check_macro_before_std_headers.log";
  static std::string const logger_name = "check_macro_logger";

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

  Logger* logger = Frontend::create_or_get_logger(logger_name, std::move(file_sink));

  std::vector<int> const numbers{1, 2, 3};
  std::map<std::string, int> const counts{{"requests", 7}};
  std::tuple<int, std::string> const number_and_name{4, "four"};
  std::optional<int> const maybe{5};
  std::variant<int, std::string> const either{std::string{"text"}};

  // The application's macro still works after the Quill headers
  check(numbers.size() == 3);

  LOG_INFO(logger, "containers {} {} {}", numbers, counts, number_and_name);
  LOG_INFO(logger, "wrappers {} {}", maybe, either);
  LOG_INFO(logger, "joined {}", fmtquill::format("{}", fmtquill::join(numbers, "+")));
  LOG_DYNAMIC(logger, LogLevel::Info, "dynamic {}", 1);
  LOG_BINARY(logger, "binary\n", 7);

  logger->flush_log();
  Backend::stop();

  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);

  std::string const expected_containers =
    "LOG_INFO      " + logger_name + " containers [1, 2, 3] {\"requests\": 7} (4, \"four\")";
  std::string const expected_wrappers =
    "LOG_INFO      " + logger_name + " wrappers optional(5) variant(\"text\")";
  std::string const expected_joined = "LOG_INFO      " + logger_name + " joined 1+2+3";

  REQUIRE(quill::testing::file_contains(file_contents, expected_containers));
  REQUIRE(quill::testing::file_contains(file_contents, expected_wrappers));
  REQUIRE(quill::testing::file_contains(file_contents, expected_joined));
  REQUIRE(quill::testing::file_contains(file_contents, logger_name + " dynamic 1"));
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"binary"}));

  testing::remove_file(filename);
}
