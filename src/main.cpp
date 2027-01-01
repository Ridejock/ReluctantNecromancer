// The Reluctant Necromancer — M2 core loop.
// Esc pauses. F4 quits. See README.md for controls.

#include "Sim/Campaign.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <algorithm>
#include <cmath>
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
        input_.BindAction("Continue", {Emerald::Key::Enter});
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
        if (!m_Campaign.Start(m_Catalog, error_)) {
            EM_ERROR("Failed to start campaign: {}", error_);
            Quit();
            return;
        }

        const Rn::EncounterDef& encounter_ = m_Campaign.GetSim().GetCatalog().m_Encounter;
        m_Camera.SetViewSize({encounter_.m_ArenaWidth, encounter_.m_ArenaHeight});
        m_Camera.SetPosition({encounter_.m_ArenaWidth * 0.5f, encounter_.m_ArenaHeight * 0.5f});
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
        if (input_.WasActionPressed("Pause") &&
            m_Campaign.GetSim().GetState().m_Phase == Rn::BattlePhase::Playing)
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
        frame_.m_Continue = input_.WasActionPressed("Continue");
        const i32 encounterBefore_ = m_Campaign.EncounterIndex();
        const Rn::BattlePhase phaseBefore_ = m_Campaign.GetSim().GetState().m_Phase;
        m_Campaign.Step(frame_);
        if (m_Campaign.EncounterIndex() != encounterBefore_ ||
            (frame_.m_Retry && phaseBefore_ != Rn::BattlePhase::Playing) || frame_.m_Retry) {
            m_Flashes.clear();
            m_Puffs.clear();
            SnapshotUnits();
        } else {
            NoteCombatFeedback();
        }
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
        for (const Rn::Unit& unit_ : m_Campaign.GetSim().GetState().m_Units) {
            m_LastHealth[unit_.m_Id] = unit_.m_Health;
            m_LastAlive[unit_.m_Id] = unit_.m_Alive;
        }
    }

    void NoteCombatFeedback()
    {
        for (const Rn::Unit& unit_ : m_Campaign.GetSim().GetState().m_Units) {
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
        const Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::Catalog& catalog_ = sim_.GetCatalog();
        const Rn::SimState& state_ = sim_.GetState();
        const f32 w_ = catalog_.m_Encounter.m_ArenaWidth;
        const f32 h_ = catalog_.m_Encounter.m_ArenaHeight;

        renderer.FillRect({0.0f, 0.0f}, {w_, h_}, {0.16f, 0.14f, 0.12f, 1.0f});
        renderer.DrawRect({8.0f, 8.0f}, {w_ - 16.0f, h_ - 16.0f}, {0.32f, 0.28f, 0.22f, 1.0f});

        const Rn::Unit* player_ = sim_.Player();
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
            const bool inRaise_ = sim_.CountRaiseableNear(m_Aim) > 0 &&
                                  Rn::Distance(corpse_.m_Position, m_Aim) <=
                                      catalog_.m_Combat.m_Raise.m_Radius;
            const bool hover_ = Rn::Distance(corpse_.m_Position, m_Aim) <= 28.0f;
            DrawCorpse(renderer, corpse_, inRaise_ || hover_, catalog_);
        }

        for (const Rn::Projectile& bolt_ : state_.m_Projectiles) {
            if (bolt_.m_Kind == Rn::ProjectileKind::Arrow) {
                const Emerald::Vec2 p_ = ToEmerald(bolt_.m_Position);
                const Emerald::Vec2 dir_ = Emerald::Vec2{bolt_.m_Velocity.x, bolt_.m_Velocity.y};
                const f32 len_ = std::sqrt(dir_.x * dir_.x + dir_.y * dir_.y);
                const Emerald::Vec2 n_ = len_ > 0.0f ? dir_ * (1.0f / len_) : Emerald::Vec2{1.0f, 0.0f};
                const Emerald::Vec4 color_ = bolt_.m_Faction == Rn::Faction::Enemy
                                                 ? Emerald::Vec4{0.95f, 0.78f, 0.32f, 1.0f}
                                                 : Emerald::Vec4{0.55f, 0.95f, 0.78f, 1.0f};
                renderer.DrawLine(p_ - n_ * 8.0f, p_ + n_ * 8.0f, color_);
            } else {
                renderer.FillRect(ToEmerald(bolt_.m_Position) + Emerald::Vec2{-5.0f, -5.0f},
                                  {10.0f, 10.0f}, {0.55f, 0.95f, 0.70f, 1.0f});
            }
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

    void DrawRoleMark(Emerald::Renderer2D& renderer, const Emerald::Vec2& p, Rn::UnitRole role,
                      const Emerald::Vec4& color, f32 scale)
    {
        if (role == Rn::UnitRole::Archer) {
            const Emerald::Vec2 tri_[3] = {
                {p.x, p.y - 8.0f * scale},
                {p.x + 7.0f * scale, p.y + 6.0f * scale},
                {p.x - 7.0f * scale, p.y + 6.0f * scale},
            };
            renderer.DrawPolygon(tri_, color);
            renderer.DrawLine(p + Emerald::Vec2{-9.0f * scale, 0.0f},
                              p + Emerald::Vec2{9.0f * scale, 0.0f}, color);
        } else if (role == Rn::UnitRole::Shieldbearer) {
            renderer.DrawRect(p + Emerald::Vec2{-8.0f * scale, -8.0f * scale},
                              {16.0f * scale, 16.0f * scale}, color);
            renderer.FillRect(p + Emerald::Vec2{6.0f * scale, -9.0f * scale},
                              {5.0f * scale, 18.0f * scale}, color);
        } else {
            renderer.DrawRect(p + Emerald::Vec2{-6.0f * scale, -6.0f * scale},
                              {12.0f * scale, 12.0f * scale}, color);
        }
    }

    void DrawCorpse(Emerald::Renderer2D& renderer, const Rn::Corpse& corpse, bool highlight,
                    const Rn::Catalog& catalog)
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
        const Rn::UnitDef* raised_ = catalog.FindUnit(corpse.m_RaisesTo);
        const Rn::UnitRole role_ = raised_ != nullptr ? raised_->m_Role : Rn::UnitRole::Infantry;
        DrawRoleMark(renderer, p_ + Emerald::Vec2{0.0f, 2.0f}, role_, edge_, 1.0f);
        if (highlight) {
            const char* label_ = role_ == Rn::UnitRole::Archer           ? "ARCHER"
                                 : role_ == Rn::UnitRole::Shieldbearer ? "SHIELD"
                                                                      : "INFANTRY";
            Emerald::DrawDebugText(renderer, p_ + Emerald::Vec2{-22.0f, 14.0f}, label_,
                                   {0.90f, 0.95f, 0.62f, 1.0f}, 1);
        }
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
        } else {
            if (unit.m_Faction == Rn::Faction::Ally)
                renderer.DrawCircle(p_, r_ + 6.0f, {0.45f, 0.95f, 0.72f, 0.55f}, 18);
            if (unit.m_Role == Rn::UnitRole::Archer) {
                const Emerald::Vec2 tri_[3] = {
                    {p_.x, p_.y - r_ - 2.0f},
                    {p_.x + r_, p_.y + r_ * 0.85f},
                    {p_.x - r_, p_.y + r_ * 0.85f},
                };
                renderer.FillRect(p_ + Emerald::Vec2{-r_ * 0.35f, -r_ * 0.2f}, {r_ * 0.7f, r_ * 1.1f},
                                  fill_);
                renderer.DrawPolygon(tri_, edge_);
                renderer.DrawLine(p_ + Emerald::Vec2{-r_ * 0.9f, 0.0f},
                                  p_ + Emerald::Vec2{r_ * 1.15f, 0.0f}, edge_);
            } else if (unit.m_Role == Rn::UnitRole::Shieldbearer) {
                renderer.FillRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, fill_);
                renderer.DrawRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, edge_);
                renderer.FillRect(p_ + Emerald::Vec2{r_ * 0.35f, -r_ * 0.95f}, {r_ * 0.7f, r_ * 1.9f},
                                  edge_);
            } else {
                renderer.FillRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, fill_);
                renderer.DrawRect(p_ + Emerald::Vec2{-r_, -r_}, {r_ * 2.0f, r_ * 2.0f}, edge_);
                renderer.FillRect(p_ + Emerald::Vec2{r_ * 0.55f, -r_ * 0.7f}, {r_ * 0.55f, r_ * 1.4f},
                                  edge_);
            }
            if (unit.m_State == Rn::UnitState::Windup) {
                const f32 t_ = unit.m_WindupDuration > 0
                                   ? 1.0f - static_cast<f32>(unit.m_WindupTicks) /
                                                static_cast<f32>(unit.m_WindupDuration)
                                   : 1.0f;
                renderer.DrawCircle(p_, r_ + 4.0f + t_ * 8.0f, {0.95f, 0.90f, 0.40f, 0.9f}, 16);
            }
        }

        const f32 hp_ = unit.m_MaxHealth > 0
                            ? static_cast<f32>(unit.m_Health) / static_cast<f32>(unit.m_MaxHealth)
                            : 0.0f;
        renderer.DrawMeter(p_ + Emerald::Vec2{-16.0f, -r_ - 14.0f}, {32.0f, 5.0f}, hp_, fill_);
    }

    void DrawDebugWorld(Emerald::Renderer2D& renderer)
    {
        const Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::Catalog& catalog_ = sim_.GetCatalog();
        const Rn::SimState& state_ = sim_.GetState();
        const Rn::Unit* player_ = sim_.Player();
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
            const Rn::Unit* target_ = sim_.FindUnit(unit_.m_TargetId);
            if (target_ == nullptr || !target_->m_Alive)
                continue;
            renderer.DrawLine(ToEmerald(unit_.m_Position), ToEmerald(target_->m_Position),
                              {0.95f, 0.95f, 0.55f, 0.85f});
        }
    }

    void DrawHud(Emerald::Renderer2D& renderer, const Emerald::Vec2i& pixels)
    {
        const Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::SimState& state_ = sim_.GetState();
        const Rn::Unit* player_ = sim_.Player();
        const f32 hp_ = (player_ != nullptr && player_->m_MaxHealth > 0)
                            ? static_cast<f32>(player_->m_Health) / static_cast<f32>(player_->m_MaxHealth)
                            : 0.0f;

        renderer.FillPanel({16.0f, 16.0f}, {340.0f, 168.0f}, {0.07f, 0.08f, 0.07f, 0.82f},
                           {0.35f, 0.40f, 0.32f, 1.0f});
        Emerald::DrawDebugText(renderer, {28.0f, 26.0f}, "HEALTH", {0.90f, 0.86f, 0.74f, 1.0f}, 2);
        renderer.DrawMeter({28.0f, 48.0f}, {180.0f, 14.0f}, hp_, {0.82f, 0.32f, 0.28f, 1.0f});

        const std::string slots_ = "SLOTS " + std::to_string(state_.m_BindingUsed) + "/" +
                                   std::to_string(state_.m_BindingMax);
        Emerald::DrawDebugText(renderer, {28.0f, 70.0f}, slots_, {0.70f, 0.90f, 0.74f, 1.0f}, 2);

        i32 infantry_ = 0;
        i32 archers_ = 0;
        i32 shields_ = 0;
        for (const Rn::Unit& unit_ : state_.m_Units) {
            if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Ally)
                continue;
            if (unit_.m_Role == Rn::UnitRole::Archer)
                ++archers_;
            else if (unit_.m_Role == Rn::UnitRole::Shieldbearer)
                ++shields_;
            else
                ++infantry_;
        }
        const std::string roles_ = "INF " + std::to_string(infantry_) + "  ARC " +
                                   std::to_string(archers_) + "  SHD " + std::to_string(shields_);
        Emerald::DrawDebugText(renderer, {28.0f, 90.0f}, roles_, {0.70f, 0.90f, 0.74f, 1.0f}, 2);

        const char* order_ = state_.m_Order == Rn::OrderKind::Assault ? "ORDER ASSAULT" : "ORDER RECALL";
        Emerald::DrawDebugText(renderer, {28.0f, 110.0f}, order_, {0.92f, 0.78f, 0.42f, 1.0f}, 2);

        std::string wave_;
        if (sim_.WavesComplete()) {
            wave_ = "WAVES COMPLETE " + std::to_string(sim_.WaveCount()) + "/" +
                    std::to_string(sim_.WaveCount());
        } else {
            const i32 nextTicks_ = sim_.NextWaveTicks();
            if (!sim_.CurrentWaveSpawned() && nextTicks_ > 0) {
                const i32 tenths_ = (nextTicks_ * 10) / Rn::kSimHz;
                wave_ = "NEXT WAVE " + std::to_string(sim_.UpcomingWaveNumber()) + " IN " +
                        std::to_string(tenths_ / 10) + "." + std::to_string(tenths_ % 10) + "S";
            } else {
                wave_ = "WAVE " + std::to_string(sim_.DisplayedWaveNumber()) + "/" +
                        std::to_string(sim_.WaveCount());
            }
        }
        const std::string encounter_ =
            "ENC " + std::to_string(m_Campaign.EncounterIndex() + 1) + "/" +
            std::to_string(m_Campaign.EncounterCount()) + "  " + wave_;
        Emerald::DrawDebugText(renderer, {28.0f, 130.0f}, encounter_, {0.82f, 0.84f, 0.78f, 1.0f}, 2);

        const Rn::RaiseBlock block_ = sim_.QueryRaise(m_Aim);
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
            } else if (sim_.CountEligibleCorpses() > 0 && block_ == Rn::RaiseBlock::OutOfRange) {
                raiseText_ = "MOVE CLOSER TO RAISE";
                raiseColor_ = {0.72f, 0.68f, 0.52f, 1.0f};
            } else if (sim_.CountEligibleCorpses() > 0) {
                raiseText_ = "CORPSE ON THE FIELD";
                raiseColor_ = {0.72f, 0.68f, 0.52f, 1.0f};
            }
        }
        if (raiseText_ != nullptr)
            Emerald::DrawDebugText(renderer, {28.0f, 196.0f}, raiseText_, raiseColor_, 2);

        const f32 lineH_ = 20.0f;
        const f32 margin_ = 10.0f;
        const i32 stripLines_ = m_ShowControls ? 2 : 0;
        const f32 stripTop_ =
            static_cast<f32>(pixels.y) - margin_ - static_cast<f32>(stripLines_) * lineH_;
        if (state_.m_FeedbackTicks > 0) {
            const f32 feedbackY_ = stripLines_ > 0 ? stripTop_ - lineH_
                                                  : static_cast<f32>(pixels.y) - margin_ - lineH_;
            Emerald::DrawDebugText(renderer, {28.0f, feedbackY_}, state_.m_Feedback,
                                   {0.95f, 0.93f, 0.82f, 1.0f}, 2);
        }

        if (m_ShowControls) {
            Emerald::DrawDebugText(renderer, {16.0f, stripTop_},
                                   "WASD MOVE  LMB BOLT  RMB RAISE  E RECALL  Q ASSAULT  F RELEASE",
                                   {0.90f, 0.92f, 0.84f, 1.0f}, 2);
            Emerald::DrawDebugText(renderer, {16.0f, stripTop_ + lineH_},
                                   "ENTER CONTINUE  R RETRY  F2 DEBUG  TAB HUD",
                                   {0.90f, 0.92f, 0.84f, 1.0f}, 2);
        }

        if (m_Paused) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 40.0f, 40.0f},
                                   "PAUSED", {1.0f, 1.0f, 1.0f, 1.0f}, 3);
        }
        if (state_.m_Phase == Rn::BattlePhase::Victory) {
            const char* title_ = m_Campaign.CampaignComplete() ? "CAMPAIGN COMPLETE" : "VICTORY";
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 90.0f, 48.0f}, title_,
                                   {0.55f, 0.95f, 0.62f, 1.0f}, 3);
            if (!m_Campaign.CampaignComplete()) {
                Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 120.0f, 78.0f},
                                       "ENTER CONTINUE   F RELEASE", {0.85f, 0.92f, 0.70f, 1.0f}, 2);
            }
        }
        if (state_.m_Phase == Rn::BattlePhase::Defeat) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 70.0f, 48.0f},
                                   "DEFEAT", {0.95f, 0.40f, 0.32f, 1.0f}, 3);
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 70.0f, 78.0f},
                                   "R RETRY", {0.95f, 0.70f, 0.55f, 1.0f}, 2);
        }

        if (m_Debug) {
            const std::string line_ =
                "TICK " + std::to_string(state_.m_Tick) + "  HASH " + std::to_string(sim_.Hash()) +
                "  ENEMY " + std::to_string(sim_.CountLiving(Rn::Faction::Enemy)) + "  ALLY " +
                std::to_string(sim_.CountLiving(Rn::Faction::Ally));
            Emerald::DrawDebugText(renderer, {16.0f, 220.0f}, line_, {0.75f, 0.80f, 0.78f, 1.0f}, 1);
        }
    }

    Rn::Catalog m_Catalog;
    Rn::Campaign m_Campaign;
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
