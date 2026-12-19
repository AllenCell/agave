#include "renderlib/CombinedVolumeLoader.h"
#include "renderlib/ImageXYZC.h"
#include "renderlib/io/FileReaderTestVolume.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Combined volume concatenates selected channels in source order")
{
  LoadSpec first;
  first.filepath = FileReaderTestVolume::PATH;
  first.channels = { 0 };
  first.maxx = first.maxy = first.maxz = 8;
  LoadSpec second = first;
  second.channels = { 1 };

  const auto result = loadCombinedVolume({ first, second });
  REQUIRE(result.error.empty());
  REQUIRE(result.image);
  CHECK(result.image->sizeC() == 2);
  CHECK(result.image->sizeX() == 8);
  CHECK(result.image->channel(0)->m_name == "Sphere");
  CHECK(result.image->channel(1)->m_name == "Torus");

  second.maxx = 7;
  const auto mismatch = loadCombinedVolume({ first, second });
  CHECK_FALSE(mismatch.image);
  CHECK(mismatch.error.find("Voxel dimensions") != std::string::npos);
}
