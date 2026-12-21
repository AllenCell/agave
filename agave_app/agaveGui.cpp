// Include first to avoid clash with Windows headers pulled in via
// QtCore/qt_windows.h; they define VOID and HALFTONE which clash with
// the TIFF enums.
#include <memory>

#include "agaveGui.h"

#include "VulkanView3D.h"

#include "renderlib/AppScene.h"
#include "renderlib/ImageXYZC.h"
#include "renderlib/Logging.h"
#include "renderlib/Status.h"
#include "renderlib/VoleState.h"
#include "renderlib/VolumeDimensions.h"
#include "renderlib/CacheManager.h"
#include "renderlib/CombinedVolumeLoader.h"
#include "renderlib/gfxapi/Backend.h"
#include "renderlib/io/FileReader.h"
#include "renderlib/io/FileReaderTestVolume.h"
#include "renderlib/renderlib.h"
#include "renderlib/version.hpp"

#include "AppearanceDockWidget.h"
#include "BffManifest.h"
#include "CacheSettingsDockWidget.h"
#include "CameraDockWidget.h"
#include "Serialize.h"
#include "SliceDockWidget.h"
#include "StatisticsDockWidget.h"
#include "TimelineDockWidget.h"
#include "ViewToolbar.h"
#include "ViewerState.h"
#include "aboutDialog.h"
#include "citationDialog.h"
#include "loadDialog.h"
#include "renderDialog.h"

#include <QAction>
#include <QComboBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QLabel>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QToolBar>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <filesystem>

const QString darkStyleSheet = R"(
QToolTip{padding:3px;}
QPushButton#rotateBtn { icon: url(":/icons/dark/rotate.svg"); qproperty-icon: url(":/icons/dark/rotate.svg") }
QPushButton#translateBtn { icon: url(":/icons/dark/translate.svg"); qproperty-icon: url(":/icons/dark/translate.svg") }
QPushButton#axisHelperBtn { icon: url(":/icons/dark/coordinates.svg"); qproperty-icon: url(":/icons/dark/coordinates.svg") }
QPushButton#homeBtn { icon: url(":/icons/dark/Home-icon.svg"); qproperty-icon: url(":/icons/dark/Home-icon.svg") }
QPushButton#frameViewBtn { icon: url(":/icons/dark/frameView.svg"); qproperty-icon: url(":/icons/dark/frameView.svg")}
QPushButton#topViewBtn { icon: url(":/icons/dark/topView.svg"); qproperty-icon: url(":/icons/dark/topView.svg") }
QPushButton#bottomViewBtn { icon: url(":/icons/dark/bottomView.svg"); qproperty-icon: url(":/icons/dark/bottomView.svg") }
QPushButton#frontViewBtn { icon: url(":/icons/dark/frontView.svg"); qproperty-icon: url(":/icons/dark/frontView.svg") }
QPushButton#backViewBtn { icon: url(":/icons/dark/backView.svg"); qproperty-icon: url(":/icons/dark/backView.svg") }
QPushButton#leftViewBtn { icon: url(":/icons/dark/leftView.svg"); qproperty-icon: url(":/icons/dark/leftView.svg") }
QPushButton#rightViewBtn { icon: url(":/icons/dark/rightView.svg"); qproperty-icon: url(":/icons/dark/rightView.svg") }
QPushButton#anyViewBtn { icon: url(":/icons/dark/anyView.svg"); qproperty-icon: url(":/icons/dark/anyView.svg") }
QPushButton#orthoViewBtn[state="0"] { icon: url(":/icons/dark/perspView.svg"); qproperty-icon: url(":/icons/dark/perspView.svg") }
QPushButton#orthoViewBtn[state="1"] { icon: url(":/icons/dark/orthoView.svg"); qproperty-icon: url(":/icons/dark/orthoView.svg")  }
QPushButton#lockAspectRatioBtn[checked="true"] { icon: url(":/icons/dark/linked.png"); qproperty-icon: url(":/icons/dark/linked.png") }
QPushButton#lockAspectRatioBtn[checked="false"] { icon: url(":/icons/dark/unlinked.png"); qproperty-icon: url(":/icons/dark/unlinked.png") }
QMenu#quickViewsMenu {border-radius: 2px;}
)";
const QString lightStyleSheet = R"(
QToolTip{padding:3px;}
QPushButton#rotateBtn { icon: url(":/icons/light/rotate.svg"); qproperty-icon: url(":/icons/light/rotate.svg") }
QPushButton#translateBtn { icon: url(":/icons/light/translate.svg"); qproperty-icon: url(":/icons/light/translate.svg") }
QPushButton#axisHelperBtn { icon: url(":/icons/light/coordinates.svg"); qproperty-icon: url(":/icons/light/coordinates.svg") }
QPushButton#homeBtn { icon: url(":/icons/light/Home-icon.svg"); qproperty-icon: url(":/icons/light/Home-icon.svg") }
QPushButton#frameViewBtn { icon: url(":/icons/light/frameView.svg"); qproperty-icon: url(":/icons/light/frameView.svg") }
QPushButton#topViewBtn { icon: url(":/icons/light/topView.svg"); qproperty-icon: url(":/icons/light/topView.svg") }
QPushButton#bottomViewBtn { icon: url(":/icons/light/bottomView.svg"); qproperty-icon: url(":/icons/light/bottomView.svg") }
QPushButton#frontViewBtn { icon: url(":/icons/light/frontView.svg"); qproperty-icon: url(":/icons/light/frontView.svg") }
QPushButton#backViewBtn { icon: url(":/icons/light/backView.svg"); qproperty-icon: url(":/icons/light/backView.svg") }
QPushButton#leftViewBtn { icon: url(":/icons/light/leftView.svg"); qproperty-icon: url(":/icons/light/leftView.svg") }
QPushButton#rightViewBtn { icon: url(":/icons/light/rightView.svg"); qproperty-icon: url(":/icons/light/rightView.svg") }
QPushButton#anyViewBtn { icon: url(":/icons/light/anyView.svg"); qproperty-icon: url(":/icons/light/anyView.svg") }
QPushButton#orthoViewBtn[state="0"] { icon: url(":/icons/light/perspView.svg"); qproperty-icon: url(":/icons/light/perspView.svg") }
QPushButton#orthoViewBtn[state="1"] { icon: url(":/icons/light/orthoView.svg"); qproperty-icon: url(":/icons/light/orthoView.svg")  }
QPushButton#lockAspectRatioBtn[checked="true"] { icon: url(":/icons/light/linked.png"); qproperty-icon: url(":/icons/light/linked.png") }
QPushButton#lockAspectRatioBtn[checked="false"] { icon: url(":/icons/light/unlinked.png"); qproperty-icon: url(":/icons/light/unlinked.png") }
QMenu#quickViewsMenu {border-radius: 2px;}
)";

agaveGui::agaveGui(QWidget* parent)
  : QMainWindow(parent)
{
  m_ui.setupUi(this);

  auto sh = QGuiApplication::styleHints();
  m_colorScheme = sh->colorScheme();
  if (m_colorScheme == Qt::ColorScheme::Dark) {
    setStyleSheet(darkStyleSheet);
  } else if (m_colorScheme == Qt::ColorScheme::Light) {
    setStyleSheet(lightStyleSheet);
  }

  // create actions first so they can be deposited in other gui elements
  createActions();
  createMenus();
  createToolbars();
  m_settings.load();
  createDockWindows();
  setDockOptions(AllowTabbedDocks);

  m_settings.applyCacheToRenderlib();
  connect(m_cacheSettingsDockWidget->widget()->applyButton(), &QPushButton::clicked, this, [this]() {
    m_cacheSettingsDockWidget->widget()->writeToSettings();
    m_settings.applyCacheToRenderlib();
    m_timelinedock->timelineWidget().updateUiFromSettings();
    m_settings.save();
  });
  connect(m_cacheSettingsDockWidget->widget()->clearDiskButton(), &QPushButton::clicked, this, [this]() {
    // Show the directory that will actually be cleared.
    QString cacheDir = QString::fromStdString(CacheManager::instance().getCacheDirectory());
    QMessageBox::StandardButton reply =
      QMessageBox::question(this,
                            tr("Clear disk cache"),
                            tr("Delete all cached volume data in:\n%1\n\nThis cannot be undone.").arg(cacheDir),
                            QMessageBox::Yes | QMessageBox::No,
                            QMessageBox::No);
    if (reply == QMessageBox::Yes) {
      CacheManager::instance().clearDiskCache();
    }
  });

  m_tabs = new QTabWidget(this);

  QHBoxLayout* mainLayout = new QHBoxLayout;
  mainLayout->addWidget(m_tabs);

  QWidget* central = new QWidget(this);
  central->setLayout(mainLayout);

  setCentralWidget(central);

  connect(m_tabs, SIGNAL(currentChanged(int)), this, SLOT(tabChanged(int)));

  connect(&m_timelinedock->timelineWidget(), &QTimelineWidget::timeChanged, this, [this](int newTime) {
    // we have loaded new data and need to update the channel histograms at least.
    m_appearanceDockWidget->onTimeChanged(newTime);
  });
  connect(m_slicedock, &SliceDockWidget::sliceChanged, this, &agaveGui::onSliceChanged);

  // add the single 3d view as a tab. Use the view that matches the active
  // graphics backend: the Vulkan swapchain view when running on Vulkan, the
  // QOpenGLWidget view otherwise.
#if AGAVE_HAS_VULKAN
  gfxApi::Backend* backend = renderlib::graphicsBackend();
  if (backend && backend->kind() == gfxApi::BackendKind::Vulkan) {
    m_view = new VulkanView3D(&m_qcamera, &m_qrendersettings, &m_renderSettings, this);
  } else
#endif
  {
    m_view = new GLView3D(&m_qcamera, &m_qrendersettings, &m_renderSettings, this);
  }
  QObject::connect(m_view->asWidget(), SIGNAL(ChangedRenderer()), this, SLOT(OnUpdateRenderer()));
  connect(&m_qrendersettings, &QRenderSettings::ChangedRenderer, this, &agaveGui::onViewModeChanged);

  m_view->asWidget()->setObjectName("glcontainer");
  // We need a minimum size or else the size defaults to zero.
  m_view->asWidget()->setMinimumSize(256, 512);
  m_view->asWidget()->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

  // TODO can make this a custom widget that exposes the toolbar and the view
  m_viewWithToolbar = new QWidget(this);
  auto vlayout = new QVBoxLayout();
  vlayout->setContentsMargins(0, 0, 0, 0);
  vlayout->setSpacing(2);
  m_viewToolbar = new ViewToolbar(m_viewWithToolbar);
  connect(m_viewToolbar->resolutionMode,
          QOverload<int>::of(&QComboBox::currentIndexChanged),
          this,
          &agaveGui::selectResolutionMode);
  connect(m_viewToolbar->resolutionLevel,
          QOverload<int>::of(&QComboBox::currentIndexChanged),
          this,
          &agaveGui::selectResolutionLevel);
  connect(m_viewToolbar->topViewButton, &QPushButton::clicked, this, &agaveGui::view_top);
  connect(m_viewToolbar->bottomViewButton, &QPushButton::clicked, this, &agaveGui::view_bottom);
  connect(m_viewToolbar->leftViewButton, &QPushButton::clicked, this, &agaveGui::view_left);
  connect(m_viewToolbar->rightViewButton, &QPushButton::clicked, this, &agaveGui::view_right);
  connect(m_viewToolbar->frontViewButton, &QPushButton::clicked, this, &agaveGui::view_front);
  connect(m_viewToolbar->backViewButton, &QPushButton::clicked, this, &agaveGui::view_back);
  connect(m_viewToolbar->frameViewButton, &QPushButton::clicked, this, &agaveGui::view_frame);
  connect(m_viewToolbar->homeButton, &QPushButton::clicked, this, &agaveGui::view_reset);
  connect(m_viewToolbar->orthoViewButton, &QPushButton::clicked, this, &agaveGui::view_toggleProjection);
  connect(m_viewToolbar->axisHelperButton, &QPushButton::clicked, this, &agaveGui::showAxisHelper);
  vlayout->addWidget(m_viewToolbar);
  vlayout->addWidget(m_view->asWidget(), 1);

  m_viewWithToolbar->setLayout(vlayout);

  onViewModeChanged(m_qrendersettings.GetRendererType());

  m_tabs->addTab(m_viewWithToolbar, "None");

  QString windowTitle =
    QApplication::instance()->applicationName() + " " + QApplication::instance()->applicationVersion();
  setWindowTitle(windowTitle);

  m_appScene.initLights();

  // find a nice size to init agave
  QScreen* screen = QApplication::primaryScreen();
  QRect screenGeometry = screen->geometry();
  int height = screenGeometry.height();
  int width = screenGeometry.width();
  resize(width * 0.8, height * 0.8);
  // consider resizeDocks to widen the appearance dock
}

void
agaveGui::OnUpdateRenderer()
{
  std::shared_ptr<CStatus> s = m_view->getStatus();
  m_statisticsDockWidget->setStatus(s);
  // s->onNewImage(info.fileName(), &m_appScene);
}

void
agaveGui::onViewModeChanged(int rendererType)
{
  const bool is3d = rendererType < 2;
  const bool isSingleSlice = rendererType >= 2 && rendererType <= 4;

  switch (rendererType) {
    case 2:
      m_renderSettings.m_SliceView.mode = SliceViewMode::Z;
      break;
    case 3:
      m_renderSettings.m_SliceView.mode = SliceViewMode::Y;
      break;
    case 4:
      m_renderSettings.m_SliceView.mode = SliceViewMode::X;
      break;
    case 5:
      m_renderSettings.m_SliceView.mode = SliceViewMode::Triple;
      break;
    default:
      break;
  }

  if (m_slicedock) {
    if (!isSingleSlice) {
      m_slicedock->stopPlayback();
    }
    m_slicedock->setSliceState(m_renderSettings.m_SliceView);
    m_slicedock->setVisible(isSingleSlice);
    m_slicedock->toggleViewAction()->setEnabled(isSingleSlice);
  }
  if (m_cameradock) {
    m_cameradock->setEnabled(is3d);
  }
  if (m_viewToolbar) {
    m_viewToolbar->setRendererMode(rendererType);
  }
  if (m_toggleCameraProjectionAction) {
    m_toggleCameraProjectionAction->setEnabled(is3d);
  }
  if (m_toggleRotateControlsAction) {
    m_toggleRotateControlsAction->setEnabled(is3d);
    m_toggleRotateControlsAction->setChecked(false);
  }
  if (m_toggleTranslateControlsAction) {
    m_toggleTranslateControlsAction->setEnabled(is3d);
    m_toggleTranslateControlsAction->setChecked(false);
  }
  if (!is3d && m_view) {
    m_view->showRotateControls(false);
    m_view->showTranslateControls(false);
  }
}

void
agaveGui::onSliceChanged(SliceViewMode mode, int index)
{
  if (m_renderSettings.m_SliceView.mode != mode || !m_renderSettings.m_SliceView.isSingleSlice()) {
    return;
  }
  m_renderSettings.m_SliceView.setActiveIndex(index);
  m_renderSettings.m_DirtyFlags.SetFlag(RenderParamsDirty);
}

void
agaveGui::refreshSliceState(bool centerIndices)
{
  if (m_appScene.m_volume) {
    m_renderSettings.m_SliceView.setDimensions(glm::ivec3(static_cast<int>(m_appScene.m_volume->sizeX()),
                                                          static_cast<int>(m_appScene.m_volume->sizeY()),
                                                          static_cast<int>(m_appScene.m_volume->sizeZ())),
                                               centerIndices);
  } else {
    m_renderSettings.m_SliceView.setDimensions(glm::ivec3(1), centerIndices);
  }
  if (m_slicedock) {
    m_slicedock->setSliceState(m_renderSettings.m_SliceView);
  }
  m_renderSettings.m_DirtyFlags.SetFlag(RenderParamsDirty);
}

void
agaveGui::createActions()
{
  // TODO ensure a proper title, shortcut, icon, and statustip for every action
  m_openAction = new QAction(tr("&Open file (.tiff, ...)"), this);
  m_openAction->setShortcuts(QKeySequence::Open);
  m_openAction->setStatusTip(tr("Open an existing volume file"));
  connect(m_openAction, SIGNAL(triggered()), this, SLOT(open()));

  m_openUrlAction = new QAction(tr("&Open from URL"), this);
  m_openUrlAction->setShortcuts(QKeySequence::Open);
  m_openUrlAction->setStatusTip(tr("Open an existing volume in the cloud"));
  connect(m_openUrlAction, SIGNAL(triggered()), this, SLOT(openUrl()));

  m_openDirectoryAction = new QAction(tr("&Open directory (.zarr, DICOM)"), this);
  m_openDirectoryAction->setShortcuts(QKeySequence::Open);
  m_openDirectoryAction->setStatusTip(tr("Open an existing volume from local directory"));
  connect(m_openDirectoryAction, SIGNAL(triggered()), this, SLOT(openDirectory()));

  m_openJsonAction = new QAction(tr("Open JSON..."), this);
  m_openJsonAction->setStatusTip(tr("Open an existing JSON settings file"));
  connect(m_openJsonAction, SIGNAL(triggered()), this, SLOT(openJson()));

  m_openVoleUrlAction = new QAction(tr("Open Vol-E &Link..."), this);
  m_openVoleUrlAction->setStatusTip(tr("Open a Vol-E share link, applying its image and settings"));
  connect(m_openVoleUrlAction, &QAction::triggered, this, &agaveGui::openVoleUrl);

  m_openVoleJsonAction = new QAction(tr("Open Vol-E JS&ON..."), this);
  m_openVoleJsonAction->setStatusTip(tr("Open a Vol-E JSON session file, applying its image and settings"));
  connect(m_openVoleJsonAction, &QAction::triggered, this, &agaveGui::openVoleJson);

  m_appendSourceAction = new QAction(tr("Append source as channels..."), this);
  m_appendSourceAction->setStatusTip(tr("Append channels from a local file, local directory, or URL"));
  connect(m_appendSourceAction, &QAction::triggered, this, &agaveGui::appendSource);

  m_openBffManifestAction = new QAction(tr("Open BFF file manifest..."), this);
  connect(m_openBffManifestAction, &QAction::triggered, this, &agaveGui::openBffManifest);

  m_quitAction = new QAction(tr("&Quit"), this);
  m_quitAction->setShortcuts(QKeySequence::Quit);
  m_quitAction->setStatusTip(tr("Quit the application"));
  connect(m_quitAction, SIGNAL(triggered()), this, SLOT(quit()));

  m_viewResetAction = new QAction(tr("&Reset"), this);
  m_viewResetAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
  m_viewResetAction->setToolTip(tr("Reset the current view"));
  m_viewResetAction->setStatusTip(tr("Reset the current view"));
  connect(m_viewResetAction, SIGNAL(triggered()), this, SLOT(view_reset()));

  m_dumpJsonAction = new QAction(tr("&Save to JSON"), this);
  m_dumpJsonAction->setStatusTip(tr("Save a file containing all render settings and loaded volume path"));
  connect(m_dumpJsonAction, SIGNAL(triggered()), this, SLOT(saveJson()));

  m_dumpPythonAction = new QAction(tr("&Save to Python script"), this);
  m_dumpPythonAction->setStatusTip(tr("Save a Python script usable with agave_py"));
  connect(m_dumpPythonAction, SIGNAL(triggered()), this, SLOT(savePython()));

  m_testMeshAction = new QAction(tr("&Open mesh..."), this);
  m_testMeshAction->setStatusTip(tr("Open a mesh obj file"));
  connect(m_testMeshAction, SIGNAL(triggered()), this, SLOT(openMeshDialog()));

  m_toggleCameraProjectionAction = new QAction(tr("Persp/Ortho"), this);
  m_toggleCameraProjectionAction->setToolTip(tr("Toggle perspective and orthographic camera projection modes"));
  m_toggleCameraProjectionAction->setStatusTip(tr("Toggle perspective and orthographic camera projection modes"));
  connect(m_toggleCameraProjectionAction, SIGNAL(triggered()), this, SLOT(view_toggleProjection()));

  m_saveImageAction = new QAction(tr("&Quick render..."), this);
  m_saveImageAction->setStatusTip(tr("Save the current render to an image file"));
  connect(m_saveImageAction, SIGNAL(triggered()), this, SLOT(saveImage()));

  m_renderAction = new QAction(tr("&Render..."), this);
  m_renderAction->setStatusTip(tr("Open the render dialog"));
  connect(m_renderAction, SIGNAL(triggered()), this, SLOT(onRenderAction()));

  m_aboutDialogAction = new QAction(tr("&About"), this);
  m_aboutDialogAction->setStatusTip(tr("Open the about dialog"));
  connect(m_aboutDialogAction, SIGNAL(triggered()), this, SLOT(onAboutDialogAction()));

  m_supportForumAction = new QAction(tr("&Support Forum"), this);
  m_supportForumAction->setStatusTip(tr("Open the support forum in your browser"));
  connect(m_supportForumAction, SIGNAL(triggered()), this, SLOT(onSupportForumAction()));

  m_documentationAction = new QAction(tr("&Documentation"), this);
  m_documentationAction->setStatusTip(tr("Open the documentation in your browser"));
  connect(m_documentationAction, SIGNAL(triggered()), this, SLOT(onDocumentationAction()));

  m_reportBugAction = new QAction(tr("&Report a bug"), this);
  m_reportBugAction->setStatusTip(tr("Open the bug reporting page in your browser"));
  connect(m_reportBugAction, SIGNAL(triggered()), this, SLOT(onReportBugAction()));

  m_sourceCodeAction = new QAction(tr("&Source code"), this);
  m_sourceCodeAction->setStatusTip(tr("Open the source code in your browser"));
  connect(m_sourceCodeAction, SIGNAL(triggered()), this, SLOT(onSourceCodeAction()));

  m_citationAction = new QAction(tr("&Cite AGAVE"), this);
  m_citationAction->setStatusTip(tr("Cite AGAVE in your research"));
  connect(m_citationAction, SIGNAL(triggered()), this, SLOT(onCitationAction()));

  m_toggleRotateControlsAction = new QAction(tr("&Rotate controls"), this);
  m_toggleRotateControlsAction->setObjectName("toggleRotateControlsAction");
  m_toggleRotateControlsAction->setStatusTip(tr("Show interactive controls in viewport for area light rotation angle"));
  m_toggleRotateControlsAction->setCheckable(true);
  m_toggleRotateControlsAction->setShortcut(QKeySequence(Qt::Key_R));
  // tie the action to the main app window.
  addAction(m_toggleRotateControlsAction);
  connect(m_toggleRotateControlsAction, &QAction::triggered, [this](bool checked) {
    // TODO restore to use checked state again when the action becomes more global
    this->m_view->showRotateControls(true);
  });

  m_toggleTranslateControlsAction = new QAction(tr("&Rotate controls"), this);
  m_toggleTranslateControlsAction->setObjectName("toggleTranslateControlsAction");
  m_toggleTranslateControlsAction->setStatusTip(
    tr("Show interactive controls in viewport for area light rotation angle"));
  m_toggleTranslateControlsAction->setCheckable(true);
  m_toggleTranslateControlsAction->setShortcut(QKeySequence(Qt::Key_T));
  // tie the action to the main app window.
  addAction(m_toggleTranslateControlsAction);
  connect(m_toggleTranslateControlsAction, &QAction::triggered, [this](bool checked) {
    // TODO restore to use checked state again when the action becomes more global
    this->m_view->showTranslateControls(true);
  });

  m_manipulatorModeGroup = new QActionGroup(this);
  m_manipulatorModeGroup->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
  m_manipulatorModeGroup->addAction(m_toggleRotateControlsAction);
  m_manipulatorModeGroup->addAction(m_toggleTranslateControlsAction);
}

void
agaveGui::createMenus()
{
  m_fileMenu = menuBar()->addMenu(tr("&File"));
  m_fileMenu->addAction(m_openAction);
  m_fileMenu->addAction(m_openDirectoryAction);
  m_fileMenu->addAction(m_openUrlAction);
  m_fileMenu->addAction(m_openJsonAction);
  m_fileMenu->addAction(m_openVoleUrlAction);
  m_fileMenu->addAction(m_openVoleJsonAction);
  m_fileMenu->addAction(m_openBffManifestAction);
  m_fileMenu->addAction(m_appendSourceAction);
  m_fileMenu->addSeparator();
  m_fileMenu->addSeparator();
  m_fileMenu->addAction(m_saveImageAction);
  m_fileMenu->addAction(m_renderAction);
  m_fileMenu->addAction(m_dumpJsonAction);
  m_fileMenu->addAction(m_dumpPythonAction);
  m_fileMenu->addSeparator();
  m_fileMenu->addAction(m_quitAction);

  QMenu* recentMenu = m_fileMenu->addMenu(tr("Recent..."));
  connect(recentMenu, &QMenu::aboutToShow, this, &agaveGui::updateRecentFileActions);
  m_recentFileSubMenuAct = recentMenu->menuAction();
  for (int i = 0; i < MaxRecentFiles; ++i) {
    m_recentFileActs[i] = recentMenu->addAction(QString(), this, &agaveGui::openRecentFile);
    m_recentFileActs[i]->setVisible(false);
  }
  m_recentFileSeparator = m_fileMenu->addSeparator();
  setRecentFilesVisible(agaveGui::hasRecentFiles());

  m_viewMenu = menuBar()->addMenu(tr("&View"));

  m_fileMenu->addSeparator();

  m_helpMenu = menuBar()->addMenu(tr("&Help"));
  m_helpMenu->addAction(m_aboutDialogAction);
  m_helpMenu->addAction(m_supportForumAction);
  m_helpMenu->addAction(m_documentationAction);
  m_helpMenu->addAction(m_reportBugAction);
  m_helpMenu->addAction(m_sourceCodeAction);
  m_helpMenu->addAction(m_citationAction);
}

void
agaveGui::createToolbars()
{
  m_ui.mainToolBar->addAction(m_openAction);
  m_ui.mainToolBar->addAction(m_openDirectoryAction);
  m_ui.mainToolBar->addAction(m_openUrlAction);
  m_ui.mainToolBar->addAction(m_openJsonAction);
  m_ui.mainToolBar->addSeparator();
  m_ui.mainToolBar->addAction(m_dumpJsonAction);
  m_ui.mainToolBar->addAction(m_dumpPythonAction);
  m_ui.mainToolBar->addAction(m_saveImageAction);
  m_ui.mainToolBar->addAction(m_renderAction);
  m_ui.mainToolBar->addSeparator();

  QToolButton* helpButton = new QToolButton(this);
  helpButton->setText("Help");
  helpButton->setPopupMode(QToolButton::InstantPopup);
  helpButton->setMenu(m_helpMenu);
  m_ui.mainToolBar->addWidget(helpButton);
}

void
agaveGui::createDockWindows()
{
  m_cameradock = new QCameraDockWidget(this, &m_qcamera, &m_renderSettings);
  m_cameradock->setAllowedAreas(Qt::AllDockWidgetAreas);
  addDockWidget(Qt::RightDockWidgetArea, m_cameradock);

  m_timelinedock = new QTimelineDockWidget(this, &m_qrendersettings, &m_settings.data().timeSeries);
  m_timelinedock->setAllowedAreas(Qt::AllDockWidgetAreas);
  addDockWidget(Qt::RightDockWidgetArea, m_timelinedock);
  m_timelinedock->setVisible(false); // hide by default

  m_volumeEntryDock = new QDockWidget(tr("Volume entries"), this);
  auto* entryWidget = new QWidget(m_volumeEntryDock);
  auto* entryLayout = new QVBoxLayout(entryWidget);
  m_volumeEntryLabel = new QLabel(tr("Entry 1 of 1"), entryWidget);
  m_volumeEntrySlider = new QSlider(Qt::Horizontal, entryWidget);
  m_volumeEntrySlider->setRange(0, 0);
  entryLayout->addWidget(m_volumeEntryLabel);
  entryLayout->addWidget(m_volumeEntrySlider);
  m_volumeEntryDock->setWidget(entryWidget);
  addDockWidget(Qt::RightDockWidgetArea, m_volumeEntryDock);
  m_volumeEntryDock->setVisible(false);
  connect(m_volumeEntrySlider, &QSlider::valueChanged, this, &agaveGui::selectVolumeEntry);

  m_slicedock = new SliceDockWidget(this);
  m_slicedock->setAllowedAreas(Qt::AllDockWidgetAreas);
  addDockWidget(Qt::RightDockWidgetArea, m_slicedock);
  m_slicedock->setVisible(false);

  m_appearanceDockWidget = new QAppearanceDockWidget(
    this, &m_qrendersettings, &m_renderSettings, m_toggleRotateControlsAction, m_toggleTranslateControlsAction);
  m_appearanceDockWidget->setAllowedAreas(Qt::AllDockWidgetAreas);
  addDockWidget(Qt::LeftDockWidgetArea, m_appearanceDockWidget);

  m_statisticsDockWidget = new QStatisticsDockWidget(this);
  // Statistics dock widget
  m_statisticsDockWidget->setEnabled(true);
  m_statisticsDockWidget->setAllowedAreas(Qt::AllDockWidgetAreas);
  addDockWidget(Qt::RightDockWidgetArea, m_statisticsDockWidget);

  m_cacheSettingsDockWidget = new CacheSettingsDockWidget(this, &m_settings.data());
  m_cacheSettingsDockWidget->setAllowedAreas(Qt::AllDockWidgetAreas);
  addDockWidget(Qt::LeftDockWidgetArea, m_cacheSettingsDockWidget);
  m_cacheSettingsDockWidget->setVisible(false);

  m_viewMenu->addSeparator();
  m_viewMenu->addAction(m_cameradock->toggleViewAction());
  m_viewMenu->addSeparator();
  m_viewMenu->addAction(m_timelinedock->toggleViewAction());
  m_viewMenu->addSeparator();
  m_viewMenu->addAction(m_slicedock->toggleViewAction());
  m_viewMenu->addSeparator();
  m_viewMenu->addAction(m_appearanceDockWidget->toggleViewAction());
  m_viewMenu->addSeparator();
  m_viewMenu->addAction(m_statisticsDockWidget->toggleViewAction());
  m_viewMenu->addSeparator();
  m_viewMenu->addAction(m_cacheSettingsDockWidget->toggleViewAction());
}

QSlider*
agaveGui::createAngleSlider()
{
  QSlider* slider = new QSlider(Qt::Vertical);
  slider->setRange(0, 365 * 16);
  slider->setSingleStep(16);
  slider->setPageStep(8 * 16);
  slider->setTickInterval(8 * 16);
  slider->setTickPosition(QSlider::TicksRight);
  return slider;
}

QSlider*
agaveGui::createRangeSlider()
{
  QSlider* slider = new QSlider(Qt::Horizontal);
  slider->setRange(0, 255 * 16);
  slider->setSingleStep(16);
  slider->setPageStep(8 * 16);
  slider->setTickInterval(8 * 16);
  slider->setTickPosition(QSlider::TicksRight);
  return slider;
}

void
agaveGui::open()
{
  QString dir = readRecentDirectory();

  QFileDialog::Options options = QFileDialog::DontResolveSymlinks | QFileDialog::DontUseNativeDialog;
  QFileDialog dlg(this, tr("Open Volume"), dir, QString());
  dlg.setFileMode(QFileDialog::ExistingFile);
  dlg.setOptions(options);
  auto layout = dlg.layout();
  // Image sequence will be interpreted as TIMES, one volume per time (= per file)
  auto imageSequenceCheckbox = new QCheckBox("Image Sequence", &dlg);
  imageSequenceCheckbox->setToolTip(
    "Will scan directory and read files as a time sequence in order sorted by filename");
  layout->addWidget(imageSequenceCheckbox);
  QStringList fileNames;
  if (dlg.exec()) {
    fileNames = dlg.selectedFiles();
    if (!fileNames.empty()) {
      // only use the first filename for loading.
      const QString& file = fileNames[0];
      if (!file.isEmpty()) {
        bool isImageSequence = imageSequenceCheckbox->isChecked();
        if (!open(file.toStdString(), nullptr, isImageSequence)) {
          showOpenFailedMessageBox(file);
        }
      }
    }
  }
}

void
agaveGui::openDirectory()
{
  QString dir = readRecentDirectory();

  QFileDialog::Options options = QFileDialog::DontResolveSymlinks | QFileDialog::ShowDirsOnly;
#ifdef __linux__
  options |= QFileDialog::DontUseNativeDialog;
#endif
  QString file = QFileDialog::getExistingDirectory(this, tr("Open Volume"), dir, options);

  if (!file.isEmpty()) {
    if (!open(file.toStdString())) {
      showOpenFailedMessageBox(file);
    }
  }
}

bool
agaveGui::openUrl()
{
  std::string urlToLoad = "";
  QInputDialog dlg(this);
  dlg.setInputMode(QInputDialog::TextInput);
  dlg.setLabelText(tr("Enter URL here:"));
  dlg.setWindowTitle(tr("Open from URL"));
  dlg.setTextValue("");
  dlg.setInputMethodHints(Qt::ImhUrlCharactersOnly);
  dlg.resize(400, dlg.sizeHint().height());
  bool ok = dlg.exec();
  QString text = dlg.textValue();
  if (ok && !text.isEmpty()) {
    urlToLoad = text.toStdString();
  } else {
    LOG_DEBUG << "Canceled load Zarr from url.";
    return false;
  }

  return open(urlToLoad);
}

void
agaveGui::openJson()
{
  QString dir = readRecentDirectory();

  QFileDialog::Options options = QFileDialog::DontResolveSymlinks;
#ifdef __linux__
  options |= QFileDialog::DontUseNativeDialog;
#endif
  QString file = QFileDialog::getOpenFileName(this, tr("Open JSON"), dir, QString(), nullptr, options);

  if (!file.isEmpty()) {
    QFile loadFile(file);
    if (!loadFile.open(QIODevice::ReadOnly)) {
      qWarning("Couldn't open JSON file.");
      return;
    }

    QByteArray saveData = loadFile.readAll();

    // get the bytes into a ViewerState object.
    try {
      std::string saveDataString = saveData.toStdString();
      nlohmann::json j = nlohmann::json::parse(saveDataString);
      Serialize::ViewerState s;
      s = stateFromJson(j);
      if (!s.volumeEntries.empty() && s.selectedVolumeEntry < s.volumeEntries.size()) {
        const auto& entry = s.volumeEntries[s.selectedVolumeEntry];
        if (!openVolumeEntry(entry, &s)) {
          showOpenFailedMessageBox(file);
        }
      }
    } catch (std::exception& e) {
      LOG_ERROR << "Failed to load from JSON: " << file.toStdString();
      LOG_ERROR << e.what();
      showOpenFailedMessageBox(file, e.what());
      return;
    }
  }
}

void
agaveGui::openBffManifest()
{
  const QString file = QFileDialog::getOpenFileName(
    this, tr("Open BFF file manifest"), readRecentDirectory(), tr("CSV files (*.csv);;All files (*)"));
  if (file.isEmpty()) {
    return;
  }
  QFile input(file);
  if (!input.open(QIODevice::ReadOnly)) {
    showOpenFailedMessageBox(file, input.errorString());
    return;
  }
  try {
    auto manifest = parseBffManifestCsv(input.readAll().toStdString());
    std::vector<Serialize::VolumeEntry> supported;
    for (auto& entry : manifest.entries) {
      const auto& source = entry.sources.front();
      std::unique_ptr<IFileReader> reader(FileReader::getReader(source.url));
      if (reader) {
        supported.push_back(std::move(entry));
      } else {
        manifest.warnings.push_back("Unsupported volume source: " + source.url);
      }
    }
    if (supported.empty()) {
      showOpenFailedMessageBox(file, tr("No supported volume sources were found."));
      return;
    }
    if (!openVolumeEntry(supported.front())) {
      showOpenFailedMessageBox(file, tr("Could not load the first supported volume entry."));
      return;
    }
    m_volumeEntries = std::move(supported);
    m_selectedVolumeEntry = 0;
    refreshVolumeEntryControl();
    refreshDataStatus();
    if (!manifest.warnings.empty()) {
      QString details = tr("Skipped %1 rows.\n").arg(static_cast<int>(manifest.warnings.size()));
      for (size_t i = 0; i < std::min<size_t>(5, manifest.warnings.size()); ++i) {
        details += QString::fromStdString(manifest.warnings[i]) + '\n';
      }
      QMessageBox::warning(this, tr("BFF import warnings"), details);
    }
  } catch (const std::exception& error) {
    showOpenFailedMessageBox(file, QString::fromUtf8(error.what()));
  }
}

void
agaveGui::openVoleUrl()
{
  QInputDialog dlg(this);
  dlg.setInputMode(QInputDialog::TextInput);
  dlg.setLabelText(tr("Paste a Vol-E link here:"));
  dlg.setWindowTitle(tr("Open Vol-E Link"));
  dlg.setTextValue("");
  dlg.resize(500, dlg.sizeHint().height());
  if (!dlg.exec() || dlg.textValue().trimmed().isEmpty()) {
    LOG_DEBUG << "Canceled open Vol-E link.";
    return;
  }

  openVoleLink(dlg.textValue().trimmed().toStdString());
}

bool
agaveGui::openVoleLink(const std::string& link)
{
  try {
    vole::Session session = vole::parseUrl(link);
    if (session.manifestUrl) {
      const QUrl manifestUrl(QString::fromStdString(*session.manifestUrl));
      QByteArray data;
      if (manifestUrl.isLocalFile()) {
        QFile input(manifestUrl.toLocalFile());
        if (!input.open(QIODevice::ReadOnly)) {
          throw std::runtime_error("Could not open Vol-E manifest: " + input.errorString().toStdString());
        }
        data = input.readAll();
      } else if (manifestUrl.scheme() == "http" || manifestUrl.scheme() == "https") {
        QNetworkAccessManager manager;
        QNetworkReply* reply = manager.get(QNetworkRequest(manifestUrl));
        QEventLoop loop;
        QTimer timeout;
        timeout.setSingleShot(true);
        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
        timeout.start(30000);
        if (!reply->isFinished()) {
          loop.exec();
        }
        if (!timeout.isActive()) {
          reply->abort();
          throw std::runtime_error("Timed out fetching Vol-E manifest.");
        }
        if (reply->error() != QNetworkReply::NoError) {
          throw std::runtime_error("Could not fetch Vol-E manifest: " + reply->errorString().toStdString());
        }
        data = reply->readAll();
      } else {
        throw std::runtime_error("Vol-E manifest must use an HTTP(S) or file URL.");
      }
      if (data.size() > 16 * 1024 * 1024) {
        throw std::runtime_error("Vol-E manifest exceeds the 16 MiB size limit.");
      }
      const auto manifest = nlohmann::json::parse(data.toStdString());
      const auto manifestSession = vole::parseJson(manifest);
      session.scenes = manifestSession.scenes;
      session.metadata = manifestSession.metadata;
      session.unresolvedSource = false;
    }
    return openVole(session);
  } catch (std::exception& e) {
    LOG_ERROR << "Failed to read Vol-E link: " << e.what();
    QMessageBox::warning(this, tr("Open Vol-E Link"), tr("Could not read the Vol-E link:\n%1").arg(e.what()));
    return false;
  }
}

void
agaveGui::openVoleJson()
{
  QString dir = readRecentDirectory();

  QFileDialog::Options options = QFileDialog::DontResolveSymlinks;
#ifdef __linux__
  options |= QFileDialog::DontUseNativeDialog;
#endif
  QString file = QFileDialog::getOpenFileName(
    this, tr("Open Vol-E JSON"), dir, tr("JSON files (*.json);;All files (*)"), nullptr, options);
  if (file.isEmpty()) {
    return;
  }

  QFile loadFile(file);
  if (!loadFile.open(QIODevice::ReadOnly)) {
    QMessageBox::warning(this, tr("Open Vol-E JSON"), tr("Couldn't open %1").arg(file));
    return;
  }
  QByteArray data = loadFile.readAll();

  try {
    vole::Session session = vole::parseJson(nlohmann::json::parse(data.toStdString()));
    openVole(session);
  } catch (std::exception& e) {
    LOG_ERROR << "Failed to read Vol-E JSON " << file.toStdString() << ": " << e.what();
    QMessageBox::warning(
      this, tr("Open Vol-E JSON"), tr("Could not read %1 as Vol-E JSON:\n%2").arg(file).arg(e.what()));
  }
}

bool
agaveGui::openVole(const vole::Session& session)
{
  const std::string reason = vole::unsupportedReason(session);
  if (!reason.empty()) {
    LOG_WARNING << "Cannot open Vol-E data: " << reason;
    QMessageBox::warning(this, tr("Open Vol-E"), QString::fromStdString(reason));
    return false;
  }

  std::vector<std::vector<std::string>> sceneUrls = session.scenes;
  bool sourceScenes = false;
  if (sceneUrls.size() == 1 && sceneUrls.front().size() == 1) {
    const auto& url = sceneUrls.front().front();
    std::unique_ptr<IFileReader> reader(FileReader::getReader(url));
    if (reader) {
      const int count = reader->loadNumScenes(url);
      if (count > 1) {
        sceneUrls.assign(static_cast<size_t>(count), { url });
        sourceScenes = true;
      }
    }
  }
  if (session.selectedScene && sceneUrls.size() > 1 &&
      static_cast<size_t>(*session.selectedScene) >= sceneUrls.size()) {
    QMessageBox::warning(this, tr("Open Vol-E"), tr("The selected scene is unavailable."));
    return false;
  }
  std::vector<Serialize::VolumeEntry> entries;
  entries.reserve(sceneUrls.size());
  for (size_t sceneIndex = 0; sceneIndex < sceneUrls.size(); ++sceneIndex) {
    Serialize::VolumeEntry entry;
    entry.name = "Scene " + std::to_string(sceneIndex);
    if (sceneIndex < session.metadata.size()) {
      entry.metadata = session.metadata[sceneIndex];
    }
    for (const auto& url : sceneUrls[sceneIndex]) {
      Serialize::LoadSettings source;
      source.url = url;
      if (sourceScenes) {
        source.scene = static_cast<uint32_t>(sceneIndex);
      } else if (sceneUrls.size() == 1) {
        source.scene = static_cast<uint32_t>(session.selectedScene.value_or(0));
      }
      source.time = static_cast<uint32_t>(std::max(0, session.time.value_or(0)));
      // A Vol-E URL may record the current scale even while automatic resolution is enabled.
      // Use it for the initial load; keep AGAVE's automatic mode selected unless esl is true.
      if (session.scaleLevelIndex || session.useExactScaleLevel.value_or(false)) {
        std::unique_ptr<IFileReader> reader(FileReader::getReader(url));
        if (!reader) {
          QMessageBox::warning(
            this, tr("Open Vol-E"), tr("Unsupported volume source: %1").arg(QString::fromStdString(url)));
          return false;
        }
        const auto levels = reader->loadMultiscaleDims(url, source.scene);
        const int level = session.scaleLevelIndex.value_or(0);
        if (level < 0 || static_cast<size_t>(level) >= levels.size()) {
          QMessageBox::warning(this,
                               tr("Open Vol-E"),
                               tr("Requested resolution level is unavailable for %1").arg(QString::fromStdString(url)));
          return false;
        }
        source.subpath = levels[static_cast<size_t>(level)].path;
      }
      entry.sources.push_back(std::move(source));
    }
    entries.push_back(std::move(entry));
  }
  const size_t selected = sceneUrls.size() == 1 ? 0 : static_cast<size_t>(session.selectedScene.value_or(0));
  if (!openVolumeEntry(entries[selected])) {
    return false;
  }
  m_volumeEntries = std::move(entries);
  m_selectedVolumeEntry = static_cast<uint32_t>(selected);
  m_autoResolution = !session.useExactScaleLevel.value_or(false);
  if (session.scaleLevelIndex || !m_autoResolution) {
    m_resolutionLevel = session.scaleLevelIndex.value_or(0);
  }
  refreshVolumeEntryControl();
  refreshResolutionControl();
  refreshDataStatus();

  std::vector<std::string> notes = applyVoleSettings(session);
  notes.insert(notes.begin(), session.ignoredSettings.begin(), session.ignoredSettings.end());

  if (!notes.empty()) {
    QStringList names;
    for (const std::string& n : notes) {
      names << QString::fromStdString(n);
    }
    LOG_WARNING << "Vol-E settings not applied: " << names.join(", ").toStdString();
    QMessageBox::information(this,
                             tr("Open Vol-E"),
                             tr("The image was loaded. These Vol-E settings have no exact AGAVE equivalent and "
                                "were ignored or approximated:\n\n%1")
                               .arg(names.join(", ")));
  }
  return true;
}

std::vector<std::string>
agaveGui::applyVoleSettings(const vole::Session& session)
{
  // ASSUMES THAT IMAGE IS LOADED AND APPSCENE INITIALIZED
  std::vector<std::string> notes;
  if (!m_appScene.m_volume) {
    return notes;
  }
  auto& mat = m_appScene.m_material;

  // View and render mode. AGAVE renderer ids: 0 ray march, 1 path trace, 2 Z, 3 Y, 4 X, 5 triple slice.
  {
    const int currentId = m_qrendersettings.GetRendererType();
    int id = 0; // Vol-E defaults to ray marching for a 3D view.
    if (session.viewMode && *session.viewMode != vole::ViewMode::ThreeD) {
      switch (*session.viewMode) {
        case vole::ViewMode::Z:
          id = 2;
          break;
        case vole::ViewMode::Y:
          id = 3;
          break;
        case vole::ViewMode::X:
          id = 4;
          break;
        default:
          id = 5;
          break;
      }
    } else if (session.viewMode || session.renderMode) {
      // 3D view: choose between ray march and path trace
      id = (session.renderMode && *session.renderMode == vole::RenderMode::PathTrace) ? 1 : 0;
    }
    if (session.renderMode && *session.renderMode == vole::RenderMode::MaxProject) {
      notes.push_back("max intensity projection (shown with ray march rendering)");
    }
    if (id != currentId) {
      m_qrendersettings.SetRendererType(id);
    }
  }
  const bool is3d = m_qrendersettings.GetRendererType() < 2;

  // Slice positions: normalized 0-1 per axis in Vol-E; voxel indices in AGAVE.
  if (session.slice) {
    const glm::ivec3 dims = m_renderSettings.m_SliceView.dimensions;
    m_renderSettings.m_SliceView.indices = glm::ivec3(vole::sliceIndexFromPosition((*session.slice)[0], dims.x),
                                                      vole::sliceIndexFromPosition((*session.slice)[1], dims.y),
                                                      vole::sliceIndexFromPosition((*session.slice)[2], dims.z));
    m_renderSettings.m_SliceView.clampIndices();
    m_slicedock->setSliceState(m_renderSettings.m_SliceView);
  }

  // Camera and brightness (exposure).
  if (is3d) {
    constexpr float voleDefaultFov = 20.0f;
    ViewerWindow* vw = m_view->borrowRenderer();
    vw->beginCameraChange();
    CCamera& cam = vw->m_CCamera;
    if (session.camera) {
      const vole::Camera& vc = *session.camera;
      // Vol-E centers the volume on the origin; AGAVE's bounding box starts at the origin.
      const glm::vec3 center = m_appScene.m_boundingBox.GetCenter();
      auto toAgave = [&](const std::array<float, 3>& v) { return glm::vec3(v[0], v[1], v[2]) + center; };
      if (vc.position) {
        cam.m_From = toAgave(*vc.position);
      }
      if (vc.target) {
        cam.m_Target = toAgave(*vc.target);
      }
      if (vc.up) {
        cam.m_Up = glm::vec3((*vc.up)[0], (*vc.up)[1], (*vc.up)[2]);
      }
      if (vc.orthoScale) {
        cam.SetProjectionMode(ORTHOGRAPHIC);
        cam.m_OrthoScale = *vc.orthoScale;
      } else {
        cam.SetProjectionMode(PERSPECTIVE);
        const float fov = vc.fov.value_or(voleDefaultFov);
        cam.m_FovV = fov;
        m_qcamera.GetProjection().SetFieldOfView(fov);
      }
    } else {
      cam.SetProjectionMode(PERSPECTIVE);
      cam.m_FovV = voleDefaultFov;
      m_qcamera.GetProjection().SetFieldOfView(voleDefaultFov);
    }
    const float exposure = vole::cameraExposureFromBrightness(session);
    cam.m_Film.m_Exposure = 1.0f - exposure;
    m_qcamera.GetFilm().SetExposure(exposure);
    vw->endCameraChange();
    m_renderSettings.m_DirtyFlags.SetFlag(CameraDirty);
    m_viewToolbar->initFromCamera(m_view->getCamera());
  } else if (!is3d && session.camera) {
    notes.push_back("camera (not used in slice views)");
  }

  if (session.backgroundColor) {
    std::copy(session.backgroundColor->begin(), session.backgroundColor->end(), mat.m_backgroundColor);
  }
  if (session.boundingBoxColor) {
    std::copy(session.boundingBoxColor->begin(), session.boundingBoxColor->end(), mat.m_boundingBoxColor);
  }
  mat.m_showBoundingBox = session.showBoundingBox.value_or(false);
  // Vol-E defaults to 50; AGAVE's pathtrace-oriented settings default to 8.5.
  // The raymarch shaders divide this percentage by 100 before sampling.
  m_renderSettings.m_RenderSettings.m_DensityScale = vole::densityPercent(session);
  const auto gamma = vole::gammaFromLevels(session.levels);
  m_renderSettings.m_RayMarchSettings.m_GammaMin = gamma.min;
  m_renderSettings.m_RayMarchSettings.m_GammaMax = gamma.max;
  m_renderSettings.m_RayMarchSettings.m_GammaScale = gamma.scale;
  if (session.region) {
    const auto& r = *session.region;
    m_appScene.m_roi.SetMinP(glm::vec3(r[0][0], r[1][0], r[2][0]));
    m_appScene.m_roi.SetMaxP(glm::vec3(r[0][1], r[1][1], r[2][1]));
  }

  bool channelHasUnsupported = false;
  const size_t numChannels = std::min<size_t>(m_appScene.m_volume->sizeC(), MAX_CPU_CHANNELS);
  for (size_t i = 0; i < numChannels; ++i) {
    Channelu16* channel = m_appScene.m_volume->channel(static_cast<uint32_t>(i));
    const vole::ChannelSettings* cs = vole::findChannel(session, static_cast<int>(i), channel->m_name);
    if (!cs) {
      continue;
    }
    if (cs->enabled) {
      mat.m_enabled[i] = *cs->enabled;
    }
    if (cs->color) {
      std::copy(cs->color->begin(), cs->color->end(), &mat.m_diffuse[i * 3]);
    }
    if (cs->lut) {
      GradientData gd = mat.m_gradientData[i];
      if (vole::lutToGradient(*cs->lut, channel->m_histogram, gd)) {
        mat.m_gradientData[i] = gd;
      }
    }
    channelHasUnsupported = channelHasUnsupported || cs->hasUnsupported;
  }
  if (channelHasUnsupported) {
    LOG_WARNING << "Some Vol-E channel settings (control points, isosurfaces, colorize) are not supported and were "
                   "ignored.";
  }

  m_renderSettings.m_DirtyFlags.SetFlag(RenderParamsDirty);
  m_renderSettings.m_DirtyFlags.SetFlag(TransferFunctionDirty);
  m_renderSettings.m_DirtyFlags.SetFlag(RoiDirty);

  // refresh the controls from the scene
  m_appearanceDockWidget->onNewImage(&m_appScene);

  if (session.time) {
    const int t = std::clamp<int>(*session.time, m_appScene.m_timeLine.minTime(), m_appScene.m_timeLine.maxTime());
    if (t != m_appScene.m_timeLine.currentTime()) {
      m_timelinedock->setTime(t);
    }
  }
  return notes;
}

void
agaveGui::saveImage()
{
  QFileDialog::Options options;
#ifdef __linux__
  options |= QFileDialog::DontUseNativeDialog;
#endif

  const QByteArrayList supportedFormats = QImageWriter::supportedImageFormats();
  QStringList supportedFormatStrings;
  foreach (const QByteArray& item, supportedFormats) {
    supportedFormatStrings.append(QString::fromLocal8Bit(item)); // Assuming local 8-bit.
  }

  static const QStringList desiredFormats = { "png", "jpg", "tif" };

  QStringList formatFilters;
  foreach (const QString& desiredFormatName, desiredFormats) {
    if (supportedFormatStrings.contains(desiredFormatName, Qt::CaseInsensitive)) {
      formatFilters.append(desiredFormatName.toUpper() + " (*." + desiredFormatName + ")");
    }
  }
  QString allSupportedFormatsFilter = formatFilters.join(";;");

  QString file =
    QFileDialog::getSaveFileName(this, tr("Save Image"), QString(), allSupportedFormatsFilter, nullptr, options);
  if (!file.isEmpty()) {
    // capture the viewport
    QImage im = m_view->captureQimage();
    im.save(file);
  }
}

void
agaveGui::onAboutDialogAction()
{
  AboutDialog* dlg = new AboutDialog();
  dlg->setModal(true);
  dlg->exec();
}

void
agaveGui::onSupportForumAction()
{
  QDesktopServices::openUrl(QUrl("https://forum.image.sc/tag/agave"));
}
void
agaveGui::onDocumentationAction()
{
  QDesktopServices::openUrl(QUrl("https://allencell.github.io/agave"));
}
void
agaveGui::onReportBugAction()
{
  QDesktopServices::openUrl(QUrl("https://github.com/AllenCell/agave/issues"));
}
void
agaveGui::onSourceCodeAction()
{
  QDesktopServices::openUrl(QUrl("https://github.com/AllenCell/agave"));
}
void
agaveGui::onCitationAction()
{
  CitationDialog* dlg = new CitationDialog();
  dlg->setModal(true);
  dlg->exec();
}

void
agaveGui::onRenderAction()
{
  // TODO keep this loadspec time in sync with the timeline and the render dialog's time
  m_loadSpec.time = m_appScene.m_timeLine.currentTime();

  // The GLView3D-only fast paths (doneCurrent, resizeGL) are OpenGL-specific.
  // Vulkan uses VulkanView3D and no per-thread context handoff.
  GLView3D* glView = dynamic_cast<GLView3D*>(m_view->asWidget());

  // if we are disabling the 3d view then might consider just making this modal
  m_view->pauseRenderLoop();
  // QImage im = m_view->captureQimage();
  // QImage* imcopy = new QImage(im);
  if (glView) {
    glView->doneCurrent();
  }
  m_view->asWidget()->setEnabled(false);
  m_view->asWidget()->setUpdatesEnabled(false);
  m_cacheSettingsDockWidget->setEnabled(false);
  if (m_captureSettings.width == 0 && m_captureSettings.height == 0) {
    m_captureSettings.width = m_view->asWidget()->width();
    m_captureSettings.height = m_view->asWidget()->height();
  }

  // TODO should we reuse the last settings for capture start and end time?
  // currently every time you enter the render window we are putting things to the current time.
  m_captureSettings.startTime = m_appScene.m_timeLine.currentTime();
  m_captureSettings.endTime = m_appScene.m_timeLine.currentTime();

  // copy of camera
  CCamera camera = m_view->getCamera();
  // extract ViewerWindow from GLView3D to hand to RenderDialog
  ViewerWindow* renderer = m_view->borrowRenderer();

  // Only OpenGL requires the render thread to reuse the widget's
  // QOpenGLContext (for resource sharing). Vulkan resources live on the device
  // and the render thread does not need a per-thread windowing context.
  if (glView && !m_glContext) {
    m_glContext = std::make_unique<QtGLContext>(glView->context());
  }
  RenderDialog* rdialog = new RenderDialog(renderer,
                                           m_renderSettings,
                                           m_appScene,
                                           camera,
                                           m_glContext.get(),
                                           m_loadSpec,
                                           &m_captureSettings,
                                           m_view->asWidget()->width(),
                                           m_view->asWidget()->height(),
                                           this);
  rdialog->resize(geometry().width(), m_tabs->height());
  rdialog->move(geometry().x(), geometry().y());
  connect(rdialog, &QDialog::finished, this, [this, glView](int result) {
    // get renderer from RenderDialog and hand it back to the view
    LOG_DEBUG << "RenderDialog finished with result " << result;
    m_renderSettings.m_DirtyFlags.SetFlag(CameraDirty);
    m_renderSettings.m_DirtyFlags.SetFlag(LightsDirty);
    m_renderSettings.m_DirtyFlags.SetFlag(RenderParamsDirty);
    m_renderSettings.m_DirtyFlags.SetFlag(TransferFunctionDirty);
    m_cacheSettingsDockWidget->setEnabled(true);
    m_view->asWidget()->setEnabled(true);
    if (glView) {
      glView->resizeGL(glView->width(), glView->height());
    }
    m_view->asWidget()->setUpdatesEnabled(true);
    m_view->restartRenderLoop();
    // refresh timeline to current time. Signals blocked: this only re-syncs the
    // widget with the scene, it must not kick off another load.
    m_timelinedock->setTime(m_appScene.m_timeLine.currentTime(), /*blockSignals=*/true);
  });

  // rdialog->setImage(imcopy);
  // delete imcopy;
  rdialog->setModal(true);
  rdialog->show();
  rdialog->raise();
  rdialog->activateWindow();
  rdialog->onZoomFitClicked();
}

void
agaveGui::saveJson()
{
  QFileDialog::Options options;
#ifdef __linux__
  options |= QFileDialog::DontUseNativeDialog;
#endif
  QString file = QFileDialog::getSaveFileName(this, tr("Save JSON"), QString(), tr("JSON (*.json)"), nullptr, options);
  if (!file.isEmpty()) {

    QFile saveFile(file);
    if (!saveFile.open(QIODevice::WriteOnly)) {
      qWarning("Couldn't open save file.");
      return;
    }
    Serialize::ViewerState st = appToViewerState();
    nlohmann::json doc = st;
    std::string str = doc.dump();
    saveFile.write(str.c_str()); // QString::fromStdString(str));
  }
}

void
agaveGui::refreshVolumeEntryControl()
{
  if (!m_volumeEntrySlider || m_volumeEntries.empty()) {
    return;
  }
  const QSignalBlocker blocker(m_volumeEntrySlider);
  m_volumeEntrySlider->setRange(0, static_cast<int>(m_volumeEntries.size()) - 1);
  m_volumeEntrySlider->setValue(static_cast<int>(m_selectedVolumeEntry));
  const auto& entry = m_volumeEntries[m_selectedVolumeEntry];
  m_volumeEntryLabel->setText(
    tr("Entry %1 of %2: %3")
      .arg(m_selectedVolumeEntry + 1)
      .arg(static_cast<int>(m_volumeEntries.size()))
      .arg(entry.name.empty() ? QString::fromStdString(m_loadSpec.getFilename()) : QString::fromStdString(entry.name)));
  m_volumeEntryDock->setVisible(m_volumeEntries.size() > 1);
}

void
agaveGui::refreshResolutionControl()
{
  if (!m_viewToolbar || m_volumeEntries.empty() || m_volumeEntries[m_selectedVolumeEntry].sources.empty()) {
    return;
  }
  const auto& source = m_volumeEntries[m_selectedVolumeEntry].sources.front();
  std::unique_ptr<IFileReader> reader(FileReader::getReader(source.url, source.isImageSequence));
  if (!reader) {
    return;
  }
  const auto levels = reader->loadMultiscaleDims(source.url, source.scene);
  const QSignalBlocker modeBlocker(m_viewToolbar->resolutionMode);
  const QSignalBlocker levelBlocker(m_viewToolbar->resolutionLevel);
  m_viewToolbar->resolutionMode->setVisible(levels.size() > 1);
  m_viewToolbar->resolutionLevel->setVisible(levels.size() > 1);
  m_viewToolbar->resolutionMode->setCurrentIndex(m_autoResolution ? 0 : 1);
  m_viewToolbar->resolutionLevel->clear();
  for (const auto& level : levels) {
    m_viewToolbar->resolutionLevel->addItem(
      tr("%1 × %2 × %3").arg(level.sizeX()).arg(level.sizeY()).arg(level.sizeZ()));
  }
  const auto current = std::find_if(
    levels.begin(), levels.end(), [&](const MultiscaleDims& level) { return level.path == source.subpath; });
  m_resolutionLevel = current == levels.end() ? static_cast<int>(levels.size()) - 1
                                              : static_cast<int>(std::distance(levels.begin(), current));
  m_viewToolbar->resolutionLevel->setCurrentIndex(m_resolutionLevel);
  m_viewToolbar->resolutionLevel->setEnabled(!m_autoResolution && levels.size() > 1);
}

void
agaveGui::refreshDataStatus()
{
  if (m_statisticsDockWidget && m_appScene.m_volume && !m_volumeEntries.empty() &&
      m_selectedVolumeEntry < m_volumeEntries.size()) {
    const bool singleSource = m_volumeEntries[m_selectedVolumeEntry].sources.size() == 1;
    m_timelinedock->setEnabled(singleSource);
    if (!singleSource) {
      m_timelinedock->setVisible(false);
    }
    m_statisticsDockWidget->setDataInfo(m_volumeEntries[m_selectedVolumeEntry],
                                        m_selectedVolumeEntry,
                                        static_cast<uint32_t>(m_volumeEntries.size()),
                                        *m_appScene.m_volume,
                                        m_resolutionLevel);
  }
}

void
agaveGui::selectResolutionMode(int index)
{
  m_autoResolution = index == 0;
  m_viewToolbar->resolutionLevel->setEnabled(!m_autoResolution);
  if (!m_autoResolution || m_volumeEntries.empty()) {
    return;
  }
  const auto& source = m_volumeEntries[m_selectedVolumeEntry].sources.front();
  std::unique_ptr<IFileReader> reader(FileReader::getReader(source.url, source.isImageSequence));
  if (!reader) {
    return;
  }
  const auto levels = reader->loadMultiscaleDims(source.url, source.scene);
  constexpr double memoryBudget = 1024.0 * 1024.0 * 1024.0;
  int selected = static_cast<int>(levels.size()) - 1;
  for (size_t i = 0; i < levels.size(); ++i) {
    const double bytes = static_cast<double>(levels[i].sizeX()) * levels[i].sizeY() * levels[i].sizeZ() *
                         m_appScene.m_volume->sizeC() * sizeof(uint16_t);
    if (bytes <= memoryBudget) {
      selected = static_cast<int>(i);
      break;
    }
  }
  selectResolutionLevel(selected);
}

void
agaveGui::selectResolutionLevel(int index)
{
  if (index < 0 || m_volumeEntries.empty() || index == m_resolutionLevel) {
    return;
  }
  auto entries = m_volumeEntries;
  auto& entry = entries[m_selectedVolumeEntry];
  for (auto& source : entry.sources) {
    std::unique_ptr<IFileReader> reader(FileReader::getReader(source.url, source.isImageSequence));
    if (!reader) {
      return;
    }
    const auto levels = reader->loadMultiscaleDims(source.url, source.scene);
    if (static_cast<size_t>(index) >= levels.size()) {
      QMessageBox::warning(
        this, tr("Resolution unavailable"), tr("A source in this volume entry has no matching resolution level."));
      refreshResolutionControl();
      return;
    }
    const auto dims = levels[static_cast<size_t>(index)].getVolumeDimensions();
    source.subpath = levels[static_cast<size_t>(index)].path;
    source.clipRegion = { 0, dims.sizeX, 0, dims.sizeY, 0, dims.sizeZ };
  }
  const auto originalEntries = m_volumeEntries;
  const uint32_t selectedEntry = m_selectedVolumeEntry;
  if (openVolumeEntry(entry)) {
    m_volumeEntries = std::move(entries);
    m_selectedVolumeEntry = selectedEntry;
    m_resolutionLevel = index;
  } else {
    m_volumeEntries = originalEntries;
  }
  refreshVolumeEntryControl();
  refreshResolutionControl();
  refreshDataStatus();
}

void
agaveGui::onImageLoaded(std::shared_ptr<ImageXYZC> image,
                        const LoadSpec& loadSpec,
                        const VolumeDimensions& dims,
                        const Serialize::ViewerState* vs,
                        std::shared_ptr<IFileReader> reader,
                        // only used if vs is null
                        bool keepCurrentUISettings)
{
  m_loadSpec = loadSpec;
  if (vs && !vs->volumeEntries.empty()) {
    m_volumeEntries = vs->volumeEntries;
    m_selectedVolumeEntry = vs->selectedVolumeEntry;
    m_autoResolution = vs->autoResolution;
  } else if (!vs) {
    Serialize::VolumeEntry entry;
    entry.sources.push_back(fromLoadSpec(loadSpec));
    m_volumeEntries = { std::move(entry) };
    m_selectedVolumeEntry = 0;
  }
  refreshVolumeEntryControl();
  refreshResolutionControl();

  if (vs) {
    // make sure that ViewerState is consistent with loaded file
    if (dims.sizeT - 1 != vs->timeline.maxTime) {
      LOG_ERROR << "Mismatch in number of frames: expected " << (vs->timeline.maxTime + 1) << " and found "
                << (dims.sizeT) << " in the loaded file.";
    }
    if (0 != vs->timeline.minTime) {
      LOG_ERROR << "Min timline time is not zero.";
    }
  }
  m_currentScene = loadSpec.scene;
  m_appScene.m_timeLine.setRange(0, dims.sizeT - 1);
  m_appScene.m_timeLine.setCurrentTime(loadSpec.time);
  m_appScene.m_timeLine.setTimeUnit(dims.timeUnit);
  m_appScene.m_timeLine.setTimeUnits(dims.timeUnits);

  // Show timeline widget if the loaded image has multiple frames.
  m_timelinedock->setVisible(dims.sizeT > 1);

  bool wasVolumeLoaded = m_appScene.m_volume != nullptr;

  // install the new volume image into the scene.
  // this is deref'ing the previous _volume shared_ptr.
  m_appScene.m_volume = image;

  // Slice positions are navigation state for this dataset. Start a new volume
  // in its center; a ViewerState, when present, restores its indices below.
  refreshSliceState(/*centerIndices=*/true);

  m_appScene.initBoundsFromImg(image);
  if (!keepCurrentUISettings || !wasVolumeLoaded) {
    m_appScene.initSceneFromImg(image);
    m_view->initCameraFromImage(&m_appScene);
  } else {
    m_view->retargetCameraForNewVolume(&m_appScene);
  }

  // initialize _appScene from ViewerState
  if (vs) {
    viewerStateToApp(*vs);
  }

  // tell the 3d view to update.
  // it causes a new renderer which owns the CStatus used below
  m_view->onNewImage(&m_appScene);
  // everything after the last / (or \ ???) is the filename.

  std::string filename = loadSpec.getFilename();
  m_tabs->setTabText(0, QString::fromStdString(filename));

  m_appearanceDockWidget->onNewImage(&m_appScene);
  m_timelinedock->onNewImage(&m_appScene, loadSpec, reader);

  // set up status view with some stats.
  std::shared_ptr<CStatus> s = m_view->getStatus();
  // set up the m_statisticsDockWidget as a CStatus  IStatusObserver
  m_statisticsDockWidget->setStatus(s);
  s->onNewImage(filename, &m_appScene);
  refreshDataStatus();

  m_currentFilePath = loadSpec.filepath;
  agaveGui::prependToRecentFiles(QString::fromStdString(loadSpec.filepath));
  writeRecentDirectory(QString::fromStdString(loadSpec.filepath));
}

bool
agaveGui::open(const std::string& file, const Serialize::ViewerState* vs, bool isImageSequence)
{
  LoadSpec loadSpec;
  VolumeDimensions dims;

  int sceneToLoad = 0;
  int timeToLoad = 0;
  if (vs) {
    loadSpec = stateToLoadSpec(*vs);
    sceneToLoad = loadSpec.scene;
    timeToLoad = loadSpec.time;
  }

  std::shared_ptr<IFileReader> reader(FileReader::getReader(file, isImageSequence));
  if (!reader) {
    QMessageBox b(QMessageBox::Warning,
                  "Error",
                  "Could not determine filetype of \"" + QString::fromStdString(file) +
                    "\".  Make sure you supply a valid URL or filepath to a file supported by AGAVE.",
                  QMessageBox::Ok,
                  this);
    b.exec();
    LOG_ERROR << "Could not find a reader for file " << file;
    return false;
  }

  // read some metadata from the cloud and present the next dialog
  // if successful
  int numScenes = reader->loadNumScenes(file);
  LOG_INFO << "Found " << numScenes << " scene(s)";
  if (numScenes < 1) {
    return false;
  }

  // if current scene is out of range or if there is not currently a scene selected
  bool needSelectScene = (numScenes > 1) && ((sceneToLoad >= numScenes) || (!vs));
  if (needSelectScene) {
    QStringList items;
    for (int i = 0; i < numScenes; ++i) {
      items.append(QString::number(i));
    }
    bool ok = false;
    QString text = QInputDialog::getItem(this, tr("Select scene"), tr("Scene"), items, m_currentScene, false, &ok);
    if (ok && !text.isEmpty()) {
      sceneToLoad = text.toInt();
    } else {
      LOG_DEBUG << "Canceled scene selection.";
      return false;
    }
  }

  std::vector<MultiscaleDims> multiscaledims;
  multiscaledims = reader->loadMultiscaleDims(file, sceneToLoad);
  if (multiscaledims.empty()) {
    LOG_DEBUG << "Failed to load dims for image.";
    showOpenFailedMessageBox(QString::fromStdString(file));
    return false;
  }

  bool keepCurrentUISettings = true;

  if (file == FileReaderTestVolume::PATH) {
    dims = multiscaledims[0].getVolumeDimensions();
    if (!vs) {
      // Direct test-volume loads use the complete volume at scene 0, time 0,
      // with all channels.
      loadSpec.filepath = file;
      loadSpec.isImageSequence = isImageSequence;
      loadSpec.subpath = multiscaledims[0].path;
      loadSpec.scene = sceneToLoad;
      loadSpec.time = timeToLoad;
      loadSpec.minx = 0;
      loadSpec.maxx = dims.sizeX;
      loadSpec.miny = 0;
      loadSpec.maxy = dims.sizeY;
      loadSpec.minz = 0;
      loadSpec.maxz = dims.sizeZ;
    }
  } else if (!vs) {
    LoadDialog* loadDialog = new LoadDialog(file, multiscaledims, sceneToLoad, this);
    // Make sure loadDialog gets initialized from the loaded prefetch setting.
    loadDialog->setPrefetchTimeSeries(m_settings.data().timeSeries.prefetchEnabled);
    if (loadDialog->exec() == QDialog::Accepted) {
      loadSpec = loadDialog->getLoadSpec();
      // the loadSpec will need to remember that we loaded an image sequence
      loadSpec.isImageSequence = isImageSequence;
      dims = multiscaledims[loadDialog->getMultiscaleLevelIndex()].getVolumeDimensions();
      keepCurrentUISettings = loadDialog->getKeepSettings();

      if (loadDialog->hasTimeSeriesChoice()) {
        // update prefetch settings from the load dialog choice
        m_settings.data().timeSeries.prefetchEnabled = loadDialog->getPrefetchTimeSeries();
        m_cacheSettingsDockWidget->widget()->updateUiFromSettings();
        m_timelinedock->timelineWidget().updateUiFromSettings();
        m_settings.save();
      }
    } else {
      LOG_INFO << "Canceled load dialog.";
      return true;
    }
    delete loadDialog;

  } else {
    // we called stateToLoadSpec above
    // now it is only necessary to get the dims for onImageLoaded...
    // huge assumption that level 0 has sizeT at least as large as the others?
    dims = multiscaledims[0].getVolumeDimensions();
  }

  // TODO make this part async and chunked so that it can be interrupted
  // and won't block during long loading times.
  // We can update the render and gui progressively as chunks are loaded.
  // Also, this would allow renders to be cancelled during loading.
  QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));
  std::shared_ptr<ImageXYZC> image = FileReader::loadAndCache(loadSpec, reader);
  QApplication::restoreOverrideCursor();
  if (!image) {
    LOG_DEBUG << "Failed to open " << file;
    showOpenFailedMessageBox(QString::fromStdString(file));
    return false;
  }
  onImageLoaded(image, loadSpec, dims, vs, reader, keepCurrentUISettings);
  if (!vs && numScenes > 1) {
    std::vector<Serialize::VolumeEntry> entries;
    entries.reserve(numScenes);
    const auto selectedLevel =
      std::find_if(multiscaledims.begin(), multiscaledims.end(), [&](const MultiscaleDims& level) {
        return level.path == loadSpec.subpath;
      });
    const size_t levelIndex = selectedLevel == multiscaledims.end()
                                ? 0
                                : static_cast<size_t>(std::distance(multiscaledims.begin(), selectedLevel));
    for (int scene = 0; scene < numScenes; ++scene) {
      const auto sceneLevels = reader->loadMultiscaleDims(file, static_cast<uint32_t>(scene));
      if (sceneLevels.empty()) {
        continue;
      }
      LoadSpec sceneSpec = loadSpec;
      sceneSpec.scene = static_cast<uint32_t>(scene);
      sceneSpec.subpath = sceneLevels[std::min(levelIndex, sceneLevels.size() - 1)].path;
      Serialize::VolumeEntry entry;
      entry.name = "Scene " + std::to_string(scene);
      entry.sources.push_back(fromLoadSpec(sceneSpec));
      entries.push_back(std::move(entry));
    }
    if (!entries.empty()) {
      m_volumeEntries = std::move(entries);
      m_selectedVolumeEntry = static_cast<uint32_t>(std::min<int>(sceneToLoad, m_volumeEntries.size() - 1));
      refreshVolumeEntryControl();
      refreshDataStatus();
    }
  }
  return true;
}

void
agaveGui::selectVolumeEntry(int index)
{
  if (index < 0 || static_cast<size_t>(index) >= m_volumeEntries.size() ||
      static_cast<uint32_t>(index) == m_selectedVolumeEntry) {
    return;
  }
  const auto entries = m_volumeEntries;
  const uint32_t previous = m_selectedVolumeEntry;
  if (openVolumeEntry(entries[static_cast<size_t>(index)])) {
    m_volumeEntries = entries;
    m_selectedVolumeEntry = static_cast<uint32_t>(index);
  } else {
    m_volumeEntries = entries;
    m_selectedVolumeEntry = previous;
  }
  refreshVolumeEntryControl();
  refreshDataStatus();
}

bool
agaveGui::openVolumeEntry(const Serialize::VolumeEntry& entry, const Serialize::ViewerState* state)
{
  if (entry.sources.empty()) {
    return false;
  }
  std::vector<LoadSpec> specs;
  specs.reserve(entry.sources.size());
  for (const auto& source : entry.sources) {
    specs.push_back(loadSettingsToSpec(source));
  }
  const LoadSpec& primary = specs.front();
  std::shared_ptr<IFileReader> reader(FileReader::getReader(primary.filepath, primary.isImageSequence));
  if (!reader) {
    return false;
  }
  const VolumeDimensions dims = reader->loadDimensions(primary.filepath, primary.scene);
  QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));
  auto combined = loadCombinedVolume(specs);
  QApplication::restoreOverrideCursor();
  if (!combined.image) {
    QMessageBox::warning(this, tr("Cannot open combined volume"), QString::fromStdString(combined.error));
    return false;
  }
  if (!combined.warnings.empty()) {
    QString details;
    for (const auto& warning : combined.warnings) {
      details += QString::fromStdString(warning) + '\n';
    }
    if (QMessageBox::warning(this,
                             tr("Source coordinate mismatch"),
                             details + tr("Continue aligning channels by voxel index?"),
                             QMessageBox::Ok | QMessageBox::Cancel,
                             QMessageBox::Cancel) != QMessageBox::Ok) {
      return false;
    }
  }
  onImageLoaded(combined.image, combined.resolvedSources.front(), dims, state, reader, true);
  return true;
}

void
agaveGui::appendSource()
{
  if (!m_appScene.m_volume || m_volumeEntries.empty()) {
    QMessageBox::information(this, tr("Append source"), tr("Open a volume before appending channels."));
    return;
  }

  bool accepted = false;
  const QString path = QInputDialog::getText(this,
                                             tr("Append source as channels"),
                                             tr("Local file, directory, or URL:"),
                                             QLineEdit::Normal,
                                             QString(),
                                             &accepted)
                         .trimmed();
  if (!accepted || path.isEmpty()) {
    return;
  }
  const std::string filepath = path.toStdString();
  std::shared_ptr<IFileReader> reader(FileReader::getReader(filepath));
  if (!reader) {
    showOpenFailedMessageBox(path, tr("Unsupported source type"));
    return;
  }
  const uint32_t sceneCount = reader->loadNumScenes(filepath);
  if (sceneCount == 0) {
    showOpenFailedMessageBox(path, tr("No source scenes found"));
    return;
  }
  uint32_t sourceScene = 0;
  if (sceneCount > 1) {
    const int selected = QInputDialog::getInt(
      this, tr("Select source scene"), tr("Scene index:"), 0, 0, static_cast<int>(sceneCount - 1), 1, &accepted);
    if (!accepted) {
      return;
    }
    sourceScene = static_cast<uint32_t>(selected);
  }
  const auto levels = reader->loadMultiscaleDims(filepath, sourceScene);
  if (levels.empty()) {
    showOpenFailedMessageBox(path, tr("No image dimensions found"));
    return;
  }
  LoadDialog dialog(filepath, levels, sourceScene, this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  const LoadSpec appended = dialog.getLoadSpec();
  auto proposedEntries = m_volumeEntries;
  auto& entry = proposedEntries[m_selectedVolumeEntry];
  entry.sources.push_back(fromLoadSpec(appended));
  std::vector<LoadSpec> specs;
  for (const auto& source : entry.sources) {
    specs.push_back(loadSettingsToSpec(source));
  }
  QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));
  auto combined = loadCombinedVolume(specs);
  QApplication::restoreOverrideCursor();
  if (!combined.image) {
    QMessageBox::warning(this, tr("Cannot append source"), QString::fromStdString(combined.error));
    return;
  }
  if (!combined.warnings.empty()) {
    QString details;
    for (const auto& warning : combined.warnings) {
      details += QString::fromStdString(warning) + '\n';
    }
    if (QMessageBox::warning(this,
                             tr("Source coordinate mismatch"),
                             details + tr("Continue aligning channels by voxel index?"),
                             QMessageBox::Ok | QMessageBox::Cancel,
                             QMessageBox::Cancel) != QMessageBox::Ok) {
      return;
    }
  }
  const LoadSpec originalSpec = m_loadSpec;
  std::shared_ptr<IFileReader> originalReader(
    FileReader::getReader(originalSpec.filepath, originalSpec.isImageSequence));
  const VolumeDimensions dimensions = originalReader->loadDimensions(originalSpec.filepath, originalSpec.scene);
  onImageLoaded(combined.image, originalSpec, dimensions, nullptr, originalReader, true);
  m_volumeEntries = std::move(proposedEntries);
  refreshDataStatus();
}

void
agaveGui::openMeshDialog()
{
  QFileDialog::Options options = QFileDialog::DontResolveSymlinks;
#ifdef __linux__
  options |= QFileDialog::DontUseNativeDialog;
#endif
  QString file = QFileDialog::getOpenFileName(this, tr("Open Mesh"), QString(), QString(), nullptr, options);

  if (!file.isEmpty())
    openMesh(file);
}

void
agaveGui::openMesh(const QString& file)
{
  if (m_appScene.m_volume) {
    return;
  }
}

void
agaveGui::viewFocusChanged(IAppView3D* newView)
{
  if (m_view == newView)
    return;

  m_viewResetAction->setEnabled(false);

  bool enable = (newView != nullptr);

  m_viewResetAction->setEnabled(enable);

  m_view = newView;
}

void
agaveGui::tabChanged(int index)
{
  IAppView3D* current = nullptr;
  if (index >= 0) {
    QWidget* w = m_tabs->currentWidget();
    if (w) {
      QLayout* layout = w->layout();
      // ASSUMES THAT THE 3D VIEW IS THE SECOND WIDGET IN THE LAYOUT
      // TODO could use a QWidget wrapper class to get the view out
      current = dynamic_cast<IAppView3D*>(layout->itemAt(1)->widget());
    }
  }
  viewFocusChanged(current);
}

void
agaveGui::quit()
{
  close();
}

void
agaveGui::view_reset()
{
  if (m_qrendersettings.GetRendererType() >= 2) {
    m_view->borrowRenderer()->resetSliceView();
  } else {
    m_view->initCameraFromImage(&m_appScene);
  }
}
void
agaveGui::view_frame()
{
  if (m_qrendersettings.GetRendererType() >= 2) {
    m_view->borrowRenderer()->resetSliceView();
  } else {
    m_view->FitToScene();
  }
}

void
agaveGui::setViewMode(EViewMode mode)
{
  if (m_qrendersettings.GetRendererType() >= 2) {
    return;
  }
  ViewerWindow* vw = m_view->borrowRenderer();
  vw->beginCameraChange();
  vw->m_CCamera.SetViewMode(mode);
  vw->endCameraChange();
  vw->m_renderSettings->m_DirtyFlags.SetFlag(CameraDirty);
}

void
agaveGui::view_top()
{
  setViewMode(ViewModeTop);
}
void
agaveGui::view_bottom()
{
  setViewMode(ViewModeBottom);
}
void
agaveGui::view_front()
{
  setViewMode(ViewModeFront);
}
void
agaveGui::view_back()
{
  setViewMode(ViewModeBack);
}
void
agaveGui::view_left()
{
  setViewMode(ViewModeLeft);
}
void
agaveGui::view_right()
{
  setViewMode(ViewModeRight);
}

void
agaveGui::view_toggleProjection()
{
  if (m_qrendersettings.GetRendererType() < 2) {
    m_view->toggleCameraProjection();
  }
}

void
agaveGui::showAxisHelper()
{
  m_appScene.m_showAxisHelper = !m_appScene.m_showAxisHelper;
}

void
agaveGui::setRecentFilesVisible(bool visible)
{
  m_recentFileSubMenuAct->setVisible(visible);
  m_recentFileSeparator->setVisible(visible);
}

static inline QString
recentDirectoryKey()
{
  return QStringLiteral("recentDirectory");
}
static inline QString
recentFilesKey()
{
  return QStringLiteral("recentFileList");
}
static inline QString
fileKey()
{
  return QStringLiteral("file");
}

static QStringList
readRecentFiles(QSettings& settings)
{
  QStringList result;
  const int count = settings.beginReadArray(recentFilesKey());
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    result.append(settings.value(fileKey()).toString());
  }
  settings.endArray();
  return result;
}

static void
writeRecentFiles(const QStringList& files, QSettings& settings)
{
  const int count = files.size();
  settings.beginWriteArray(recentFilesKey());
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    settings.setValue(fileKey(), files.at(i));
  }
  settings.endArray();
}

void
agaveGui::writeRecentDirectory(const QString& directory)
{
  QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
  settings.setValue(recentDirectoryKey(), directory);
}

QString
agaveGui::readRecentDirectory()
{
  QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
  QString result = settings.value(recentDirectoryKey()).toString();
  return result;
}

bool
agaveGui::hasRecentFiles()
{
  QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
  const int count = settings.beginReadArray(recentFilesKey());
  settings.endArray();
  return count > 0;
}

void
agaveGui::prependToRecentFiles(const QString& fileName)
{
  QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());

  const QStringList oldRecentFiles = readRecentFiles(settings);
  QStringList recentFiles = oldRecentFiles;
  recentFiles.removeAll(fileName);
  recentFiles.prepend(fileName);
  if (oldRecentFiles != recentFiles)
    writeRecentFiles(recentFiles, settings);

  setRecentFilesVisible(!recentFiles.isEmpty());
}

void
agaveGui::updateRecentFileActions()
{
  QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());

  const QStringList recentFiles = readRecentFiles(settings);
  const int count = qMin(int(MaxRecentFiles), recentFiles.size());
  int i = 0;
  for (; i < count; ++i) {
    const QString fileName = agaveGui::strippedName(recentFiles.at(i));
    m_recentFileActs[i]->setText(tr("&%1 %2").arg(i + 1).arg(fileName));
    m_recentFileActs[i]->setData(recentFiles.at(i));
    m_recentFileActs[i]->setVisible(true);
  }
  for (; i < MaxRecentFiles; ++i)
    m_recentFileActs[i]->setVisible(false);
}

void
agaveGui::showOpenFailedMessageBox(QString path, QString details)
{
  QMessageBox msgBox;
  msgBox.setIcon(QMessageBox::Warning);
  msgBox.setWindowTitle(tr("Error opening file"));
  msgBox.setText(tr("Failed to open ") + path + "\n\n" + details);
  msgBox.setInformativeText(tr("Check logfile.log for additional error information."));
  msgBox.exec();
}

void
agaveGui::openRecentFile()
{
  if (const QAction* action = qobject_cast<const QAction*>(sender())) {
    QString path = action->data().toString();
    if (path.endsWith(".obj")) {
      // assume that .obj is mesh
      openMesh(path);
    } else {
      if (!open(path.toStdString())) {
        showOpenFailedMessageBox(path);
      }
    }
  }
}

QString
agaveGui::strippedName(const QString& fullFileName)
{
  if (fullFileName.startsWith("http")) {
    return fullFileName;
  } else {
    return QFileInfo(fullFileName).fileName();
  }
}

void
agaveGui::savePython()
{
  QFileDialog::Options options;
#ifdef __linux__
  options |= QFileDialog::DontUseNativeDialog;
#endif
  QString file = QFileDialog::getSaveFileName(this, tr("Save Python"), QString(), tr("py (*.py)"), nullptr, options);
  if (!file.isEmpty()) {
    QFile saveFile(file);
    if (!saveFile.open(QIODevice::WriteOnly)) {
      qWarning("Couldn't open save file.");
      return;
    }
    Serialize::ViewerState st = appToViewerState();
    QString doc = stateToPythonScript(st);
    saveFile.write(doc.toUtf8());
  }
}

void
agaveGui::viewerStateToApp(const Serialize::ViewerState& v)
{
  // ASSUME THAT IMAGE IS LOADED AND APPSCENE INITIALIZED

  m_renderSettings.m_SliceView.indices = glm::ivec3(
    static_cast<int>(v.sliceIndices[0]), static_cast<int>(v.sliceIndices[1]), static_cast<int>(v.sliceIndices[2]));
  m_renderSettings.m_SliceView.clampIndices();

  // position camera
  m_view->fromViewerState(v);
  m_slicedock->setSliceState(m_renderSettings.m_SliceView);
  m_viewToolbar->initFromCamera(m_view->getCamera());

  m_appScene.m_roi.SetMinP(glm::vec3(v.clipRegion[0][0], v.clipRegion[1][0], v.clipRegion[2][0]));
  m_appScene.m_roi.SetMaxP(glm::vec3(v.clipRegion[0][1], v.clipRegion[1][1], v.clipRegion[2][1]));

  m_appScene.m_clipPlane->m_plane.normal =
    glm::vec3(v.clipPlane.clipPlane[0], v.clipPlane.clipPlane[1], v.clipPlane.clipPlane[2]);
  m_appScene.m_clipPlane->m_plane.d = v.clipPlane.clipPlane[3];
  m_appScene.m_clipPlane->m_transform.m_center = glm::vec3(
    v.clipPlane.transform.translation[0], v.clipPlane.transform.translation[1], v.clipPlane.transform.translation[2]);
  // quat ctor is w,x,y,z
  m_appScene.m_clipPlane->m_transform.m_rotation = glm::quat(v.clipPlane.transform.rotation[3],
                                                             v.clipPlane.transform.rotation[0],
                                                             v.clipPlane.transform.rotation[1],
                                                             v.clipPlane.transform.rotation[2]);
  m_appScene.m_clipPlane->m_enabled = v.clipPlane.enabled;
  m_appScene.m_clipPlane->updateTransform();

  m_appScene.m_timeLine.setRange(v.timeline.minTime, v.timeline.maxTime);
  m_appScene.m_timeLine.setCurrentTime(v.timeline.currentTime);

  m_currentScene = !v.volumeEntries.empty() && v.selectedVolumeEntry < v.volumeEntries.size() &&
                       !v.volumeEntries[v.selectedVolumeEntry].sources.empty()
                     ? static_cast<int>(v.volumeEntries[v.selectedVolumeEntry].sources.front().scene)
                     : static_cast<int>(v.datasets[0].scene);

  m_appScene.m_volume->setPhysicalSize(v.scale[0], v.scale[1], v.scale[2]);
  m_appScene.m_volume->setVolumeAxesFlipped(v.flipAxis[0], v.flipAxis[1], v.flipAxis[2]);

  m_appScene.m_material.m_backgroundColor[0] = v.backgroundColor[0];
  m_appScene.m_material.m_backgroundColor[1] = v.backgroundColor[1];
  m_appScene.m_material.m_backgroundColor[2] = v.backgroundColor[2];

  m_appScene.m_material.m_boundingBoxColor[0] = v.boundingBoxColor[0];
  m_appScene.m_material.m_boundingBoxColor[1] = v.boundingBoxColor[1];
  m_appScene.m_material.m_boundingBoxColor[2] = v.boundingBoxColor[2];

  m_appScene.m_material.m_showBoundingBox = v.showBoundingBox;
  m_appScene.m_showScaleBar = v.showScaleBar;
  m_appScene.m_showTimeStamp = v.showTimeStamp;
  m_appScene.m_timeStampDisplayMode = static_cast<Scene::TimeStampDisplayMode>(v.timeStampFormat);

  m_renderSettings.m_RenderSettings.m_DensityScale = v.density;
  m_renderSettings.m_RayMarchSettings.m_GammaMin = v.gamma[0];
  m_renderSettings.m_RayMarchSettings.m_GammaMax = v.gamma[1];
  m_renderSettings.m_RayMarchSettings.m_GammaScale = v.gamma[2];
  m_renderSettings.m_RenderSettings.m_StepSizeFactor = v.pathTracer.primaryStepSize;
  m_renderSettings.m_RenderSettings.m_StepSizeFactorShadow = v.pathTracer.secondaryStepSize;
  m_renderSettings.m_RenderSettings.m_MultichannelBlendMode =
    v.pathTracer.multichannelBlendMode == static_cast<int32_t>(MultichannelBlendMode::Weighted)
      ? MultichannelBlendMode::Weighted
      : MultichannelBlendMode::Max;
  m_renderSettings.m_RenderSettings.m_InterpolatedVolumeSampling = v.interpolate;

  // channels
  for (size_t i = 0; i < m_appScene.m_volume->sizeC() && i < v.channels.size(); ++i) {
    Serialize::ChannelSettings_V1 ch = v.channels[i];
    m_appScene.m_material.m_enabled[i] = ch.enabled;

    m_appScene.m_material.m_diffuse[i * 3] = ch.diffuseColor[0];
    m_appScene.m_material.m_diffuse[i * 3 + 1] = ch.diffuseColor[1];
    m_appScene.m_material.m_diffuse[i * 3 + 2] = ch.diffuseColor[2];

    m_appScene.m_material.m_specular[i * 3] = ch.specularColor[0];
    m_appScene.m_material.m_specular[i * 3 + 1] = ch.specularColor[1];
    m_appScene.m_material.m_specular[i * 3 + 2] = ch.specularColor[2];

    m_appScene.m_material.m_emissive[i * 3] = ch.emissiveColor[0];
    m_appScene.m_material.m_emissive[i * 3 + 1] = ch.emissiveColor[1];
    m_appScene.m_material.m_emissive[i * 3 + 2] = ch.emissiveColor[2];

    m_appScene.m_material.m_roughness[i] = ch.glossiness;
    m_appScene.m_material.m_opacity[i] = ch.opacity;

    m_appScene.m_material.m_gradientData[i] = stateToGradientData(v, i);

    m_appScene.m_material.m_colormap[i] = stateToColorRamp(v, i);
  }

  // lights
  // The SceneLights were already created by initLights() with the correct
  // types (sphere at SphereLightIndex, area at AreaLightIndex). initBounds
  // centers each SceneLight transform on the volume's bounding box so that
  // stateToLight's updateTransform() pivots correctly.
  m_appScene.initBounds(m_appScene.m_boundingBox);

  // Apply full serialized light state (params + rotation) to the SceneLights.
  stateToLight(v, 0, *m_appScene.SceneSphereLight());
  stateToLight(v, 1, *m_appScene.SceneAreaLight());

  // capture settings
  m_captureSettings.width = v.capture.width;
  m_captureSettings.height = v.capture.height;
  m_captureSettings.renderDuration.samples = v.capture.samples;
  m_captureSettings.renderDuration.duration = v.capture.seconds;
  // TODO proper lookup for permid
  m_captureSettings.renderDuration.durationType = (eRenderDurationType)v.capture.durationType;
  m_captureSettings.startTime = v.capture.startTime;
  m_captureSettings.endTime = v.capture.endTime;
  m_captureSettings.outputDir = v.capture.outputDirectory;
  m_captureSettings.filenamePrefix = v.capture.filenamePrefix;

  m_renderSettings.m_DirtyFlags.SetFlag(CameraDirty);
  m_renderSettings.m_DirtyFlags.SetFlag(LightsDirty);
  m_renderSettings.m_DirtyFlags.SetFlag(RenderParamsDirty);
  m_renderSettings.m_DirtyFlags.SetFlag(TransferFunctionDirty);
}

Serialize::ViewerState
agaveGui::appToViewerState()
{
  Serialize::ViewerState v;
  v.version = { AICS_VERSION_MAJOR, AICS_VERSION_MINOR, AICS_VERSION_PATCH };

  v.datasets.push_back(fromLoadSpec(m_loadSpec));
  v.volumeEntries = m_volumeEntries;
  v.selectedVolumeEntry = m_selectedVolumeEntry;
  v.autoResolution = m_autoResolution;
  if (v.volumeEntries.empty()) {
    Serialize::VolumeEntry entry;
    entry.sources = v.datasets;
    v.volumeEntries.push_back(std::move(entry));
  }

  if (m_appScene.m_volume) {
    v.scale[0] = m_appScene.m_volume->physicalSizeX();
    v.scale[1] = m_appScene.m_volume->physicalSizeY();
    v.scale[2] = m_appScene.m_volume->physicalSizeZ();
    glm::ivec3 vflip = m_appScene.m_volume->getVolumeAxesFlipped();
    v.flipAxis[0] = vflip.x > 0 ? 1 : -1;
    v.flipAxis[1] = vflip.y > 0 ? 1 : -1;
    v.flipAxis[2] = vflip.z > 0 ? 1 : -1;
  }

  v.backgroundColor = { m_appScene.m_material.m_backgroundColor[0],
                        m_appScene.m_material.m_backgroundColor[1],
                        m_appScene.m_material.m_backgroundColor[2] };

  v.boundingBoxColor = { m_appScene.m_material.m_boundingBoxColor[0],
                         m_appScene.m_material.m_boundingBoxColor[1],
                         m_appScene.m_material.m_boundingBoxColor[2] };
  v.showBoundingBox = m_appScene.m_material.m_showBoundingBox;
  v.showScaleBar = m_appScene.m_showScaleBar;
  v.showTimeStamp = m_appScene.m_showTimeStamp;
  v.timeStampFormat = static_cast<int32_t>(m_appScene.m_timeStampDisplayMode);

  v.capture.samples = m_renderSettings.GetNoIterations();

  v.timeline.minTime = m_appScene.m_timeLine.minTime();
  v.timeline.maxTime = m_appScene.m_timeLine.maxTime();
  v.timeline.currentTime = m_appScene.m_timeLine.currentTime();

  v.clipRegion[0][1] = m_appScene.m_roi.GetMaxP().x;
  v.clipRegion[1][1] = m_appScene.m_roi.GetMaxP().y;
  v.clipRegion[2][1] = m_appScene.m_roi.GetMaxP().z;
  v.clipRegion[0][0] = m_appScene.m_roi.GetMinP().x;
  v.clipRegion[1][0] = m_appScene.m_roi.GetMinP().y;
  v.clipRegion[2][0] = m_appScene.m_roi.GetMinP().z;

  v.clipPlane.clipPlane[0] = m_appScene.m_clipPlane->m_plane.normal.x;
  v.clipPlane.clipPlane[1] = m_appScene.m_clipPlane->m_plane.normal.y;
  v.clipPlane.clipPlane[2] = m_appScene.m_clipPlane->m_plane.normal.z;
  v.clipPlane.clipPlane[3] = m_appScene.m_clipPlane->m_plane.d;
  v.clipPlane.transform.translation[0] = m_appScene.m_clipPlane->m_transform.m_center.x;
  v.clipPlane.transform.translation[1] = m_appScene.m_clipPlane->m_transform.m_center.y;
  v.clipPlane.transform.translation[2] = m_appScene.m_clipPlane->m_transform.m_center.z;
  // note that the quat ctor takes w,x,y,z
  v.clipPlane.transform.rotation[0] = m_appScene.m_clipPlane->m_transform.m_rotation[0];
  v.clipPlane.transform.rotation[1] = m_appScene.m_clipPlane->m_transform.m_rotation[1];
  v.clipPlane.transform.rotation[2] = m_appScene.m_clipPlane->m_transform.m_rotation[2];
  v.clipPlane.transform.rotation[3] = m_appScene.m_clipPlane->m_transform.m_rotation[3];
  v.clipPlane.enabled = m_appScene.m_clipPlane->m_enabled;

  v.camera.eye[0] = m_view->getCamera().m_From.x;
  v.camera.eye[1] = m_view->getCamera().m_From.y;
  v.camera.eye[2] = m_view->getCamera().m_From.z;

  v.camera.target[0] = m_view->getCamera().m_Target.x;
  v.camera.target[1] = m_view->getCamera().m_Target.y;
  v.camera.target[2] = m_view->getCamera().m_Target.z;

  v.camera.up[0] = m_view->getCamera().m_Up.x;
  v.camera.up[1] = m_view->getCamera().m_Up.y;
  v.camera.up[2] = m_view->getCamera().m_Up.z;

  v.camera.projection = m_view->getCamera().m_Projection == PERSPECTIVE ? Serialize::Projection_PID::PERSPECTIVE
                                                                        : Serialize::Projection_PID::ORTHOGRAPHIC;
  v.camera.orthoScale = m_view->getCamera().m_OrthoScale;
  v.camera.fovY = m_qcamera.GetProjection().GetFieldOfView();

  v.camera.exposure = m_qcamera.GetFilm().GetExposure();
  v.camera.aperture = m_qcamera.GetAperture().GetSize();
  v.camera.focalDistance = m_qcamera.GetFocus().GetFocalDistance();
  v.density = m_renderSettings.m_RenderSettings.m_DensityScale;
  v.gamma = { m_renderSettings.m_RayMarchSettings.m_GammaMin,
              m_renderSettings.m_RayMarchSettings.m_GammaMax,
              m_renderSettings.m_RayMarchSettings.m_GammaScale };
  v.interpolate = m_renderSettings.m_RenderSettings.m_InterpolatedVolumeSampling;

  switch (m_qrendersettings.GetRendererType()) {
    case 0:
      v.rendererType = Serialize::RendererType_PID::RAYMARCH;
      break;
    case 2:
      v.rendererType = Serialize::RendererType_PID::SLICE_Z;
      break;
    case 3:
      v.rendererType = Serialize::RendererType_PID::SLICE_Y;
      break;
    case 4:
      v.rendererType = Serialize::RendererType_PID::SLICE_X;
      break;
    case 5:
      v.rendererType = Serialize::RendererType_PID::TRIPLE;
      break;
    case 1:
    default:
      v.rendererType = Serialize::RendererType_PID::PATHTRACE;
      break;
  }
  v.sliceIndices = { static_cast<uint32_t>(m_renderSettings.m_SliceView.indices.x),
                     static_cast<uint32_t>(m_renderSettings.m_SliceView.indices.y),
                     static_cast<uint32_t>(m_renderSettings.m_SliceView.indices.z) };

  v.pathTracer.primaryStepSize = m_renderSettings.m_RenderSettings.m_StepSizeFactor;
  v.pathTracer.secondaryStepSize = m_renderSettings.m_RenderSettings.m_StepSizeFactorShadow;
  v.pathTracer.multichannelBlendMode = static_cast<int32_t>(m_renderSettings.m_RenderSettings.m_MultichannelBlendMode);

  if (m_appScene.m_volume) {
    for (size_t i = 0; i < m_appScene.m_volume->sizeC(); ++i) {
      Serialize::ChannelSettings_V1 ch;
      ch.enabled = m_appScene.m_material.m_enabled[i];
      ch.diffuseColor = { m_appScene.m_material.m_diffuse[i * 3],
                          m_appScene.m_material.m_diffuse[i * 3 + 1],
                          m_appScene.m_material.m_diffuse[i * 3 + 2] };
      ch.specularColor = { m_appScene.m_material.m_specular[i * 3],
                           m_appScene.m_material.m_specular[i * 3 + 1],
                           m_appScene.m_material.m_specular[i * 3 + 2] };
      ch.emissiveColor = { m_appScene.m_material.m_emissive[i * 3],
                           m_appScene.m_material.m_emissive[i * 3 + 1],
                           m_appScene.m_material.m_emissive[i * 3 + 2] };
      ch.glossiness = m_appScene.m_material.m_roughness[i];
      ch.opacity = m_appScene.m_material.m_opacity[i];

      ch.lutParams = fromGradientData(m_appScene.m_material.m_gradientData[i]);
      ch.colorMap = fromColorRamp(m_appScene.m_material.m_colormap[i]);

      v.channels.push_back(ch);
    }
  }

  // lighting
  v.lights.push_back(fromLight(*m_appScene.SceneSphereLight()));
  v.lights.push_back(fromLight(*m_appScene.SceneAreaLight()));

  // capture settings

  v.capture = fromCaptureSettings(m_captureSettings, m_view->asWidget()->width(), m_view->asWidget()->height());

  return v;
}

void
agaveGui::changeEvent(QEvent* event)
{
  if (event->type() == QEvent::ThemeChange) {
    // check for dark or light mode
    auto sh = QGuiApplication::styleHints();
    auto colorScheme = sh->colorScheme();
    if (m_colorScheme == colorScheme) {
      return;
    }
    if (colorScheme == Qt::ColorScheme::Dark) {
      setStyleSheet(darkStyleSheet);
      LOG_DEBUG << "ThemeChange to Dark";
    } else if (colorScheme == Qt::ColorScheme::Light) {
      setStyleSheet(lightStyleSheet);
      LOG_DEBUG << "ThemeChange to Light";
    }
    m_colorScheme = colorScheme;
  }
  QMainWindow::changeEvent(event);
}
