#include "agave_app/BffManifest.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("BFF CSV rows become separate volume entries")
{
  const auto manifest = parseBffManifestCsv(
    "file_name,file_path,Scene Index,Notes\r\n"
    "first,a.czi,2,\"contains, comma\"\r\n"
    "second,b.ome.zarr,0,other\r\n");
  REQUIRE(manifest.entries.size() == 2);
  CHECK(manifest.entries[0].name == "first");
  CHECK(manifest.entries[0].sources[0].url == "a.czi");
  CHECK(manifest.entries[0].sources[0].scene == 2);
  CHECK(manifest.entries[0].metadata["Notes"] == "contains, comma");
  CHECK(manifest.entries[1].sources[0].url == "b.ome.zarr");
}
