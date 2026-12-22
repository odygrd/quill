#include "doctest/doctest.h"

#include "quill/Backend.h"
#include "quill/BinaryWriter.h"
#include "quill/Frontend.h"
#include "quill/sinks/Sink.h"

#include <algorithm>
#include <string>
#include <thread>
#include <vector>

namespace
{
struct RecordingSink final : quill::Sink
{
  void write_log(quill::LogRecord const&) override {}
  void write_binary(quill::BinaryRecord const& record) override
  {
    records.emplace_back(reinterpret_cast<char const*>(record.data), record.size);
  }
  void flush_sink(quill::SinkFlushReason) override {}

  std::vector<std::string> records;
};
} // namespace

TEST_CASE("binary_writer_disable")
{
  auto sink = quill::Frontend::create_sink<RecordingSink>("binary_writer_disable_sink");
  auto const* capture = static_cast<RecordingSink const*>(sink.get());
  quill::BinaryWriter<quill::FrontendOptions> writer{"binary_writer_disable_first", sink};
  quill::BinaryWriter<quill::FrontendOptions> other_writer{"binary_writer_disable_second", sink};

  // Keep all accepted records queued through disable().
  REQUIRE(writer.write("before", 6));
  bool concurrent_write_accepted{false};
  std::thread producer([&] { concurrent_write_accepted = writer.write("during", 6); });
  writer.disable();
  producer.join();

  CHECK_FALSE(writer.write("after", 5));
  CHECK_FALSE(writer.write("head", 4, "after", 5));
  REQUIRE(other_writer.write("other", 5));

  quill::Backend::start();
  writer.close();
  other_writer.close();
  quill::Backend::stop();

  // The racing call can pass the level check on either side of disable().
  REQUIRE_EQ(capture->records.size(), concurrent_write_accepted ? 3u : 2u);
  CHECK_EQ(std::count(capture->records.begin(), capture->records.end(), "before"), 1);
  CHECK_EQ(std::count(capture->records.begin(), capture->records.end(), "during"),
           concurrent_write_accepted ? 1 : 0);
  CHECK_EQ(std::count(capture->records.begin(), capture->records.end(), "other"), 1);
}
