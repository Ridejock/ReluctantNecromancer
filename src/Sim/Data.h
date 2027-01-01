#pragma once

#include "Types.h"

#include <filesystem>
#include <string>

namespace Rn {

// Loads catalog.json and the files it names. Unknown fields and unresolved
// references fail with a clear error in `error`. JSON types stay in Data.cpp.
[[nodiscard]] bool LoadCatalog(const std::filesystem::path& dataDir, Catalog& catalog,
                               std::string& error);

[[nodiscard]] bool LoadCatalogFromFiles(const std::filesystem::path& unitsPath,
                                        const std::filesystem::path& combatPath,
                                        const std::filesystem::path& encounterPath, Catalog& catalog,
                                        std::string& error);

[[nodiscard]] bool LoadEncounterFile(const std::filesystem::path& encounterPath, Catalog& catalog,
                                     std::string& error);

} // namespace Rn

