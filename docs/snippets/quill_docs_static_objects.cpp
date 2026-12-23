#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/ConsoleSink.h"

/** Starts the backend on the first call. Its options belong here: a running backend keeps them */
quill::Logger* app_logger()
{
  static quill::Logger* const logger = []()
  {
    quill::Backend::start();

    return quill::Frontend::create_or_get_logger(
      "app", quill::Frontend::create_or_get_sink<quill::ConsoleSink>("console"));
  }();

  return logger;
}

class Service
{
public:
  Service() : _logger{app_logger()} { LOG_INFO(_logger, "Service started"); }
  ~Service() { LOG_INFO(_logger, "Service stopped"); }

private:
  quill::Logger* _logger;
};

Service service;

int main() { LOG_INFO(app_logger(), "Application started"); }
