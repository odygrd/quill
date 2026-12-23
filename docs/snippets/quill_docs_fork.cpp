#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/FileSink.h"

#include <sys/wait.h>
#include <unistd.h>
#include <utility>

int main()
{
  quill::Backend::start();

  auto file_sink = quill::Frontend::create_or_get_sink<quill::FileSink>("app.log");
  quill::Logger* logger = quill::Frontend::create_or_get_logger("root", std::move(file_sink));

  LOG_INFO(logger, "Hello from Parent {}", 123);

  pid_t const child_pid = fork();

  if (child_pid == 0)
  {
    // The child has the loggers of the parent, but not its backend thread
    quill::Backend::start();

    LOG_INFO(logger, "Hello from Child {}", 123);
    return 0;
  }

  waitpid(child_pid, nullptr, 0);
}
