#include "RenderSettings.h"
#include "ImageXYZC.h"

RenderSettings::RenderSettings()
  : m_DirtyFlags()
  , m_DenoiseParams()
  , m_NoIterations(0)
{
}

RenderSettings::RenderSettings(const RenderSettings& Other)
{
  *this = Other;
}

RenderSettings&
RenderSettings::operator=(const RenderSettings& Other)
{
  m_DirtyFlags = Other.m_DirtyFlags;
  m_DenoiseParams = Other.m_DenoiseParams;
  m_NoIterations = Other.m_NoIterations;
  m_RenderSettings = Other.m_RenderSettings;
  m_GammaMin = Other.m_GammaMin;
  m_GammaMax = Other.m_GammaMax;
  m_GammaScale = Other.m_GammaScale;
  m_SliceView = Other.m_SliceView;

  return *this;
}
