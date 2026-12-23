#include "CombinedVolumeLoader.h"

#include "AppScene.h"
#include "ImageXYZC.h"
#include "io/FileReader.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>

namespace {
bool
closeSpacing(float a, float b)
{
  return std::isfinite(a) && std::isfinite(b) &&
         std::abs(a - b) <= 0.0001f * std::max(std::abs(a), std::abs(b));
}
}

CombinedVolumeResult
loadCombinedVolume(const std::vector<LoadSpec>& sources)
{
  CombinedVolumeResult result;
  if (sources.empty()) {
    result.error = "A combined volume must contain at least one source";
    return result;
  }

  std::vector<std::shared_ptr<ImageXYZC>> images;
  images.reserve(sources.size());
  size_t channelCount = 0;
  for (const auto& source : sources) {
    LoadSpec selected = source;
    if (selected.subpath.empty() || selected.maxx == 0 || selected.maxy == 0 || selected.maxz == 0) {
      std::unique_ptr<IFileReader> reader(FileReader::getReader(selected.filepath, selected.isImageSequence));
      if (!reader) {
        result.error = "Unsupported source: " + selected.filepath;
        return result;
      }
      const auto levels = reader->loadMultiscaleDims(selected.filepath, selected.scene);
      if (levels.empty()) {
        result.error = "No volume dimensions found for source: " + selected.filepath;
        return result;
      }
      const auto selectedLevel = std::find_if(levels.begin(), levels.end(), [&](const MultiscaleDims& candidate) {
        return candidate.path == selected.subpath;
      });
      const auto& level = selectedLevel == levels.end() ? levels.back() : *selectedLevel;
      const auto dims = level.getVolumeDimensions();
      if (selected.subpath.empty()) {
        selected.subpath = level.path;
      }
      if (selected.maxx == 0) {
        selected.maxx = dims.sizeX;
      }
      if (selected.maxy == 0) {
        selected.maxy = dims.sizeY;
      }
      if (selected.maxz == 0) {
        selected.maxz = dims.sizeZ;
      }
    }
    auto image = FileReader::loadAndCache(selected);
    if (!image) {
      result.error = "Could not load source: " + source.filepath;
      return result;
    }
    if (image->sizeC() == 0) {
      result.error = "Source contains no channels: " + source.filepath;
      return result;
    }
    if (!images.empty()) {
      const auto& first = *images.front();
      if (image->sizeX() != first.sizeX() || image->sizeY() != first.sizeY() ||
          image->sizeZ() != first.sizeZ() || image->sizeOfElement() != first.sizeOfElement()) {
        result.error = "Voxel dimensions or data type differ for source: " + source.filepath;
        return result;
      }
      if (!closeSpacing(image->physicalSizeX(), first.physicalSizeX()) ||
          !closeSpacing(image->physicalSizeY(), first.physicalSizeY()) ||
          !closeSpacing(image->physicalSizeZ(), first.physicalSizeZ()) ||
          image->spatialUnits() != first.spatialUnits() ||
          image->getVolumeAxesFlipped() != first.getVolumeAxesFlipped()) {
        result.warnings.push_back("Physical voxel spacing, units, or axis orientation differ for source: " +
                                  source.filepath + ". Channels will be aligned by voxel index.");
      }
    }
    if (channelCount > std::numeric_limits<uint32_t>::max() - image->sizeC()) {
      result.error = "Combined channel count exceeds the supported limit";
      return result;
    }
    channelCount += image->sizeC();
    if (channelCount > MAX_CPU_CHANNELS) {
      result.error = "Combined volume exceeds the renderer's 32-channel limit";
      return result;
    }
    images.push_back(std::move(image));
    result.resolvedSources.push_back(std::move(selected));
  }

  if (images.size() == 1) {
    result.image = images.front();
    return result;
  }

  const auto& first = *images.front();
  if (first.sizeOfChannel() > std::numeric_limits<size_t>::max() / channelCount) {
    result.error = "Combined image size exceeds addressable memory";
    return result;
  }
  auto bytes = std::make_unique<uint8_t[]>(first.sizeOfChannel() * channelCount);
  std::vector<std::string> names;
  names.reserve(channelCount);
  size_t destinationChannel = 0;
  for (size_t sourceIndex = 0; sourceIndex < images.size(); ++sourceIndex) {
    const auto& image = *images[sourceIndex];
    for (size_t channel = 0; channel < image.sizeC(); ++channel) {
      std::memcpy(bytes.get() + destinationChannel * first.sizeOfChannel(),
                  image.ptr(channel),
                  first.sizeOfChannel());
      names.push_back(image.channel(static_cast<uint32_t>(channel))->m_name);
      ++destinationChannel;
    }
  }

  ImageXYZC* combinedRaw = new ImageXYZC(static_cast<uint32_t>(first.sizeX()),
                                                            static_cast<uint32_t>(first.sizeY()),
                                                            static_cast<uint32_t>(first.sizeZ()),
                                                            static_cast<uint32_t>(channelCount),
                                                            static_cast<uint32_t>(first.sizeOfElement() * 8),
                                                            bytes.get(),
                                                            first.physicalSizeX(),
                                                            first.physicalSizeY(),
                                                            first.physicalSizeZ(),
                                                            first.spatialUnits());
  bytes.release();
  auto combined = std::shared_ptr<ImageXYZC>(combinedRaw);
  combined->setVolumeAxesFlipped(first.getVolumeAxesFlipped().x,
                                 first.getVolumeAxesFlipped().y,
                                 first.getVolumeAxesFlipped().z);
  combined->setChannelNames(names);
  result.image = std::move(combined);
  return result;
}
