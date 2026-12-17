#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/sinks/FileSink.h"

#include "quill/DeferredFormatCodec.h"
#include "quill/MemberwiseCodec.h"
#include "quill/bundled/fmt/format.h"

#include <atomic>
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace quill;

/***/
class MoveOnlyTypeWithCounter
{
public:
  static inline std::atomic<uint32_t> move_ctor_count{0};
  static inline std::atomic<uint32_t> dtor_count{0};

  MoveOnlyTypeWithCounter() = default;
  ~MoveOnlyTypeWithCounter() { ++dtor_count; }

  explicit MoveOnlyTypeWithCounter(std::string in_value) : value(std::move(in_value)) {}

  MoveOnlyTypeWithCounter(MoveOnlyTypeWithCounter&& other) noexcept : value(std::move(other.value))
  {
    ++move_ctor_count;
  }

  MoveOnlyTypeWithCounter& operator=(MoveOnlyTypeWithCounter&&) = default;

  // Delete copy operations to make it move-only
  MoveOnlyTypeWithCounter(MoveOnlyTypeWithCounter const&) = delete;
  MoveOnlyTypeWithCounter& operator=(MoveOnlyTypeWithCounter const&) = delete;

  std::string value;
};

/***/
template <>
struct fmtquill::formatter<MoveOnlyTypeWithCounter>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::MoveOnlyTypeWithCounter const& obj, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "MoveOnly({})", obj.value);
  }
};

/***/
template <>
struct quill::Codec<MoveOnlyTypeWithCounter> : quill::DeferredFormatCodec<MoveOnlyTypeWithCounter>
{
};

/***/
class CopyOnlyTypeWithCounter
{
public:
  static inline std::atomic<uint32_t> copy_ctor_count{0};
  static inline std::atomic<uint32_t> dtor_count{0};

  CopyOnlyTypeWithCounter() = default;
  ~CopyOnlyTypeWithCounter() { ++dtor_count; }

  explicit CopyOnlyTypeWithCounter(std::string in_value) : value(in_value) {}

  CopyOnlyTypeWithCounter(CopyOnlyTypeWithCounter const& other) : value(other.value)
  {
    ++copy_ctor_count;
  }

  CopyOnlyTypeWithCounter& operator=(CopyOnlyTypeWithCounter const&) = default;

  // Delete move operations to make it copy-only
  CopyOnlyTypeWithCounter(CopyOnlyTypeWithCounter&&) = delete;
  CopyOnlyTypeWithCounter& operator=(CopyOnlyTypeWithCounter&&) = delete;

  std::string value;
};

/***/
template <>
struct fmtquill::formatter<CopyOnlyTypeWithCounter>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::CopyOnlyTypeWithCounter const& obj, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "CopyOnly({})", obj.value);
  }
};

/***/
template <>
struct quill::Codec<CopyOnlyTypeWithCounter> : quill::DeferredFormatCodec<CopyOnlyTypeWithCounter>
{
};

/***/
class MoveAndCopyTypeWithCounter
{
public:
  static inline std::atomic<uint32_t> move_ctor_count{0};
  static inline std::atomic<uint32_t> copy_ctor_count{0};
  static inline std::atomic<uint32_t> dtor_count{0};

  MoveAndCopyTypeWithCounter() = default;
  ~MoveAndCopyTypeWithCounter() { ++dtor_count; }

  explicit MoveAndCopyTypeWithCounter(std::string in_value) : value(std::move(in_value)) {}

  MoveAndCopyTypeWithCounter(MoveAndCopyTypeWithCounter&& other) noexcept
    : value(std::move(other.value))
  {
    ++move_ctor_count;
  }

  MoveAndCopyTypeWithCounter& operator=(MoveAndCopyTypeWithCounter&&) = default;

  MoveAndCopyTypeWithCounter(MoveAndCopyTypeWithCounter const& other) : value(other.value)
  {
    ++copy_ctor_count;
  }

  MoveAndCopyTypeWithCounter& operator=(MoveAndCopyTypeWithCounter const&) = default;

  std::string value;
};

/***/
template <>
struct fmtquill::formatter<MoveAndCopyTypeWithCounter>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::MoveAndCopyTypeWithCounter const& obj, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "MoveAndCopy({})", obj.value);
  }
};

/***/
template <>
struct quill::Codec<MoveAndCopyTypeWithCounter> : quill::DeferredFormatCodec<MoveAndCopyTypeWithCounter>
{
};

/***/
class TriviallyCopyableRecipeType
{
public:
  TriviallyCopyableRecipeType(int in_id, double in_price) : id(in_id), price(in_price) {}

  TriviallyCopyableRecipeType(TriviallyCopyableRecipeType const&) = default;
  TriviallyCopyableRecipeType(TriviallyCopyableRecipeType&&) = delete;

  int id;
  double price;

private:
  friend struct quill::DeferredFormatCodec<TriviallyCopyableRecipeType>;

  TriviallyCopyableRecipeType() = default;
};

static_assert(std::is_trivially_copyable_v<TriviallyCopyableRecipeType>,
              "TriviallyCopyableRecipeType must be trivially copyable");

// The documented "trivially copyable type with non-default (private) constructor + friend"
// recipe must take the memcpy fast path; the friend declaration makes the private default
// constructor accessible to the codec
static_assert(quill::DeferredFormatCodec<TriviallyCopyableRecipeType>::use_memcpy,
              "the trivially copyable private-constructor + friend recipe must use memcpy");

/***/
template <>
struct fmtquill::formatter<TriviallyCopyableRecipeType>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::TriviallyCopyableRecipeType const& obj, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "Recipe({}, {})", obj.id, obj.price);
  }
};

/***/
template <>
struct quill::Codec<TriviallyCopyableRecipeType> : quill::DeferredFormatCodec<TriviallyCopyableRecipeType>
{
};

struct CopyOnlyReading
{
  CopyOnlyReading() = default;
  CopyOnlyReading(CopyOnlyReading const&) = default;
  CopyOnlyReading(CopyOnlyReading&&) = delete;

  int value{0};
  friend int format_as(CopyOnlyReading const& reading) { return reading.value; }
};

template <>
struct quill::Codec<CopyOnlyReading> : quill::MemberwiseCodec<CopyOnlyReading, &CopyOnlyReading::value>
{
};

struct HandleValue
{
  int value;
  HandleValue* operator&() = delete;
  HandleValue const* operator&() const = delete;

  friend int format_as(HandleValue const& handle) { return handle.value; }
};

template <>
struct quill::Codec<HandleValue> : quill::DeferredFormatCodec<HandleValue>
{
};

/***/
TEST_CASE("custom_type_defined_type_deferred_format_logging_move_and_copy_semantics")
{
  static constexpr char const* filename =
    "custom_type_defined_type_deferred_format_logging_move_and_copy_semantics.log";
  static std::string const logger_name = "logger";

  Frontend::preallocate();

  // Create a file sink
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

  // Reset all counters
  MoveOnlyTypeWithCounter::move_ctor_count = 0;
  CopyOnlyTypeWithCounter::copy_ctor_count = 0;
  MoveAndCopyTypeWithCounter::move_ctor_count = 0;
  MoveAndCopyTypeWithCounter::copy_ctor_count = 0;

  // Test 1: MoveOnlyType with rvalue (std::move)
  {
    MoveOnlyTypeWithCounter move_obj{"MoveOnlyValue"};
    LOG_INFO(logger, "Test: {}", std::move(move_obj));
  }

  // Test 2: CopyOnlyType with lvalue (should copy)
  {
    CopyOnlyTypeWithCounter copy_obj{"CopyOnlyValue"};
    LOG_INFO(logger, "Test: {}", copy_obj);
  }

  // Test 3: MoveAndCopyType with lvalue (should copy to preserve object)
  {
    MoveAndCopyTypeWithCounter both_lvalue{"BothLvalue"};
    LOG_INFO(logger, "Test: {}", both_lvalue);
    // Verify object is still usable (was copied, not moved)
    REQUIRE_EQ(both_lvalue.value, "BothLvalue");
  }

  // Test 4: MoveAndCopyType with rvalue (should move)
  {
    MoveAndCopyTypeWithCounter both_rvalue{"BothRvalue"};
    LOG_INFO(logger, "Test: {}", std::move(both_rvalue));
  }

  // Test 5: the documented trivially-copyable private-constructor + friend recipe (memcpy path)
  {
    TriviallyCopyableRecipeType recipe_obj{42, 3.5};
    LOG_INFO(logger, "Test: {}", recipe_obj);
  }

  // Passing a temporary to the slow path must not require a move constructor.
  LOG_INFO(logger, "Temporary {} {}", TriviallyCopyableRecipeType{24, 5.5}, CopyOnlyReading{});

  CopyOnlyReading reading;
  reading.value = 32;
  LOG_INFO(logger, "Reading {}", reading);

  HandleValue const handle{17};
  LOG_INFO(logger, "Handle {}", handle);

  // Encode Phase Counters
  REQUIRE_EQ(MoveOnlyTypeWithCounter::move_ctor_count.load(), 1);
  REQUIRE_EQ(CopyOnlyTypeWithCounter::copy_ctor_count.load(), 1);
  REQUIRE_EQ(MoveAndCopyTypeWithCounter::copy_ctor_count.load(), 1);
  REQUIRE_EQ(MoveAndCopyTypeWithCounter::move_ctor_count.load(), 1);

  // Reset all counters
  MoveOnlyTypeWithCounter::move_ctor_count = 0;
  CopyOnlyTypeWithCounter::copy_ctor_count = 0;
  MoveAndCopyTypeWithCounter::move_ctor_count = 0;
  MoveAndCopyTypeWithCounter::copy_ctor_count = 0;

  // Start the logging backend thread
  Backend::start();

  logger->flush_log();

  // Decode Phase Counters
  // The backend formats each object where it is in the queue: it neither moves nor copies it
  REQUIRE_EQ(MoveOnlyTypeWithCounter::move_ctor_count.load(), 0);
  REQUIRE_EQ(CopyOnlyTypeWithCounter::copy_ctor_count.load(), 0);
  REQUIRE_EQ(MoveAndCopyTypeWithCounter::move_ctor_count.load(), 0);
  REQUIRE_EQ(MoveAndCopyTypeWithCounter::copy_ctor_count.load(), 0);

  // Test destruction
  MoveOnlyTypeWithCounter::move_ctor_count = 0;
  MoveOnlyTypeWithCounter::dtor_count = 0;
  {
    MoveOnlyTypeWithCounter move_obj{"MoveOnlyValue"};
    LOG_INFO(logger, "Test: {}", std::move(move_obj));
  }
  logger->flush_log();

  // Moved into the queue once. The object of the statement and the one in the queue are destroyed
  REQUIRE_EQ(MoveOnlyTypeWithCounter::move_ctor_count.load(), 1);
  REQUIRE_EQ(MoveOnlyTypeWithCounter::dtor_count.load(), 2);

  // Test destruction
  CopyOnlyTypeWithCounter::copy_ctor_count = 0;
  CopyOnlyTypeWithCounter::dtor_count = 0;
  {
    CopyOnlyTypeWithCounter copy_obj{"CopyOnlyValue"};
    LOG_INFO(logger, "Test: {}", copy_obj);
  }
  logger->flush_log();

  REQUIRE_EQ(CopyOnlyTypeWithCounter::copy_ctor_count.load(), 1);
  REQUIRE_EQ(CopyOnlyTypeWithCounter::dtor_count.load(), 2);

  // Test destruction
  MoveAndCopyTypeWithCounter::move_ctor_count = 0;
  MoveAndCopyTypeWithCounter::copy_ctor_count = 0;
  MoveAndCopyTypeWithCounter::dtor_count = 0;
  {
    MoveAndCopyTypeWithCounter both_lvalue{"BothLvalue"};
    LOG_INFO(logger, "Test: {}", both_lvalue);
    REQUIRE_EQ(both_lvalue.value, "BothLvalue");
  }
  logger->flush_log();

  REQUIRE_EQ(MoveAndCopyTypeWithCounter::move_ctor_count.load(), 0);
  REQUIRE_EQ(MoveAndCopyTypeWithCounter::copy_ctor_count.load(), 1);
  REQUIRE_EQ(MoveAndCopyTypeWithCounter::dtor_count.load(), 2);

  logger->flush_log();
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Verify the friend-accessible recipe type decoded and formatted correctly end-to-end
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE(quill::testing::file_contains(file_contents, "Test: Recipe(42, 3.5)"));

  REQUIRE(quill::testing::file_contains(file_contents, "Temporary Recipe(24, 5.5) 0"));
  REQUIRE(quill::testing::file_contains(file_contents, "Reading 32"));

  REQUIRE(quill::testing::file_contains(file_contents, "Handle 17"));

  testing::remove_file(filename);
}
