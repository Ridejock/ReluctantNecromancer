#pragma once

#include "Tutorial.h"

#include <Emerald/Emerald.h>

namespace Rn {

void DrawTutorialPrompt(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels,
                        const TutorialView& view, const TutorialPanelDef& panel);
void DrawTutorialPause(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels,
                       const TutorialDirector& director);
void DrawCapacityIncrease(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels,
                          const std::string& text, i32 ticks, i32 duration);

[[nodiscard]] std::string FormatCapacityIncrease(const std::string& pattern, i32 maxSlots);

} // namespace Rn
