#include "quill/CompactLogReader.h"
#include "quill/sinks/JsonSink.h"

#include <cstdio>

/** Prints a compact file as JSON with its own fields, e.g. ./qlog-to-json app.qlog */
int main(int argc, char* argv[])
{
  if (argc != 2)
  {
    std::fputs("usage: qlog-to-json FILE\n", stderr);
    return 1;
  }

  // Other keys and level names than the ones of quill-cat --json
  quill::JsonSinkConfig json_config;
  json_config.set_timestamp_key("ts");
  json_config.set_log_level_key("severity");
  json_config.set_log_level_description(quill::LogLevel::Warning, "WARN");
  json_config.set_file_name_key(""); // leaves the field out
  json_config.set_line_key("");

  // Used without a logger: each record of the file is passed to the sink
  quill::JsonConsoleSink json_sink{json_config};
  quill::CompactLogReader reader{argv[1]};

  while (quill::LogRecord const* record = reader.next())
  {
    json_sink.write_log(*record);
  }
}
