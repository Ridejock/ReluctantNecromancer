#pragma once

#include "Types.h"

namespace Rn {

struct SimState;

[[nodiscard]] u64 HashState(const SimState& state);

} // namespace Rn
