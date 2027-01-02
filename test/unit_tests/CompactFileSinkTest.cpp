#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/CompactLogReader.h"
#include "quill/backend/CompactLogFormat.h"
#include "quill/core/DynamicFormatArgStore.h"
#include "quill/core/LogLevel.h"
#include "quill/core/MacroMetadata.h"
#include "quill/core/QuillError.h"
#include "quill/sinks/CompactFileSink.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/LogRecord.h"
#include "quill/sinks/RotatingCompactFileSink.h"
#include "quill/sinks/Sink.h"

#include "quill/bundled/fmt/format.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <iterator>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(__linux__)
  #include <csignal>
  #include <sys/resource.h>
#endif

TEST_SUITE_BEGIN("CompactFileSink");

using namespace quill;

namespace
{
constexpr uint64_t first_timestamp{1'700'000'000'000'000'000};

FileSinkConfig make_config(char open_mode = 'w')
{
  FileSinkConfig config;
  config.set_open_mode(open_mode);
  return config;
}

/** The record of a log statement, with the arguments encoded as the backend encodes them */
class Record
{
public:
  template <typename... Args>
  explicit Record(MacroMetadata const& metadata, Args const&... args)
  {
    DynamicFormatArgStore store;
    (store.push_back(args), ...);

    std::string_view const format{metadata.message_format(), metadata.message_format_size()};
    detail::CompactArgsEncoder encoder;
    REQUIRE(encoder.encode(_encoded_args, metadata, format, store));

    record.log_metadata = &metadata;
    record.log_timestamp = first_timestamp;
    record.thread_id = "17";
    record.thread_name = "worker";
    record.process_id = "4242";
    record.logger_name = "root";
    record.log_level = metadata.log_level();
    record.log_level_description = "INFO";
    record.log_level_short_code = "I";
    record.encoded_args = std::string_view{_encoded_args.data(), _encoded_args.size()};
  }

  LogRecord record;

private:
  fmtquill::memory_buffer _encoded_args;
};

constexpr MacroMetadata one_field{"reader.cpp:1", "read",         "value {}",
                                  nullptr,        LogLevel::Info, MacroMetadata::Event::Log};

template <typename T>
void write_value(CompactFileSink& sink, T const& value)
{
  Record const record{one_field, value};
  sink.write_log(record.record);
}

std::string read_file(fs::path const& filename)
{
  std::ifstream file{filename, std::ios::binary};
  return std::string{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

void write_file(fs::path const& filename, std::string const& content)
{
  std::ofstream file{filename, std::ios::binary | std::ios::trunc};
  file.write(content.data(), static_cast<std::streamsize>(content.size()));
}

std::vector<std::string> read_messages(CompactLogReader& reader)
{
  std::vector<std::string> messages;

  while (LogRecord const* record = reader.next())
  {
    messages.emplace_back(record->log_message);
  }
  return messages;
}

std::vector<std::string> read_messages(fs::path const& filename)
{
  CompactLogReader reader{filename};
  return read_messages(reader);
}

/** The messages of numbers from `first` to `last` */
std::vector<std::string> numbered_messages(int first, int last)
{
  std::vector<std::string> messages;

  for (int i = first; i <= last; ++i)
  {
    messages.push_back("value " + std::to_string(i));
  }
  return messages;
}

template <typename T>
void require_round_trip(fs::path const& filename, std::vector<T> const& values)
{
  std::vector<std::string> expected_messages;

  {
    CompactFileSink sink{filename, make_config()};

    for (T const& value : values)
    {
      write_value(sink, value);
      expected_messages.push_back(fmtquill::format("value {}", value));
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(filename), expected_messages);
  testing::remove_file(filename);
}
} // namespace

/***/
TEST_CASE("integers_round_trip")
{
  std::vector<int64_t> signed_values;
  std::vector<uint64_t> unsigned_values;

  for (unsigned shift = 0; shift < 64u; ++shift)
  {
    for (uint64_t const offset : {uint64_t{0}, uint64_t{1}, ~uint64_t{0}})
    {
      uint64_t const value = (uint64_t{1} << shift) + offset;
      unsigned_values.push_back(value);
      signed_values.push_back(static_cast<int64_t>(value));
      signed_values.push_back(static_cast<int64_t>(0u - value));
    }
  }

  require_round_trip("compact_file_sink_signed.qlog", signed_values);
  require_round_trip("compact_file_sink_unsigned.qlog", unsigned_values);
}

/***/
TEST_CASE("doubles_round_trip")
{
  std::vector<double> values{0.0,
                             -0.0,
                             0.1,
                             0.3,
                             -2.5,
                             1.005,
                             99.99,
                             167772.15,
                             167772.16,
                             0.00001,
                             1e300,
                             2e7,
                             -19999999.99,
                             (std::numeric_limits<double>::max)(),
                             (std::numeric_limits<double>::min)(),
                             std::numeric_limits<double>::denorm_min(),
                             std::numeric_limits<double>::epsilon(),
                             std::numeric_limits<double>::infinity(),
                             -std::numeric_limits<double>::infinity(),
                             std::numeric_limits<double>::quiet_NaN()};

  std::mt19937_64 generator{42};

  for (int i = 0; i < 20'000; ++i)
  {
    // Any bits, and numbers with few decimal digits
    uint64_t const bits = generator();
    double value;
    std::memcpy(&value, &bits, sizeof(value));
    values.push_back(value);

    auto const integer = static_cast<int64_t>(generator() >> (generator() % 64u));
    double const scale = (i % 3 == 0) ? 100.0 : ((i % 3 == 1) ? 1000.0 : 100000.0);
    values.push_back(static_cast<double>(integer) / scale);
    values.push_back(static_cast<double>(-(integer % 100'000)) / scale);
  }

  require_round_trip("compact_file_sink_double.qlog", values);
}

/***/
TEST_CASE("strings_round_trip")
{
  std::vector<std::string> values;

  for (size_t const size : {size_t{100}, size_t{127}, size_t{128}, size_t{16383}, size_t{16384}, size_t{300'000}})
  {
    values.emplace_back(size, 'x');
  }

  for (size_t size = 0; size < 20; ++size)
  {
    values.push_back(std::string{"abcdefghijklmnopqrstuvwxyz"}.substr(0, size));
  }

  // The first bytes of a segment, also cut short, repeated and with the byte that escapes them
  std::string const magic{detail::compact_log_magic};
  std::string const magic_start{detail::compact_log_magic_start};
  values.push_back(magic_start);
  values.push_back(magic_start + magic_start + detail::compact_log_escape_byte + magic_start + "Q");
  values.push_back(magic_start.substr(0, 3) + magic + magic + magic.substr(0, 2));
  values.push_back(std::string(300'000, 'x') + magic + std::string(300'000, 'x'));
  values.push_back(magic);

  {
    CompactFileSink sink{"compact_file_sink_string.qlog", make_config()};

    for (std::string const& value : values)
    {
      write_value(sink, value);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  // The reader replaces non-printable characters unless it is told not to
  CompactLogReader reader{"compact_file_sink_string.qlog", nullptr};
  for (std::string const& value : values)
  {
    LogRecord const* const record = reader.next();
    REQUIRE(record);
    REQUIRE_EQ(std::string{record->log_message}, "value " + value);
  }
  REQUIRE_FALSE(reader.next());

  std::vector<std::string> const messages = read_messages("compact_file_sink_string.qlog");
  REQUIRE_EQ(messages.size(), values.size());
  REQUIRE_EQ(messages.back(), "value \\x00\\x0F\\x0E\rQLOG");

  testing::remove_file("compact_file_sink_string.qlog");
}

/***/
TEST_CASE("text_with_the_bytes_of_a_file")
{
  // An application can log what it has received, also another compact file
  static constexpr char const* filename = "compact_file_sink_nested.qlog";

  {
    CompactFileSink sink{filename, make_config()};
    write_value(sink, 1);
    sink.flush_sink(SinkFlushReason::Final);
  }

  std::string const file = read_file(filename);
  std::vector<std::pair<std::string, std::string>> const mdc_fields{{"body", file}};

  {
    CompactFileSink sink{filename, make_config()};

    Record argument{one_field, file};
    sink.write_log(argument.record);

    Record mdc{one_field, 2};
    mdc.record.thread_name = file;
    mdc.record.mdc = file;
    mdc.record.mdc_fields = &mdc_fields;
    sink.write_log(mdc.record);

    // A record that is stored as its message
    Record message{one_field, 3};
    message.record.encoded_args = {};
    message.record.log_message = file;
    sink.write_log(message.record);

    write_value(sink, 4);
    sink.flush_sink(SinkFlushReason::Final);
  }

  // The only segment is the one of the file itself
  REQUIRE_EQ(read_file(filename).rfind(detail::compact_log_magic), 0);

  CompactLogReader reader{filename, nullptr};
  REQUIRE_EQ(std::string{reader.next()->log_message}, "value " + file);

  LogRecord const* const record = reader.next();
  REQUIRE_EQ(std::string{record->log_message}, "value 2");
  REQUIRE_EQ(std::string{record->thread_name}, file);
  REQUIRE_EQ(std::string{record->mdc}, file);
  REQUIRE_EQ(*record->mdc_fields, mdc_fields);

  REQUIRE_EQ(read_messages(reader), std::vector<std::string>{file, "value 4"});
  REQUIRE_EQ(reader.skipped_bytes(), 0);
  REQUIRE_EQ(reader.incomplete_bytes(), 0);

  testing::remove_file(filename);
}

/***/
TEST_CASE("bytes_of_a_segment_are_escaped_anywhere_in_a_record")
{
  static constexpr char const* filename = "compact_file_sink_escaped.qlog";
  static constexpr MacroMetadata two_fields{
    "reader.cpp:2", "read", "value {} {}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  std::string const magic_start{detail::compact_log_magic_start};
  std::vector<std::string> expected_messages;

  {
    CompactFileSink sink{filename, make_config()};

    for (size_t i = 0; i < 70; ++i)
    {
      std::string const value = std::string(i, 'x') + magic_start;
      write_value(sink, value);
      expected_messages.push_back("value " + value);
    }

    // The time since the last record is the first byte, and the types of the arguments the second
    uint32_t const value_bits{0x40510D0Eu};
    float value;
    std::memcpy(&value, &value_bits, sizeof(value));

    Record const record{two_fields, 7u, value};
    sink.write_log(record.record);
    expected_messages.push_back(fmtquill::format("value 7 {}", value));

    sink.flush_sink(SinkFlushReason::Final);
  }

  std::string const file = read_file(filename);
  size_t escaped_count{0};
  size_t position = file.find(magic_start, magic_start.size());

  while (position != std::string::npos)
  {
    REQUIRE_EQ(file[position + magic_start.size()], detail::compact_log_escape_byte);
    ++escaped_count;
    position = file.find(magic_start, position + 1);
  }
  REQUIRE_EQ(escaped_count, expected_messages.size());

  CompactLogReader reader{filename, nullptr};
  REQUIRE_EQ(read_messages(reader), expected_messages);

  testing::remove_file(filename);
}

/***/
TEST_CASE("record_fields_round_trip")
{
  static constexpr char const* filename = "compact_file_sink_fields.qlog";
  static constexpr MacroMetadata other_metadata{
    "src/writer.cpp:22", "write", "size {}", "#io ", LogLevel::Warning, MacroMetadata::Event::Log};

  std::vector<std::pair<std::string, std::string>> const mdc_fields{{"request", "7"},
                                                                    {"user", "ann"}};

  {
    CompactFileSink sink{filename, make_config()};

    Record first{one_field, 1};
    sink.write_log(first.record);

    // Another statement, thread, logger and context, at an earlier time
    Record second{other_metadata, 2};
    second.record.log_timestamp = first_timestamp - 5'000;
    second.record.thread_id = "18";
    second.record.thread_name = "";
    second.record.logger_name = "other";
    second.record.log_level_description = "WARNING";
    second.record.log_level_short_code = "W";
    second.record.mdc = " [request: 7, user: ann]";
    second.record.mdc_fields = &mdc_fields;
    sink.write_log(second.record);

    // The first ones again
    first.record.log_timestamp = first_timestamp + 1;
    sink.write_log(first.record);
    sink.flush_sink(SinkFlushReason::Final);
  }

  CompactLogReader reader{filename};

  for (uint64_t const timestamp : {first_timestamp, first_timestamp - 5'000, first_timestamp + 1})
  {
    LogRecord const* const record = reader.next();
    REQUIRE(record);
    REQUIRE_EQ(record->log_timestamp, timestamp);
    REQUIRE_EQ(std::string{record->process_id}, "4242");

    if (timestamp >= first_timestamp)
    {
      REQUIRE_EQ(std::string{record->thread_id}, "17");
      REQUIRE_EQ(std::string{record->thread_name}, "worker");
      REQUIRE_EQ(std::string{record->logger_name}, "root");
      REQUIRE_EQ(std::string{record->log_metadata->source_location()}, "reader.cpp:1");
      REQUIRE_EQ(record->log_level, LogLevel::Info);
      REQUIRE_FALSE(record->log_metadata->tags());
      REQUIRE_FALSE(record->mdc_fields);
      continue;
    }

    REQUIRE_EQ(std::string{record->thread_id}, "18");
    REQUIRE(record->thread_name.empty());
    REQUIRE_EQ(std::string{record->logger_name}, "other");
    REQUIRE_EQ(std::string{record->log_level_description}, "WARNING");
    REQUIRE_EQ(std::string{record->log_level_short_code}, "W");
    REQUIRE_EQ(record->log_level, LogLevel::Warning);
    REQUIRE_EQ(std::string{record->log_message}, "size 2");
    REQUIRE_EQ(std::string{record->log_metadata->short_source_location()}, "writer.cpp:22");
    REQUIRE_EQ(std::string{record->log_metadata->line()}, "22");
    REQUIRE_EQ(std::string{record->log_metadata->caller_function()}, "write");
    REQUIRE_EQ(std::string{record->log_metadata->tags()}, "#io ");
    REQUIRE_EQ(std::string{record->mdc}, " [request: 7, user: ann]");
    REQUIRE(record->mdc_fields);
    REQUIRE_EQ(*record->mdc_fields, mdc_fields);
  }

  REQUIRE_FALSE(reader.next());
  testing::remove_file(filename);
}

/***/
TEST_CASE("occurrence_count_that_is_not_an_integer")
{
  // Only a damaged file has such a count, as Quill writes an integer
  static constexpr char const* filename = "compact_file_sink_occurrence_count.qlog";
  static constexpr MacroMetadata rate_limited{
    "reader.cpp:1", "read", "{value}", nullptr, LogLevel::Info, MacroMetadata::Event::Log, true};

  {
    CompactFileSink sink{filename, make_config()};
    Record const record{rate_limited, 1.5, 2.5};
    sink.write_log(record.record);
    sink.write_log(record.record);
    sink.flush_sink(SinkFlushReason::Final);
  }

  std::vector<std::pair<std::string, std::string>> const named_args{{"value", "1.5"},
                                                                    {"occurred", "2.5"}};
  CompactLogReader reader{filename};

  for (int i = 0; i < 2; ++i)
  {
    LogRecord const* const record = reader.next();
    REQUIRE(record);
    REQUIRE_EQ(std::string{record->log_message}, "1.5 (2.5x)");
    REQUIRE(record->named_args);
    REQUIRE_EQ(*record->named_args, named_args);
  }

  REQUIRE_FALSE(reader.next());
  testing::remove_file(filename);
}

/***/
TEST_CASE("record_without_a_thread_id_and_a_logger_name")
{
  // As a sink of the user can write it, e.g. a summary of other records
  static constexpr char const* filename = "compact_file_sink_no_thread.qlog";

  {
    CompactFileSink sink{filename, make_config()};
    Record record{one_field, 1};
    record.record.thread_id = std::string_view{};
    record.record.logger_name = std::string_view{};
    sink.write_log(record.record);
    write_value(sink, 2);
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(filename), numbered_messages(1, 2));

  testing::remove_file(filename);
}

/***/
TEST_CASE("mdc_fields_with_the_same_text_are_different")
{
  static constexpr char const* filename = "compact_file_sink_mdc.qlog";
  using MdcFields = std::vector<std::pair<std::string, std::string>>;

  std::vector<MdcFields> const contexts{{{"path", "/a, user: ann"}, {"user", "bob"}},
                                        {{"path", "/a"}, {"user", "ann, user: bob"}},
                                        {{"path", "/a, user: ann"}, {"user", "bob"}}};

  {
    CompactFileSink sink{filename, make_config()};

    for (MdcFields const& mdc_fields : contexts)
    {
      Record record{one_field, 1};
      record.record.mdc = " [path: /a, user: ann, user: bob]";
      record.record.mdc_fields = &mdc_fields;
      sink.write_log(record.record);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  CompactLogReader reader{filename};

  for (MdcFields const& mdc_fields : contexts)
  {
    LogRecord const* const record = reader.next();
    REQUIRE(record);
    REQUIRE(record->mdc_fields);
    REQUIRE_EQ(*record->mdc_fields, mdc_fields);
  }
  REQUIRE_FALSE(reader.next());

  testing::remove_file(filename);
}

/***/
TEST_CASE("mdc_with_a_new_value_for_each_record")
{
  static constexpr char const* filename = "compact_file_sink_mdc_values.qlog";
  static constexpr int record_count{5000};

  // Every second record has the same value
  auto const get_mdc = [](int i) { return " [request: " + std::to_string(i % 2 == 0 ? i : 1) + "]"; };

  {
    CompactFileSink sink{filename, make_config()};

    for (int i = 0; i < record_count; ++i)
    {
      std::string const mdc = get_mdc(i);
      Record record{one_field, i};
      record.record.mdc = mdc;
      sink.write_log(record.record);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  CompactLogReader reader{filename};

  for (int i = 0; i < record_count; ++i)
  {
    LogRecord const* const record = reader.next();
    REQUIRE(record);
    REQUIRE_EQ(std::string{record->mdc}, get_mdc(i));
  }
  REQUIRE_FALSE(reader.next());

  testing::remove_file(filename);
}

/***/
TEST_CASE("threads_whose_names_differ_in_one_character")
{
  static constexpr char const* filename = "compact_file_sink_similar_threads.qlog";
  std::vector<std::string> names;

  for (size_t size = 1; size <= 20; ++size)
  {
    for (size_t position = 0; position < size; ++position)
    {
      names.emplace_back(size, 'a');
      names.emplace_back(size, 'a');
      names.back()[position] = 'b';
    }
  }

  {
    CompactFileSink sink{filename, make_config()};
    Record record{one_field, 1};

    for (std::string const& name : names)
    {
      record.record.thread_name = name;
      sink.write_log(record.record);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  CompactLogReader reader{filename};

  for (std::string const& name : names)
  {
    LogRecord const* const record = reader.next();
    REQUIRE(record);
    REQUIRE_EQ(std::string{record->thread_name}, name);
  }

  testing::remove_file(filename);
}

/***/
TEST_CASE("metadata_at_a_reused_address")
{
  static constexpr char const* filename = "compact_file_sink_reused_address.qlog";
  static constexpr MacroMetadata other_metadata{
    "reader.cpp:2", "read", "other {}", nullptr, LogLevel::Info, MacroMetadata::Event::Log};

  {
    CompactFileSink sink{filename, make_config()};

    // The metadata of a macro-free call is another one for each record
    MacroMetadata metadata{one_field};
    metadata.set_temporary();
    sink.write_log(Record{metadata, 1}.record);
    metadata = other_metadata;
    metadata.set_temporary();
    sink.write_log(Record{metadata, 2}.record);
    metadata = one_field;
    metadata.set_temporary();
    sink.write_log(Record{metadata, 3}.record);

    // The one of a macro can only be another one after a flush, when its library was unloaded
    MacroMetadata macro_metadata{one_field};
    sink.write_log(Record{macro_metadata, 4}.record);
    sink.flush_sink(SinkFlushReason::Explicit);
    macro_metadata = other_metadata;
    sink.write_log(Record{macro_metadata, 5}.record);
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(filename),
             std::vector<std::string>{"value 1", "other 2", "value 3", "value 4", "other 5"});

  testing::remove_file(filename);
}

/***/
TEST_CASE("more_statements_than_the_sink_remembers")
{
  static constexpr char const* filename = "compact_file_sink_many_statements.qlog";
  static constexpr size_t statement_count{5000};

  std::vector<std::string> formats;
  std::vector<MacroMetadata> statements;
  formats.reserve(statement_count);
  statements.reserve(statement_count);

  for (size_t i = 0; i < statement_count; ++i)
  {
    formats.push_back("statement " + std::to_string(i) + " value {}");
    statements.emplace_back("reader.cpp:4", "read", formats.back().c_str(), nullptr, LogLevel::Info,
                            MacroMetadata::Event::Log);
  }

  std::vector<std::string> expected_messages;

  {
    CompactFileSink sink{filename, make_config()};

    // Each statement logs again after others with the same place in the table of the sink
    for (size_t i = 0; i < 4 * statement_count; ++i)
    {
      size_t const statement = (i * 7) % statement_count;
      sink.write_log(Record{statements[statement], i}.record);
      expected_messages.push_back("statement " + std::to_string(statement) + " value " + std::to_string(i));
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(filename), expected_messages);
  testing::remove_file(filename);
}

/***/
TEST_CASE("log_level_names_of_a_backend_that_starts_again")
{
  static constexpr char const* filename = "compact_file_sink_level_names.qlog";

  {
    CompactFileSink sink{filename, make_config()};
    Record record{one_field, 1};
    sink.write_log(record.record);
    sink.flush_sink(SinkFlushReason::Final);

    record.record.log_level_description = "NOTICE";
    record.record.log_level_short_code = "N";
    sink.write_log(record.record);
    sink.flush_sink(SinkFlushReason::Final);
  }

  CompactLogReader reader{filename};

  for (std::string const& name : {std::string{"INFO"}, std::string{"NOTICE"}})
  {
    LogRecord const* const record = reader.next();
    REQUIRE(record);
    REQUIRE_EQ(std::string{record->log_level_description}, name);
    REQUIRE_EQ(std::string{record->log_level_short_code}, name.substr(0, 1));
  }
  REQUIRE_FALSE(reader.next());

  testing::remove_file(filename);
}

/***/
TEST_CASE("message_of_a_literal_statement_that_was_changed")
{
  static constexpr char const* filename = "compact_file_sink_changed.qlog";
  static constexpr MacroMetadata literal{"reader.cpp:3", "read",         "ready",
                                         nullptr,        LogLevel::Info, MacroMetadata::Event::Log};

  {
    CompactFileSink sink{filename, make_config()};
    Record record{literal};
    record.record.encoded_args = std::string_view{};
    record.record.log_message = "ready";
    sink.write_log(record.record);

    record.record.log_message = "service is ready";
    sink.write_log(record.record);
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(filename), std::vector<std::string>{"ready", "service is ready"});
  testing::remove_file(filename);
}

/***/
TEST_CASE("rotation_that_fails_and_drops_records")
{
#if defined(__linux__) && !defined(QUILL_NO_EXCEPTIONS)
  static constexpr char const* filename = "compact_file_sink_failed_rotation.qlog";
  static constexpr uint64_t minute_ns{60'000'000'000};

  {
    RotatingFileSinkConfig config;
    config.set_open_mode('w');
    config.set_rotation_frequency_and_interval('M', 1);
    RotatingCompactFileSink sink{
      filename, config, FileEventNotifier{},
      std::chrono::system_clock::time_point{std::chrono::duration_cast<std::chrono::system_clock::duration>(
        std::chrono::nanoseconds{first_timestamp})}};

    Record record{one_field, 1};
    sink.write_log(record.record);
    sink.flush_sink(SinkFlushReason::Explicit);

    // The file has no room for this record, nor for its thread
    record.record.thread_id = "18";
    record.record.log_timestamp = first_timestamp + 20;
    sink.write_log(record.record);

    rlimit previous_limit{};
    REQUIRE_EQ(::getrlimit(RLIMIT_FSIZE, &previous_limit), 0);
    auto* const previous_handler = std::signal(SIGXFSZ, SIG_IGN);
    rlimit limit = previous_limit;
    limit.rlim_cur = static_cast<rlim_t>(fs::file_size(filename));
    REQUIRE_EQ(::setrlimit(RLIMIT_FSIZE, &limit), 0);

    record.record.log_timestamp = first_timestamp + minute_ns;
    REQUIRE_THROWS_AS(sink.write_log(record.record), QuillError);

    ::setrlimit(RLIMIT_FSIZE, &previous_limit);
    std::signal(SIGXFSZ, previous_handler);

    // From before the rotation time, so it is written to the same file
    record.record.log_timestamp = first_timestamp + 30;
    sink.write_log(record.record);
    sink.flush_sink(SinkFlushReason::Final);
  }

  CompactLogReader reader{filename};
  LogRecord const* record = reader.next();
  REQUIRE(record);
  REQUIRE_EQ(std::string{record->thread_id}, "17");
  REQUIRE_EQ(record->log_timestamp, first_timestamp);

  record = reader.next();
  REQUIRE(record);
  REQUIRE_EQ(std::string{record->thread_id}, "18");
  REQUIRE_EQ(record->log_timestamp, first_timestamp + 30);
  REQUIRE_FALSE(reader.next());
  REQUIRE_EQ(reader.skipped_bytes(), 0);

  testing::remove_file(filename);
#endif
}

/***/
TEST_CASE("rotation_by_size_fills_the_file")
{
  static constexpr char const* filename = "compact_file_sink_size.qlog";
  static constexpr char const* rotated_filename = "compact_file_sink_size.1.qlog";
  std::string const value(1000, 'x');

  // The size of a file with ten records
  {
    CompactFileSink sink{filename, make_config()};

    for (int i = 0; i < 10; ++i)
    {
      write_value(sink, value);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  // The estimate of a record has a few bytes more than most records need
  RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_rotation_max_file_size(static_cast<size_t>(fs::file_size(filename)) + 16);

  {
    RotatingCompactFileSink sink{filename, config, FileEventNotifier{}, std::chrono::system_clock::now()};

    for (int i = 0; i < 11; ++i)
    {
      write_value(sink, value);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(rotated_filename).size(), 10);
  REQUIRE_EQ(read_messages(filename).size(), 1);

  testing::remove_file(filename);
  testing::remove_file(rotated_filename);
}

/***/
TEST_CASE("read_a_file_that_is_cut_short")
{
  static constexpr char const* filename = "compact_file_sink_cut.qlog";
  static constexpr char const* cut_filename = "compact_file_sink_cut_copy.qlog";

  {
    CompactFileSink sink{filename, make_config()};

    for (int i = 1; i <= 3; ++i)
    {
      write_value(sink, i);
      write_value(sink, std::string(20, 'x'));
      write_value(sink, 1.0 / i);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  std::string const content = read_file(filename);
  std::vector<std::string> const messages = read_messages(filename);
  REQUIRE_EQ(messages.size(), 9);

  size_t previous_count{0};

  for (size_t size = 0; size <= content.size(); ++size)
  {
    write_file(cut_filename, content.substr(0, size));
    CompactLogReader reader{cut_filename};
    std::vector<std::string> const cut_messages = read_messages(reader);

    // Every record that is complete, and no other
    REQUIRE_LE(cut_messages.size(), messages.size());
    REQUIRE_EQ(cut_messages,
               std::vector<std::string>(
                 messages.begin(), messages.begin() + static_cast<std::ptrdiff_t>(cut_messages.size())));
    REQUIRE_GE(cut_messages.size(), previous_count);
    REQUIRE_LE(cut_messages.size(), previous_count + 1);
    REQUIRE_EQ(reader.skipped_bytes(), 0);
    REQUIRE_LT(reader.incomplete_bytes(), content.size());
    previous_count = cut_messages.size();

    if (size == content.size())
    {
      REQUIRE_EQ(cut_messages, messages);
      REQUIRE_EQ(reader.incomplete_bytes(), 0);
    }
  }

  testing::remove_file(filename);
  testing::remove_file(cut_filename);
}

/***/
TEST_CASE("read_a_file_that_ends_with_zeros")
{
  // As some file systems leave a file after a power cut
  static constexpr char const* filename = "compact_file_sink_zeros.qlog";

  {
    CompactFileSink sink{filename, make_config()};

    for (int i = 1; i <= 3; ++i)
    {
      write_value(sink, i * 1000);
      write_value(sink, std::string(20, 'x'));
      write_value(sink, 1.0 / i);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  std::string const content = read_file(filename);
  std::vector<std::string> const messages = read_messages(filename);
  REQUIRE_EQ(messages.size(), 9);

  for (size_t size = detail::compact_segment_header_size; size <= content.size(); ++size)
  {
    write_file(filename, content.substr(0, size));
    std::vector<std::string> expected_messages = read_messages(filename);

    write_file(filename, content.substr(0, size) + std::string(500, '\0'));
    REQUIRE_EQ(read_messages(filename), expected_messages);

    // The application starts again
    {
      CompactFileSink sink{filename, make_config('a')};
      write_value(sink, 1);
      write_value(sink, 2);
      sink.flush_sink(SinkFlushReason::Final);
    }

    expected_messages.insert(expected_messages.end(), {"value 1", "value 2"});
    REQUIRE_EQ(read_messages(filename), expected_messages);
  }

  testing::remove_file(filename);
}

/***/
TEST_CASE("append_to_a_file_that_is_cut_short")
{
  static constexpr char const* filename = "compact_file_sink_append.qlog";

  {
    CompactFileSink sink{filename, make_config()};
    for (int i = 1; i <= 5; ++i)
    {
      write_value(sink, i);
    }
    write_value(sink, std::string(50, 'x'));
    sink.flush_sink(SinkFlushReason::Final);
  }

  std::string const content = read_file(filename);

  for (size_t size = 0; size <= content.size(); ++size)
  {
    write_file(filename, content.substr(0, size));

    CompactLogReader cut_reader{filename};
    std::vector<std::string> expected_messages = read_messages(cut_reader);

    {
      CompactFileSink sink{filename, make_config('a')};
      for (int i = 6; i <= 9; ++i)
      {
        write_value(sink, i);
        expected_messages.push_back("value " + std::to_string(i));
      }
      sink.flush_sink(SinkFlushReason::Final);
    }

    CompactLogReader reader{filename};
    REQUIRE_EQ(read_messages(reader), expected_messages);
    REQUIRE_EQ(reader.skipped_bytes(), cut_reader.incomplete_bytes());
    REQUIRE_EQ(reader.incomplete_bytes(), 0);
  }

  testing::remove_file(filename);
}

/***/
TEST_CASE("append_where_the_reader_stops_reading")
{
  static constexpr char const* filename = "compact_file_sink_append_large.qlog";
  static constexpr size_t read_size{1024 * 1024};

  // The reader reads 1 MiB at first, which ends in the header of the second segment
  size_t text_size{read_size - 100};
  size_t file_size{0};

  while (file_size != read_size - 10)
  {
    text_size += (file_size == 0) ? 0 : (read_size - 10 - file_size);
    CompactFileSink sink{filename, make_config()};
    write_value(sink, std::string(text_size, 'x'));
    sink.flush_sink(SinkFlushReason::Final);
    file_size = read_file(filename).size();
  }

  write_file(filename, read_file(filename).substr(0, file_size - 1));

  {
    CompactFileSink sink{filename, make_config('a')};
    write_value(sink, 1);
    write_value(sink, 2);
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(filename), numbered_messages(1, 2));

  testing::remove_file(filename);
}

/***/
TEST_CASE("write_the_records_of_a_reader")
{
  static constexpr char const* filename = "compact_file_sink_original.qlog";
  static constexpr char const* copy_filename = "compact_file_sink_copy.qlog";
  static constexpr MacroMetadata before{"before.cpp:1", "before",       "before",
                                        nullptr,        LogLevel::Info, MacroMetadata::Event::Log};
  static constexpr MacroMetadata after{"after.cpp:2", "after",        "after",
                                       nullptr,       LogLevel::Info, MacroMetadata::Event::Log};

  // Two segments. A reader has the statements of the second one where it had the ones of the first
  for (MacroMetadata const* metadata : {&before, &after})
  {
    CompactFileSink sink{filename, make_config(metadata == &before ? 'w' : 'a')};
    Record record{*metadata};
    record.record.encoded_args = std::string_view{};
    record.record.log_message = metadata->message_format();
    sink.write_log(record.record);
    sink.flush_sink(SinkFlushReason::Final);
  }

  {
    CompactLogReader reader{filename};
    CompactFileSink sink{copy_filename, make_config()};

    while (LogRecord const* record = reader.next())
    {
      sink.write_log(*record);
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  REQUIRE_EQ(read_messages(copy_filename), std::vector<std::string>{"before", "after"});

  testing::remove_file(filename);
  testing::remove_file(copy_filename);
}

/***/
TEST_CASE("read_a_file_with_damaged_bytes")
{
#if defined(QUILL_NO_EXCEPTIONS)
  // A damaged format string ends the program
  return;
#else
  static constexpr char const* filename = "compact_file_sink_damaged.qlog";
  size_t first_segment_size{0};

  for (int segment = 0; segment < 2; ++segment)
  {
    CompactFileSink sink{filename, make_config(segment == 0 ? 'w' : 'a')};

    for (int i = 1; i <= 3; ++i)
    {
      write_value(sink, i);
      write_value(sink, "text");
      write_value(sink, 0.25);
    }
    sink.flush_sink(SinkFlushReason::Final);
    first_segment_size = (segment == 0) ? read_file(filename).size() : first_segment_size;
  }

  std::string const content = read_file(filename);
  std::vector<std::string> const messages = read_messages(filename);
  REQUIRE_EQ(messages.size(), 18);
  std::vector<std::string> const last_messages(messages.begin() + 9, messages.end());

  for (size_t position = 0; position < content.size(); ++position)
  {
    for (unsigned const mask : {0x01u, 0x80u, 0xFFu})
    {
      std::string damaged_content{content};
      damaged_content[position] = static_cast<char>(static_cast<unsigned char>(content[position]) ^ mask);
      write_file(filename, damaged_content);

      std::vector<std::string> read;
      bool is_other_version{false};

      try
      {
        read = read_messages(filename);
      }
      catch (QuillError const&)
      {
        is_other_version = true;
      }

      bool const is_version_byte = (position % first_segment_size) == detail::compact_log_magic.size();
      REQUIRE_EQ(is_other_version, is_version_byte);

      // The second segment does not depend on the first one
      if (position < first_segment_size && !is_other_version)
      {
        REQUIRE_GE(read.size(), last_messages.size());
        REQUIRE_EQ(std::vector<std::string>(read.end() - 9, read.end()), last_messages);
      }
    }
  }

  testing::remove_file(filename);
#endif
}

/***/
TEST_CASE("large_files_have_several_segments")
{
  static constexpr char const* filename = "compact_file_sink_segments.qlog";
  static constexpr int record_count{100};
  std::string const text(200'000, 'x');

  {
    CompactFileSink sink{filename, make_config()};
    for (int i = 0; i < record_count; ++i)
    {
      write_value(sink, text + std::to_string(i));
    }
    sink.flush_sink(SinkFlushReason::Final);
  }

  CompactLogReader reader{filename};
  std::vector<std::string> const messages = read_messages(reader);
  REQUIRE_EQ(messages.size(), record_count);
  REQUIRE_EQ(messages.back(), "value " + text + std::to_string(record_count - 1));

  // The records from the first segment after a position in the file
  REQUIRE(reader.seek(1));
  size_t const second_segment_count = read_messages(reader).size();
  REQUIRE_GT(second_segment_count, 40);
  REQUIRE_LT(second_segment_count, record_count);

  REQUIRE(reader.seek(12'000'000));
  std::vector<std::string> const last_messages = read_messages(reader);
  REQUIRE_LT(last_messages.size(), second_segment_count);
  REQUIRE_EQ(last_messages.back(), messages.back());

  REQUIRE_FALSE(reader.seek(19'000'000));
  REQUIRE_FALSE(reader.next());

  REQUIRE(reader.seek(0));
  REQUIRE_EQ(read_messages(reader).size(), record_count);
  REQUIRE_EQ(reader.skipped_bytes(), 0);

  // The end of the file, in another file and as appended bytes
  std::string const end_of_file = read_file(filename).substr(12'000'000);

  CompactLogReader appended_reader;
  appended_reader.append(end_of_file);
  REQUIRE_EQ(read_messages(appended_reader), last_messages);

  write_file(filename, end_of_file);
  REQUIRE_EQ(read_messages(filename), last_messages);

  testing::remove_file(filename);
}

/***/
TEST_CASE("read_appended_bytes")
{
  static constexpr char const* filename = "compact_file_sink_appended_bytes.qlog";

  auto const make_file = [](int first, int last)
  {
    CompactFileSink sink{filename, make_config()};
    for (int i = first; i <= last; ++i)
    {
      write_value(sink, i);
    }
    sink.flush_sink(SinkFlushReason::Final);
    return read_file(filename);
  };

  std::string const first_file = make_file(1, 5);
  std::string const second_file = make_file(6, 9);
  testing::remove_file(filename);

  // The parts can have any size, and the bytes can be of several files
  CompactLogReader reader;
  std::vector<std::string> messages;

  for (char const byte : first_file + second_file)
  {
    reader.append(std::string_view{&byte, 1});

    for (std::string const& message : read_messages(reader))
    {
      messages.push_back(message);
    }
  }

  REQUIRE_EQ(messages, numbered_messages(1, 9));
  REQUIRE_EQ(reader.skipped_bytes(), 0);
  REQUIRE_EQ(reader.incomplete_bytes(), 0);

  // There is no file to seek in or to open again
  REQUIRE_FALSE(reader.seek(0));
  REQUIRE_FALSE(reader.reopen_if_replaced());

  // The first file is cut short in its last record
  CompactLogReader cut_reader;
  cut_reader.append(first_file.substr(0, first_file.size() - 1) + second_file);
  std::vector<std::string> expected_messages = numbered_messages(1, 4);

  for (std::string const& message : numbered_messages(6, 9))
  {
    expected_messages.push_back(message);
  }

  REQUIRE_EQ(read_messages(cut_reader), expected_messages);
  REQUIRE_GT(cut_reader.skipped_bytes(), 0);
}

/***/
TEST_CASE("follow_a_file_that_is_rotated")
{
  static constexpr char const* filename = "compact_file_sink_follow.qlog";

  RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_rotation_max_file_size(1024);

  RotatingCompactFileSink sink{filename, config, FileEventNotifier{}, std::chrono::system_clock::now()};
  CompactLogReader reader{filename};
  REQUIRE_FALSE(reader.next());

  std::vector<std::string> messages;
  size_t reopened_count{0};

  for (int i = 1; i <= 2000; ++i)
  {
    write_value(sink, i);
    sink.flush_sink(SinkFlushReason::Periodic);

    if (i % 7 != 0 && i != 2000)
    {
      continue;
    }

    for (;;)
    {
      for (std::string& message : read_messages(reader))
      {
        messages.push_back(std::move(message));
      }

      if (!reader.reopen_if_replaced())
      {
        break;
      }
      ++reopened_count;
    }
  }

  REQUIRE_EQ(messages, numbered_messages(1, 2000));
  REQUIRE_GT(reopened_count, 3);

  // Each file is complete on its own
  std::vector<std::string> const rotated_messages =
    read_messages("compact_file_sink_follow.1.qlog");
  REQUIRE_GT(rotated_messages.size(), 100);

  testing::remove_file(filename);
  for (size_t i = 1; i <= reopened_count; ++i)
  {
    testing::remove_file("compact_file_sink_follow." + std::to_string(i) + ".qlog");
  }
}

/***/
TEST_CASE("read_a_file_of_version_1")
{
  // Files are kept, so these bytes must stay readable. A change that fails here needs a new version
  // of the format, and the reader both
  // clang-format off
  static constexpr char content[] =
    // The magic, version 1, the time of creation and the first timestamp
    "\x00\x0f\x0e\x0d" "QLOG" "\x01" "\xeb\xaa\x7f\x15\x63\x55\xf5\x18" "\x00\x00\x2a\x36\xfe\x9c\x97\x17"
    // Site 0, Info: signed, unsigned, bool, char, float, double, double
    "\x01\x3d\x04\x00" "\x07\x00\x01\x02\x03\x04\x05\x05" "\x10" "src/cache.cpp:12" "\x04" "load" "\x14" "{} {} {} {} {} {} {}" "\x00" "\x04" "INFO" "\x01" "I"
    // Context 0, without an MDC
    "\x02\x16" "\x02" "17" "\x06" "worker" "\x04" "4242" "\x04" "root" "\x00\x00"
    // Record of site 0: 4 bits for each argument, then -300, 70000, q, 0.5, 1.25 and 1 / 3
    "\x10\x00" "\x32\x01\x20\x08" "\x57\x02" "\x70\x11\x01" "q" "\x00\x00\x00\x3f" "\xf4\x3f" "\x55\x55\x55\x55\x55\x55\xd5\x3f"
    // Site 1, Warning: string, double
    "\x01\x44\x06\x00" "\x02\x06\x05" "\x10" "src/cache.cpp:20" "\x05" "store" "\x17" "{user} took {ms:.2f} ms" "\x05" "#net " "\x07" "WARNING" "\x01" "W"
    // Record of site 1, 1500 ns later: ada and 1234567 / 1000
    "\x11\xdc\x0b" "\xc3" "ada" "\x0e\xad\x25"
    // Site 2, TraceL3: string, text, signed
    "\x01\x38\x00\x00" "\x03\x06\x08\x00" "\x10" "src/cache.cpp:31" "\x05" "evict" "\x0d" "{:>8}|{}|{:x}" "\x00" "\x08" "TRACE_L3" "\x02" "T3"
    // Context 1, with one MDC field
    "\x02\x2d" "\x02" "17" "\x06" "worker" "\x04" "4242" "\x04" "root" "\x0c" " request: 42" "\x01" "\x07" "request" "\x02" "42"
    // The time goes back 500 ns, and the record of site 2
    "\x04" "\x12\xf4\x03" "\x53\x02" "key" "tag#7" "\xfe\x01"
    // Site 3, Critical, without arguments
    "\x01\x32\x08\x00" "\x00" "\x10" "src/cache.cpp:40" "\x05" "close" "\x0b" "closed {{}}" "\x00" "\x08" "CRITICAL" "\x01" "C"
    // Context 0 again, and the record of site 3
    "\x03\x00" "\x13\xe8\x07"
    // Site 4, Error: the records have their message
    "\x01\x30\x07\x02" "\x00" "\x10" "src/cache.cpp:44" "\x05" "close" "\x0c" "{count} left" "\x00" "\x05" "ERROR" "\x01" "E"
    // Record of site 4: the message, one named argument, which JSON can have without quotes
    "\x14\xe8\x07" "\x06" "3 left" "\x01" "\x05" "count" "\x01" "3" "\x01"
    // Record of site 1, escaped as the string is the first 4 bytes of the magic, with a byte after them
    "\x05\x0a" "\x11\xe8\x07" "\x14" "\x00\x0f\x0e\x0d" "\x01" "\x40"
    // The same 1000 ns before it: the escaped entry has both, that the time goes back and the record
    "\x05\x0b" "\x04\x11\xe8\x07" "\x14" "\x00\x0f\x0e\x0d" "\x01" "\x40"
    // Site 5, Backtrace, rate limited: 6 doubles, pointer, number as text, and the occurrence count
    "\x01\x49\x09\x01" "\x09\x05\x05\x05\x05\x05\x05\x07\x09\x01" "\x10" "src/cache.cpp:50" "\x05" "stats" "\x17" "{} {} {} {} {} {} {} {}" "\x00" "\x09" "BACKTRACE" "\x02" "BT"
    // Record of site 5. The doubles have the other forms of compact_decimals, in their order
    "\x15\x00" "\xa9\xdb\xfe\x32\x0d" "\x12\x01" "\x42\x0d\x03" "\x02\x2d\x31\x01" "\x02\x2d\x31\x01" "\x72\x60\x00" "\x02\x2d\x31\x01" "\x34\x12" "0.1";
  // clang-format on

  static constexpr char const* filename = "compact_file_sink_version_1.qlog";
  write_file(filename, std::string{content, sizeof(content) - 1});

  CompactLogReader reader{filename};
  std::vector<std::string> records;

  while (LogRecord const* record = reader.next())
  {
    char const* const tags = record->log_metadata->tags();

    REQUIRE_EQ(std::string{record->thread_id}, "17");
    REQUIRE_EQ(std::string{record->thread_name}, "worker");
    REQUIRE_EQ(std::string{record->process_id}, "4242");
    REQUIRE_EQ(std::string{record->logger_name}, "root");

    std::string text = std::to_string(record->log_timestamp - first_timestamp) + " " +
      std::to_string(static_cast<int>(record->log_level)) + " " +
      std::string{record->log_level_description} + " " + std::string{record->log_level_short_code} +
      " " + record->log_metadata->source_location() + " " + record->log_metadata->caller_function() +
      " " + (tags ? tags : "") + "[" + std::string{record->log_message} + "]" + std::string{record->mdc};

    if (record->mdc_fields)
    {
      for (auto const& field : *record->mdc_fields)
      {
        text += " " + field.first + "=" + field.second;
      }
    }

    if (record->named_args)
    {
      for (auto const& named_arg : *record->named_args)
      {
        text += " " + named_arg.first + "=" + named_arg.second;
      }
      text += " " + std::to_string(record->unquoted_named_args);
    }

    records.push_back(text);
  }

  REQUIRE_EQ(reader.skipped_bytes(), 0);
  REQUIRE_EQ(
    records,
    std::vector<std::string>{
      "0 4 INFO I src/cache.cpp:12 load [-300 70000 true q 0.5 1.25 0.3333333333333333]",
      "1500 6 WARNING W src/cache.cpp:20 store #net [ada took 1234.57 ms] user=ada ms=1234.57 2",
      "1000 0 TRACE_L3 T3 src/cache.cpp:31 evict [     key|tag#7|ff] request: 42 request=42",
      "2000 8 CRITICAL C src/cache.cpp:40 close [closed {}]",
      "3000 7 ERROR E src/cache.cpp:44 close [3 left] count=3 1",
      "4000 6 WARNING W src/cache.cpp:20 store #net [\\x00\\x0F\\x0E\r took 2.00 ms] "
      "user=\\x00\\x0F\\x0E\r ms=2.00 2",
      "3000 6 WARNING W src/cache.cpp:20 store #net [\\x00\\x0F\\x0E\r took 2.00 ms] "
      "user=\\x00\\x0F\\x0E\r ms=2.00 2",
      "3000 9 BACKTRACE BT src/cache.cpp:50 stats [1.37 1000.01 100000.01 10000.001 0.12345 "
      "100.00001 "
      "0x1234 0.1 (5x)]"});

  testing::remove_file(filename);
}

/***/
TEST_CASE("skip_what_a_later_version_of_quill_adds")
{
  // This version must read such a file, see CompactLogFormat.h for what can be added without a new
  // version of the format
  using namespace std::string_literals;

  // The size and the bytes, as strings and entries have them
  auto const with_size = [](std::string const& bytes)
  { return std::string(1, static_cast<char>(bytes.size())) + bytes; };

  std::string const new_text = with_size("new");
  std::string const level = with_size("INFO") + with_size("I");
  std::string const location = with_size("a.cpp") + with_size("f");

  std::string many_fields;
  for (int i = 0; i < 17; ++i)
  {
    many_fields += "{}";
  }

  // The magic, version 1, the time of creation and the first timestamp
  std::string content = "\0\x0f\x0e\x0dQLOG\x01"s + std::string(16, '\0');

  // The first reserved entry
  content += "\x06" + with_size("new");

  // Site 0, Info, with a signed integer, and context 0, each with one more string at the end
  content += "\x01" +
    with_size("\x04\x00"s + with_size("\x00"s) + location + with_size("{}") + with_size("") + level + new_text);
  content += "\x02" +
    with_size(with_size("17") + with_size("t") + with_size("42") + with_size("root") + "\x00\x00"s + new_text);

  // The record of site 0: 2
  content += "\x10\x00\x0c"s;

  // The last reserved entry, with 200 bytes
  content += "\x0c\xc8\x01" + std::string(200, '\x10');

  // Site 1, with 17 signed integers, and its record: 0, and 1 as the last one
  content += "\x01" +
    with_size("\x04\x00"s + with_size(std::string(17, '\0')) + location + with_size(many_fields) +
              with_size("") + level);
  content += "\x11\x00"s + std::string(8, '\0') + "\x0a";

  // The record of site 0 again: -1
  content += "\x10\x00\x09"s;

  static constexpr char const* filename = "compact_file_sink_later_version.qlog";
  write_file(filename, content);

  CompactLogReader reader{filename};
  std::vector<std::string> messages;

  while (LogRecord const* record = reader.next())
  {
    messages.emplace_back(record->log_message);
  }

  REQUIRE_EQ(reader.skipped_bytes(), 0);
  REQUIRE_EQ(reader.incomplete_bytes(), 0);
  REQUIRE_EQ(messages, std::vector<std::string>{"2", "00000000000000001", "-1"});

  testing::remove_file(filename);
}

/***/
TEST_CASE("unsupported_options_and_files_throw")
{
#if !defined(QUILL_NO_EXCEPTIONS)
  static constexpr char const* filename = "compact_file_sink_unsupported.qlog";

  FileSinkConfig config = make_config();
  config.set_file_header("header");
  REQUIRE_THROWS_AS((CompactFileSink{filename, config}), QuillError);

  config = make_config();
  config.set_write_buffer_size(0);
  REQUIRE_THROWS_AS((CompactFileSink{filename, config}), QuillError);

  FileEventNotifier notifier;
  notifier.before_write = [](std::string_view message) { return std::string{message}; };
  REQUIRE_THROWS_AS((CompactFileSink{filename, make_config(), notifier}), QuillError);

  REQUIRE_THROWS_AS(CompactLogReader{filename}, QuillError);

  // A text file has no records
  testing::create_file(filename, "a line of text\nanother line\n");
  CompactLogReader reader{filename};
  REQUIRE_FALSE(reader.next());
  REQUIRE_GT(reader.skipped_bytes() + reader.incomplete_bytes(), 0);

  testing::remove_file(filename);
#endif
}

TEST_SUITE_END();
