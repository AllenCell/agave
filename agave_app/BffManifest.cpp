#include "BffManifest.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {
std::vector<std::vector<std::string>>
parseRows(const std::string& csv)
{
  std::vector<std::vector<std::string>> rows;
  std::vector<std::string> row;
  std::string field;
  bool quoted = false;
  for (size_t i = 0; i < csv.size(); ++i) {
    const char ch = csv[i];
    if (ch == '"') {
      if (quoted && i + 1 < csv.size() && csv[i + 1] == '"') {
        field.push_back('"');
        ++i;
      } else {
        quoted = !quoted;
      }
    } else if (ch == ',' && !quoted) {
      row.push_back(std::move(field));
      field.clear();
    } else if ((ch == '\n' || ch == '\r') && !quoted) {
      if (ch == '\r' && i + 1 < csv.size() && csv[i + 1] == '\n') {
        ++i;
      }
      row.push_back(std::move(field));
      field.clear();
      rows.push_back(std::move(row));
      row.clear();
    } else {
      field.push_back(ch);
    }
  }
  if (quoted) {
    throw std::invalid_argument("Unterminated quoted CSV field");
  }
  if (!row.empty() || !field.empty()) {
    row.push_back(std::move(field));
    rows.push_back(std::move(row));
  }
  return rows;
}
}

BffManifest
parseBffManifestCsv(const std::string& csv)
{
  BffManifest result;
  const auto rows = parseRows(csv);
  if (rows.empty()) {
    throw std::invalid_argument("BFF manifest is empty");
  }
  const auto& header = rows.front();
  const auto pathColumn = std::find(header.begin(), header.end(), "file_path");
  if (pathColumn == header.end()) {
    throw std::invalid_argument("BFF manifest needs a file_path column");
  }
  const size_t pathIndex = static_cast<size_t>(std::distance(header.begin(), pathColumn));
  const auto nameColumn = std::find(header.begin(), header.end(), "file_name");
  const size_t nameIndex = nameColumn == header.end() ? header.size()
                                                         : static_cast<size_t>(std::distance(header.begin(), nameColumn));
  const auto sceneColumn = std::find(header.begin(), header.end(), "Scene Index");
  const size_t sceneIndex = sceneColumn == header.end() ? header.size()
                                                         : static_cast<size_t>(std::distance(header.begin(), sceneColumn));
  for (size_t rowIndex = 1; rowIndex < rows.size(); ++rowIndex) {
    const auto& row = rows[rowIndex];
    if (pathIndex >= row.size() || row[pathIndex].empty()) {
      result.warnings.push_back("Row " + std::to_string(rowIndex + 1) + " has no file_path");
      continue;
    }
    Serialize::VolumeEntry entry;
    entry.name = nameIndex < row.size() && !row[nameIndex].empty() ? row[nameIndex] : row[pathIndex];
    Serialize::LoadSettings source;
    source.url = row[pathIndex];
    if (sceneIndex < row.size() && !row[sceneIndex].empty()) {
      try {
        size_t parsed = 0;
        const unsigned long index = std::stoul(row[sceneIndex], &parsed);
        if (row[sceneIndex][0] == '-' || parsed != row[sceneIndex].size() ||
            index > std::numeric_limits<uint32_t>::max()) {
          throw std::invalid_argument("Invalid scene index");
        }
        source.scene = static_cast<uint32_t>(index);
      } catch (const std::exception&) {
        result.warnings.push_back("Row " + std::to_string(rowIndex + 1) + " has an invalid Scene Index");
        continue;
      }
    }
    entry.sources.push_back(std::move(source));
    for (size_t column = 0; column < std::min(header.size(), row.size()); ++column) {
      if (!header[column].empty() && !row[column].empty()) {
        entry.metadata[header[column]] = row[column];
      }
    }
    result.entries.push_back(std::move(entry));
  }
  return result;
}
