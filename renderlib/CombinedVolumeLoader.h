#pragma once

#include "IFileReader.h"

#include <memory>
#include <string>
#include <vector>

class ImageXYZC;

struct CombinedVolumeResult
{
  std::shared_ptr<ImageXYZC> image;
  std::string error;
  std::vector<std::string> warnings;
  std::vector<LoadSpec> resolvedSources;
};

// Loads every source through AGAVE's format-independent reader dispatch and
// concatenates the selected channels in source order.
CombinedVolumeResult loadCombinedVolume(const std::vector<LoadSpec>& sources);
