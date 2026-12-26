# Binary files, pcap, CSV, metrics

The backend thread also writes data that is not log text. The calling thread pays what a log
statement costs: a copy into its queue.

```cpp
#include "quill/Backend.h"
#include "quill/BinaryWriter.h"
#include "quill/CsvWriter.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/PcapWriter.h"
#include "quill/sinks/Sink.h"

#include <cstdint>
#include <cstdio>

struct OrderCsvSchema
{
  static constexpr char const* header = "order_id,symbol,price";
  static constexpr char const* format = "{},{},{:.2f}";
};

class PrintMetricsSink final : public quill::Sink
{
public:
  void write_log(quill::LogRecord const&) override {}
  void flush_sink(quill::SinkFlushReason) override {}

  void write_metric(quill::MetricRecord const& record) override
  {
    std::printf("%s %f\n", record.metric_metadata->metric_name().c_str(), record.value);
  }
};

int main()
{
  quill::Backend::start();

  // Raw records. Use LOG_BINARY(logger, data, size) with a dedicated logger and file sink.
  quill::FileSinkConfig binary_config;
  binary_config.set_open_mode('w');
  binary_config.set_binary_record_framing(quill::BinaryRecordFraming::TimestampAndSize); // or Size, None
  quill::BinaryWriter<quill::FrontendOptions> binary_writer{"ticks.bin", binary_config};
  uint64_t const tick{42};
  binary_writer.write(&tick, sizeof(tick));
  binary_writer.disable(); // later writes return false; needs check_runtime_log_level (default true)
  binary_writer.close(); // waits until everything is written

  // A capture that Wireshark and tcpdump open; a RotatingFileSinkConfig starts a new one per interval
  quill::PcapWriter<quill::FrontendOptions> pcap_writer{"capture.pcap"};
  unsigned char const frame[14]{};
  pcap_writer.write_packet(frame, sizeof(frame), uint64_t{1700000000000000000}); // ns since epoch
  pcap_writer.close();

  // CSV: the constructor appends, and writes the header to an empty file; 'w' truncates
  quill::CsvWriter<OrderCsvSchema, quill::FrontendOptions> csv_writer{"orders.csv", 'w'};
  bool const queued = csv_writer.append_row(13212123, "AAPL", 210.32321);
  if (!queued)
  {
    std::puts("CSV row skipped");
  }
  csv_writer.close();

  // Metrics: register each series once, keep the pointer, publish doubles
  auto sink = quill::Frontend::create_or_get_sink<PrintMetricsSink>("metrics_sink");
  quill::Logger* metrics = quill::Frontend::create_or_get_logger("metrics", sink);
  quill::MetricMetadata const* requests_total =
    quill::Frontend::create_metric("requests_post_200", "requests_total", {{"method", "POST"}, {"status", "200"}});
  METRIC(metrics, requests_total, 1.0);
  // Inline labels are a std::initializer_list<quill::MetricLabelView>; the call copies name and labels
  DYNAMIC_METRIC(metrics, "requests_total", {{"method", "GET"}, {"status", "500"}}, 1.0);
  metrics->flush_log(); // before the drain at exit, in which MinGW's first printf("%f") hangs
}
```

- CSV, binary and pcap writers start at `Info`. Use their loggers only for binary records. With
  `check_runtime_log_level` enabled (the default), setting a logger to `None` mutes binary writes and
  `LOG_BINARY` skips its data and size expressions. `BinaryWriter`, `PcapWriter` and `CsvWriter` have
  `disable()` for this.
- `Frontend::get_all_loggers()` also returns the loggers of the writers, named `__binary__...` and
  `__csv__...`: skip them in a loop that logs text or sets levels, as `Frontend::set_log_level()`
  and `Frontend::get_valid_logger()` do.
- `ConsoleSink` and the JSON sinks ignore binary records. A dropping queue loses them like log
  records.
- The template argument of a writer, the second one of `CsvWriter`, is the `FrontendOptions` type of
  the threads that use it: `quill::FrontendOptions` or the application's own type.
- `CsvWriter::append_row()` and `write_header()` return queue acceptance. A disabled row or dropped
  record returns false. With a supplied sink and a dropping queue, pass `should_write_header=false`
  and check `write_header()` before sending rows. A filename-based writer uses the file sink's header.
- CSV fields are written as given: use `quill::utility::csv_escape_field(text)` (`quill/Utility.h`)
  for text that can contain commas, quotes or line breaks.
- To log a binary protocol message as text that the backend decodes, define
  `using Msg = quill::BinaryData<struct MsgTag>;`, a `fmtquill::formatter<Msg>` and
  `template <> struct quill::Codec<Msg> : quill::BinaryDataDeferredFormatCodec<Msg> {};`
  (`quill/BinaryDataDeferredFormatCodec.h`), then `LOG_INFO(logger, "{}", Msg{data, size})`.
- Guides: [Binary Protocols](https://quillcpp.readthedocs.io/en/latest/binary_protocols.html),
  [CSV Writing](https://quillcpp.readthedocs.io/en/latest/csv_writing.html),
  [Metrics](https://quillcpp.readthedocs.io/en/latest/metrics.html), including the Prometheus sink.
