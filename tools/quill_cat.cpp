/**
 * quill-cat: prints the files that quill::CompactFileSink writes, as text or as JSON.
 *
 * It needs only the headers of Quill, not the application that wrote the files:
 *
 *   g++ -std=c++17 -O2 -I quill/include tools/quill_cat.cpp -o quill-cat -pthread
 */
#include "quill/CompactLogReader.h"
#include "quill/backend/BackendOptions.h"
#include "quill/backend/CompactLogFormat.h"
#include "quill/backend/PatternFormatter.h"
#include "quill/core/Attributes.h"
#include "quill/core/Common.h"
#include "quill/core/LogLevel.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/core/TimeUtilities.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogRecord.h"
#include "quill/sinks/Sink.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#if defined(_WIN32)
  #if !defined(WIN32_LEAN_AND_MEAN)
    #define WIN32_LEAN_AND_MEAN
  #endif

  #if !defined(NOMINMAX)
    #define NOMINMAX
  #endif

  #include <fcntl.h>
  #include <io.h>
  #include <windows.h>
#else
  #include <unistd.h>
#endif

namespace
{
constexpr char const* usage = R"(Usage: quill-cat [OPTION]... FILE...
Prints the log files that quill::CompactFileSink wrote. The file - is the standard input.

  -p, --pattern PATTERN       the pattern of a line, as PatternFormatterOptions::format_pattern
  -t, --time-pattern PATTERN  the pattern of %(time), as PatternFormatterOptions::timestamp_pattern
      --gmt                   print %(time) in GMT and not in the local time zone
  -j, --json                  print each record as a JSON object
  -l, --level LEVEL           print only the records of this log level and higher ones, e.g. warning
      --since TIME            print only the records from this time on
      --until TIME            print only the records up to this time
  -n, --lines COUNT           print only the last COUNT records
  -f, --follow                wait for more records at the end of the file, also after a rotation
  -r, --raw                   print control characters as they were logged, and not as e.g. \x1B
  -h, --help                  print this text
      --version               print the version of Quill

TIME is "2026-12-28 09:30:15.25", also without its last parts, 09:30 for today, or e.g. 10m
for 10 minutes ago, with s, m, h or d. It is in the time zone of %(time), or in GMT with a Z
at the end.

-n and -f take one file. Several files are printed in the given order.
The standard input is printed as it arrives, until its end. It cannot be used with -n.
)";

constexpr char const* standard_input = "-";
constexpr std::chrono::milliseconds poll_interval{100};
constexpr uint64_t one_second{1'000'000'000};

/** What is read from the end of a large file at least. It has a whole segment */
constexpr uint64_t end_size{16u * 1024u * 1024u};

struct Options
{
  quill::PatternFormatterOptions pattern;
  std::vector<std::string> filenames;
  std::function<bool(char)> check_printable_char{quill::BackendOptions{}.check_printable_char};
  std::optional<std::string> since_text;
  std::optional<std::string> until_text;
  uint64_t since{0}; /**< Nanoseconds since 1970, as `until` */
  uint64_t until{(std::numeric_limits<uint64_t>::max)()};
  std::optional<uint64_t> last_count;
  quill::LogLevel log_level{quill::LogLevel::TraceL3};
  bool is_json{false};
  bool follows{false};
  bool prints_usage{false};
  bool prints_version{false};
};

uint64_t parse_count(std::string const& value)
{
  if (value.empty() || value.size() > 18 || value.find_first_not_of("0123456789") != std::string::npos)
  {
    throw std::invalid_argument{"\"" + value + "\" is not a number of lines"};
  }
  return std::stoull(value);
}

/** @return the seconds of e.g. 10m, or nothing for another text */
std::optional<std::time_t> parse_duration(std::string const& text)
{
  size_t const digit_count = text.find_first_not_of("0123456789");

  if (digit_count == 0 || digit_count > 8 || digit_count + 1 != text.size())
  {
    return std::nullopt;
  }

  std::time_t const count = std::stol(text);

  switch (text.back())
  {
  case 's':
    return count;
  case 'm':
    return count * 60;
  case 'h':
    return count * 60 * 60;
  case 'd':
    return count * 24 * 60 * 60;
  default:
    return std::nullopt;
  }
}

/** @return the nanoseconds since 1970 of a TIME, see usage */
uint64_t parse_time(std::string text, quill::Timezone timezone)
{
  std::invalid_argument const error{"\"" + text + "\" is not a time, see quill-cat --help"};
  std::time_t const now = std::time(nullptr);

  if (std::optional<std::time_t> const duration = parse_duration(text))
  {
    return static_cast<uint64_t>((std::max)(now - *duration, std::time_t{0})) * one_second;
  }

  if (!text.empty() && text.back() == 'Z')
  {
    timezone = quill::Timezone::GmtTime;
    text.pop_back();
  }

  bool const is_gmt = timezone == quill::Timezone::GmtTime;

  for (char const* format :
       {"%Y-%m-%d %H:%M:%S", "%Y-%m-%dT%H:%M:%S", "%Y-%m-%d %H:%M", "%Y-%m-%d", "%H:%M:%S", "%H:%M"})
  {
    // Today at midnight
    std::tm time{};
    (void)(is_gmt ? quill::detail::gmtime_rs(&now, &time) : quill::detail::localtime_rs(&now, &time));
    time.tm_hour = 0;
    time.tm_min = 0;
    time.tm_sec = 0;
    time.tm_isdst = -1;

    // MSVC accepts a text that ends too early, e.g. 10 for %H:%M, unless another character follows
    std::istringstream stream{text + '|'};
    stream >> std::get_time(&time, format);

    double fraction{0};
    if (stream.good() && stream.peek() == '.')
    {
      stream >> fraction;
    }

    // quill::detail::timegm() throws for some of the years that do not fit into the nanoseconds
    bool const has_valid_year = time.tm_year >= 70 && time.tm_year < 654;

    if (has_valid_year && stream.get() == '|' && stream.peek() == std::istringstream::traits_type::eof())
    {
      std::time_t const seconds = is_gmt ? quill::detail::timegm(&time) : std::mktime(&time);

      if (seconds >= 0)
      {
        return (static_cast<uint64_t>(seconds) * one_second) +
          static_cast<uint64_t>(std::llround(fraction * 1e9));
      }
    }
  }

  throw error;
}

struct Option
{
  std::string_view short_name;
  std::string_view long_name;
  bool has_value;
  void (*apply)(Options& options, std::string const& value);
};

constexpr Option known_options[]{
  {"-p", "--pattern", true,
   [](Options& options, std::string const& value) { options.pattern.format_pattern = value; }},
  {"-t", "--time-pattern", true,
   [](Options& options, std::string const& value) { options.pattern.timestamp_pattern = value; }},
  {"", "--gmt", false,
   [](Options& options, std::string const&)
   { options.pattern.timestamp_timezone = quill::Timezone::GmtTime; }},
  {"-j", "--json", false, [](Options& options, std::string const&) { options.is_json = true; }},
  {"-l", "--level", true,
   [](Options& options, std::string const& value)
   { options.log_level = quill::log_level_from_string(value); }},
  {"", "--since", true,
   [](Options& options, std::string const& value) { options.since_text = value; }},
  {"", "--until", true,
   [](Options& options, std::string const& value) { options.until_text = value; }},
  {"-n", "--lines", true,
   [](Options& options, std::string const& value) { options.last_count = parse_count(value); }},
  {"-f", "--follow", false, [](Options& options, std::string const&) { options.follows = true; }},
  {"-r", "--raw", false,
   [](Options& options, std::string const&) { options.check_printable_char = nullptr; }},
  {"-h", "--help", false, [](Options& options, std::string const&) { options.prints_usage = true; }},
  {"", "--version", false,
   [](Options& options, std::string const&) { options.prints_version = true; }}};

Option const& find_option(std::string_view name)
{
  for (Option const& option : known_options)
  {
    if (name == option.short_name || name == option.long_name)
    {
      return option;
    }
  }

  throw std::invalid_argument{"unknown option " + std::string{name}};
}

/** Checks which options are used together, and reads the times, which depend on --gmt */
void complete_options(Options& options)
{
  if (options.filenames.empty())
  {
    throw std::invalid_argument{"no file, see quill-cat --help"};
  }

  if ((options.follows || options.last_count) && options.filenames.size() > 1)
  {
    throw std::invalid_argument{"--follow and --lines take one file"};
  }

  if (options.last_count && options.filenames.front() == standard_input)
  {
    throw std::invalid_argument{"--lines needs a file and not the standard input"};
  }

  if (options.since_text)
  {
    options.since = parse_time(*options.since_text, options.pattern.timestamp_timezone);
  }

  if (options.until_text)
  {
    if (options.follows)
    {
      throw std::invalid_argument{"--follow cannot be used with --until"};
    }
    options.until = parse_time(*options.until_text, options.pattern.timestamp_timezone);
  }
}

Options parse_options(std::vector<std::string> const& arguments)
{
  Options options;

  for (size_t i = 0; i < arguments.size(); ++i)
  {
    std::string const& argument = arguments[i];

    if (argument.size() < 2 || argument[0] != '-')
    {
      options.filenames.push_back(argument);
      continue;
    }

    Option const& option = find_option(argument);
    std::string value;

    if (option.has_value)
    {
      ++i;
      if (i == arguments.size())
      {
        throw std::invalid_argument{argument + " needs a value"};
      }
      value = arguments[i];
    }

    option.apply(options, value);
  }

  if (!options.prints_usage && !options.prints_version)
  {
    complete_options(options);
  }

  return options;
}

/**
 * The JSON line of a JsonConsoleSink, for the caller to write: on Windows the sink makes one
 * system call for each record when the output is a file or a pipe
 */
class JsonFormatter : public quill::JsonConsoleSink
{
public:
  /** @return the JSON line of the record, valid until the next call */
  std::string_view format(quill::LogRecord const& record)
  {
    size_t const size = estimate_write_size(record);
    discard_write_estimate();
    return std::string_view{_json_message.data(), size};
  }
};

class Printer
{
public:
  Printer(quill::PatternFormatterOptions const& pattern, bool is_json)
    : _formatter(pattern), _is_json(is_json)
  {
  }

  void print(quill::LogRecord const& record)
  {
    std::string_view const line = _is_json ? _json_formatter.format(record) : _formatter.format(record);

    if (std::fwrite(line.data(), 1, line.size(), stdout) != line.size())
    {
      _throw_write_error();
    }
  }

  void flush()
  {
    // Only the error indicator has a failed write of a line-buffered stream
    if (std::fflush(stdout) != 0 || std::ferror(stdout) != 0)
    {
      _throw_write_error();
    }
  }

private:
  [[noreturn]] static void _throw_write_error()
  {
    throw std::runtime_error{"could not write to the standard output"};
  }

  quill::PatternFormatter _formatter;
  JsonFormatter _json_formatter;
  bool _is_json;
};

/** What was found in a file */
struct Progress
{
  bool has_records{false};   /**< Also ones that the options leave out */
  bool is_past_until{false}; /**< The rest was not read */
};

/** @return true if `time` is a minute or more after `other`. A thread can write a record late */
bool is_well_after(uint64_t time, uint64_t other) noexcept
{
  return time > other && time - other >= 60 * one_second;
}

/** @return the next record that the options ask for, or nullptr at the end of the file or after --until */
quill::LogRecord const* next_record(quill::CompactLogReader& reader, Options const& options, Progress& progress)
{
  while (quill::LogRecord const* record = reader.next())
  {
    progress.has_records = true;

    if (is_well_after(record->log_timestamp, options.until))
    {
      progress.is_past_until = true;
      return nullptr;
    }

    if (record->log_level >= options.log_level && record->log_timestamp >= options.since &&
        record->log_timestamp <= options.until)
    {
      return record;
    }
  }

  return nullptr;
}

/** @return a position in the file with no record of --since before it, reading only a few records */
uint64_t find_since(quill::CompactLogReader& reader, Options const& options, uint64_t file_size)
{
  uint64_t begin{0};
  uint64_t end{file_size};

  while (end - begin > end_size)
  {
    uint64_t const middle = begin + ((end - begin) / 2u);
    quill::LogRecord const* record = reader.seek(middle) ? reader.next() : nullptr;

    while (record && record->log_level == quill::LogLevel::Backtrace)
    {
      // Kept until an error was logged, so it is older than the records around it
      record = reader.next();
    }

    if (record && is_well_after(options.since, record->log_timestamp))
    {
      begin = middle;
    }
    else
    {
      end = middle;
    }
  }

  return begin;
}

/** Moves the reader to the first record for --since and --lines, reading only a part of a large file */
void skip_to_first_record(quill::CompactLogReader& reader, std::string const& filename, Options const& options)
{
  uint64_t const file_size = std::filesystem::file_size(filename);
  uint64_t const begin = (options.since == 0) ? 0 : find_since(reader, options, file_size);

  if (!options.last_count)
  {
    reader.seek(begin);
    return;
  }

  for (uint64_t size = end_size;; size *= 2u)
  {
    uint64_t const position = (size < file_size - begin) ? (file_size - size) : begin;
    uint64_t record_count{0};
    Progress progress;

    reader.seek(position);
    while (next_record(reader, options, progress))
    {
      ++record_count;
    }

    if (record_count >= *options.last_count || position == begin)
    {
      reader.seek(position);
      for (; record_count > *options.last_count; --record_count)
      {
        (void)next_record(reader, options, progress);
      }
      return;
    }
  }
}

/** Prints the records up to the end of what the reader has, or up to --until */
void print_records(quill::CompactLogReader& reader, Options const& options, Printer& printer, Progress& progress)
{
  while (quill::LogRecord const* record = next_record(reader, options, progress))
  {
    printer.print(*record);
  }

  printer.flush();
}

/** @return false if it does not have the bytes of CompactFileSink */
bool report_unread_bytes(quill::CompactLogReader const& reader, char const* name, Progress const& progress)
{
  if (!progress.has_records && (reader.skipped_bytes() != 0 || reader.incomplete_bytes() != 0))
  {
    std::fprintf(stderr, "quill-cat: %s has no records of quill::CompactFileSink\n", name);
    return false;
  }

  if (reader.skipped_bytes() != 0)
  {
    std::fprintf(stderr, "quill-cat: %s: skipped %llu damaged or incomplete bytes\n", name,
                 static_cast<unsigned long long>(reader.skipped_bytes()));
  }

  if (reader.incomplete_bytes() != 0 && !progress.is_past_until)
  {
    std::fprintf(stderr, "quill-cat: %s: the last %llu bytes are not a complete record\n", name,
                 static_cast<unsigned long long>(reader.incomplete_bytes()));
  }

  return true;
}

bool print_file(std::string const& filename, Options const& options, Printer& printer)
{
  if (options.follows && !std::filesystem::exists(filename))
  {
    std::fprintf(stderr, "quill-cat: waiting for %s\n", filename.c_str());

    while (!std::filesystem::exists(filename))
    {
      std::this_thread::sleep_for(poll_interval);
    }
  }

  quill::CompactLogReader reader{filename, options.check_printable_char};

  if (options.since != 0 || options.last_count)
  {
    skip_to_first_record(reader, filename, options);
  }

  Progress progress;
  print_records(reader, options, printer, progress);

  while (options.follows)
  {
    std::this_thread::sleep_for(poll_interval);
    (void)reader.reopen_if_replaced();
    print_records(reader, options, printer, progress);
  }

  return report_unread_bytes(reader, filename.c_str(), progress);
}

/** @return how many bytes at the end can be the first ones of the header of the next segment */
size_t header_start_size(std::string_view bytes)
{
  std::string_view const magic{quill::detail::compact_log_magic};
  size_t size = (std::min)(bytes.size(), magic.size() - 1);

  while (bytes.substr(bytes.size() - size) != magic.substr(0, size))
  {
    --size;
  }

  return size;
}

bool print_standard_input(Options const& options, Printer& printer)
{
#if defined(_WIN32)
  (void)::_setmode(::_fileno(stdin), _O_BINARY);
#endif

  quill::CompactLogReader reader{options.check_printable_char};
  std::array<char, 65536> buffer;
  std::string bytes;
  Progress progress;

  while (!progress.is_past_until)
  {
    // Returns what is there, while std::fread would wait until the buffer is full
#if defined(_WIN32)
    auto const size = ::_read(::_fileno(stdin), buffer.data(), static_cast<unsigned>(buffer.size()));
#else
    auto const size = ::read(STDIN_FILENO, buffer.data(), buffer.size()); // Flawfinder: ignore
#endif

    if (size < 0)
    {
      throw std::runtime_error{"could not read the standard input"};
    }

    if (size == 0)
    {
      break;
    }

    bytes.append(buffer.data(), static_cast<size_t>(size));

    // A record that a crash cut short must not be completed with the first bytes of the next
    // header. Only after a full read, which has more after it: a record can end in the same bytes
    bool const is_full = static_cast<size_t>(size) == buffer.size();
    size_t const complete_size = bytes.size() - (is_full ? header_start_size(bytes) : 0);
    reader.append(std::string_view{bytes}.substr(0, complete_size));
    bytes.erase(0, complete_size);
    print_records(reader, options, printer, progress);
  }

  reader.append(bytes);
  print_records(reader, options, printer, progress);

  return report_unread_bytes(reader, "the standard input", progress);
}

#if defined(_WIN32)
/** Prints as ConsoleSink does: lines that end in LF, and with --raw the colors in a console */
void prepare_standard_output()
{
  int const file_descriptor = ::_fileno(stdout);

  if (file_descriptor < 0)
  {
    return;
  }

  (void)::_setmode(file_descriptor, _O_BINARY);

  auto const handle = reinterpret_cast<HANDLE>(::_get_osfhandle(file_descriptor));
  DWORD mode{0};

  if (::GetConsoleMode(handle, &mode))
  {
    (void)::SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
  }
}
#endif
} // namespace

int main(int argc, char** argv)
{
  try
  {
#if defined(_WIN32)
    prepare_standard_output();
#endif

    Options const options = parse_options(std::vector<std::string>(argv + 1, argv + argc));

    if (options.prints_usage)
    {
      std::fputs(usage, stdout);
      return EXIT_SUCCESS;
    }

    if (options.prints_version)
    {
      std::printf("quill-cat %d.%d.%d\n", QUILL_VERSION_MAJOR, QUILL_VERSION_MINOR, QUILL_VERSION_PATCH);
      return EXIT_SUCCESS;
    }

    Printer printer{options.pattern, options.is_json};
    bool is_read{true};

    for (std::string const& filename : options.filenames)
    {
      is_read &= (filename == standard_input) ? print_standard_input(options, printer)
                                              : print_file(filename, options, printer);
    }

    return is_read ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  catch (std::exception const& e)
  {
    std::fflush(stdout);
    std::fprintf(stderr, "quill-cat: %s\n", e.what());
    return EXIT_FAILURE;
  }
}
