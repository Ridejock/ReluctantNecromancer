#pragma once

#include "PlayerSprite.h"

#include <filesystem>
#include <string>

namespace Rn {

// Loads data/player_sprite.json. Unknown fields, bad values and missing sprite
// files fail with a path in `error`. JSON types stay in PlayerSpriteData.cpp.
[[nodiscard]] bool LoadPlayerSprite(const std::filesystem::path& path,
                                    const std::filesystem::path& assetRoot, PlayerSpriteDef& def,
                                    std::string& error);

} // namespace Rn
