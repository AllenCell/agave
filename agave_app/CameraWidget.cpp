#include "CameraWidget.h"
#include "RenderSettings.h"

QCameraWidget::QCameraWidget(QWidget* pParent, QCamera* cam, RenderSettings* rs)
  : QWidget(pParent)
  , m_MainLayout()
  , m_qcamera(cam)
  , m_renderSettings(rs)
{
  Controls::initFormLayout(m_MainLayout);
  setLayout(&m_MainLayout);

  // Exposure, controls how bright or dim overall scene is
  m_ExposureSlider.setRange(-1.0f, 1.0f);
  m_ExposureSlider.setValue(cam->GetFilm().GetExposure());
  m_ExposureSlider.setDecimals(2);
  m_ExposureSlider.setSingleStep(0.01);

  Controls::addFormRow(&m_MainLayout, "Exposure", &m_ExposureSlider, tr("Set camera exposure"), tr("Set Exposure"));

  connect(&m_ExposureSlider, &QNumericSlider::valueChanged, this, &QCameraWidget::SetExposure);

  // Number of render iterations per viewport update
  m_ExposureIterationsSpinner.addItem("1", 1);
  m_ExposureIterationsSpinner.addItem("2", 2);
  m_ExposureIterationsSpinner.addItem("4", 4);
  m_ExposureIterationsSpinner.addItem("8", 8);
  m_ExposureIterationsSpinner.setCurrentIndex(
    m_ExposureIterationsSpinner.findData(cam->GetFilm().GetExposureIterations()));
  Controls::addFormRow(&m_MainLayout,
                       "Exposure Time",
                       &m_ExposureIterationsSpinner,
                       tr("Set number of samples to accumulate per viewport update"),
                       tr("Set Exposure Time"));
  connect(&m_ExposureIterationsSpinner, &QComboBox::currentIndexChanged, this, &QCameraWidget::SetExposureIterations);

  m_NoiseReduction.setCheckState(rs->m_DenoiseParams.m_Enabled ? Qt::CheckState::Checked : Qt::CheckState::Unchecked);
  Controls::addFormRow(
    &m_MainLayout, "Noise Reduction", &m_NoiseReduction, tr("Enable denoising pass"), tr("Enable denoising pass"));

  connect(&m_NoiseReduction, &QCheckBox::stateChanged, this, &QCameraWidget::OnNoiseReduction);

  m_ApertureSizeSlider.setRange(0.0, 0.1);
  m_ApertureSizeSlider.setSuffix(" mm");
  m_ApertureSizeSlider.setDecimals(2);
  m_ApertureSizeSlider.setValue(0.0);
  m_ApertureSizeSlider.setSingleStep(0.01);
  Controls::addFormRow(&m_MainLayout,
                       "Aperture Size",
                       &m_ApertureSizeSlider,
                       tr("Set camera aperture size"),
                       tr("Set camera aperture size"));

  connect(&m_ApertureSizeSlider, &QNumericSlider::valueChanged, this, &QCameraWidget::SetAperture);

  m_FieldOfViewSlider.setRange(10.0, 150.0);
  m_FieldOfViewSlider.setDecimals(2);
  m_FieldOfViewSlider.setValue(cam->GetProjection().GetFieldOfView());
  m_FieldOfViewSlider.setSuffix(" deg.");
  Controls::addFormRow(&m_MainLayout,
                       "Field of view",
                       &m_FieldOfViewSlider,
                       tr("Set camera field of view angle"),
                       tr("Set camera field of view angle"));

  connect(&m_FieldOfViewSlider, &QNumericSlider::valueChanged, this, &QCameraWidget::SetFieldOfView);

  // Focal distance
  m_FocalDistanceSlider.setRange(0.0, 15.0);
  m_FocalDistanceSlider.setDecimals(2);
  m_FocalDistanceSlider.setValue(0.0);
  m_FocalDistanceSlider.setSuffix(" m");

  Controls::addFormRow(
    &m_MainLayout, "Focal distance", &m_FocalDistanceSlider, tr("Set focal distance"), tr("Set focal distance"));

  connect(&m_FocalDistanceSlider, &QNumericSlider::valueChanged, this, &QCameraWidget::SetFocalDistance);

  QObject::connect(&cam->GetFilm(), SIGNAL(Changed(const QFilm&)), this, SLOT(OnFilmChanged()));
  QObject::connect(&cam->GetAperture(), SIGNAL(Changed(const QAperture&)), this, SLOT(OnApertureChanged()));
  QObject::connect(&cam->GetProjection(), SIGNAL(Changed(const QProjection&)), this, SLOT(OnProjectionChanged()));
  QObject::connect(&cam->GetFocus(), SIGNAL(Changed(const QFocus&)), this, SLOT(OnFocusChanged()));
}

void
QCameraWidget::OnFilmChanged()
{
  m_ExposureSlider.setValue(m_qcamera->GetFilm().GetExposure(), true);
  m_ExposureIterationsSpinner.blockSignals(true);
  m_ExposureIterationsSpinner.setCurrentIndex(
    m_ExposureIterationsSpinner.findData(m_qcamera->GetFilm().GetExposureIterations()));
  m_ExposureIterationsSpinner.blockSignals(false);
  m_NoiseReduction.blockSignals(true);
  m_NoiseReduction.setCheckState(m_renderSettings->m_DenoiseParams.m_Enabled ? Qt::CheckState::Checked
                                                                             : Qt::CheckState::Unchecked);
  m_NoiseReduction.blockSignals(false);
  emit m_qcamera->Changed();
}
void
QCameraWidget::OnApertureChanged()
{
  m_ApertureSizeSlider.setValue(m_qcamera->GetAperture().GetSize(), true);
  emit m_qcamera->Changed();
}
void
QCameraWidget::OnProjectionChanged()
{
  m_FieldOfViewSlider.setValue(m_qcamera->GetProjection().GetFieldOfView(), true);
  emit m_qcamera->Changed();
}
void
QCameraWidget::OnFocusChanged()
{
  m_FocalDistanceSlider.setValue(m_qcamera->GetFocus().GetFocalDistance(), true);
  emit m_qcamera->Changed();
}

QSize
QCameraWidget::sizeHint() const
{
  return QSize(20, 20);
}

void
QCameraWidget::SetExposure(const double& Exposure)
{
  m_qcamera->GetFilm().SetExposure(Exposure);
}

void
QCameraWidget::SetExposureIterations(int index)
{
  int value = m_ExposureIterationsSpinner.currentData().toInt();
  m_qcamera->GetFilm().SetExposureIterations(value);
}

void
QCameraWidget::OnNoiseReduction(const int& ReduceNoise)
{
  m_qcamera->GetFilm().SetNoiseReduction(m_NoiseReduction.checkState());
}

void
QCameraWidget::SetAperture(const double& Aperture)
{
  m_qcamera->GetAperture().SetSize(Aperture);
}

void
QCameraWidget::SetFieldOfView(const double& FieldOfView)
{
  m_qcamera->GetProjection().SetFieldOfView(FieldOfView);
}

void
QCameraWidget::SetFocalDistance(const double& FocalDistance)
{
  m_qcamera->GetFocus().SetFocalDistance(FocalDistance);
}
