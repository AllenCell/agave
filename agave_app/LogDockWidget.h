#pragma once

#include "renderlib/Logging.h"

#include <QDockWidget>

class LogDockWidget : public QDockWidget
{
public:
  explicit LogDockWidget(QWidget* parent = nullptr);
  ~LogDockWidget() override;

private:
  Logging::SinkId m_logSinkId = 0;
};
