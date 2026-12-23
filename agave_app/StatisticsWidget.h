#pragma once

#include "renderlib/Status.h"

#include <QGridLayout>
#include <QTreeWidget>

class CStatus;

class QStatisticsWidget : public QTreeWidget
{
  Q_OBJECT

public:
  QStatisticsWidget(QWidget* pParent = nullptr);
  ~QStatisticsWidget() override;

  QSize sizeHint() const override;

  void Init();
  void ExpandAll(const bool& Expand);

  void set(std::shared_ptr<CStatus> status);

private:
  void PopulateTree();
  QTreeWidgetItem* AddItem(QTreeWidgetItem* pParent,
                           const QString& Property,
                           const QString& Value = "",
                           const QString& Unit = "",
                           const QString& Icon = "");
  void UpdateStatistic(const QString& Group,
                       const QString& Name,
                       const QString& Value,
                       const QString& Unit,
                       const QString& Icon = "");
  QTreeWidgetItem* FindItem(const QString& Name);
  void RemoveChildren(const QString& Name);

public:
  void OnRenderBegin();
  void OnRenderEnd();
  void OnStatisticChanged(const QString& Group,
                          const QString& Name,
                          const QString& Value,
                          const QString& Unit,
                          const QString& Icon = "");

private:
  QGridLayout m_MainLayout;

  class MyStatusObserver : public IStatusObserver
  {
  public:
    virtual ~MyStatusObserver() {}
    void RenderBegin() override { mWidget->OnRenderBegin(); }
    void RenderEnd() override { mWidget->OnRenderEnd(); }
    void PreRenderFrame() override {}
    void PostRenderFrame() override {}
    void RenderPause(const bool& Paused) override {}
    void Resize() override {}
    void LoadPreset(const std::string& PresetName) override {}
    void StatisticChanged(const std::string& Group,
                          const std::string& Name,
                          const std::string& Value,
                          const std::string& Unit = "",
                          const std::string& Icon = "") override
    {
      mWidget->OnStatisticChanged(QString::fromStdString(Group),
                                  QString::fromStdString(Name),
                                  QString::fromStdString(Value),
                                  QString::fromStdString(Unit),
                                  QString::fromStdString(Icon));
    }
    // convoluted, yes
    QStatisticsWidget* mWidget;
  } mStatusObserver;

  std::shared_ptr<CStatus> mStatusObject;
};
