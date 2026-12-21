#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "renderlib/VoleState.h"

#include <vector>

TEST_CASE("Vol-E URL parsing", "[voleState]")
{
  SECTION("single image with settings")
  {
    auto s = vole::parseUrl(
      "https://vole.allencell.org/viewer?url=https://example.com/a%20b.ome.zarr&t=3&bgcol=ff0000"
      "&bb=1&bbcol=00ff00&dens=40&reg=0:0.5,0:1,0.25:0.75&c0=ven:1,col:0000ff,lut:p50:p99"
      "&c1=ven:0,ram:100:2000&view=Z&cam=pos:1:2:3,fov:40&mode=pathtrace&bright=80&slice=0.25,0.5,1&lvl=0,128,255");
    REQUIRE(vole::unsupportedReason(s).empty());
    REQUIRE(vole::imageUrl(s) == "https://example.com/a%20b.ome.zarr");
    REQUIRE(*s.time == 3);
    REQUIRE(s.backgroundColor.value()[0] == 1.0f);
    REQUIRE(s.boundingBoxColor.value()[1] == 1.0f);
    REQUIRE(*s.showBoundingBox);
    REQUIRE(*s.density == 40.0f);
    REQUIRE(s.region.value()[2][0] == 0.25f);

    const auto& c0 = s.channelsByIndex.at(0);
    REQUIRE(*c0.enabled);
    REQUIRE(c0.color.value()[2] == 1.0f);
    REQUIRE(c0.lut.value()[0].kind == vole::LutBound::Kind::Percentile);
    REQUIRE(c0.lut.value()[1].value == 99.0f);
    const auto& c1 = s.channelsByIndex.at(1);
    REQUIRE_FALSE(*c1.enabled);
    REQUIRE(c1.lut.value()[0].kind == vole::LutBound::Kind::Intensity);
    REQUIRE(c1.lut.value()[1].value == 2000.0f);

    REQUIRE(*s.renderMode == vole::RenderMode::PathTrace);
    REQUIRE(*s.brightness == 80.0f);
    REQUIRE(s.slice.value()[0] == 0.25f);
    REQUIRE(*s.camera->fov == 40.0f);
    REQUIRE(*s.viewMode == vole::ViewMode::Z);
    REQUIRE(s.camera->position.value()[2] == 3.0f);
    REQUIRE(s.levels.value()[1] == 128.0f);
    REQUIRE(s.ignoredSettings.empty());
  }

  SECTION("encoded url parameter")
  {
    auto s = vole::parseUrl("?url=https%3A%2F%2Fexample.com%2Fa.zarr");
    REQUIRE(vole::unsupportedReason(s).empty());
    REQUIRE(vole::imageUrl(s) == "https://example.com/a.zarr");
  }

  SECTION("multiple sources are preserved")
  {
    auto s = vole::parseUrl("?url=https://a.com/x.zarr,https://b.com/y.zarr");
    REQUIRE(s.scenes.size() == 1);
    REQUIRE(s.scenes[0].size() == 2);
    REQUIRE(vole::unsupportedReason(s).empty());
  }

  SECTION("multiple scenes and selected scene are preserved")
  {
    auto s = vole::parseUrl("agave://viewer?url=https://a.com/x.zarr+https://b.com/y.zarr&scene=1&esl=1&scl=2");
    REQUIRE(s.scenes.size() == 2);
    REQUIRE(s.selectedScene == 1);
    REQUIRE(s.useExactScaleLevel == true);
    REQUIRE(s.scaleLevelIndex == 2);
    REQUIRE(vole::unsupportedReason(s).empty());
  }

  SECTION("current scale is preserved without exact-scale mode")
  {
    auto s = vole::parseUrl("agave://?url=https://a.com/x.zarr&scl=2");
    REQUIRE(s.scaleLevelIndex == 2);
    REQUIRE_FALSE(s.useExactScaleLevel.has_value());
  }

  SECTION("manifest and missing url are rejected")
  {
    auto manifest = vole::parseUrl("agave://viewer?manifest=https%3A%2F%2Fa.com%2Fm.json&scene=1");
    REQUIRE(manifest.manifestUrl == "https://a.com/m.json");
    REQUIRE(manifest.selectedScene == 1);
    REQUIRE_FALSE(vole::unsupportedReason(manifest).empty());
    REQUIRE_FALSE(vole::unsupportedReason(vole::parseUrl("agave://viewer?collectionid=local-only")).empty());
    REQUIRE_FALSE(vole::unsupportedReason(vole::parseUrl("?t=1")).empty());
    REQUIRE_THROWS(vole::parseUrl("https://example.com/not-a-vole-link"));
  }

  SECTION("deprecated channel params")
  {
    auto s = vole::parseUrl("?url=https://a.com/x.zarr&ch=1,2&luts=0,255,10,200&colors=ff0000,00ff00");
    REQUIRE(*s.channelsByIndex.at(1).enabled);
    REQUIRE(s.channelsByIndex.at(2).lut.value()[1].value == 200.0f);
    REQUIRE(s.channelsByIndex.at(2).color.value()[1] == 1.0f);
  }
}

TEST_CASE("Vol-E levels conversion", "[voleState]")
{
  const auto defaults = vole::gammaFromLevels(std::nullopt);
  REQUIRE(defaults.min == 35.0f / 255.0f);
  REQUIRE(defaults.max == 1.0f);
  REQUIRE(defaults.scale == Catch::Approx(4.0f * (105.0f / 220.0f) * (105.0f / 220.0f)));

  const auto explicitLevels = vole::gammaFromLevels(std::array<float, 3>{ 0.0f, 128.0f, 255.0f });
  REQUIRE(explicitLevels.min == 0.0f);
  REQUIRE(explicitLevels.max == 1.0f);
  REQUIRE(explicitLevels.scale == 1.0f);
}

TEST_CASE("Vol-E density defaults and explicit values", "[voleState]")
{
  REQUIRE(vole::densityPercent(vole::parseUrl("agave://?url=https://a.com/x.zarr")) == 50.0f);
  REQUIRE(vole::densityPercent(vole::parseUrl("agave://?url=https://a.com/x.zarr&dens=73")) == 73.0f);
  REQUIRE(vole::densityPercent(vole::parseUrl("agave://?url=https://a.com/x.zarr&dens=0")) == 0.0f);
  REQUIRE(vole::cameraExposureFromBrightness(vole::parseUrl("agave://?url=https://a.com/x.zarr")) ==
          Catch::Approx(0.4f));
  REQUIRE(vole::cameraExposureFromBrightness(vole::parseUrl("agave://?url=https://a.com/x.zarr&bright=30")) ==
          Catch::Approx(-0.4f));
  REQUIRE(vole::cameraExposureFromBrightness(vole::parseUrl("agave://?url=https://a.com/x.zarr&bright=0")) == -1.0f);
  REQUIRE(vole::cameraExposureFromBrightness(vole::parseUrl("agave://?url=https://a.com/x.zarr&bright=100")) == 1.0f);
}

TEST_CASE("Vol-E JSON parsing", "[voleState]")
{
  auto doc = nlohmann::json::parse(R"({
    "version": "3.8.3",
    "scenes": [["https://a.com/x.zarr"]],
    "bgcol": "000000", "bb": true, "dens": 55, "t": 2, "slice": [0.5,0.5,0.5], "view": "TRIPLE", "cam": {"pos":[1,2,3],"tar":[0,0,0],"ort":0.4}, "rot": true,
    "reg": [[0,1],[0.1,0.9],[0,1]],
    "channels": {
      "DNA": { "ven": true, "col": "ff00ff", "lut": ["p10", "p90"] },
      "Membrane": { "ven": false, "ram": [10, 500], "cpe": true }
    }
  })");
  auto s = vole::parseJson(doc);
  REQUIRE(vole::unsupportedReason(s).empty());
  REQUIRE(vole::imageUrl(s) == "https://a.com/x.zarr");
  REQUIRE(*s.time == 2);
  REQUIRE(*s.viewMode == vole::ViewMode::Triple);
  REQUIRE(s.camera->position.value()[1] == 2.0f);
  REQUIRE(*s.camera->orthoScale == 0.4f);
  REQUIRE(vole::sliceIndexFromPosition(0.5f, 11) == 6);
  REQUIRE(vole::sliceIndexFromPosition(1.0f, 11) == 10);
  REQUIRE(s.region.value()[1][0] == 0.1f);
  REQUIRE(s.ignoredSettings.size() == 1);

  const auto* dna = vole::findChannel(s, 7, "DNA");
  REQUIRE(dna != nullptr);
  REQUIRE(*dna->enabled);
  const auto* mem = vole::findChannel(s, 0, "Membrane");
  REQUIRE(mem != nullptr);
  REQUIRE(mem->hasUnsupported);
  REQUIRE(mem->lut.value()[0].kind == vole::LutBound::Kind::Intensity);
  REQUIRE(vole::findChannel(s, 0, "nope") == nullptr);

  SECTION("multi-source json")
  {
    auto multi = vole::parseJson(nlohmann::json::parse(R"({"scenes": [["https://a.com/x", "https://b.com/y"]]})"));
    REQUIRE(vole::unsupportedReason(multi).empty());
  }
  SECTION("manifest metadata")
  {
    auto manifest = vole::parseJson(nlohmann::json::parse(
      R"({"scenes":["https://a.com/x",["https://b.com/y","https://c.com/z"]],"meta":[{"name":"one"},{"name":"two"}]})"));
    REQUIRE(manifest.scenes.size() == 2);
    REQUIRE(manifest.scenes[1].size() == 2);
    REQUIRE(manifest.metadata.size() == 2);
    REQUIRE(manifest.metadata[1]["name"] == "two");
  }
  SECTION("no scenes")
  {
    auto none = vole::parseJson(nlohmann::json::parse(R"({"version": "1", "channels": {}})"));
    REQUIRE_FALSE(vole::unsupportedReason(none).empty());
  }
  REQUIRE_THROWS(vole::parseJson(nlohmann::json::parse("[1,2]")));
}

TEST_CASE("Vol-E lut to gradient", "[voleState]")
{
  std::vector<uint16_t> data(1000);
  for (size_t i = 0; i < data.size(); ++i) {
    data[i] = static_cast<uint16_t>(i); // 0..999
  }
  Histogram h(data.data(), data.size());

  GradientData gd;
  SECTION("raw intensities become min/max")
  {
    std::array<vole::LutBound, 2> lut = { vole::LutBound{ vole::LutBound::Kind::Intensity, 100 },
                                          vole::LutBound{ vole::LutBound::Kind::Intensity, 700 } };
    REQUIRE(vole::lutToGradient(lut, h, gd));
    REQUIRE(gd.m_activeMode == GradientEditMode::MINMAX);
    REQUIRE(gd.m_minu16 == 100);
    REQUIRE(gd.m_maxu16 == 700);
  }
  SECTION("percentiles use percentile mode")
  {
    std::array<vole::LutBound, 2> lut = { vole::LutBound{ vole::LutBound::Kind::Percentile, 50 },
                                          vole::LutBound{ vole::LutBound::Kind::Percentile, 98 } };
    REQUIRE(vole::lutToGradient(lut, h, gd));
    REQUIRE(gd.m_activeMode == GradientEditMode::PERCENTILE);
    REQUIRE(gd.m_pctLow == 0.5f);
    REQUIRE(gd.m_pctHigh == 0.98f);
  }
  SECTION("bins scale across the data range")
  {
    std::array<vole::LutBound, 2> lut = { vole::LutBound{ vole::LutBound::Kind::Bin, 0 },
                                          vole::LutBound{ vole::LutBound::Kind::Bin, 255 } };
    REQUIRE(vole::lutToGradient(lut, h, gd));
    REQUIRE(gd.m_minu16 == 0);
    REQUIRE(gd.m_maxu16 == 999);
  }
  SECTION("auto-ij is not resolved")
  {
    std::array<vole::LutBound, 2> lut = { vole::LutBound{ vole::LutBound::Kind::AutoIJ, 0 },
                                          vole::LutBound{ vole::LutBound::Kind::Bin, 0 } };
    REQUIRE_FALSE(vole::lutToGradient(lut, h, gd));
  }
}
