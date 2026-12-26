#include "doctest/doctest.h"

#if defined(_WIN32)
  #include "quill/sinks/LogRecord.h"
  #include "quill/sinks/WindowsDebuggerSink.h"

  #include <string>
  #include <string_view>
  #include <windows.h>

namespace
{
std::wstring written_text;

/** OutputDebugStringW() raises an exception with the text, which a debugger handles before this function */
LONG CALLBACK take_debug_text(EXCEPTION_POINTERS* exception)
{
  constexpr DWORD debug_text_exception{0x4001000A};
  EXCEPTION_RECORD const& record = *exception->ExceptionRecord;

  if (record.ExceptionCode != debug_text_exception)
  {
    return EXCEPTION_CONTINUE_SEARCH;
  }

  written_text = reinterpret_cast<wchar_t const*>(record.ExceptionInformation[1]);
  return EXCEPTION_CONTINUE_EXECUTION;
}
} // namespace
#endif

TEST_SUITE_BEGIN("WindowsDebuggerSink");

/***/
TEST_CASE("write_to_the_debugger")
{
#if defined(_WIN32)
  if (::IsDebuggerPresent())
  {
    return;
  }

  PVOID const handler = ::AddVectoredExceptionHandler(1, &take_debug_text);
  REQUIRE_NE(handler, nullptr);

  // The statement is a part of a longer buffer, so the sink has to terminate it
  std::string const buffer{"12:00:00 caf\xC3\xA9\nnext"};

  quill::LogRecord record;
  record.log_message = "caf\xC3\xA9";
  record.log_statement = std::string_view{buffer.data(), buffer.size() - 4};

  // Nothing without a debugger
  quill::WindowsDebuggerSink{}.write_log(record);
  CHECK(written_text.empty());

  quill::WindowsDebuggerSinkConfig config;
  config.set_check_debugger_present(false);
  quill::WindowsDebuggerSink{config}.write_log(record);
  CHECK(written_text == L"12:00:00 caf\u00E9\n");

  ::RemoveVectoredExceptionHandler(handler);
#endif
}

TEST_SUITE_END();
