#pragma once

#include "Tutorial.h"

#include <filesystem>
#include <string>

namespace Rn {

// Loads data/tutorial.json. Unknown fields, unknown trigger/complete names and
// empty prompt text fail with a path in `error`. JSON types stay in TutorialData.cpp.
[[nodiscard]] bool LoadTutorial(const std::filesystem::path& path, TutorialDef& def,
                                std::string& error);

} // namespace Rn
