#pragma once

#include "Effects.h"

#include <filesystem>
#include <string>

namespace Rn {

// Loads data/effects.json. Unknown fields and bad values fail with a path in `error`.
// JSON types stay in EffectsData.cpp.
[[nodiscard]] bool LoadEffects(const std::filesystem::path& path, EffectsDef& def, std::string& error);

} // namespace Rn
