#pragma once

#include "UnitSprite.h"

#include <filesystem>
#include <string>

namespace Rn {

// Loads data/unit_sprites.json. Unknown fields, bad values, unresolved unit or
// sprite references fail with a path in `error`. JSON types stay in UnitSpriteData.cpp.
// Infantry and archer entries are required. Shieldbearer entries are optional.
// A previewOnly entry may load before its gameplay unit exists.
[[nodiscard]] bool LoadUnitSprites(const std::filesystem::path& path,
                                   const std::filesystem::path& assetRoot, const Catalog& catalog,
                                   UnitSpriteAtlasDef& def, std::string& error);

} // namespace Rn
