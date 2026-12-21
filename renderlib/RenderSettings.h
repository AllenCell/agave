#pragma once

#include "DenoiseParams.h"
#include "Flags.h"
#include "SliceViewState.h"

struct RayMarchRenderSettings
{
  // Per-sample alpha remapping before density scaling and ray accumulation.
  float m_GammaMin = 0.0f;
  float m_GammaMax = 1.0f;
  float m_GammaScale = 1.3657f;
};

class RenderSettings
{
public:
  RenderSettings();
  RenderSettings(const RenderSettings& Other);
  RenderSettings& operator=(const RenderSettings& Other);

  Flags m_DirtyFlags;
  PathTraceRenderSettings m_RenderSettings;
  RayMarchRenderSettings m_RayMarchSettings;
  DenoiseParams m_DenoiseParams;
  SliceViewState m_SliceView;

  int GetNoIterations() const { return m_NoIterations; }
  void SetNoIterations(const int& NoIterations) { m_NoIterations = NoIterations; }

private:
  int m_NoIterations;
};
