// Generic engine smoke window. Escape or closing the window quits.

#include <string>
#include <string_view>

#include <Emerald/Emerald.h>

namespace {

constexpr std::string_view kHello = "Hello, Emerald!";
constexpr u32 kWindowWidth = 960;
constexpr u32 kWindowHeight = 540;

class Hello final : public Emerald::Application {
public:
    using Application::Application;

protected:
    void OnStart() override { GetInput().BindAction("Quit", {Emerald::Key::Escape}); }

    void OnUpdate(f32 /*deltaSeconds*/) override
    {
        if (GetInput().WasActionPressed("Quit")) {
            Quit();
        }
    }

    void OnRender2D(Emerald::Renderer2D& renderer) override
    {
        const Emerald::Vec2i window_ = GetWindowSize();
        const Emerald::Vec2 view_(window_);
        // About an eighth of the window, in whole pixels of the 5x7 debug font.
        const i32 scale_ = Emerald::Max(1, (window_.y / 8) / Emerald::kDebugTextLineHeight);
        const Emerald::Vec2 text_ = Emerald::MeasureDebugText(kHello, scale_);
        const Emerald::Vec2 topLeft_ = (view_ - text_) * 0.5f;

        renderer.Begin(Emerald::Mat4::OrthoPixelSpace(view_.x, view_.y));
        Emerald::DrawDebugText(renderer, topLeft_, kHello, {1.0f, 1.0f, 1.0f, 1.0f}, scale_);
        renderer.End();
    }
};

} // namespace

int main(int argc, char** argv)
{
    Emerald::ApplicationSpec spec_;
    spec_.Window.Title = std::string(kHello);
    spec_.Window.Width = kWindowWidth;
    spec_.Window.Height = kWindowHeight;
    // The swapchain is cleared to this at the start of every frame.
    spec_.ClearColor = {0.07f, 0.094f, 0.086f, 1.0f};
    spec_.ShaderFormats = Emerald::ShaderFormatFromMask(EMERALD_SHADER_FORMATS);
    spec_.Args = {argv, static_cast<usize>(argc)};
    return Hello{spec_}.Run();
}
