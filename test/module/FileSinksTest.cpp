// GCC/libstdc++ needs some declarations before the module import. No other standard header is here:
// MSVC compiles the templates of the module in this file, and must do so without the declarations
// that e.g. <ostream> brings
#include <cstdio>
#include <cstdlib>
#include <new>

import quill;

#ifndef QUILL_USE_MODULE
  #define QUILL_USE_MODULE
#endif
#include "quill/LogMacros.h"

/** Text, JSON, logfmt and compact files that rotate, written and read by a program that imports the module */
int main()
{
  static constexpr int record_count{1000};

  quill::Backend::start();

  quill::RotatingFileSinkConfig config;
  config.set_open_mode('w');
  config.set_rotation_max_file_size(4096);
  config.set_max_backup_files(1);

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "module_file_sinks_logger",
    {quill::Frontend::create_or_get_sink<quill::RotatingFileSink>("module_file_sinks.log", config),
     quill::Frontend::create_or_get_sink<quill::RotatingJsonFileSink>("module_file_sinks.json", config),
     quill::Frontend::create_or_get_sink<quill::RotatingSink<quill::LogfmtFileSink>>(
       "module_file_sinks.logfmt", config),
     quill::Frontend::create_or_get_sink<quill::RotatingCompactFileSink>("module_file_sinks.qlog", config)});

  for (int i = 1; i <= record_count; ++i)
  {
    LOG_INFO(logger, "Record {}", i);
  }
  logger->flush_log();

  // The last records are in the file of the sink, and the ones before them in the backup
  int next_record{0};

  for (char const* filename : {"module_file_sinks.1.qlog", "module_file_sinks.qlog"})
  {
    quill::CompactLogReader reader{filename};

    while (quill::LogRecord const* record = reader.next())
    {
      int number{0};

      // The message does not end with a null character, so std::atoi() would read past its end
      for (size_t i = sizeof("Record"); i < record->log_message.size(); ++i)
      {
        number = number * 10 + (record->log_message[i] - '0');
      }

      if (next_record != 0 && number != next_record)
      {
        std::printf("Record %d is missing\n", next_record);
        return EXIT_FAILURE;
      }
      next_record = number + 1;
    }
  }

  if (next_record == record_count + 1)
  {
    std::puts("Rotated files through the Quill module");
  }

  return EXIT_SUCCESS;
}
