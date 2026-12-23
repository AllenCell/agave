#pragma once

#include "GradientData.h"
#include "Histogram.h"
#include "json/json.hpp"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

// Decoding of Vol-E (https://vole.allencell.org) viewer state, either from a
// Vol-E share URL (query parameters) or from a Vol-E JSON session/snapshot
// file. No Qt dependency: the GUI layer decides what to do with the result.
namespace vole {

// One end of a channel "lut" setting, in Vol-E's notation.
struct LutBound
{
  enum class Kind
  {
    Bin,         // "128": histogram bin index, nominally 0-255
    Intensity,   // "v1200": raw intensity value
    Percentile,  // "p98": percentile, 0-100
    MedianScale, // "m150": median * value / 100
    AutoIJ       // "autoij"
  };
  Kind kind = Kind::Bin;
  float value = 0.0f;
};

struct ChannelSettings
{
  std::optional<bool> enabled;
  std::optional<std::array<float, 3>> color; // 0-1 RGB
  std::optional<std::array<LutBound, 2>> lut;
  // true if the channel asked for something AGAVE cannot represent (control points, isosurfaces, colorize)
  bool hasUnsupported = false;
};

enum class ViewMode
{
  ThreeD,
  Z, // Vol-E "Z": the XY plane
  Y, // the XZ plane
  X, // the YZ plane
  Triple
};

enum class RenderMode
{
  Volumetric, // ray march
  MaxProject,
  PathTrace
};

// Vol-E camera, in Vol-E world coordinates: the volume is centered on the origin and its longest side has length 1.
struct Camera
{
  std::optional<std::array<float, 3>> position;
  std::optional<std::array<float, 3>> target;
  std::optional<std::array<float, 3>> up;
  std::optional<float> fov;        // vertical, degrees (perspective)
  std::optional<float> orthoScale; // orthographic
};

struct GammaSettings
{
  float min = 0.0f;
  float max = 1.0f;
  float scale = 1.0f;
};

struct Session
{
  // scenes[i] is the list of sources (image URLs) that Vol-E combines into scene i.
  std::vector<std::vector<std::string>> scenes;
  std::vector<nlohmann::json> metadata;
  // true if a source still needs resolution (for example, browser-local collectionid).
  bool unresolvedSource = false;
  std::optional<std::string> manifestUrl;

  std::optional<int> time;
  std::optional<int> selectedScene;
  std::optional<bool> useExactScaleLevel;
  std::optional<int> scaleLevelIndex;
  std::optional<std::array<float, 3>> backgroundColor; // 0-1 RGB
  std::optional<std::array<float, 3>> boundingBoxColor;
  std::optional<bool> showBoundingBox;
  std::optional<float> density;                              // 0-100
  std::optional<std::array<float, 3>> levels;                // Vol-E slider values in the 0-255 range
  std::optional<std::array<std::array<float, 2>, 3>> region; // [[xmin,xmax],[ymin,ymax],[zmin,zmax]] in 0-1

  std::optional<ViewMode> viewMode;
  std::optional<RenderMode> renderMode;
  std::optional<float> brightness; // 0-100
  // normalized slice position along each axis; voxel index = round(position * size), clamped
  std::optional<std::array<float, 3>> slice;
  std::optional<Camera> camera;

  std::map<int, ChannelSettings> channelsByIndex;
  std::map<std::string, ChannelSettings> channelsByName;

  // Human-readable names of Vol-E settings that were present but that AGAVE does not apply.
  std::vector<std::string> ignoredSettings;
};

// Parse a Vol-E share link. Accepts a full URL ("https://vole.allencell.org/viewer?url=...") or just the query
// string. Throws std::runtime_error if no image source can be found.
Session
parseUrl(const std::string& voleUrl);

// Parse a Vol-E JSON session or snapshot. Throws std::runtime_error (or nlohmann::json exceptions) on malformed input.
Session
parseJson(const nlohmann::json& doc);

// Empty string if AGAVE can load this session; otherwise a user-facing explanation of why not
// (unresolved collection or no image at all).
std::string
unsupportedReason(const Session& session);

// The single image URL to load. Only valid if unsupportedReason() is empty.
const std::string&
imageUrl(const Session& session);

// Settings for a channel, looked up by index first, then by name. nullptr if there are none.
const ChannelSettings*
findChannel(const Session& session, int index, const std::string& name);

// Convert a channel's lut into AGAVE gradient settings, using the channel's histogram to resolve percentiles and bins.
// Returns false (leaving gd untouched) if the channel has no lut or it cannot be resolved.
bool
lutToGradient(const std::array<LutBound, 2>& lut, const Histogram& histogram, GradientData& gd);

// Voxel index for a normalized slice position along an axis of the given size.
int
sliceIndexFromPosition(float position, int axisSize);

// Percent-decode (%XX). If plusIsSpace, '+' becomes a space (form encoding).
std::string
percentDecode(const std::string& s, bool plusIsSpace = false);

// Apply Vol-E's levels-slider conversion. Missing levels use Vol-E's [35, 140, 255] default.
GammaSettings
gammaFromLevels(const std::optional<std::array<float, 3>>& levels);

// Vol-E's density slider is 0-100 and defaults to 50 when omitted.
float
densityPercent(const Session& session);

// Convert Vol-E's 0-100 brightness slider (default 70) to AGAVE's camera exposure.
float
cameraExposureFromBrightness(const Session& session);

} // namespace vole
