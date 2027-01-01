// The Reluctant Necromancer — M1 first playable.
// Esc pauses. F4 quits. See README.md for controls.

#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

#include <Emerald/Emerald.h>

namespace {

constexpr u32 kWindowWidth = 1280;
constexpr u32 kWindowHeight = 720;

Emerald::Vec2 ToEmerald(const Rn::Vec2& v)
{
    return {v.x, v.y};
}

Rn::Vec2 FromEmerald(const Emerald::Vec2& v)
{
    return {v.x, v.y};
}

struct Flash {
    u32 m_Id = 0;
    i32 m_Ticks = 0;
};

struct Puff {
    Rn::Vec2 m_Position;
    i32 m_Ticks = 0;
};

class Game final : public Emerald::Application {
public:
    using Application::Application;

protected:
    void OnStart() override
    {
        Emerald::Input& input_ = GetInput();
        input_.BindAxis("MoveX", Emerald::Key::A, Emerald::Key::D);
        input_.BindAxis("MoveY", Emerald::Key::W, Emerald::Key::S);
        input_.BindAction("Fire", {Emerald::MouseButton::Left});
        input_.BindAction("Raise", {Emerald::MouseButton::Right});
        input_.BindAction("Assault", {Emerald::Key::Q});
        input_.BindAction("Recall", {Emerald::Key::E});
        input_.BindAction("Release", {Emerald::Key::F});
        input_.BindAction("Retry", {Emerald::Key::R});
        input_.BindAction("Pause", {Emerald::Key::Escape});
        input_.BindAction("Debug", {Emerald::Key::F2});
        input_.BindAction("Controls", {Emerald::Key::Tab});
        input_.BindAction("Quit", {Emerald::Key::F4});

        std::string error_;
        const auto dataDir_ = Emerald::Paths::GetBasePath() / "data";
        if (!Rn::LoadCatalog(dataDir_, m_Catalog, error_)) {
            EM_ERROR("Failed to load game data: {}", error_);
            Quit();
            return;
        }
        if (!m_Sim.Start(m_Catalog, error_)) {
            EM_ERROR("Failed to start encounter: {}", error_);
            Quit();
            return;
        }

        m_Camera.SetViewSize({m_Catalog.m_Encounter.m_ArenaWidth, m_Catalog.m_Encounter.m_ArenaHeight});
        m_Camera.SetPosition({m_Catalog.m_Encounter.m_ArenaWidth * 0.5f,
                              m_Catalog.m_Encounter.m_ArenaHeight * 0.5f});
        m_Camera.Snap();
        SnapshotUnits();
    }

    void OnFixedUpdate(f32 /*dt*/) override
    {
        Emerald::Input& input_ = GetInput();
        if (input_.WasActionPressed("Quit"))
            Quit();
        if (input_.WasActionPressed("Debug"))
            m_Debug = !m_Debug;
        if (input_.WasActionPressed("Controls"))
            m_ShowControls = !m_ShowControls;
        if (input_.WasActionPressed("Pause") && m_Sim.GetState().m_Phase == Rn::BattlePhase::Playing)
            m_Paused = !m_Paused;

        if (m_Paused)
            return;

        m_Camera.SetTargetSize(Emerald::Vec2(GetWindowSizeInPixels()));
        const Emerald::Vec2 mouse_ = input_.GetMouse().GetPosition();
        const Rn::Vec2 aim_ = FromEmerald(m_Camera.ScreenToWorld(mouse_));

        Rn::InputFrame frame_;
        frame_.m_MoveX = input_.GetAxis("MoveX");
        frame_.m_MoveY = input_.GetAxis("MoveY");
        frame_.m_Aim = aim_;
        frame_.m_Fire = input_.IsActionDown("Fire");
        frame_.m_Raise = input_.WasActionPressed("Raise");
        frame_.m_Assault = input_.WasActionPressed("Assault");
        frame_.m_Recall = input_.WasActionPressed("Recall");
        frame_.m_Release = input_.WasActionPressed("Release");
        frame_.m_Retry = input_.WasActionPressed("Retry");
        m_Sim.Step(frame_);
        NoteCombatFeedback();
        m_Aim = aim_;
        TickEffects();
    }

    void OnRender2D(Emerald::Renderer2D& renderer) override
    {
        const Emerald::Vec2i pixels_ = GetWindowSizeInPixels();
        m_Camera.SetTargetSize(Emerald::Vec2(pixels_));
        renderer.Begin(m_Camera);
        DrawWorld(renderer);
        renderer.End();

        renderer.Begin(Emerald::Mat4::OrthoPixelSpace(static_cast<f32>(pixels_.x),
                                                      static_cast<f32>(pixels_.y)));
        DrawHud(renderer, pixels_);
        renderer.End();
    }

private:
    void SnapshotUnits()
    {
        m_LastHealth.clear();
        m_LastAlive.clear();
        for (const Rn::Unit& unit_ : m_Sim.GetState().m_Units) {
            m_LastHealth[unit_.m_Id] = unit_.m_Health;
            m_LastAlive[unit_.m_Id] = unit_.m_Alive;
        }
    }

    void NoteCombatFeedback()
    {
        for (const Rn::Unit& unit_ : m_Sim.GetState().m_Units) {
            const auto healthIt_ = m_LastHealth.find(unit_.m_Id);
            const auto aliveIt_ = m_LastAlive.find(unit_.m_Id);
            if (healthIt_ != m_LastHealth.end() && unit_.m_Health < healthIt_->second)
                m_Flashes.push_back({unit_.m_Id, 8});
            if (aliveIt_ != m_LastAlive.end() && aliveIt_->second && !unit_.m_Alive)
                m_Puffs.push_back({unit_.m_Position, 14});
        }
        SnapshotUnits();
    }

    void TickEffects()
    {
        for (Flash& flash_ : m_Flashes) {
            if (flash_.m_Ticks > 0)
                --flash_.m_Ticks;
        }
        m_Flashes.erase(std::remove_if(m_Flashes.begin(), m_Flashes.end(),
                                       [](const Flash& flash) { return flash.m_Ticks <= 0; }),
                        m_Flashes.end());
        for (Puff& puff_ : m_Puffs) {
            if (puff_.m_Ticks > 0)
                --puff_.m_Ticks;
        }
        m_Puffs.erase(std::remove_if(m_Puffs.begin(), m_Puffs.end(),
                                     [](const Puff& puff) { return puff.m_Ticks <= 0; }),
                      m_Puffs.end());
    }

    [[nodiscard]] bool IsFlashing(u32 id) const
    {
        for (const Flash& flash_ : m_Flashes) {
            if (flash_.m_Id == id && flash_.m_Ticks > 0)
                return true;
        }
        return false;
    }

    void DrawWorld(Emerald::Renderer2D& renderer)
    {
        const Rn::Catalog& catalog_ = m_Sim.GetCatalog();
        const Rn::SimState& state_ = m_Sim.GetState();
        const f32 w_ = catalog_.m_Encounter.m_ArenaWidth;
        const f32 h_ = catalog_.m_Encounter.m_ArenaHeight;

        renderer.FillRect({0.0f, 0.0f}, {w_, h_}, {0.16f, 0.14f, 0.12f, 1.0f});
        renderer.DrawRect({8.0f, 8.0f}, {w_ - 16.0f, h_ - 16.0f}, {0.32f, 0.28f, 0.22f, 1.0f});

        const Rn::Unit* player_ = m_Sim.Player();
        if (player_ != nullptr) {
            const bool inRange_ =
                Rn::Distance(player_->m_Position, m_Aim) <= catalog_.m_Combat.m_Raise.m_CastRange;
            const Emerald::Vec4 ring_ =
                inRange_ ? Emerald::Vec4{0.45f, 0.85f, 0.55f, 0.85f}
                         : Emerald::Vec4{0.55f, 0.35f, 0.30f, 0.55f};
            renderer.DrawCircle(ToEmerald(m_Aim), catalog_.m_Combat.m_Raise.m_Radius, ring_, 28);
        }

        if (state_.m_HasAssaultPoint) {
            renderer.DrawCircle(ToEmerald(state_.m_AssaultPoint), 18.0f, {0.95f, 0.55f, 0.20f, 1.0f},
                                20);
            renderer.DrawLine(ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{-10.0f, 0.0f},
                              ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{10.0f, 0.0f},
                              {0.95f, 0.55f, 0.20f, 1.0f});
            renderer.DrawLine(ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{0.0f, -10.0f},
                              ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{0.0f, 10.0f},
                              {0.95f, 0.55f, 0.20f, 1.0f});
        }

        for (const Rn::Corpse& corpse_ : state_.m_Corpses) {
            if (corpse_.m_Consumed)
                continue;
            const bool inRaise_ = m_Sim.CountRaiseableNear(m_Aim) > 0 &&
                                  Rn::Distance(corpse_.m_Position, m_Aim) <=
                                      catalog_.m_Combat.m_Raise.m_Radius;
            DrawCorpse(renderer, corpse_, inRaise_);
        }

        for (const Rn::Projectile& bolt_ : state_.m_Projectiles) {
            renderer.FillRect(ToEmerald(bolt_.m_Position) + Emerald::Vec2{-5.0f, -5.0f}, {10.0f, 10.0f},
                              {0.55f, 0.95f, 0.70f, 1.0f});
        }

        for (const Puff& puff_ : m_Puffs) {
            if (puff_.m_Ticks <= 0)
                continue;
            const f32 t_ = static_cast<f32>(puff_.m_Ticks) / 14.0f;
            renderer.DrawCircle(ToEmerald(puff_.m_Position), 10.0f + (1.0f - t_) * 22.0f,
                                {0.75f, 0.75f, 0.70f, t_}, 16);
        }

        for (const Rn::Unit& unit_ : state_.m_Units) {
            if (!unit_.m_Alive)
                continue;
            DrawUnit(renderer, unit_);
        }

        if (m_Debug)
            DrawDebugWorld(renderer);
    }

    void DrawCorpse(Emerald::Renderer2D& renderer, const Rn::Corpse& corpse, bool highlight)
    {
        const Emerald::Vec2 p_ = ToEmerald(corpse.m_Position);
        const Emerald::Vec4 fill_ =
            highlight ? Emerald::Vec4{0.62f, 0.70f, 0.48f, 0.95f}
                      : Emerald::Vec4{0.42f, 0.40f, 0.36f, 0.95f};
        const Emerald::Vec4 edge_ =
            highlight ? Emerald::Vec4{0.85f, 0.95f, 0.55f, 1.0f}
                      : Emerald::Vec4{0.22f, 0.20f, 0.18f, 1.0f};
        renderer.FillRect(p_ + Emerald::Vec2{-18.0f, -8.0f}, {36.0f, 16.0f}, fill_);
        renderer.FillRect(p_ + Emerald::Vec2{-8.0f, -14.0f}, {16.0f, 10.0f}, fill_);
        renderer.DrawRect(p_ + Emerald::Vec2{-18.0f, -8.0f}, {36.0f, 16.0f}, edge_);
        renderer.DrawCircle(p_ + Emerald::Vec2{0.0f, -10.0f}, 7.0f, edge_, 12);
    }

    void DrawUnit(Emerald::Renderer2D& renderer, const Rn::Unit& unit)
    {
        const f32 scale_ = 1.55f;
        const f32 r_ = unit.m_Radius * scale_;
        Emerald::Vec4 fill_{0.8f, 0.8f, 0.8f, 1.0f};
        Emerald::Vec4 edge_{0.1f, 0.1f, 0.1f, 1.0f};
        if (unit.m_Faction == Rn::Faction::Player) {
            fill_ = {0.86f, 0.62f, 0.38f, 1.0f};
            edge_ = {0.35f, 0.20f, 0.10f, 1.0f};
        } else if (unit.m_Faction == Rn::Faction::Enemy) {
            fill_ = {0.78f, 0.28f, 0.22f, 1.0f};
            edge_ = {0.85f, 0.70f, 0.28f, 1.0f};
        } else {
            fill_ = {0.32f, 0.78f, 0.58f, 1.0f};
            edge_ = {0.55f, 0.95f, 0.78f, 1.0f};
        }
        if (unit.m_State == Rn::UnitState::Rising)
            fill_.w = 0.55f;
        if (IsFlashing(unit.m_Id))
            fill_ = {1.0f, 1.0f, 0.92f, 1.0f};

        const Emerald::Vec2 p_ = ToEmerald(unit.m_Position);
        if (unit.m_Faction == Rn::Faction::Player) {
            const Emerald::Vec2 robe_[5] = {
                {p_.x, p_.y - r_ - 6.0f},
                {p_.x + r_ * 0.85f, p_.y + r_},
                {p_.x + r_ * 0.35f, p_.y + r_ * 0.55f},
                {p_.x - r_ * 0.35f, p_.y + r_ * 0.55f},
                {p_.x - r_ * 0.85f, p_.y + r_},
            };
            renderer.FillRect(p_ + Emerald::Vec2{-r_ * 0.55f, -r_ * 0.2f}, {r_ * 1.1f, r_ * 1.2f},
                              fill_);
            renderer.DrawPolygon(robe_, edge_);
            renderer.DrawCircle(p_ + Emerald::Vec2{0.0f, -r_ * 0.55f}, r_ * 0.42f, edge_, 14);
            renderer.FillRect(p_ + Emerald::Vec2{-r_ * 0.28f, -r_ * 0.85f}, {r_ * 0.56f, r_ * 0.5f},
                              fill_);
        } else if (unit.m_Faction == Rn::Faction::Enemy) {
            renderer.FillRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, fill_);
            renderer.DrawRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, edge_);
            renderer.FillRect(p_ + Emerald::Vec2{r_ * 0.55f, -r_ * 0.7f}, {r_ * 0.55f, r_ * 1.4f},
                              edge_);
        } else {
            renderer.DrawCircle(p_, r_ + 6.0f, {0.45f, 0.95f, 0.72f, 0.55f}, 18);
            renderer.FillRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, fill_);
            renderer.DrawRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, edge_);
            renderer.FillRect(p_ + Emerald::Vec2{r_ * 0.55f, -r_ * 0.7f}, {r_ * 0.55f, r_ * 1.4f},
                              edge_);
        }

        const f32 hp_ = unit.m_MaxHealth > 0
                            ? static_cast<f32>(unit.m_Health) / static_cast<f32>(unit.m_MaxHealth)
                            : 0.0f;
        renderer.DrawMeter(p_ + Emerald::Vec2{-16.0f, -r_ - 14.0f}, {32.0f, 5.0f}, hp_, fill_);
    }

    void DrawDebugWorld(Emerald::Renderer2D& renderer)
    {
        const Rn::Catalog& catalog_ = m_Sim.GetCatalog();
        const Rn::SimState& state_ = m_Sim.GetState();
        const Rn::Unit* player_ = m_Sim.Player();
        if (player_ != nullptr) {
            renderer.DrawCircle(ToEmerald(player_->m_Position), catalog_.m_Combat.m_Raise.m_CastRange,
                                {0.45f, 0.75f, 0.95f, 0.7f}, 32);
            if (state_.m_Order == Rn::OrderKind::Recall) {
                renderer.DrawCircle(ToEmerald(player_->m_Position),
                                    catalog_.m_Combat.m_Orders.m_RecallLeash,
                                    {0.95f, 0.85f, 0.35f, 0.7f}, 32);
            }
        }
        if (state_.m_HasAssaultPoint) {
            renderer.DrawCircle(ToEmerald(state_.m_AssaultPoint),
                                catalog_.m_Combat.m_Orders.m_AssaultEngage,
                                {0.95f, 0.55f, 0.20f, 0.55f}, 28);
        }
        for (const Rn::Unit& unit_ : state_.m_Units) {
            if (!unit_.m_Alive)
                continue;
            renderer.DrawCircle(ToEmerald(unit_.m_Position), unit_.m_AggroRange,
                                {0.55f, 0.55f, 0.70f, 0.25f}, 20);
            if (unit_.m_TargetId == 0)
                continue;
            const Rn::Unit* target_ = m_Sim.FindUnit(unit_.m_TargetId);
            if (target_ == nullptr || !target_->m_Alive)
                continue;
            renderer.DrawLine(ToEmerald(unit_.m_Position), ToEmerald(target_->m_Position),
                              {0.95f, 0.95f, 0.55f, 0.85f});
        }
    }

    void DrawHud(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels)
    {
        const Rn::SimState& state_ = m_Sim.GetState();
        const Rn::Unit* player_ = m_Sim.Player();
        const f32 hp_ = (player_ != nullptr && player_->m_MaxHealth > 0)
                            ? static_cast<f32>(player_->m_Health) / static_cast<f32>(player_->m_MaxHealth)
                            : 0.0f;

        renderer.FillPanel({16.0f, 16.0f}, {300.0f, 148.0f}, {0.07f, 0.08f, 0.07f, 0.82f},
                           {0.35f, 0.40f, 0.32f, 1.0f});
        Emerald::DrawDebugText(renderer, {28.0f, 26.0f}, "HEALTH", {0.90f, 0.86f, 0.74f, 1.0f}, 2);
        renderer.DrawMeter({28.0f, 48.0f}, {180.0f, 14.0f}, hp_, {0.82f, 0.32f, 0.28f, 1.0f});

        const std::string slots_ = "SLOTS " + std::to_string(state_.m_BindingUsed) + "/" +
                                   std::to_string(state_.m_BindingMax);
        Emerald::DrawDebugText(renderer, {28.0f, 70.0f}, slots_, {0.70f, 0.90f, 0.74f, 1.0f}, 2);

        const char* order_ = state_.m_Order == Rn::OrderKind::Assault ? "ORDER ASSAULT" : "ORDER RECALL";
        Emerald::DrawDebugText(renderer, {28.0f, 92.0f}, order_, {0.92f, 0.78f, 0.42f, 1.0f}, 2);

        std::string wave_;
        const i32 nextTicks_ = m_Sim.NextWaveTicks();
        if (!m_Sim.CurrentWaveSpawned() && nextTicks_ > 0) {
            const i32 tenths_ = (nextTicks_ * 10) / Rn::kSimHz;
            wave_ = "NEXT WAVE " + std::to_string(m_Sim.UpcomingWaveNumber()) + " IN " +
                    std::to_string(tenths_ / 10) + "." + std::to_string(tenths_ % 10) + "S";
        } else {
            const i32 current_ = m_Sim.CurrentWaveSpawned() ? m_Sim.UpcomingWaveNumber()
                                                            : Rn::MaxI(1, m_Sim.UpcomingWaveNumber() - 1);
            wave_ = "WAVE " + std::to_string(current_) + "/" + std::to_string(m_Sim.WaveCount());
        }
        Emerald::DrawDebugText(renderer, {28.0f, 114.0f}, wave_, {0.82f, 0.84f, 0.78f, 1.0f}, 2);

        const Rn::RaiseBlock block_ = m_Sim.QueryRaise(m_Aim);
        const char* raiseText_ = nullptr;
        Emerald::Vec4 raiseColor_{0.55f, 0.95f, 0.62f, 1.0f};
        if (state_.m_Phase != Rn::BattlePhase::Defeat) {
            if (block_ == Rn::RaiseBlock::None)
                raiseText_ = "RMB RAISE";
            else if (block_ == Rn::RaiseBlock::SlotsFull) {
                raiseText_ = "SLOTS FULL";
                raiseColor_ = {0.95f, 0.55f, 0.40f, 1.0f};
            } else if (block_ == Rn::RaiseBlock::Cooldown) {
                raiseText_ = "RAISE COOLDOWN";
                raiseColor_ = {0.90f, 0.78f, 0.42f, 1.0f};
            } else if (m_Sim.CountEligibleCorpses() > 0 && block_ == Rn::RaiseBlock::OutOfRange) {
                raiseText_ = "MOVE CLOSER TO RAISE";
                raiseColor_ = {0.72f, 0.68f, 0.52f, 1.0f};
            } else if (m_Sim.CountEligibleCorpses() > 0) {
                raiseText_ = "CORPSE ON THE FIELD";
                raiseColor_ = {0.72f, 0.68f, 0.52f, 1.0f};
            }
        }
        if (raiseText_ != nullptr)
            Emerald::DrawDebugText(renderer, {28.0f, 176.0f}, raiseText_, raiseColor_, 2);

        if (state_.m_FeedbackTicks > 0) {
            Emerald::DrawDebugText(renderer, {28.0f, static_cast<f32>(pixels.y) - 52.0f},
                                   state_.m_Feedback, {0.95f, 0.93f, 0.82f, 1.0f}, 2);
        }

        if (m_ShowControls) {
            Emerald::DrawDebugText(
                renderer, {16.0f, static_cast<f32>(pixels.y) - 28.0f},
                "WASD MOVE  LMB BOLT  RMB RAISE  E RECALL  Q ASSAULT  F RELEASE  R RETRY  F2 DEBUG  TAB HUD",
                {0.90f, 0.92f, 0.84f, 1.0f}, 2);
        }

        if (m_Paused) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 40.0f, 40.0f},
                                   "PAUSED", {1.0f, 1.0f, 1.0f, 1.0f}, 3);
        }
        if (state_.m_Phase == Rn::BattlePhase::Victory) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 70.0f, 48.0f},
                                   "VICTORY", {0.55f, 0.95f, 0.62f, 1.0f}, 3);
        }
        if (state_.m_Phase == Rn::BattlePhase::Defeat) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 70.0f, 48.0f},
                                   "DEFEAT", {0.95f, 0.40f, 0.32f, 1.0f}, 3);
        }

        if (m_Debug) {
            const std::string line_ =
                "TICK " + std::to_string(state_.m_Tick) + "  HASH " + std::to_string(m_Sim.Hash()) +
                "  ENEMY " + std::to_string(m_Sim.CountLiving(Rn::Faction::Enemy)) + "  ALLY " +
                std::to_string(m_Sim.CountLiving(Rn::Faction::Ally));
            Emerald::DrawDebugText(renderer, {16.0f, 200.0f}, line_, {0.75f, 0.80f, 0.78f, 1.0f}, 1);
        }
    }

    Rn::Catalog m_Catalog;
    Rn::Sim m_Sim;
    Emerald::Camera2D m_Camera{{1280.0f, 720.0f}};
    Rn::Vec2 m_Aim{640.0f, 360.0f};
    bool m_Paused = false;
    bool m_Debug = false;
    bool m_ShowControls = true;
    std::unordered_map<u32, i32> m_LastHealth;
    std::unordered_map<u32, bool> m_LastAlive;
    std::vector<Flash> m_Flashes;
    std::vector<Puff> m_Puffs;
};

} // namespace

int main(int argc, char** argv)
{
    Emerald::ApplicationSpec spec_;
    spec_.Window.Title = "The Reluctant Necromancer";
    spec_.Window.Width = kWindowWidth;
    spec_.Window.Height = kWindowHeight;
    spec_.ClearColor = {0.07f, 0.08f, 0.07f, 1.0f};
    spec_.FixedUpdateRate = 60.0;
    spec_.ShaderFormats = Emerald::ShaderFormatFromMask(EMERALD_SHADER_FORMATS);
    spec_.Args = {argv, static_cast<usize>(argc)};
    return Game{spec_}.Run();
}
