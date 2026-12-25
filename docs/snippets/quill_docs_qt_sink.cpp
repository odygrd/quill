#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/core/LogLevel.h"
#include "quill/sinks/FileSink.h"
#include "quill/sinks/QtSink.h"

#include <QApplication>
#include <QMessageLogContext>
#include <QPlainTextEdit>
#include <QString>
#include <QtGlobal>

#include <cstdint>
#include <cstdlib>

/** Sends the messages of Qt itself, e.g. of qDebug() and qWarning(), to the logger "root" */
void log_qt_message(QtMsgType type, QMessageLogContext const& context, QString const& message)
{
  quill::Logger* logger = quill::Frontend::get_logger("root");
  quill::LogLevel const log_level = (type == QtDebugMsg) ? quill::LogLevel::Debug
    : (type == QtInfoMsg)                                ? quill::LogLevel::Info
    : (type == QtWarningMsg)                             ? quill::LogLevel::Warning
    : (type == QtCriticalMsg)                            ? quill::LogLevel::Error
                                                         : quill::LogLevel::Critical;

  // A release build of Qt code has no source location, unless it defines QT_MESSAGELOGCONTEXT
  LOG_RUNTIME_METADATA(logger, log_level, context.file ? context.file : "",
                       static_cast<uint32_t>(context.line),
                       context.function ? context.function : "", "{}", qUtf8Printable(message));

  if (type == QtFatalMsg)
  {
    logger->flush_log(); // Qt ends the program when this function returns
  }
}

int main(int argc, char** argv)
{
  QApplication const application{argc, argv};

  QPlainTextEdit log_window;
  log_window.setReadOnly(true);
  log_window.setMaximumBlockCount(10'000); // removes the oldest lines
  log_window.show();

  quill::Backend::start();

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "root",
    {quill::Frontend::create_or_get_sink<quill::FileSink>("qt_application.log"),
     quill::Frontend::create_or_get_sink<quill::QtSink>("log_window", &log_window)});

  qInstallMessageHandler(log_qt_message);
  std::atexit([]() { qInstallMessageHandler(nullptr); }); // Qt can print after the loggers are gone

  LOG_INFO(logger, "Written to the file and shown in the window");
  LOG_ERROR(logger, "Shown in red");
  qWarning("From Qt");

  return QApplication::exec();
}
