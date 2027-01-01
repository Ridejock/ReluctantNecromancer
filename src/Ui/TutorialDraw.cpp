#include "TutorialDraw.h"

#include <string>

namespace Rn {

std::string FormatCapacityIncrease(const std::string& pattern, i32 maxSlots)
{
    std::string text_ = pattern;
    const std::string token_ = "{max}";
    const auto pos_ = text_.find(token_);
    if (pos_ != std::string::npos)
        text_.replace(pos_, token_.size(), std::to_string(maxSlots));
    return text_;
}

void DrawTutorialPrompt(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels,
                        const TutorialView& view)
{
    if (!view.m_Visible)
        return;
    const f32 w_ = 720.0f;
    const f32 h_ = 78.0f;
    const f32 x_ = (static_cast<f32>(pixels.x) - w_) * 0.5f;
    const f32 y_ = static_cast<f32>(pixels.y) - 128.0f;
    renderer.FillPanel({x_, y_}, {w_, h_}, {0.06f, 0.08f, 0.07f, 0.88f}, {0.55f, 0.78f, 0.52f, 1.0f});
    Emerald::DrawDebugText(renderer, {x_ + 16.0f, y_ + 16.0f}, view.m_Text, {0.92f, 0.95f, 0.82f, 1.0f},
                           2);
    Emerald::DrawDebugText(renderer, {x_ + 16.0f, y_ + 46.0f}, view.m_Hint, {0.70f, 0.78f, 0.62f, 1.0f},
                           1);
}

void DrawTutorialPause(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels,
                       const TutorialDirector& director)
{
    const TutorialDef& def_ = director.Def();
    const f32 x_ = static_cast<f32>(pixels.x) * 0.5f - 220.0f;
    f32 y_ = 90.0f;
    Emerald::DrawDebugText(renderer, {x_, y_}, def_.m_PauseTitle, {0.92f, 0.95f, 0.82f, 1.0f}, 2);
    y_ += 28.0f;
    Emerald::DrawDebugText(renderer, {x_, y_},
                           director.Enabled() ? "TUTORIALS ON" : "TUTORIALS OFF",
                           {0.75f, 0.88f, 0.70f, 1.0f}, 2);
    y_ += 24.0f;
    Emerald::DrawDebugText(renderer, {x_, y_}, def_.m_PauseToggleHint, {0.70f, 0.78f, 0.62f, 1.0f}, 1);
    y_ += 22.0f;
    Emerald::DrawDebugText(renderer, {x_, y_}, def_.m_PauseReplayHint, {0.70f, 0.78f, 0.62f, 1.0f}, 1);
    y_ += 26.0f;
    for (usize i_ = 0; i_ < def_.m_Prompts.size(); ++i_) {
        const TutorialPromptDef& prompt_ = def_.m_Prompts[i_];
        const std::string line_ = std::to_string(i_ + 1) + "  " + prompt_.m_Id +
                                  (director.Completed(prompt_.m_Id) ? "  done" : "");
        Emerald::DrawDebugText(renderer, {x_, y_}, line_, {0.86f, 0.90f, 0.78f, 1.0f}, 1);
        y_ += 18.0f;
    }
}

void DrawCapacityIncrease(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels,
                          const std::string& text, i32 ticks, i32 duration)
{
    if (ticks <= 0 || duration <= 0 || text.empty())
        return;
    const f32 fade_ = static_cast<f32>(ticks) / static_cast<f32>(duration);
    Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 160.0f, 118.0f}, text,
                           {0.62f, 0.95f, 0.70f, fade_}, 3);
}

} // namespace Rn
