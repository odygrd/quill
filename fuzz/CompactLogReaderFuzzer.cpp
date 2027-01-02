// CompactLogReaderFuzzer - Reads arbitrary bytes as a file of CompactFileSink
//
// Compact files are often read on another computer than the one that wrote them, and can be cut
// short or damaged. The same bytes are read in several ways, which must give the same records:
// - as a file from its start, and from a position in it
// - with append(), in parts whose sizes come from the input
// - as a file that grows while it is read, and that another file replaces
//
// Each record is also formatted as text and as JSON. The last 8 bytes of the input are options, and
// not part of the file. To make a seed of a compact file, add 8 bytes to its end. An input larger
// than max_input_size is skipped.

// A text that needs more than 5000 bytes throws: a field such as {:2000000000} would need all the memory
#define FMTQUILL_FUZZ

#include "FuzzDataExtractor.h"
#include "FuzzPath.h"

#include "quill/CompactLogReader.h"
#include "quill/backend/BackendOptions.h"
#include "quill/backend/CompactLogFormat.h"
#include "quill/backend/PatternFormatter.h"
#include "quill/core/Common.h"
#include "quill/core/PatternFormatterOptions.h"
#include "quill/core/QuillError.h"
#include "quill/sinks/JsonSink.h"
#include "quill/sinks/LogRecord.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
constexpr size_t options_size{8};
constexpr size_t max_input_size{4096}; // check_append() can read a record again for each byte of it
constexpr std::string_view too_long_error{"fuzzing limit reached"}; // of FMTQUILL_FUZZ

using CheckPrintableChar = std::function<bool(char)>;

class JsonFormatter : public quill::JsonConsoleSink
{
public:
  std::string_view format(quill::LogRecord const& record)
  {
    size_t const size = estimate_write_size(record);
    discard_write_estimate();
    return std::string_view{_json_message.data(), size};
  }
};

/** What a reader made of some bytes */
struct Output
{
  std::vector<size_t> records; /**< A hash of each one */
  uint64_t skipped_bytes{0};
  uint64_t incomplete_bytes{0};
  bool has_error{false};   /**< A later version of Quill wrote the file */
  bool is_too_long{false}; /**< FMTQUILL_FUZZ stopped a text */
};

void require(bool condition, char const* what)
{
  if (!condition)
  {
    std::fprintf(stderr, "CompactLogReaderFuzzer: %s\n", what);
    std::abort();
  }
}

/** Reads all the records that the reader has now */
void read_records(quill::CompactLogReader& reader, Output& output)
{
  static quill::PatternFormatter text_formatter{quill::PatternFormatterOptions{
    "%(time) %(thread_id) %(thread_name) %(process_id) %(logger) %(log_level) "
    "%(log_level_short_code) %(file_name) "
    "%(full_path) %(line_number) %(source_location) %(short_source_location) %(caller_function) "
    "%(tags)%(message)%(mdc) %(named_args)",
    "%Y-%m-%d %H:%M:%S.%Qns", quill::Timezone::GmtTime}};
  static JsonFormatter json_formatter;

  if (output.has_error || output.is_too_long)
  {
    return;
  }

  try
  {
    while (quill::LogRecord const* record = reader.next())
    {
      // The reader catches the exception of a message, and gives its text
      if (record->log_message.find(too_long_error) != std::string_view::npos)
      {
        output.is_too_long = true;
        return;
      }

      size_t hash = std::hash<uint64_t>{}(record->log_timestamp) ^ static_cast<size_t>(record->log_level);

      for (std::string_view const text :
           {record->log_message, text_formatter.format(*record), json_formatter.format(*record)})
      {
        hash = (hash * 31u) + std::hash<std::string_view>{}(text);
      }

      output.records.push_back(hash);
    }

    output.skipped_bytes = reader.skipped_bytes();
    output.incomplete_bytes = reader.incomplete_bytes();
  }
  catch (quill::QuillError const&)
  {
    output.has_error = true;
  }
  catch (std::runtime_error const& e)
  {
    if (e.what() != too_long_error)
    {
      throw;
    }

    output.is_too_long = true;
  }
}

void require_equal(Output const& output, Output const& expected, char const* what)
{
  // A text that is too long for one reader can fit in the buffer of another one
  if (output.is_too_long || expected.is_too_long)
  {
    return;
  }

  require(output.records == expected.records && output.has_error == expected.has_error, what);
  require(output.has_error ||
            (output.skipped_bytes == expected.skipped_bytes && output.incomplete_bytes == expected.incomplete_bytes),
          what);
}

std::string const& filename()
{
  static std::string const path = fuzz_path("compact_log_reader.qlog").string();
  return path;
}

void write_file(char const* mode, std::string_view content)
{
  std::FILE* const file = std::fopen(filename().c_str(), mode);
  require(file, "could not open the file");
  require(std::fwrite(content.data(), 1, content.size(), file) == content.size(),
          "could not write the file");
  std::fclose(file);
}

/** Writes the file, and reads it from its start */
Output read_file(std::string_view content, CheckPrintableChar const& check_printable_char)
{
  write_file("wb", content);
  quill::CompactLogReader reader{filename(), check_printable_char};
  Output output;
  read_records(reader, output);
  return output;
}

/**
 * Moves a position forward until it is not inside of one of these. A reader that has only the first bytes of one can read
 * what is before it differently:
 * - a header, whose first bytes complete a record that was cut short, see CompactLogReader::append()
 * - zeros, which do the same
 * - an escaped magic in a damaged record, because the reader removes the escape byte
 */
size_t find_clear_end(std::string_view content, size_t position)
{
  using namespace std::string_view_literals;

  auto const is_inside = [content, &position](std::string_view bytes)
  {
    // Not the first bytes of the file, which have no record before them
    size_t const first_begin = (std::max)(position, bytes.size()) - bytes.size() + 1;
    return content.substr(0, position + bytes.size() - 1).find(bytes, first_begin) != std::string_view::npos;
  };

  while (is_inside(quill::detail::compact_log_magic) || is_inside("\0\0\0"sv) || is_inside("\0\x0F\x0E\x0D\x01QLOG"sv))
  {
    ++position;
  }

  return position;
}

CheckPrintableChar make_check_printable_char(uint8_t selector)
{
  switch (selector % 3)
  {
  case 0:
    return quill::BackendOptions{}.check_printable_char;
  case 1:
    return [](char c) { return c >= ' ' && c <= '~' && c != 'e'; };
  default:
    return nullptr;
  }
}

/** append() gives the same records when the bytes arrive in parts that end where find_clear_end() allows it */
void check_append(std::string_view content, std::string const& part_sizes,
                  CheckPrintableChar const& check_printable_char, Output const& expected)
{
  quill::CompactLogReader reader{check_printable_char};
  Output output;
  size_t begin{0};

  for (size_t i = 0; begin != content.size(); ++i)
  {
    size_t const part_size = size_t{static_cast<uint8_t>(part_sizes[i % part_sizes.size()])} + 1;
    size_t const end = find_clear_end(content, (std::min)(begin + part_size, content.size()));
    reader.append(content.substr(begin, end - begin));
    read_records(reader, output);
    begin = end;
  }

  require_equal(output, expected, "append() gives other records than the file");
}

/** The records from a segment on do not depend on what is before it */
void check_seek(std::string_view content, size_t position, CheckPrintableChar const& check_printable_char)
{
  size_t const segment = content.find(quill::detail::compact_log_magic, position);
  bool const has_segment = segment != std::string_view::npos;

  write_file("wb", content);
  quill::CompactLogReader reader{filename(), check_printable_char};
  require(reader.seek(position) == has_segment, "seek() returned a wrong value");

  if (!has_segment)
  {
    require(!reader.next(), "seek() found no segment, but next() a record");
    return;
  }

  Output output;
  read_records(reader, output);
  Output const expected = read_file(content.substr(segment), check_printable_char);
  require_equal(output, expected, "seek() gives other records than the segment");
}

/** An application writes the second part of the file while it is read */
void check_file_that_grows(std::string_view content, size_t position,
                           CheckPrintableChar const& check_printable_char, Output const& expected)
{
  size_t const end = find_clear_end(content, position);

  write_file("wb", content.substr(0, end));
  quill::CompactLogReader reader{filename(), check_printable_char};
  Output output;
  read_records(reader, output);

  write_file("ab", content.substr(end));
  read_records(reader, output);
  require_equal(output, expected, "a file that grows gives other records");
}

/** A rotation renames the file, and starts another one */
void check_file_that_is_replaced(std::string_view content, size_t position, CheckPrintableChar const& check_printable_char)
{
  std::string_view const old_content = content.substr(0, position);
  std::string_view const new_content = content.substr(position);

  write_file("wb", old_content);
  quill::CompactLogReader reader{filename(), check_printable_char};
  Output output;
  read_records(reader, output);

  std::filesystem::rename(filename(), filename() + ".old");
  Output const expected = read_file(new_content, check_printable_char);

  if (reader.reopen_if_replaced())
  {
    Output new_output;
    read_records(reader, new_output);
    require_equal(new_output, expected, "a file that was opened again gives other records");
  }
  else
  {
    size_t const header_size = quill::detail::compact_segment_header_size;
    require(new_content.size() < header_size || output.has_error || output.is_too_long ||
              new_content.substr(0, header_size) == old_content.substr(0, header_size),
            "a file that was replaced was not opened again");
  }
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
  if (size < options_size || size > max_input_size)
  {
    return 0;
  }

  std::string_view const content{reinterpret_cast<char const*>(data), size - options_size};
  FuzzDataExtractor options{data + content.size(), options_size};
  uint8_t const selector = options.get_byte();
  CheckPrintableChar const check_printable_char = make_check_printable_char(options.get_byte());
  size_t const position = options.get_uint16() % (content.size() + 1);

  Output const expected = read_file(content, check_printable_char);

  switch (selector % 4)
  {
  case 0:
    check_append(content, options.get_bytes(4), check_printable_char, expected);
    break;
  case 1:
    check_seek(content, position, check_printable_char);
    break;
  case 2:
    check_file_that_grows(content, position, check_printable_char, expected);
    break;
  case 3:
    check_file_that_is_replaced(content, position, check_printable_char);
    break;
  }

  return 0;
}
