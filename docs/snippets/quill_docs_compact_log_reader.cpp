#include "quill/CompactLogReader.h"

#include <cstdint>
#include <iostream>

int main()
{
  quill::CompactLogReader reader{"app.qlog"};
  uint64_t warning_count{0};

  // The records are the ones that a sink receives, with the message formatted
  while (quill::LogRecord const* record = reader.next())
  {
    if (record->log_level >= quill::LogLevel::Warning)
    {
      ++warning_count;
      std::cout << record->log_metadata->short_source_location() << ' ' << record->log_message << '\n';
    }
  }

  std::cout << warning_count << " warnings\n";

  if (reader.skipped_bytes() + reader.incomplete_bytes() != 0)
  {
    std::cout << "a part of the file is damaged\n";
  }
}
