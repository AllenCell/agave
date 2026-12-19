#include "StatisticsDockWidget.h"

#include "renderlib/ImageXYZC.h"

namespace {
void
addMetadata(QTreeWidgetItem* parent, const nlohmann::json& metadata)
{
  if (!metadata.is_object()) {
    return;
  }
  for (auto it = metadata.begin(); it != metadata.end(); ++it) {
    auto* item = new QTreeWidgetItem(parent);
    item->setText(0, QString::fromStdString(it.key()));
    if (it.value().is_object()) {
      addMetadata(item, it.value());
    } else {
      item->setText(1, QString::fromStdString(it.value().is_string()
                                                   ? it.value().get<std::string>()
                                                   : it.value().dump()));
    }
  }
}
}

QStatisticsDockWidget::QStatisticsDockWidget(QWidget* pParent)
  : QDockWidget(pParent)
  , m_MainWidget(this)
  , m_MainLayout()
  , m_StatisticsWidget(&m_MainWidget)
  , m_Tabs(&m_MainWidget)
  , m_DataTree(&m_Tabs)
{
  setWindowTitle("Status");

  m_MainLayout.setContentsMargins(0, 0, 8, 0);
  m_MainLayout.setSpacing(0);
  m_MainWidget.setLayout(&m_MainLayout);
  m_DataTree.setColumnCount(2);
  m_DataTree.setHeaderLabels({ tr("Property"), tr("Value") });
  m_Tabs.addTab(&m_DataTree, tr("Data"));
  m_Tabs.addTab(&m_StatisticsWidget, tr("Performance"));
  m_MainLayout.addWidget(&m_Tabs, 0, 0);

  setWidget(&m_MainWidget);
}

void
QStatisticsDockWidget::setDataInfo(const Serialize::VolumeEntry& entry,
                                   uint32_t entryIndex,
                                   uint32_t entryCount,
                                   const ImageXYZC& image,
                                   int resolutionLevel)
{
  m_DataTree.clear();
  auto add = [this](QTreeWidgetItem* parent, const QString& name, const QString& value) {
    auto* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(&m_DataTree);
    item->setText(0, name);
    item->setText(1, value);
    return item;
  };
  add(nullptr, tr("Volume entry"), tr("%1 of %2").arg(entryIndex + 1).arg(entryCount));
  add(nullptr, tr("Name"), QString::fromStdString(entry.name));
  add(nullptr, tr("Dimensions"), tr("%1 × %2 × %3 × %4")
    .arg(image.sizeX()).arg(image.sizeY()).arg(image.sizeZ()).arg(image.sizeC()));
  add(nullptr, tr("Voxel spacing"), tr("%1 × %2 × %3 %4")
    .arg(image.physicalSizeX()).arg(image.physicalSizeY()).arg(image.physicalSizeZ())
    .arg(QString::fromStdString(image.spatialUnits())));
  add(nullptr, tr("Resolution level"), QString::number(resolutionLevel));
  auto* sources = add(nullptr, tr("Sources"), QString::number(entry.sources.size()));
  for (const auto& source : entry.sources) {
    auto* item = add(sources, QString::fromStdString(source.url), QString());
    add(item, tr("Source scene"), QString::number(source.scene));
    add(item, tr("Subpath"), QString::fromStdString(source.subpath));
    add(item, tr("Selected channels"), source.channels.empty()
                                              ? tr("All") : QString::number(source.channels.size()));
  }
  auto* metadata = add(nullptr, tr("Metadata"), QString());
  addMetadata(metadata, entry.metadata);
  m_DataTree.expandToDepth(0);
  m_DataTree.resizeColumnToContents(0);
}
