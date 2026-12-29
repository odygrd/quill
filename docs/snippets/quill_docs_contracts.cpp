#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/LogLevel.h"
#include "quill/sinks/ConsoleSink.h"

#include <contracts>
#include <source_location>

// The program calls it for each violation, instead of the handler of the compiler
void handle_contract_violation(std::contracts::contract_violation const& violation)
{
  quill::Logger* logger = quill::Frontend::get_logger("root");
  if (logger == nullptr)
  {
    return;
  }

  std::source_location const location = violation.location();
  QUILL_LOG_RUNTIME_METADATA(logger, quill::LogLevel::Critical, location.file_name(), location.line(),
                             location.function_name(), "Contract violated: {}", violation.comment());

  // The program can end after this function returns
  logger->flush_log();
}

double average(double total, int count) pre(count > 0) { return total / count; }

int main()
{
  quill::Backend::start();

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root", quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console"));

  LOG_INFO(logger, "Average: {}", average(10.0, 4));
  LOG_INFO(logger, "Average: {}", average(10.0, 0));
}
