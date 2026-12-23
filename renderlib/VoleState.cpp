#include "VoleState.h"

#include "Logging.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

namespace vole {

namespace {

std::vector<std::string>
split(const std::string& s, char delim)
{
  std::vector<std::string> out;
  size_t start = 0;
  while (true) {
    size_t pos = s.find(delim, start);
    if (pos == std::string::npos) {
      out.push_back(s.substr(start));
      return out;
    }
    out.push_back(s.substr(start, pos - start));
    start = pos + 1;
  }
}

std::string
trimmed(const std::string& s)
{
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b])))
    ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])))
    --e;
  return s.substr(b, e - b);
}

std::string
lower(std::string s)
{
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::optional<float>
parseFloat(const std::string& str)
{
  const std::string s = trimmed(str);
  if (s.empty()) {
    return std::nullopt;
  }
  char* end = nullptr;
  float v = std::strtof(s.c_str(), &end);
  if (end != s.c_str() + s.size() || !std::isfinite(v)) {
    return std::nullopt;
  }
  return v;
}

std::optional<int>
parseInt(const std::string& str)
{
  auto f = parseFloat(str);
  if (!f) {
    return std::nullopt;
  }
  return static_cast<int>(*f);
}

// Vol-E stringifies booleans as 0/1.
std::optional<bool>
parseBool(const std::string& s)
{
  const std::string t = trimmed(s);
  if (t == "1") {
    return true;
  }
  if (t == "0") {
    return false;
  }
  return std::nullopt;
}

std::optional<std::array<float, 3>>
parseHexColor(const std::string& str)
{
  const std::string s = trimmed(str);
  if (s.size() != 6 || !std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isxdigit(c) != 0; })) {
    return std::nullopt;
  }
  std::array<float, 3> rgb;
  for (int i = 0; i < 3; ++i) {
    rgb[i] = static_cast<float>(std::strtol(s.substr(i * 2, 2).c_str(), nullptr, 16)) / 255.0f;
  }
  return rgb;
}

std::optional<LutBound>
parseLutBound(const std::string& str)
{
  const std::string s = lower(trimmed(str));
  if (s.empty()) {
    return std::nullopt;
  }
  if (s == "autoij") {
    return LutBound{ LutBound::Kind::AutoIJ, 0.0f };
  }
  LutBound b;
  std::string num = s;
  if (s[0] == 'v' || s[0] == 'p' || s[0] == 'm') {
    b.kind = s[0] == 'v' ? LutBound::Kind::Intensity
                         : (s[0] == 'p' ? LutBound::Kind::Percentile : LutBound::Kind::MedianScale);
    num = s.substr(1);
  }
  auto v = parseFloat(num);
  if (!v) {
    return std::nullopt;
  }
  b.value = *v;
  return b;
}

std::optional<std::array<LutBound, 2>>
lutFromStrings(const std::string& a, const std::string& b)
{
  auto lo = parseLutBound(a);
  auto hi = parseLutBound(b);
  if (!lo || !hi) {
    return std::nullopt;
  }
  return std::array<LutBound, 2>{ *lo, *hi };
}

// "xmin:xmax,ymin:ymax,zmin:zmax"
std::optional<std::array<std::array<float, 2>, 3>>
parseRegionString(const std::string& s)
{
  auto axes = split(s, ',');
  if (axes.size() != 3) {
    return std::nullopt;
  }
  std::array<std::array<float, 2>, 3> r;
  for (size_t i = 0; i < 3; ++i) {
    auto mm = split(axes[i], ':');
    if (mm.size() != 2) {
      return std::nullopt;
    }
    auto lo = parseFloat(mm[0]);
    auto hi = parseFloat(mm[1]);
    if (!lo || !hi) {
      return std::nullopt;
    }
    r[i] = { std::clamp(std::min(*lo, *hi), 0.0f, 1.0f), std::clamp(std::max(*lo, *hi), 0.0f, 1.0f) };
  }
  return r;
}

bool
looksLikeUrl(const std::string& s)
{
  return s.find("://") != std::string::npos;
}

// Vol-E links may have been %-encoded more than once (each source encoded, joined, and encoded again). Decode until
// the string looks like a URL or `done` is satisfied.
template<typename Cond>
std::string
decodeUntil(const std::string& s, Cond done)
{
  std::string cur = s;
  while (!done(cur) && !looksLikeUrl(cur)) {
    std::string next = percentDecode(cur);
    if (next == cur) {
      break;
    }
    cur = next;
  }
  return cur;
}

// Vol-E: scenes are delimited by '+', and the sources of one scene by ','.
std::vector<std::vector<std::string>>
parseImageUrlParam(const std::string& raw)
{
  const std::string decodedScenes = decodeUntil(
    raw, [](const std::string& u) { return u.find('+') != std::string::npos || u.find(',') != std::string::npos; });
  std::vector<std::vector<std::string>> scenes;
  for (const std::string& scene : split(decodedScenes, '+')) {
    const std::string decodedSources =
      decodeUntil(scene, [](const std::string& u) { return u.find(',') != std::string::npos; });
    std::vector<std::string> sources;
    for (const std::string& src : split(decodedSources, ',')) {
      sources.push_back(decodeUntil(src, [](const std::string&) { return false; }));
    }
    scenes.push_back(std::move(sources));
  }
  return scenes;
}

// "key1:value1,key2:value2" with each key and value percent-encoded.
std::map<std::string, std::string>
parseKeyValueList(const std::string& data)
{
  std::map<std::string, std::string> out;
  if (data.empty()) {
    return out;
  }
  for (const std::string& pair : split(data, ',')) {
    size_t colon = pair.find(':');
    if (colon == std::string::npos) {
      continue;
    }
    out[trimmed(percentDecode(pair.substr(0, colon)))] = trimmed(percentDecode(pair.substr(colon + 1)));
  }
  return out;
}

// Viewer-level settings that Vol-E has and AGAVE does not apply (yet).
const std::vector<std::pair<std::string, std::string>> kIgnoredViewerKeys = {
  { "mask", "mask opacity" },       { "image", "image type" },         { "axes", "axes helper" },
  { "rot", "autorotate" },          { "fps", "target frame rate" },    { "interp", "interpolation" },
  { "scm", "single channel mode" }, { "sci", "single channel index" }, { "msgorigin", "browser message origin" },
};

std::optional<float>
jsonFloat(const nlohmann::json& j);

std::optional<ViewMode>
parseViewMode(const std::string& str)
{
  const std::string s = lower(trimmed(str));
  if (s == "3d")
    return ViewMode::ThreeD;
  if (s == "z")
    return ViewMode::Z;
  if (s == "y")
    return ViewMode::Y;
  if (s == "x")
    return ViewMode::X;
  if (s == "triple")
    return ViewMode::Triple;
  return std::nullopt;
}

std::optional<RenderMode>
parseRenderMode(const std::string& str)
{
  const std::string s = lower(trimmed(str));
  if (s == "volumetric")
    return RenderMode::Volumetric;
  if (s == "maxproject")
    return RenderMode::MaxProject;
  if (s == "pathtrace")
    return RenderMode::PathTrace;
  return std::nullopt;
}

// "a:b:c"
std::optional<std::array<float, 3>>
parseVec3(const std::string& s, char delim)
{
  auto parts = split(s, delim);
  if (parts.size() != 3) {
    return std::nullopt;
  }
  std::array<float, 3> v;
  for (size_t i = 0; i < 3; ++i) {
    auto f = parseFloat(parts[i]);
    if (!f) {
      return std::nullopt;
    }
    v[i] = *f;
  }
  return v;
}

std::optional<std::array<float, 3>>
jsonVec3(const nlohmann::json& j)
{
  if (!j.is_array() || j.size() != 3) {
    return std::nullopt;
  }
  std::array<float, 3> v;
  for (size_t i = 0; i < 3; ++i) {
    auto f = jsonFloat(j[i]);
    if (!f) {
      return std::nullopt;
    }
    v[i] = *f;
  }
  return v;
}

// "pos:1:2:3,tar:...,up:...,ort:0.5,fov:55"
std::optional<Camera>
cameraFromString(const std::string& s)
{
  // key/value pairs are comma separated; vector values use colons
  auto kv = parseKeyValueList(s);
  Camera c;
  if (auto it = kv.find("pos"); it != kv.end())
    c.position = parseVec3(it->second, ':');
  if (auto it = kv.find("tar"); it != kv.end())
    c.target = parseVec3(it->second, ':');
  if (auto it = kv.find("up"); it != kv.end())
    c.up = parseVec3(it->second, ':');
  if (auto it = kv.find("ort"); it != kv.end())
    c.orthoScale = parseFloat(it->second);
  if (auto it = kv.find("fov"); it != kv.end())
    c.fov = parseFloat(it->second);
  if (!c.position && !c.target && !c.up && !c.orthoScale && !c.fov) {
    return std::nullopt;
  }
  return c;
}

bool
isChannelKey(const std::string& key)
{
  return key.size() > 1 && key[0] == 'c' &&
         std::all_of(key.begin() + 1, key.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

void
noteIgnored(Session& s, const std::string& label)
{
  if (std::find(s.ignoredSettings.begin(), s.ignoredSettings.end(), label) == s.ignoredSettings.end()) {
    s.ignoredSettings.push_back(label);
  }
}

// JSON helpers: Vol-E snapshots store numbers as numbers and colors as hex strings, but be lenient about numbers
// that arrive as strings.
std::optional<float>
jsonFloat(const nlohmann::json& j)
{
  if (j.is_number()) {
    return j.get<float>();
  }
  if (j.is_string()) {
    return parseFloat(j.get<std::string>());
  }
  return std::nullopt;
}

std::optional<bool>
jsonBool(const nlohmann::json& j)
{
  if (j.is_boolean()) {
    return j.get<bool>();
  }
  if (j.is_string()) {
    return parseBool(j.get<std::string>());
  }
  return std::nullopt;
}

std::optional<LutBound>
jsonLutBound(const nlohmann::json& j)
{
  if (j.is_number()) {
    return LutBound{ LutBound::Kind::Bin, j.get<float>() };
  }
  if (j.is_string()) {
    return parseLutBound(j.get<std::string>());
  }
  return std::nullopt;
}

std::optional<std::array<LutBound, 2>>
jsonLut(const nlohmann::json& j)
{
  if (!j.is_array() || j.size() != 2) {
    return std::nullopt;
  }
  auto lo = jsonLutBound(j[0]);
  auto hi = jsonLutBound(j[1]);
  if (!lo || !hi) {
    return std::nullopt;
  }
  return std::array<LutBound, 2>{ *lo, *hi };
}

ChannelSettings
channelFromJson(const nlohmann::json& j)
{
  ChannelSettings c;
  if (!j.is_object()) {
    return c;
  }
  if (j.contains("ven")) {
    c.enabled = jsonBool(j["ven"]);
  }
  if (j.contains("col") && j["col"].is_string()) {
    c.color = parseHexColor(j["col"].get<std::string>());
  }
  // Precedence follows Vol-E: ram (raw intensities) > rmp (legacy bins) > lut
  auto rampPair = [&](const char* key, LutBound::Kind kind) -> std::optional<std::array<LutBound, 2>> {
    if (!j.contains(key) || !j[key].is_array() || j[key].size() != 2) {
      return std::nullopt;
    }
    auto lo = jsonFloat(j[key][0]);
    auto hi = jsonFloat(j[key][1]);
    if (!lo || !hi) {
      return std::nullopt;
    }
    return std::array<LutBound, 2>{ LutBound{ kind, std::min(*lo, *hi) }, LutBound{ kind, std::max(*lo, *hi) } };
  };
  if (auto r = rampPair("ram", LutBound::Kind::Intensity)) {
    c.lut = r;
  } else if (auto r2 = rampPair("rmp", LutBound::Kind::Bin)) {
    c.lut = r2;
  } else if (j.contains("lut")) {
    c.lut = jsonLut(j["lut"]);
  }
  auto truthy = [&](const char* key) { return j.contains(key) && jsonBool(j[key]).value_or(false); };
  c.hasUnsupported = truthy("cpe") || truthy("sen") || truthy("clz");
  return c;
}

ChannelSettings
channelFromKeyValues(const std::map<std::string, std::string>& kv)
{
  auto get = [&](const char* k) -> const std::string* {
    auto it = kv.find(k);
    return it == kv.end() ? nullptr : &it->second;
  };
  ChannelSettings c;
  if (auto* v = get("ven")) {
    c.enabled = parseBool(*v);
  }
  if (auto* v = get("col")) {
    c.color = parseHexColor(*v);
  }
  auto pair = [&](const char* k) -> std::optional<std::pair<std::string, std::string>> {
    auto* v = get(k);
    if (!v) {
      return std::nullopt;
    }
    auto parts = split(*v, ':');
    if (parts.size() != 2) {
      return std::nullopt;
    }
    return std::make_pair(parts[0], parts[1]);
  };
  auto rampBounds = [&](const char* k, LutBound::Kind kind) -> std::optional<std::array<LutBound, 2>> {
    auto p = pair(k);
    if (!p) {
      return std::nullopt;
    }
    auto lo = parseFloat(p->first);
    auto hi = parseFloat(p->second);
    if (!lo || !hi) {
      return std::nullopt;
    }
    return std::array<LutBound, 2>{ LutBound{ kind, std::min(*lo, *hi) }, LutBound{ kind, std::max(*lo, *hi) } };
  };
  if (auto r = rampBounds("ram", LutBound::Kind::Intensity)) {
    c.lut = r;
  } else if (auto r2 = rampBounds("rmp", LutBound::Kind::Bin)) {
    c.lut = r2;
  } else if (auto p = pair("lut")) {
    c.lut = lutFromStrings(p->first, p->second);
  }
  auto truthy = [&](const char* k) {
    auto* v = get(k);
    return v && parseBool(*v).value_or(false);
  };
  c.hasUnsupported = truthy("cpe") || truthy("sen") || truthy("clz");
  return c;
}

} // namespace

int
sliceIndexFromPosition(float position, int axisSize)
{
  if (axisSize <= 0) {
    return 0;
  }
  return std::clamp(static_cast<int>(std::lround(position * static_cast<float>(axisSize))), 0, axisSize - 1);
}

std::string
percentDecode(const std::string& s, bool plusIsSpace)
{
  auto hexval = [](char c) -> int {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    return -1;
  };
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size() && hexval(s[i + 1]) >= 0 && hexval(s[i + 2]) >= 0) {
      out.push_back(static_cast<char>(hexval(s[i + 1]) * 16 + hexval(s[i + 2])));
      i += 2;
    } else if (s[i] == '+' && plusIsSpace) {
      out.push_back(' ');
    } else {
      out.push_back(s[i]);
    }
  }
  return out;
}

Session
parseUrl(const std::string& voleUrl)
{
  std::string query = trimmed(voleUrl);
  size_t hash = query.find('#');
  if (hash != std::string::npos) {
    query.erase(hash);
  }
  size_t q = query.find('?');
  if (q != std::string::npos) {
    query = query.substr(q + 1);
  } else if (query.find('=') == std::string::npos) {
    throw std::runtime_error("This does not look like a Vol-E link: it has no query parameters.");
  }

  // Keep values raw: the url parameter needs custom decoding.
  std::map<std::string, std::string> raw;
  for (const std::string& kv : split(query, '&')) {
    size_t eq = kv.find('=');
    if (eq == std::string::npos) {
      continue;
    }
    raw[kv.substr(0, eq)] = kv.substr(eq + 1);
  }
  auto decoded = [&](const char* key) -> std::optional<std::string> {
    auto it = raw.find(key);
    if (it == raw.end()) {
      return std::nullopt;
    }
    return percentDecode(it->second, true);
  };

  Session s;
  if (raw.count("manifest") || (raw.count("collectionid") && !raw.count("url"))) {
    s.unresolvedSource = true;
  }
  if (auto v = decoded("manifest")) {
    s.manifestUrl = *v;
  }
  if (auto it = raw.find("url"); it != raw.end() && !it->second.empty()) {
    s.scenes = parseImageUrlParam(it->second);
  }

  if (auto v = decoded("t")) {
    s.time = parseInt(*v);
  }
  if (auto v = decoded("scene")) {
    s.selectedScene = parseInt(*v);
  }
  if (auto v = decoded("esl")) {
    s.useExactScaleLevel = parseBool(*v);
  }
  if (auto v = decoded("scl")) {
    s.scaleLevelIndex = parseInt(*v);
  }
  if (auto v = decoded("bgcol")) {
    s.backgroundColor = parseHexColor(*v);
  }
  if (auto v = decoded("bbcol")) {
    s.boundingBoxColor = parseHexColor(*v);
  }
  if (auto v = decoded("bb")) {
    s.showBoundingBox = parseBool(*v);
  }
  if (auto v = decoded("dens")) {
    s.density = parseFloat(*v);
  }
  if (auto v = decoded("lvl")) {
    s.levels = parseVec3(*v, ',');
  }
  if (auto v = decoded("reg")) {
    s.region = parseRegionString(*v);
  }
  if (auto v = decoded("view")) {
    s.viewMode = parseViewMode(*v);
  }
  if (auto v = decoded("mode")) {
    s.renderMode = parseRenderMode(*v);
  }
  if (auto v = decoded("bright")) {
    s.brightness = parseFloat(*v);
  }
  if (auto v = decoded("slice")) {
    s.slice = parseVec3(*v, ',');
  }
  if (auto v = decoded("cam")) {
    s.camera = cameraFromString(*v);
  }
  for (const auto& [key, label] : kIgnoredViewerKeys) {
    if (raw.count(key)) {
      noteIgnored(s, label);
    }
  }

  for (const auto& [key, value] : raw) {
    if (isChannelKey(key)) {
      int index = std::atoi(key.c_str() + 1);
      s.channelsByIndex[index] = channelFromKeyValues(parseKeyValueList(value));
    }
  }

  // Deprecated "ch" (channels on), "luts" and "colors" parameters.
  if (auto ch = decoded("ch")) {
    std::vector<int> on;
    for (const std::string& n : split(*ch, ',')) {
      if (auto i = parseInt(n)) {
        on.push_back(*i);
      }
    }
    auto luts = decoded("luts");
    auto colors = decoded("colors");
    std::vector<std::string> lutParts = luts ? split(*luts, ',') : std::vector<std::string>();
    std::vector<std::string> colorParts = colors ? split(*colors, ',') : std::vector<std::string>();
    for (size_t k = 0; k < on.size(); ++k) {
      ChannelSettings& c = s.channelsByIndex[on[k]];
      c.enabled = true;
      if (lutParts.size() == on.size() * 2) {
        c.lut = lutFromStrings(lutParts[k * 2], lutParts[k * 2 + 1]);
      }
      if (colorParts.size() == on.size()) {
        c.color = parseHexColor(colorParts[k]);
      }
    }
  }
  return s;
}

Session
parseJson(const nlohmann::json& doc)
{
  if (!doc.is_object()) {
    throw std::runtime_error("Expected a Vol-E JSON object.");
  }
  Session s;

  if (doc.contains("scenes") && doc["scenes"].is_array()) {
    for (const auto& scene : doc["scenes"]) {
      if (scene.is_string()) {
        s.scenes.push_back({ scene.get<std::string>() });
      } else if (scene.is_array()) {
        std::vector<std::string> sources;
        for (const auto& src : scene) {
          if (src.is_string()) {
            sources.push_back(src.get<std::string>());
          }
        }
        s.scenes.push_back(std::move(sources));
      }
    }
  } else if (doc.contains("scenes") && doc["scenes"].is_string()) {
    s.scenes.push_back({ doc["scenes"].get<std::string>() });
  }
  if (doc.contains("meta") && doc["meta"].is_array()) {
    for (const auto& metadata : doc["meta"]) {
      s.metadata.push_back(metadata);
    }
  }
  if (doc.contains("manifest") || doc.contains("collectionid")) {
    s.unresolvedSource = true;
  }

  if (doc.contains("t")) {
    if (auto t = jsonFloat(doc["t"])) {
      s.time = static_cast<int>(*t);
    }
  }
  if (doc.contains("scene")) {
    if (auto scene = jsonFloat(doc["scene"])) {
      s.selectedScene = static_cast<int>(*scene);
    }
  }
  if (doc.contains("esl")) {
    s.useExactScaleLevel = jsonBool(doc["esl"]);
  }
  if (doc.contains("scl")) {
    if (auto level = jsonFloat(doc["scl"])) {
      s.scaleLevelIndex = static_cast<int>(*level);
    }
  }
  if (doc.contains("bgcol") && doc["bgcol"].is_string()) {
    s.backgroundColor = parseHexColor(doc["bgcol"].get<std::string>());
  }
  if (doc.contains("bbcol") && doc["bbcol"].is_string()) {
    s.boundingBoxColor = parseHexColor(doc["bbcol"].get<std::string>());
  }
  if (doc.contains("bb")) {
    s.showBoundingBox = jsonBool(doc["bb"]);
  }
  if (doc.contains("dens")) {
    s.density = jsonFloat(doc["dens"]);
  }
  if (doc.contains("lvl")) {
    s.levels = jsonVec3(doc["lvl"]);
  }
  if (doc.contains("reg") && doc["reg"].is_array() && doc["reg"].size() == 3) {
    std::array<std::array<float, 2>, 3> r;
    bool ok = true;
    for (size_t i = 0; i < 3 && ok; ++i) {
      const auto& axis = doc["reg"][i];
      auto lo = axis.is_array() && axis.size() == 2 ? jsonFloat(axis[0]) : std::nullopt;
      auto hi = axis.is_array() && axis.size() == 2 ? jsonFloat(axis[1]) : std::nullopt;
      if (!lo || !hi) {
        ok = false;
        break;
      }
      r[i] = { std::clamp(std::min(*lo, *hi), 0.0f, 1.0f), std::clamp(std::max(*lo, *hi), 0.0f, 1.0f) };
    }
    if (ok) {
      s.region = r;
    }
  }
  if (doc.contains("view") && doc["view"].is_string()) {
    s.viewMode = parseViewMode(doc["view"].get<std::string>());
  }
  if (doc.contains("mode") && doc["mode"].is_string()) {
    s.renderMode = parseRenderMode(doc["mode"].get<std::string>());
  }
  if (doc.contains("bright")) {
    s.brightness = jsonFloat(doc["bright"]);
  }
  if (doc.contains("slice")) {
    s.slice = jsonVec3(doc["slice"]);
  }
  if (doc.contains("cam") && doc["cam"].is_object()) {
    const auto& c = doc["cam"];
    Camera cam;
    if (c.contains("pos"))
      cam.position = jsonVec3(c["pos"]);
    if (c.contains("tar"))
      cam.target = jsonVec3(c["tar"]);
    if (c.contains("up"))
      cam.up = jsonVec3(c["up"]);
    if (c.contains("ort"))
      cam.orthoScale = jsonFloat(c["ort"]);
    if (c.contains("fov"))
      cam.fov = jsonFloat(c["fov"]);
    s.camera = cam;
  }
  for (const auto& [key, label] : kIgnoredViewerKeys) {
    if (doc.contains(key)) {
      noteIgnored(s, label);
    }
  }

  // Channels are keyed by channel name in session files.
  if (doc.contains("channels") && doc["channels"].is_object()) {
    for (const auto& [name, ch] : doc["channels"].items()) {
      s.channelsByName[name] = channelFromJson(ch);
    }
  }
  return s;
}

std::string
unsupportedReason(const Session& session)
{
  if (session.unresolvedSource) {
    return "This Vol-E link refers to a browser-local collection of images. AGAVE cannot access Vol-E browser storage. "
           "Use a link containing image URLs or a remotely accessible manifest.";
  }
  if (session.scenes.empty()) {
    return "No image URL was found in the Vol-E data.";
  }
  if (session.selectedScene &&
      (*session.selectedScene < 0 ||
       (session.scenes.size() > 1 && static_cast<size_t>(*session.selectedScene) >= session.scenes.size()))) {
    return "The selected Vol-E scene is outside the collection.";
  }
  for (const auto& scene : session.scenes) {
    if (scene.empty() || std::any_of(scene.begin(), scene.end(), [](const std::string& url) { return url.empty(); })) {
      return "A Vol-E scene has no image URL.";
    }
  }
  return std::string();
}

const std::string&
imageUrl(const Session& session)
{
  return session.scenes.at(0).at(0);
}

const ChannelSettings*
findChannel(const Session& session, int index, const std::string& name)
{
  if (auto it = session.channelsByIndex.find(index); it != session.channelsByIndex.end()) {
    return &it->second;
  }
  if (auto it = session.channelsByName.find(name); it != session.channelsByName.end()) {
    return &it->second;
  }
  return nullptr;
}

GammaSettings
gammaFromLevels(const std::optional<std::array<float, 3>>& levels)
{
  const auto values = levels.value_or(std::array<float, 3>{ 35.0f, 140.0f, 255.0f });
  float min = values[0];
  float mid = values[1];
  float max = values[2];
  if (mid < min || mid > max) {
    mid = 0.5f * (min + max);
  }
  min /= 255.0f;
  mid /= 255.0f;
  max /= 255.0f;
  const float range = max - min;
  const float position = range > 0.0f ? (mid - min) / range : 0.5f;
  const float scale = (mid - 0.5f) * (mid - 0.5f) < 0.0005f ? 1.0f : 4.0f * position * position;
  return { min, max, scale };
}

float
densityPercent(const Session& session)
{
  return session.density.value_or(50.0f);
}

float
cameraExposureFromBrightness(const Session& session)
{
  return 2.0f * std::clamp(session.brightness.value_or(70.0f), 0.0f, 100.0f) / 100.0f - 1.0f;
}

bool
lutToGradient(const std::array<LutBound, 2>& lut, const Histogram& histogram, GradientData& gd)
{
  const float dataMin = static_cast<float>(histogram.getDataMin());
  const float dataRange = static_cast<float>(histogram.getDataMax()) - dataMin;
  if (dataRange <= 0.0f) {
    return false;
  }

  // Both ends are percentiles: AGAVE has a native mode for that.
  if (lut[0].kind == LutBound::Kind::Percentile && lut[1].kind == LutBound::Kind::Percentile) {
    float lo = std::clamp(lut[0].value / 100.0f, 0.0f, 1.0f);
    float hi = std::clamp(lut[1].value / 100.0f, 0.0f, 1.0f);
    gd.m_activeMode = GradientEditMode::PERCENTILE;
    gd.m_pctLow = std::min(lo, hi);
    gd.m_pctHigh = std::max(lo, hi);
    return true;
  }

  float resolved[2];
  for (int i = 0; i < 2; ++i) {
    const LutBound& b = lut[i];
    switch (b.kind) {
      case LutBound::Kind::Bin:
        resolved[i] = dataMin + (b.value / 255.0f) * dataRange;
        break;
      case LutBound::Kind::Intensity:
        resolved[i] = b.value;
        break;
      case LutBound::Kind::Percentile:
        resolved[i] = histogram.rank_data_value(std::clamp(b.value / 100.0f, 0.0f, 1.0f));
        break;
      case LutBound::Kind::MedianScale:
        resolved[i] = histogram.rank_data_value(0.5f) * b.value / 100.0f;
        break;
      case LutBound::Kind::AutoIJ:
      default:
        // Vol-E's Auto-IJ picks both ends together; not reproduced here.
        return false;
    }
  }
  float lo = std::clamp(std::min(resolved[0], resolved[1]), 0.0f, 65535.0f);
  float hi = std::clamp(std::max(resolved[0], resolved[1]), 0.0f, 65535.0f);
  gd.m_activeMode = GradientEditMode::MINMAX;
  gd.m_minu16 = static_cast<uint16_t>(lo);
  gd.m_maxu16 = static_cast<uint16_t>(hi);
  return true;
}

} // namespace vole
