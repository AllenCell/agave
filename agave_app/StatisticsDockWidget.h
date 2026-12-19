#pragma once

#include "StatisticsWidget.h"
#include "Serialize.h"

#include <QDockWidget>
#include <QGraphicsScene>
#include <QGridLayout>
#include <QWidget>
#include <QTabWidget>
#include <QTreeWidget>
#include <QtGui>

class ImageXYZC;

class QStatisticsDockWidget : public QDockWidget
{
  Q_OBJECT

public:
  QStatisticsDockWidget(QWidget* pParent = nullptr);
  void setStatus(std::shared_ptr<CStatus> s) { m_StatisticsWidget.set(s); }
  void setDataInfo(const Serialize::VolumeEntry& entry,
                   uint32_t entryIndex,
                   uint32_t entryCount,
                   const ImageXYZC& image,
                   int resolutionLevel);

private:
  QWidget m_MainWidget;
  QGridLayout m_MainLayout;
  QStatisticsWidget m_StatisticsWidget;
  QTabWidget m_Tabs;
  QTreeWidget m_DataTree;
  QGraphicsScene m_scene;
};
