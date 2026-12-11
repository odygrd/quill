#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Utility.h"
#include "quill/sinks/FileSink.h"

#include "quill/DirectFormatCodec.h"
#include "quill/core/Codec.h"
#include "quill/core/DynamicFormatArgStore.h"
#include "quill/core/InlinedVector.h"

#include "quill/std/Array.h"
#include "quill/std/Deque.h"
#include "quill/std/ForwardList.h"
#include "quill/std/List.h"
#include "quill/std/Vector.h"

#include "quill/std/Optional.h"
#include "quill/std/Pair.h"
#include "quill/std/Tuple.h"

#include "quill/HelperMacros.h"
#include "quill/bundled/fmt/ranges.h"
#include "quill/std/Map.h"
#include "quill/std/Set.h"
#include "quill/std/UnorderedMap.h"
#include "quill/std/UnorderedSet.h"

#include <algorithm>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

using namespace quill;

/***/
struct CustomTypeTC
{
  CustomTypeTC(int n, double s, uint32_t a) : name(n), surname(s), age(a) {}

private:
  template <typename T, typename Char, typename Enable>
  friend struct fmtquill::formatter;

  int name{};
  double surname{};
  uint32_t age{};
};

/***/
template <>
struct fmtquill::formatter<CustomTypeTC>
{
  template <typename FormatContext>
  constexpr auto parse(FormatContext& ctx)
  {
    return ctx.begin();
  }

  template <typename FormatContext>
  auto format(::CustomTypeTC const& custom_type, FormatContext& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "Name: {}, Surname: {}, Age: {}", custom_type.name,
                               custom_type.surname, custom_type.age);
  }
};

template <>
struct quill::Codec<CustomTypeTC> : quill::DirectFormatCodec<CustomTypeTC>
{
};

/***/
struct CustomTypeTCThrows
{
  CustomTypeTCThrows(int n, double s, uint32_t a) : name(n), surname(s), age(a) {}

private:
  template <typename T, typename Char, typename Enable>
  friend struct fmtquill::formatter;

  int name{};
  double surname{};
  uint32_t age{};
};

/***/
template <>
struct fmtquill::formatter<CustomTypeTCThrows>
{
  template <typename FormatContext>
  constexpr auto parse(FormatContext& ctx)
  {
    return ctx.begin();
  }

  template <typename FormatContext>
  auto format(::CustomTypeTCThrows const& custom_type, FormatContext& ctx) const
  {
    return fmtquill::format_to(ctx.out(), fmtquill::runtime("Name: {}, Surname: {}, Age: {} {}"),
                               custom_type.name, custom_type.surname, custom_type.age);
  }
};

template <>
struct quill::Codec<CustomTypeTCThrows> : quill::DirectFormatCodec<CustomTypeTCThrows>
{
};

/***/
// The formatter reads state that changes on every call. A codec that formats twice (once to size
// the record, once to encode it) would copy bytes of a different length than it reserved.
// The count lives outside the object because small arguments can reach the codec as a copy.
struct ChangingFormat
{
  uint32_t* calls;
};

template <>
struct fmtquill::formatter<ChangingFormat>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::ChangingFormat const& changing, format_context& ctx) const
  {
    ++*changing.calls;
    return fmtquill::format_to(ctx.out(), "calls={}", (*changing.calls == 1) ? 7 : 1000000);
  }
};

template <>
struct quill::Codec<ChangingFormat> : quill::DirectFormatCodec<ChangingFormat>
{
};

/***/
// Formats to more than the initial queue capacity, so the record misses the cached reservation
// and takes the slow path, which must not format the argument again.
struct LargeFormat
{
  uint32_t* calls;
};

template <>
struct fmtquill::formatter<LargeFormat>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::LargeFormat const& large, format_context& ctx) const
  {
    ++*large.calls;
    return std::fill_n(ctx.out(), 256u * 1024u, 'x');
  }
};

template <>
struct quill::Codec<LargeFormat> : quill::DirectFormatCodec<LargeFormat>
{
};

/***/
class CustomTypeCC
{
public:
  CustomTypeCC() = default;

  CustomTypeCC(std::string in_name, std::string in_surname, uint32_t in_age)
    : name(std::move(in_name)), surname(std::move(in_surname)), age(in_age)
  {
    favorite_colors.push_back("red");
    favorite_colors.push_back("blue");
    favorite_colors.push_back("green");
  }

  bool operator<(CustomTypeCC const& other) const { return this->age < other.age; }

  bool operator==(CustomTypeCC const& other) const
  {
    return this->age == other.age && this->name == other.name && this->surname == other.surname;
  }

  std::string name;
  std::string surname;
  uint32_t age{};
  std::vector<std::string> favorite_colors;
};

/***/
namespace std
{
template <>
struct hash<CustomTypeCC>
{
  std::size_t operator()(CustomTypeCC const& obj) const
  {
    return std::hash<uint32_t>()(obj.age); // Hash only the `age` member
  }
};
} // namespace std

/***/
template <>
struct fmtquill::formatter<CustomTypeCC>
{
  constexpr auto parse(format_parse_context& ctx) { return ctx.begin(); }

  auto format(::CustomTypeCC const& user, format_context& ctx) const
  {
    return fmtquill::format_to(ctx.out(), "Name: {}, Surname: {}, Age: {}, Favorite Colors: {}",
                               user.name, user.surname, user.age, user.favorite_colors);
  }
};

/***/
template <>
struct quill::Codec<CustomTypeCC> : quill::DirectFormatCodec<CustomTypeCC>
{
};

/***/
enum CustomEnum
{
  A,
  BB,
  CCC
};

/***/
std::ostream& operator<<(std::ostream& os, CustomEnum const& e)
{
  switch (e)
  {
  case CustomEnum::A:
    os << "A";
    break;
  case CustomEnum::BB:
    os << "BB";
    break;
  case CustomEnum::CCC:
    os << "CCC";
    break;
  }
  return os;
}

/***/
namespace std
{
template <>
struct hash<CustomEnum>
{
  std::size_t operator()(CustomEnum const& e) const
  {
    return std::hash<int>()(static_cast<int>(e));
  }
};
} // namespace std

QUILL_LOGGABLE_DIRECT_FORMAT(CustomEnum)

/** A template type with two parameters, whose name has a comma */
template <typename T1, typename T2>
struct LoggablePair
{
  T1 first;
  T2 second;
};

template <typename T1, typename T2>
std::ostream& operator<<(std::ostream& os, LoggablePair<T1, T2> const& pair)
{
  return os << "LoggablePair(" << pair.first << ", " << pair.second << ")";
}

QUILL_LOGGABLE_DIRECT_FORMAT(LoggablePair<int, int>)
QUILL_LOGGABLE_DEFERRED_FORMAT(LoggablePair<int, double>)

/***/
TEST_CASE("custom_type_defined_type_direct_format_logging")
{
  static constexpr char const* filename = "custom_type_defined_type_direct_format_logging.log";
  static std::string const logger_name = "logger";

  // Start the logging backend thread
  Backend::start();

  // Set writing logging to a file
  auto file_sink = Frontend::create_or_get_sink<FileSink>(
    filename,
    []()
    {
      FileSinkConfig cfg;
      cfg.set_open_mode('w');
      return cfg;
    }(),
    FileEventNotifier{});

  Logger* logger = Frontend::create_or_get_logger(
    logger_name, std::move(file_sink),
    PatternFormatterOptions{
      "%(time) [%(thread_id)] %(short_source_location:<28) LOG_%(log_level:<9) "
      "%(logger:<12) %(message)"});

  logger->set_log_level(quill::LogLevel::TraceL3);

#if !defined(QUILL_NO_EXCEPTIONS)
  {
    CustomTypeTCThrows custom_type_cct{1222, 13.12, 12};
    bool throws{false};

    try
    {
      LOG_INFO(logger, "CustomTypeTCThrows {}", custom_type_cct);
    }
    catch (std::exception const&)
    {
      throws = true;
    }

    REQUIRE(throws);
  }
#endif

  {
    uint32_t calls{0};
    ChangingFormat const changing{&calls};
    LOG_INFO(logger, "ChangingFormat {} end", changing);
    REQUIRE_EQ(calls, 1u);
  }

  {
    uint32_t calls{0};
    LargeFormat const large{&calls};
    LOG_INFO(logger, "LargeFormat {}", large);
    REQUIRE_EQ(calls, 1u);
  }

  {
    CustomTypeTC custom_type_tc{1222, 13.12, 12};
    LOG_INFO(logger, "CustomTypeTC {}", custom_type_tc);
  }

  {
    CustomTypeTC custom_type_tcar[2] = {CustomTypeTC{1222, 13.12, 12}, CustomTypeTC{1222, 13.12, 12}};
    LOG_INFO(logger, "CustomTypeTCAr {}", custom_type_tcar);
  }

  {
    std::vector<CustomTypeTC> custom_type_tc_vec;
    custom_type_tc_vec.emplace_back(CustomTypeTC{111, 1.1, 13});
    custom_type_tc_vec.emplace_back(CustomTypeTC{123, 12.1, 23});
    custom_type_tc_vec.emplace_back(CustomTypeTC{456, 13.1, 33});
    LOG_INFO(logger, "CustomTypeTC Vec {}", custom_type_tc_vec);
  }

  {
    CustomTypeCC custom_type_cc{"Super", "User", 1};
    LOG_INFO(logger, "CustomTypeCC {}", custom_type_cc);
  }

  {
    std::vector<CustomTypeCC> custom_type_cc_vec;
    custom_type_cc_vec.emplace_back(CustomTypeCC{"Super", "User", 1});
    custom_type_cc_vec.emplace_back(CustomTypeCC{"Super-Duper", "User", 12});
    custom_type_cc_vec.emplace_back(CustomTypeCC{"Another", "Name", 13});
    LOG_INFO(logger, "CustomTypeCC Vec {}", custom_type_cc_vec);
  }

  {
    std::array<CustomTypeCC, 2> custom_type_arr;
    custom_type_arr[0] = CustomTypeCC{"Super", "User", 1};
    custom_type_arr[1] = CustomTypeCC{"Super", "User", 2};
    LOG_INFO(logger, "CustomTypeCC Array {}", custom_type_arr);
  }

  {
    std::deque<CustomTypeCC> custom_type_cc_deq;
    custom_type_cc_deq.emplace_back(CustomTypeCC{"Super", "User", 1});
    custom_type_cc_deq.emplace_back(CustomTypeCC{"Super-Duper", "User", 12});
    custom_type_cc_deq.emplace_back(CustomTypeCC{"Another", "Name", 13});
    LOG_INFO(logger, "CustomTypeCC Deq {}", custom_type_cc_deq);
  }

  {
    std::forward_list<CustomTypeCC> custom_type_cc_flist;
    custom_type_cc_flist.push_front(CustomTypeCC{"Another", "Name", 13});
    custom_type_cc_flist.push_front(CustomTypeCC{"Super-Duper", "User", 12});
    custom_type_cc_flist.push_front(CustomTypeCC{"Super", "User", 1});
    LOG_INFO(logger, "CustomTypeCC FList {}", custom_type_cc_flist);
  }

  {
    std::list<CustomTypeCC> custom_type_cc_list;
    custom_type_cc_list.push_back(CustomTypeCC{"Super", "User", 1});
    custom_type_cc_list.push_back(CustomTypeCC{"Super-Duper", "User", 12});
    custom_type_cc_list.push_back(CustomTypeCC{"Another", "Name", 13});
    LOG_INFO(logger, "CustomTypeCC List {}", custom_type_cc_list);
  }

  {
    std::optional<CustomTypeCC> custom_type_opt;
    custom_type_opt = CustomTypeCC{"Super", "User", 1};
    LOG_INFO(logger, "CustomTypeCC Opt {}", custom_type_opt);
  }

  {
    auto custom_type_pair =
      std::make_pair(CustomTypeCC{"Super", "User", 1}, CustomTypeCC{"Super", "User", 2});
    LOG_INFO(logger, "CustomTypeCC Pair {}", custom_type_pair);
  }

  {
    auto custom_type_tuple =
      std::make_tuple(CustomTypeCC{"Super", "User", 1}, CustomTypeCC{"Super", "User", 2},
                      CustomTypeCC{"Super", "User", 3});
    LOG_INFO(logger, "CustomTypeCC Tuple {}", custom_type_tuple);
  }

  {
    std::map<int, CustomTypeCC> custom_type_cc_map;
    custom_type_cc_map.emplace(1, CustomTypeCC{"Another", "Name", 13});
    custom_type_cc_map.emplace(2, CustomTypeCC{"Super-Duper", "User", 12});
    LOG_INFO(logger, "CustomTypeCC Map {}", custom_type_cc_map);
  }

  {
    std::set<CustomTypeCC> custom_type_cc_set;
    custom_type_cc_set.emplace("Another", "Name", 1);
    custom_type_cc_set.emplace("Super-Duper", "User", 2);
    LOG_INFO(logger, "CustomTypeCC Set {}", custom_type_cc_set);
  }

  {
    std::unordered_map<int, CustomTypeCC> custom_type_cc_unmap;
    custom_type_cc_unmap.emplace(1, CustomTypeCC{"Another", "Name", 13});
    LOG_INFO(logger, "CustomTypeCC UnMap {}", custom_type_cc_unmap);
  }

  {
    std::unordered_set<CustomTypeCC> custom_type_cc_unset;
    custom_type_cc_unset.emplace(CustomTypeCC{"Another", "Name", 13});
    LOG_INFO(logger, "CustomTypeCC UnSet {}", custom_type_cc_unset);
  }

  {
    CustomEnum e{CustomEnum::A};
    LOG_INFO(logger, "CustomEnum_1 [{}]", e);
    e = CustomEnum::BB;
    LOG_INFO(logger, "CustomEnum_2 [{}]", e);
    e = CustomEnum::CCC;
    LOG_INFO(logger, "CustomEnum_3 [{}]", e);
  }

  {
    std::vector<CustomEnum> custom_enum_vec;
    custom_enum_vec.push_back(CustomEnum::A);
    custom_enum_vec.push_back(CustomEnum::BB);
    custom_enum_vec.push_back(CustomEnum::CCC);
    LOG_INFO(logger, "CustomEnum Vec {}", custom_enum_vec);
  }

  {
    std::array<CustomEnum, 3> custom_enum_arr;
    custom_enum_arr[0] = CustomEnum::A;
    custom_enum_arr[1] = CustomEnum::BB;
    custom_enum_arr[2] = CustomEnum::CCC;
    LOG_INFO(logger, "CustomEnum Array {}", custom_enum_arr);
  }

  {
    std::deque<CustomEnum> custom_enum_deq;
    custom_enum_deq.push_back(CustomEnum::A);
    custom_enum_deq.push_back(CustomEnum::BB);
    custom_enum_deq.push_back(CustomEnum::CCC);
    LOG_INFO(logger, "CustomEnum Deq {}", custom_enum_deq);
  }

  {
    std::list<CustomEnum> custom_enum_list;
    custom_enum_list.push_back(CustomEnum::A);
    custom_enum_list.push_back(CustomEnum::BB);
    custom_enum_list.push_back(CustomEnum::CCC);
    LOG_INFO(logger, "CustomEnum List {}", custom_enum_list);
  }

  {
    std::set<CustomEnum> custom_enum_set;
    custom_enum_set.insert(CustomEnum::A);
    custom_enum_set.insert(CustomEnum::BB);
    custom_enum_set.insert(CustomEnum::CCC);
    LOG_INFO(logger, "CustomEnum Set {}", custom_enum_set);
  }

  {
    std::unordered_set<CustomEnum> custom_enum_unset;
    custom_enum_unset.insert(CustomEnum::A);
    custom_enum_unset.insert(CustomEnum::BB);
    custom_enum_unset.insert(CustomEnum::CCC);
    LOG_INFO(logger, "CustomEnum UnSet {}", custom_enum_unset);
  }

  {
    std::map<int, CustomEnum> custom_enum_map;
    custom_enum_map.emplace(1, CustomEnum::A);
    custom_enum_map.emplace(2, CustomEnum::BB);
    custom_enum_map.emplace(3, CustomEnum::CCC);
    LOG_INFO(logger, "CustomEnum Map {}", custom_enum_map);
  }

  {
    std::unordered_map<int, CustomEnum> custom_enum_unmap;
    custom_enum_unmap.emplace(1, CustomEnum::A);
    custom_enum_unmap.emplace(2, CustomEnum::BB);
    custom_enum_unmap.emplace(3, CustomEnum::CCC);
    LOG_INFO(logger, "CustomEnum UnMap {}", custom_enum_unmap);
  }

  {
    std::vector<std::string_view> words{"direct", "format", "join"};
    LOG_INFO(logger, "JoinView {}", fmtquill::join(words, " | "));
  }

  {
    LoggablePair<int, int> direct_pair{1, 2};
    LoggablePair<int, double> deferred_pair{3, 4.5};
    LOG_INFO(logger, "LoggablePair {} {}", direct_pair, deferred_pair);
  }

  logger->flush_log();
  Frontend::remove_logger(logger);

  // Wait until the backend thread stops for test stability
  Backend::stop();

  // Read file and check
  std::vector<std::string> const file_contents = quill::testing::file_contents(filename);
  REQUIRE_EQ(file_contents.size(), 31);

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       ChangingFormat calls=7 end"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeTC Name: 1222, Surname: 13.12, Age: 12"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeTCAr [\"Name: 1222, Surname: 13.12, Age: 12\", \"Name: 1222, Surname: 13.12, Age: 12\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeTC Vec [\"Name: 111, Surname: 1.1, Age: 13\", \"Name: 123, Surname: 12.1, Age: 23\", \"Name: 456, Surname: 13.1, Age: 33\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Name: Super, Surname: User, Age: 1, Favorite Colors: [\"red\", \"blue\", \"green\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Vec [\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super-Duper, Surname: User, Age: 12, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Another, Surname: Name, Age: 13, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\""}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Array [\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super, Surname: User, Age: 2, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Deq [\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super-Duper, Surname: User, Age: 12, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Another, Surname: Name, Age: 13, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\""}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC FList [\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super-Duper, Surname: User, Age: 12, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Another, Surname: Name, Age: 13, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\""}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC List [\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super-Duper, Surname: User, Age: 12, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Another, Surname: Name, Age: 13, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\""}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Opt optional(\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\")"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Pair (\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super, Surname: User, Age: 2, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\")"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Tuple (\"Name: Super, Surname: User, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super, Surname: User, Age: 2, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super, Surname: User, Age: 3, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\")"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Map {1: \"Name: Another, Surname: Name, Age: 13, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", 2: \"Name: Super-Duper, Surname: User, Age: 12, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC Set {\"Name: Another, Surname: Name, Age: 1, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\", \"Name: Super-Duper, Surname: User, Age: 2, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\""}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC UnMap {1: \"Name: Another, Surname: Name, Age: 13, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\""}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomTypeCC UnSet {\"Name: Another, Surname: Name, Age: 13, Favorite Colors: [\\\"red\\\", \\\"blue\\\", \\\"green\\\"]\""}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum_1 [A]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum_2 [BB]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum_3 [CCC]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum Vec [\"A\", \"BB\", \"CCC\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum Array [\"A\", \"BB\", \"CCC\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum Deq [\"A\", \"BB\", \"CCC\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum List [\"A\", \"BB\", \"CCC\"]"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum Set {\"A\", \"BB\", \"CCC\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum UnSet {"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum Map {1: \"A\", 2: \"BB\", 3: \"CCC\"}"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       CustomEnum UnMap {"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       JoinView direct | format | join"}));

  REQUIRE(quill::testing::file_contains(
    file_contents, std::string{"LOG_INFO      " + logger_name + "       LoggablePair LoggablePair(1, 2) LoggablePair(3, 4.5)"}));

  REQUIRE(quill::testing::file_contains(file_contents, std::string{"1: \"A\""}));
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"2: \"BB\""}));
  REQUIRE(quill::testing::file_contains(file_contents, std::string{"3: \"CCC\""}));

  testing::remove_file(filename);
}
