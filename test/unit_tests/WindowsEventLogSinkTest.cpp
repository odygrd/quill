#include "doctest/doctest.h"

#if defined(_WIN32)
  #include "quill/core/LogLevel.h"
  #include "quill/core/QuillError.h"
  #include "quill/sinks/LogRecord.h"
  #include "quill/sinks/WindowsEventLogSink.h"

  #include <chrono>
  #include <cstddef>
  #include <string>
  #include <thread>
  #include <vector>
  #include <windows.h>

namespace
{
struct Event
{
  WORD type;
  DWORD id;
  std::wstring text;
};

/** Wine has no Event Log: its functions do nothing */
bool is_wine()
{
  return ::GetProcAddress(::GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;
}

/** @return the events of a source among the last ones of the Application log, the newest first */
std::vector<Event> read_events(std::wstring const& source)
{
  std::vector<Event> events;
  HANDLE const event_log = ::OpenEventLogW(nullptr, L"Application");
  REQUIRE_NE(event_log, nullptr);

  std::vector<DWORD> buffer(100'000);
  DWORD bytes_read{0};
  DWORD bytes_needed{0};

  if (::ReadEventLogW(event_log, EVENTLOG_SEQUENTIAL_READ | EVENTLOG_BACKWARDS_READ, 0, buffer.data(),
                      static_cast<DWORD>(buffer.size() * sizeof(DWORD)), &bytes_read, &bytes_needed))
  {
    auto const* const data = reinterpret_cast<std::byte const*>(buffer.data());

    for (DWORD offset = 0; offset < bytes_read;)
    {
      auto const& record = *reinterpret_cast<EVENTLOGRECORD const*>(data + offset);

      if (source == reinterpret_cast<wchar_t const*>(data + offset + sizeof(EVENTLOGRECORD)))
      {
        events.push_back({record.EventType, record.EventID,
                          reinterpret_cast<wchar_t const*>(data + offset + record.StringOffset)});
      }

      offset += record.Length;
    }
  }

  ::CloseEventLog(event_log);
  return events;
}
} // namespace
#endif

TEST_SUITE_BEGIN("WindowsEventLogSink");

/***/
TEST_CASE("write_events")
{
#if defined(_WIN32)
  using namespace quill;

  // The log also has the events of earlier runs
  std::string const source = "quill_event_log_sink_test_" +
    std::to_string(std::chrono::system_clock::now().time_since_epoch().count());

  LogRecord record;
  record.log_level = LogLevel::Warning;
  record.log_message = "caf\xC3\xA9";
  record.log_statement = "12:00:00 caf\xC3\xA9";
  WindowsEventLogSink{source}.write_log(record);

  WindowsEventLogSinkConfig config;
  config.set_event_id(7);
  config.set_format_message(true);
  WindowsEventLogSink sink{source, config};

  record.log_level = LogLevel::Info;
  sink.write_log(record);

  // Longer than an event can be
  std::string const long_statement(40'000, 'x');
  record.log_level = LogLevel::Critical;
  record.log_statement = long_statement;
  sink.write_log(record);

  if (is_wine())
  {
    return;
  }

  std::vector<Event> events;

  for (size_t attempt = 0; (attempt < 100) && (events.size() < 3); ++attempt)
  {
    std::this_thread::sleep_for(std::chrono::milliseconds{50});
    events = read_events(std::wstring{source.begin(), source.end()});
  }

  REQUIRE_EQ(events.size(), 3);

  CHECK_EQ(events[0].type, EVENTLOG_ERROR_TYPE);
  CHECK_EQ(events[0].id, 7);
  CHECK_EQ(events[0].text.size(), 31'000);

  CHECK_EQ(events[1].type, EVENTLOG_INFORMATION_TYPE);
  CHECK(events[1].text == L"12:00:00 caf\u00E9");

  CHECK_EQ(events[2].type, EVENTLOG_WARNING_TYPE);
  CHECK_EQ(events[2].id, 1000);
  CHECK(events[2].text == L"caf\u00E9");
#endif
}

/***/
TEST_CASE("reject_an_empty_source")
{
#if defined(_WIN32) && !defined(QUILL_NO_EXCEPTIONS)
  if (!is_wine())
  {
    REQUIRE_THROWS_AS(quill::WindowsEventLogSink{std::string{}}, quill::QuillError);
  }
#endif
}

TEST_SUITE_END();
