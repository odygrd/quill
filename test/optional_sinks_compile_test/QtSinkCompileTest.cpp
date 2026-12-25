// The Qt headers come first: they define signals, slots and emit, and the Quill headers still have to compile
#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QCoreApplication>
#include <QObject>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QString>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextEdit>
#include <QThread>

#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/sinks/QtSink.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
void require(bool condition, char const* message)
{
  if (!condition)
  {
    std::fprintf(stderr, "Failed: %s\n", message);
    std::exit(EXIT_FAILURE);
  }
}

quill::Logger* create_logger(std::string const& name, std::shared_ptr<quill::Sink> sink)
{
  return quill::Frontend::create_or_get_logger(
    name, std::move(sink), quill::PatternFormatterOptions{"%(log_level:<8) %(message)"});
}

/** Waits until the backend handed the lines over, then runs the event loop */
void show_lines(quill::Logger* logger)
{
  logger->flush_log();
  QCoreApplication::processEvents();
}

QBrush line_colour(QTextDocument const& document, int line)
{
  return document.findBlockByNumber(line).begin().fragment().charFormat().foreground();
}

void test_text_widgets()
{
  QPlainTextEdit plain_text_edit;
  QTextEdit text_edit;

  quill::QtSinkConfig config;
  config.assign_colour_to_log_level(quill::LogLevel::Error, QColor{1, 2, 3});
  config.set_override_pattern_formatter_options(quill::PatternFormatterOptions{"[%(message)]"});

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "text_widgets",
    {quill::Frontend::create_or_get_sink<quill::QtSink>("plain_text_edit", &plain_text_edit),
     quill::Frontend::create_or_get_sink<quill::QtSink>("text_edit", &text_edit, config)},
    quill::PatternFormatterOptions{"%(log_level:<8) %(message)"});

  LOG_INFO(logger, "Ελλάδα {}", 1);
  LOG_ERROR(logger, "two\nlines");

  logger->flush_log();
  require(plain_text_edit.toPlainText().isEmpty(), "Only the event loop changes a widget");

  QCoreApplication::processEvents();

  require(plain_text_edit.toPlainText() == QString::fromUtf8("INFO     Ελλάδα 1\nERROR    two\nERROR    lines"),
          "The QPlainTextEdit has the lines of the log");
  require(text_edit.toPlainText() == QString::fromUtf8("[Ελλάδα 1]\n[two]\n[lines]"),
          "The QTextEdit has the lines with the pattern of its sink");

  require(line_colour(*plain_text_edit.document(), 0).style() == Qt::NoBrush,
          "An info line has the text colour of the widget");
  require(line_colour(*text_edit.document(), 2).color() == QColor{1, 2, 3},
          "An error line has the configured colour");

  quill::Frontend::remove_logger_blocking(logger);
}

void test_scrolling()
{
  QPlainTextEdit text_edit;
  text_edit.setMaximumBlockCount(500);
  text_edit.show();

  quill::Logger* logger = create_logger(
    "scrolling", quill::Frontend::create_or_get_sink<quill::QtSink>("scrolling", &text_edit));

  // More than a batch, so that the lines come in several
  for (int i = 0; i < 2500; ++i)
  {
    LOG_INFO(logger, "line {}", i);
  }

  show_lines(logger);

  QScrollBar* const scroll_bar = text_edit.verticalScrollBar();
  require(text_edit.blockCount() == 500, "The widget keeps the last lines");
  require(text_edit.document()->findBlockByNumber(0).text() == QString{"INFO     line 2000"},
          "All batches arrived in order");
  require((scroll_bar->maximum() > 0) && (scroll_bar->value() == scroll_bar->maximum()),
          "The widget follows the log");

  scroll_bar->setValue(10);
  LOG_INFO(logger, "one more");
  show_lines(logger);
  require(scroll_bar->value() < scroll_bar->maximum(),
          "The widget stays where the user scrolled to");

  quill::Frontend::remove_logger_blocking(logger);
}

void test_scrolling_of_a_widget_that_is_shown_later()
{
  QTextEdit text_edit;
  quill::Logger* logger = create_logger(
    "shown_later", quill::Frontend::create_or_get_sink<quill::QtSink>("shown_later", &text_edit));

  for (int i = 0; i < 200; ++i)
  {
    LOG_INFO(logger, "line {}", i);
  }

  show_lines(logger);
  text_edit.show();
  QCoreApplication::processEvents();

  for (int i = 0; i < 200; ++i)
  {
    LOG_INFO(logger, "line {}", i);
  }

  show_lines(logger);

  QScrollBar* const scroll_bar = text_edit.verticalScrollBar();
  require(scroll_bar->maximum() - scroll_bar->value() < scroll_bar->singleStep(),
          "The widget follows the log");

  quill::Frontend::remove_logger_blocking(logger);
}

void test_object()
{
  auto object = std::make_unique<QObject>();
  std::vector<std::string> received;

  auto sink = quill::Frontend::create_or_get_sink<quill::QtSink>(
    "object", object.get(),
    [&received, context = object.get()](std::vector<quill::QtLogLine> const& lines)
    {
      require(QThread::currentThread() == context->thread(),
              "The thread of the object gets the lines");

      for (quill::QtLogLine const& line : lines)
      {
        require(line.log_level == quill::LogLevel::Warning, "A line has its log level");
        received.push_back(line.text.toStdString());
      }
    });

  quill::Logger* logger = create_logger("object", std::move(sink));

  std::thread{[logger]() { LOG_WARNING(logger, "from a thread"); }}.join();
  show_lines(logger);
  require(received == std::vector<std::string>{"WARNING  from a thread"},
          "The object gets the lines");

  // The sink is destroyed before the event loop runs
  LOG_WARNING(logger, "last");
  quill::Frontend::remove_logger_blocking(logger);
  QCoreApplication::processEvents();
  require(received.size() == 2, "The object gets the lines of a removed logger");

  logger = create_logger("destroyed_object",
                         quill::Frontend::create_or_get_sink<quill::QtSink>(
                           "destroyed_object", object.get(),
                           [](std::vector<quill::QtLogLine> const&)
                           { require(false, "A destroyed object gets no lines"); }));

  LOG_WARNING(logger, "before the object is destroyed");
  logger->flush_log();
  object.reset();
  LOG_WARNING(logger, "after the object is destroyed");
  show_lines(logger);
}
} // namespace

int main(int argc, char** argv)
{
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QApplication const application{argc, argv};

  quill::Backend::start();

  test_text_widgets();
  test_scrolling();
  test_scrolling_of_a_widget_that_is_shown_later();
  test_object();

  quill::Backend::stop();
}
