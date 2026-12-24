#include "doctest/doctest.h"

#include "misc/TestUtilities.h"
#include "quill/Backend.h"
#include "quill/CsvWriter.h"
#include "quill/Frontend.h"
#include "quill/core/FrontendOptions.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/NullSink.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

struct CsvQueueOptions : quill::FrontendOptions
{
  static constexpr quill::QueueType queue_type = quill::QueueType::BoundedDropping;
  static constexpr size_t initial_queue_capacity = 4096;
};

struct CsvQueueSchema
{
  static constexpr char const* header = "request_id,result";
  static constexpr char const* format = "{},{}";
};

TEST_CASE("csv_writer_reports_queue_acceptance")
{
  using Writer = quill::CsvWriter<CsvQueueSchema, CsvQueueOptions>;
  using Frontend = quill::FrontendImpl<CsvQueueOptions>;
  static constexpr char const* filename = "csv_writer_queue_result.csv";

  quill::FileSinkConfig config;
  config.set_open_mode('w');
  Writer writer{"csv_queue_result", Frontend::create_or_get_sink<quill::FileSink>(filename, config), false};
  Writer filler{"csv_queue_filler", std::make_shared<quill::NullSink>(), false};

  // Before the backend starts, fill this thread's queue with rows smaller than the header.
  for (size_t i = 0; i < CsvQueueOptions::initial_queue_capacity; ++i)
  {
    if (!filler.append_row(1, "ok"))
    {
      break;
    }
  }
  CHECK_FALSE(writer.write_header());
  CHECK_FALSE(writer.append_row(2, "ok"));

  quill::Backend::start();
  writer.flush();
  CHECK(writer.write_header());
  CHECK(writer.append_row(3, "ok"));
  writer.disable();
  CHECK_FALSE(writer.write_header());
  CHECK_FALSE(writer.append_row(4, "ok"));

  writer.close();
  filler.close();
  quill::Backend::stop();

  std::vector<std::string> const expected{"request_id,result", "3,ok"};
  CHECK_EQ(quill::testing::file_contents(filename), expected);
  quill::testing::remove_file(filename);
}
