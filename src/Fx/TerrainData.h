#pragma once

#include "Terrain.h"

#include <filesystem>
#include <string>

namespace Rn {

// Loads burial_grounds_prop_regions.json. Unknown fields, bad values and a missing
// atlas fail with a path in `error`. JSON types stay in TerrainData.cpp.
[[nodiscard]] bool LoadTerrainAtlas(const std::filesystem::path& path,
                                    const std::filesystem::path& assetRoot, TerrainAtlas& atlas,
                                    std::string& error);

// Loads a Tiled .tmj burial-ground map and resolves tiles and props against `atlas`.
// Unknown fields, unknown layers, unresolved references and rotation fail with a path
// in `error`. JSON types stay in TerrainData.cpp.
[[nodiscard]] bool LoadTerrainMap(const std::filesystem::path& path, const TerrainAtlas& atlas,
                                  const std::filesystem::path& assetRoot, TerrainMap& map,
                                  std::string& error);

} // namespace Rn
