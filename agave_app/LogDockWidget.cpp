#include "LogDockWidget.h"

#include <QApplication>
#include <QPlainTextEdit>
#include <QPointer>

LogDockWidget::LogDockWidget(QWidget* parent)
  : QDockWidget(tr("Log console"), parent)
{
  setObjectName("logConsoleDock");
  setAllowedAreas(Qt::AllDockWidgetAreas);
  auto* logText = new QPlainTextEdit(this);
  logText->setReadOnly(true);
  logText->setMaximumBlockCount(10000);
  setWidget(logText);

  QPointer<QPlainTextEdit> safeLogText(logText);
  m_logSinkId = Logging::AddSink([safeLogText](const std::string& line) {
    QMetaObject::invokeMethod(
      qApp,
      [safeLogText, line]() {
        if (safeLogText) {
          safeLogText->appendPlainText(QString::fromStdString(line).trimmed());
        }
      },
      Qt::QueuedConnection);
  }, spdlog::level::trace, true);
}

LogDockWidget::~LogDockWidget()
{
  Logging::RemoveSink(m_logSinkId);
}
