#pragma once

#include "Serialize.h"

#include <string>
#include <vector>

struct BffManifest
{
  std::vector<Serialize::VolumeEntry> entries;
  std::vector<std::string> warnings;
};

// Parses the file-manifest CSV exported by BFF. Each data row becomes one
// selectable volume entry, with non-empty columns retained as metadata.
BffManifest parseBffManifestCsv(const std::string& csv);
