// The Reluctant Necromancer — M2 core loop with a presentation effects pass.
// Esc pauses. F4 quits. See README.md and docs/effects.md for controls.

#include "Fx/Effects.h"
#include "Fx/EffectsData.h"
#include "Fx/PlayerSprite.h"
#include "Fx/PlayerSpriteData.h"
#include "Fx/SpriteAtlas.h"
#include "Fx/UnitSprite.h"
#include "Fx/UnitSpriteData.h"
#include "Fx/Terrain.h"
#include "Fx/TerrainData.h"
#include "Sim/Campaign.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"
#include "Ui/Tutorial.h"
#include "Ui/TutorialData.h"
#include "Ui/TutorialDraw.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <Emerald/Emerald.h>

namespace {

constexpr u32 kWindowWidth = 1280;
constexpr u32 kWindowHeight = 720;

enum class CaptureStage : Rn::u8 {
    None,
    Raise,
    Battle,
    Release,
    Player,
    Infantry,
    InfantryWalk,
    InfantryMelee,
    Archer,
    Lifecycle,
    ArcherWalk,
    RaiseV2,
    Shieldbearer,
    ShieldbearerWalk,
    ShieldbearerMelee,
    ShieldbearerLife,
    ArcherLife,
    Commander,
    Sort,
    Markers,
    Map,
    RaiseNearProp,
    Tutorial,
    Capacity
};
enum class CaptureMelee : Rn::u8 { First, Repeat, Invuln, Interrupt, Crowd, West };
enum class CapturePose : Rn::u8 { Walk, Cast, Hit, Death };
enum class CaptureFacing : Rn::u8 { South, East, North, West };

CaptureStage g_Stage = CaptureStage::None;
CapturePose g_Pose = CapturePose::Walk;
CaptureFacing g_Facing = CaptureFacing::East;
CaptureMelee g_Melee = CaptureMelee::First;
int g_RiseShotTicks = 8;
int g_ShotTick = -1;
std::string g_ShotPath;
std::string g_LifeShot = "fall";
bool g_ReduceFx = false;
bool g_HoldStage = false;
bool g_FacingSpecified = false;
bool g_Grayscale = false;
bool g_HideHud = false;
bool g_TerrainCollision = false;

Rn::Vec2 FacingDelta(CaptureFacing facing)
{
    if (facing == CaptureFacing::East)
        return {1.0f, 0.0f};
    if (facing == CaptureFacing::West)
        return {-1.0f, 0.0f};
    if (facing == CaptureFacing::North)
        return {0.0f, -1.0f};
    return {0.0f, 1.0f};
}

bool IsBossWalkPreview(const std::string& life)
{
    return life == "commander-walk" || life == "priestess-walk" ||
           life == "commander-stop-turn" || life == "priestess-stop-turn";
}

Emerald::Vec2 ToEmerald(const Rn::Vec2& v)
{
    return {v.x, v.y};
}

Rn::Vec2 FromEmerald(const Emerald::Vec2& v)
{
    return {v.x, v.y};
}

bool g_PaintGray = false;

Emerald::Vec4 Paint(Emerald::Vec4 color)
{
    if (!g_PaintGray)
        return color;
    const f32 y_ = 0.2126f * color.x + 0.7152f * color.y + 0.0722f * color.z;
    return {y_, y_, y_, color.w};
}

Emerald::Vec4 ToColor(const Rn::FxColor& color, f32 alphaScale = 1.0f)
{
    return Paint({color.m_R, color.m_G, color.m_B, color.m_A * alphaScale});
}

void GrayImage(Emerald::Image& image)
{
    for (usize i_ = 0; i_ + 3 < image.Pixels.size(); i_ += 4) {
        const f32 y_ = 0.2126f * static_cast<f32>(image.Pixels[i_]) +
                       0.7152f * static_cast<f32>(image.Pixels[i_ + 1]) +
                       0.0722f * static_cast<f32>(image.Pixels[i_ + 2]);
        const u8 g_ = static_cast<u8>(y_ + 0.5f);
        image.Pixels[i_] = g_;
        image.Pixels[i_ + 1] = g_;
        image.Pixels[i_ + 2] = g_;
    }
}

void BlitTile(const Emerald::Image& atlas, Emerald::Image& dest, const Rn::TerrainTile& tile, i32 dstX,
              i32 dstY)
{
    if (tile.m_Gid == 0)
        return;
    for (i32 y_ = 0; y_ < tile.m_Atlas.m_H; ++y_) {
        for (i32 x_ = 0; x_ < tile.m_Atlas.m_W; ++x_) {
            const i32 srcX_ = tile.m_FlipX ? tile.m_Atlas.m_W - 1 - x_ : x_;
            const i32 srcY_ = tile.m_FlipY ? tile.m_Atlas.m_H - 1 - y_ : y_;
            const i32 ax_ = tile.m_Atlas.m_X + srcX_;
            const i32 ay_ = tile.m_Atlas.m_Y + srcY_;
            if (ax_ < 0 || ay_ < 0 || ax_ >= atlas.Width || ay_ >= atlas.Height)
                continue;
            const usize src_ = static_cast<usize>((ay_ * atlas.Width + ax_) * 4);
            if (atlas.Pixels[src_ + 3] == 0)
                continue;
            const i32 dx_ = dstX + x_;
            const i32 dy_ = dstY + y_;
            if (dx_ < 0 || dy_ < 0 || dx_ >= dest.Width || dy_ >= dest.Height)
                continue;
            const usize dst_ = static_cast<usize>((dy_ * dest.Width + dx_) * 4);
            dest.Pixels[dst_] = atlas.Pixels[src_];
            dest.Pixels[dst_ + 1] = atlas.Pixels[src_ + 1];
            dest.Pixels[dst_ + 2] = atlas.Pixels[src_ + 2];
            dest.Pixels[dst_ + 3] = atlas.Pixels[src_ + 3];
        }
    }
}

f32 MarkFade(const Rn::TimedMark& mark)
{
    if (mark.m_MaxLife <= 0.0f)
        return 0.0f;
    return Rn::Clamp(mark.m_Life / mark.m_MaxLife, 0.0f, 1.0f);
}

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
        input_.BindAction("Screenshot", {Emerald::Key::F5});
        input_.BindAction("Shake", {Emerald::Key::F6});
        input_.BindAction("ReduceFx", {Emerald::Key::F7});
        input_.BindAction("Ambient", {Emerald::Key::F8});
        input_.BindAction("DismissPrompt", {Emerald::Key::X});
        input_.BindAction("Tutorials", {Emerald::Key::T});
        input_.BindAction("Replay1", {Emerald::Key::Num1});
        input_.BindAction("Replay2", {Emerald::Key::Num2});
        input_.BindAction("Replay3", {Emerald::Key::Num3});
        input_.BindAction("Replay4", {Emerald::Key::Num4});
        input_.BindAction("Replay5", {Emerald::Key::Num5});
        input_.BindAction("Replay6", {Emerald::Key::Num6});
        input_.BindAction("Replay7", {Emerald::Key::Num7});

        std::string error_;
        const auto dataDir_ = Emerald::Paths::GetBasePath() / "data";
        if (!Rn::LoadCatalog(dataDir_, m_Catalog, error_)) {
            EM_ERROR("Failed to load game data: {}", error_);
            Quit();
            return;
        }
        if (!Rn::LoadTutorial(dataDir_ / "tutorial.json", m_TutorialDef, error_)) {
            EM_ERROR("Failed to load tutorial data: {}", error_);
            Quit();
            return;
        }
        m_Tutorial.Start(m_TutorialDef);
        if (!Rn::LoadEffects(dataDir_ / "effects.json", m_EffectsDef, error_)) {
            EM_ERROR("Failed to load effects data: {}", error_);
            Quit();
            return;
        }
        const auto assetRoot_ = Emerald::Paths::GetBasePath();
        if (!Rn::LoadPlayerSprite(dataDir_ / "player_sprite.json", assetRoot_, m_SpriteDef, error_)) {
            EM_ERROR("Failed to load player sprite data: {}", error_);
            Quit();
            return;
        }
        if (!Rn::LoadUnitSprites(dataDir_ / "unit_sprites.json", assetRoot_, m_Catalog, m_UnitSpriteDef,
                                 error_)) {
            EM_ERROR("Failed to load unit sprite data: {}", error_);
            Quit();
            return;
        }
        Emerald::TextureOptions texOpts_{};
        texOpts_.Filter = Emerald::TextureFilter::Nearest;
        m_IdleTex = GetAssets().Load<Emerald::Texture>(m_SpriteDef.m_Idle, texOpts_);
        m_WalkTex = GetAssets().Load<Emerald::Texture>(m_SpriteDef.m_Walk, texOpts_);
        m_CastTex = GetAssets().Load<Emerald::Texture>(m_SpriteDef.m_Cast, texOpts_);
        m_HitTex = GetAssets().Load<Emerald::Texture>(m_SpriteDef.m_Hit.m_Sprite, texOpts_);
        m_DeathTex = GetAssets().Load<Emerald::Texture>(m_SpriteDef.m_Death.m_Sprite, texOpts_);
        if (!m_IdleTex || !m_WalkTex || !m_CastTex || !m_HitTex || !m_DeathTex) {
            EM_ERROR("Failed to load protagonist textures");
            Quit();
            return;
        }
        for (const Rn::BossDefeatDef& defeat_ : m_UnitSpriteDef.m_BossDefeats.m_Units) {
            Emerald::AssetHandle<Emerald::Texture> tex_ =
                GetAssets().Load<Emerald::Texture>(defeat_.m_Sprite, texOpts_);
            if (!tex_) {
                EM_ERROR("Failed to load unit texture {}", defeat_.m_Sprite);
                Quit();
                return;
            }
            m_BossDefeatTex[defeat_.m_Id] = tex_;
        }
        for (const Rn::UnitSpriteDef& unit_ : m_UnitSpriteDef.m_Units) {
            Emerald::AssetHandle<Emerald::Texture> idle_ =
                GetAssets().Load<Emerald::Texture>(unit_.m_Idle, texOpts_);
            if (!idle_) {
                EM_ERROR("Failed to load unit texture {}", unit_.m_Idle);
                Quit();
                return;
            }
            m_UnitTex[unit_.m_Id] = idle_;
            if (!unit_.m_Walk.empty()) {
                Emerald::AssetHandle<Emerald::Texture> walk_ =
                    GetAssets().Load<Emerald::Texture>(unit_.m_Walk, texOpts_);
                if (!walk_) {
                    EM_ERROR("Failed to load unit texture {}", unit_.m_Walk);
                    Quit();
                    return;
                }
                m_UnitWalkTex[unit_.m_Id] = walk_;
            }
            const std::string& attackSprite_ = unit_.m_RangedAttack.Enabled() ? unit_.m_RangedAttack.m_Sprite
                                                                              : unit_.m_Attack.m_Sprite;
            if (!attackSprite_.empty()) {
                Emerald::AssetHandle<Emerald::Texture> attack_ =
                    GetAssets().Load<Emerald::Texture>(attackSprite_, texOpts_);
                if (!attack_) {
                    EM_ERROR("Failed to load unit texture {}", attackSprite_);
                    Quit();
                    return;
                }
                m_UnitAttackTex[unit_.m_Id] = attack_;
            }
            if (unit_.m_RangedAttack.m_Arrow.Enabled()) {
                const std::string& arrowSprite_ = unit_.m_RangedAttack.m_Arrow.m_Sprite;
                Emerald::AssetHandle<Emerald::Texture> arrow_ = GetAssets().Load<Emerald::Texture>(arrowSprite_, texOpts_);
                if (!arrow_) {
                    EM_ERROR("Failed to load unit texture {}", arrowSprite_);
                    Quit();
                    return;
                }
                m_ArrowTex[unit_.m_Id] = arrow_;
            }
            if (!unit_.m_Sweep.empty()) {
                Emerald::AssetHandle<Emerald::Texture> sweep_ =
                    GetAssets().Load<Emerald::Texture>(unit_.m_Sweep, texOpts_);
                if (!sweep_) {
                    EM_ERROR("Failed to load unit texture {}", unit_.m_Sweep);
                    Quit();
                    return;
                }
                m_UnitSweepTex[unit_.m_Id] = sweep_;
            }
            if (!unit_.m_Severance.empty()) {
                Emerald::AssetHandle<Emerald::Texture> severance_ =
                    GetAssets().Load<Emerald::Texture>(unit_.m_Severance, texOpts_);
                if (!severance_) {
                    EM_ERROR("Failed to load unit texture {}", unit_.m_Severance);
                    Quit();
                    return;
                }
                m_UnitSeveranceTex[unit_.m_Id] = severance_;
            }
            if (!unit_.m_GroundCast.empty()) {
                Emerald::AssetHandle<Emerald::Texture> cast_ =
                    GetAssets().Load<Emerald::Texture>(unit_.m_GroundCast, texOpts_);
                if (!cast_) {
                    EM_ERROR("Failed to load unit texture {}", unit_.m_GroundCast);
                    Quit();
                    return;
                }
                m_UnitGroundCastTex[unit_.m_Id] = cast_;
            }
            if (!unit_.m_Death.empty()) {
                Emerald::AssetHandle<Emerald::Texture> death_ =
                    GetAssets().Load<Emerald::Texture>(unit_.m_Death, texOpts_);
                if (!death_) {
                    EM_ERROR("Failed to load unit texture {}", unit_.m_Death);
                    Quit();
                    return;
                }
                m_UnitDeathTex[unit_.m_Id] = death_;
            }
            if (!unit_.m_Raise.empty()) {
                Emerald::AssetHandle<Emerald::Texture> raise_ =
                    GetAssets().Load<Emerald::Texture>(unit_.m_Raise, texOpts_);
                if (!raise_) {
                    EM_ERROR("Failed to load unit texture {}", unit_.m_Raise);
                    Quit();
                    return;
                }
                m_UnitRaiseTex[unit_.m_Id] = raise_;
            }
        }
        if (g_Stage == CaptureStage::Commander) {
            // Capture-only presentation preview. No Commander gameplay unit is shipped yet.
            const Rn::UnitDef* base_ = m_Catalog.FindUnit("crown_infantry");
            if (m_Catalog.FindUnit("royal_commander") == nullptr && base_ != nullptr) {
                Rn::UnitDef preview_ = *base_;
                preview_.m_Id = "royal_commander";
                preview_.m_RaisesTo.clear();
                m_Catalog.m_Units.push_back(preview_);
            }
            const Rn::UnitDef* priestessBase_ = m_Catalog.FindUnit("crown_infantry");
            if (g_LifeShot.rfind("priestess-", 0) == 0 &&
                m_Catalog.FindUnit("royal_priestess") == nullptr && priestessBase_ != nullptr) {
                Rn::UnitDef preview_ = *priestessBase_;
                preview_.m_Id = "royal_priestess";
                preview_.m_RaisesTo.clear();
                m_Catalog.m_Units.push_back(preview_);
            }
            const bool sweepPreview_ = g_LifeShot.rfind("commander-sweep", 0) == 0;
            if (sweepPreview_) {
                // Capture-only stand-in: Crown infantry stats plus the dormant sweep attack type.
                for (Rn::UnitDef& unit_ : m_Catalog.m_Units) {
                    if (unit_.m_Id != "royal_commander")
                        continue;
                    for (const Rn::AttackTypeDef& type_ : m_Catalog.m_AttackTypes) {
                        if (type_.m_Id == "royal_sweep")
                            unit_.m_Sweep = type_.m_Sweep;
                    }
                }
            }
            const Rn::UnitDef* paladinBase_ = m_Catalog.FindUnit("crown_infantry");
            if (g_LifeShot.rfind("paladin-", 0) == 0 &&
                m_Catalog.FindUnit("first_paladin") == nullptr && paladinBase_ != nullptr) {
                Rn::UnitDef preview_ = *paladinBase_;
                preview_.m_Id = "first_paladin";
                preview_.m_RaisesTo.clear();
                m_Catalog.m_Units.push_back(preview_);
            }
            if (g_LifeShot.rfind("paladin-severance", 0) == 0) {
                // Capture-only stand-in: Crown infantry stats plus the dormant Divine Severance cast.
                for (Rn::UnitDef& unit_ : m_Catalog.m_Units) {
                    if (unit_.m_Id != "first_paladin")
                        continue;
                    for (const Rn::AttackTypeDef& type_ : m_Catalog.m_AttackTypes) {
                        if (type_.m_Id == "divine_severance")
                            unit_.m_Severance = type_.m_Severance;
                    }
                }
            }
            if (g_LifeShot.rfind("priestess-cast", 0) == 0) {
                // Capture-only stand-in: Crown infantry stats plus the dormant Sanctified Ground cast.
                for (Rn::UnitDef& unit_ : m_Catalog.m_Units) {
                    if (unit_.m_Id != "royal_priestess")
                        continue;
                    for (const Rn::AttackTypeDef& type_ : m_Catalog.m_AttackTypes) {
                        if (type_.m_Id == "sanctified_ground")
                            unit_.m_Ground = type_.m_Ground;
                    }
                }
            }
            if (g_LifeShot.rfind("boss-defeat", 0) == 0) {
                // Capture-only stand-ins borrow Crown infantry stats; no boss HP is invented.
                const Rn::UnitDef* standInBase_ = m_Catalog.FindUnit("crown_infantry");
                for (const char* id_ : {"royal_commander", "royal_priestess", "first_paladin"}) {
                    if (m_Catalog.FindUnit(id_) == nullptr && standInBase_ != nullptr) {
                        Rn::UnitDef preview_ = *standInBase_;
                        preview_.m_Id = id_;
                        preview_.m_RaisesTo.clear();
                        m_Catalog.m_Units.push_back(preview_);
                    }
                    for (Rn::UnitDef& unit_ : m_Catalog.m_Units) {
                        if (unit_.m_Id == id_) {
                            unit_.m_BossDefeat = true;
                            unit_.m_RaisesTo.clear();
                        }
                    }
                }
            }
            if (const Rn::UnitDef* standIn_ = m_Catalog.FindUnit("crown_infantry"))
                m_StagePreviewSpeed = standIn_->m_Speed;
            for (Rn::UnitDef& unit_ : m_Catalog.m_Units) {
                if (unit_.m_Role == Rn::UnitRole::Player)
                    continue;
                unit_.m_Speed = 0.0f;
                unit_.m_AttackDamage = 0;
                // The cast preview needs its aggro range so the stand-in can start a cast.
                const bool castStandIn_ =
                    (g_LifeShot.rfind("priestess-cast", 0) == 0 && unit_.m_Id == "royal_priestess") ||
                    (g_LifeShot.rfind("paladin-severance", 0) == 0 && unit_.m_Id == "first_paladin");
                if (!castStandIn_)
                    unit_.m_AggroRange = 0.0f;
            }
        }
        if (!m_Campaign.Start(m_Catalog, error_)) {
            EM_ERROR("Failed to start campaign: {}", error_);
            Quit();
            return;
        }
        if (!LoadEncounterTerrain(error_)) {
            EM_ERROR("Failed to load encounter terrain: {}", error_);
            Quit();
            return;
        }

        const Rn::EncounterDef& encounter_ = m_Campaign.GetSim().GetCatalog().m_Encounter;
        m_Camera.SetPixelSnap(true);
        const f32 extra_ = ApplyTopClearance();
        m_Camera.SetPosition({encounter_.m_ArenaWidth * 0.5f, (encounter_.m_ArenaHeight - extra_) * 0.5f});
        m_Camera.GetShakeParams().MaxOffset = m_EffectsDef.m_Camera.m_ShakeMaxOffset;
        m_Camera.GetShakeParams().MaxAngle = m_EffectsDef.m_Camera.m_ShakeMaxAngle;
        m_Camera.GetShakeParams().Decay = m_EffectsDef.m_Camera.m_ShakeDecay;
        m_Camera.Snap();
        m_Effects.Start(m_EffectsDef, encounter_.m_ArenaWidth, encounter_.m_ArenaHeight);
        {
            std::vector<std::string> bossIds_;
            for (const Rn::BossDefeatDef& defeat_ : m_UnitSpriteDef.m_BossDefeats.m_Units)
                bossIds_.push_back(defeat_.m_Id);
            m_Effects.SetBossDefeatIds(std::move(bossIds_));
        }
        if (g_ReduceFx) {
            m_ReduceFx = true;
            m_Effects.SetReduce(true);
        }
        m_Effects.SetBoltDrawDecay(m_SpriteDef.m_BoltDrawDecay);
        m_Effects.SetMuzzlePresentation(m_SpriteDef.m_MuzzleOffsetPx, m_SpriteDef.m_MuzzleRadius);
        m_Effects.SetMuzzlePresentation(m_SpriteDef.m_MuzzleOffsetPx, m_SpriteDef.m_MuzzleRadius);
        m_Sprite.Start(m_SpriteDef);
        m_Sprite.Observe(m_Campaign.GetSim().GetState(), m_Aim);
        m_UnitSprites.Start(m_UnitSpriteDef);
        m_UnitSprites.Observe(m_Campaign.GetSim().GetState(), &m_Campaign.GetSim().GetCatalog());
        m_Effects.SetArrowDrawOffsets(m_UnitSprites.ArrowDrawOffsets());
        m_Effects.SetCasterPalm(m_Sprite.Palm());
        m_Effects.Observe(m_Campaign.GetSim().GetState());
        m_Stage = g_Stage;
        m_ShotPath = g_ShotPath;
        m_ReduceFx = g_ReduceFx;
        m_Grayscale = g_Grayscale;
        g_PaintGray = m_Grayscale;
        m_Effects.SetReduce(m_ReduceFx);
        if (m_Stage != CaptureStage::None || g_HideHud)
            m_ShowControls = false;
        if (g_HideHud || m_Stage == CaptureStage::Map || m_Stage == CaptureStage::Sort ||
            m_Stage == CaptureStage::Markers || m_Stage == CaptureStage::RaiseNearProp)
            m_HideHud = true;
    }

    void OnFixedUpdate(f32 dt) override
    {
        Emerald::Input& input_ = GetInput();
        if (input_.WasActionPressed("Quit"))
            Quit();
        if (input_.WasActionPressed("Debug"))
            m_Debug = !m_Debug;
        if (input_.WasActionPressed("Controls"))
            m_ShowControls = !m_ShowControls;
        if (input_.WasActionPressed("Shake")) {
            m_ShakeOn = !m_ShakeOn;
            m_Effects.SetShakeEnabled(m_ShakeOn);
            m_Camera.GetShakeParams().Enabled = m_ShakeOn;
            ShowToast(m_ShakeOn ? "Shake on" : "Shake off");
        }
        if (input_.WasActionPressed("ReduceFx")) {
            m_ReduceFx = !m_ReduceFx;
            m_Effects.SetReduce(m_ReduceFx);
            ShowToast(m_ReduceFx ? "Reduce effects on" : "Reduce effects off");
        }
        if (input_.WasActionPressed("Ambient")) {
            m_AmbientOn = !m_AmbientOn;
            m_Effects.SetAmbientEnabled(m_AmbientOn);
            ShowToast(m_AmbientOn ? "Ambient on" : "Ambient off");
        }
        if (m_ToastTicks > 0)
            --m_ToastTicks;
        if (input_.WasActionPressed("Screenshot"))
            RequestShot("effects-shot.png");
        if (input_.WasActionPressed("Pause") &&
            m_Campaign.GetSim().GetState().m_Phase == Rn::BattlePhase::Playing)
            m_Paused = !m_Paused;
        if (m_Paused) {
            if (input_.WasActionPressed("Tutorials"))
                m_Tutorial.ToggleEnabled();
            if (input_.WasActionPressed("Replay1"))
                (void)m_Tutorial.ReplayIndex(0);
            if (input_.WasActionPressed("Replay2"))
                (void)m_Tutorial.ReplayIndex(1);
            if (input_.WasActionPressed("Replay3"))
                (void)m_Tutorial.ReplayIndex(2);
            if (input_.WasActionPressed("Replay4"))
                (void)m_Tutorial.ReplayIndex(3);
            if (input_.WasActionPressed("Replay5"))
                (void)m_Tutorial.ReplayIndex(4);
            if (input_.WasActionPressed("Replay6"))
                (void)m_Tutorial.ReplayIndex(5);
            if (input_.WasActionPressed("Replay7"))
                (void)m_Tutorial.ReplayIndex(6);
            return;
        }
        if (m_CapacityTicks > 0)
            --m_CapacityTicks;

        m_Camera.SetTargetSize(Emerald::Vec2(GetWindowSizeInPixels()));
        const Emerald::Vec2 mouse_ = input_.GetMouse().GetPosition();
        const Rn::Vec2 aim_ = FromEmerald(m_Camera.ScreenToWorld(mouse_));

        Rn::InputFrame frame_;
        if (m_Stage != CaptureStage::None) {
            frame_ = StageInput();
        } else {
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
        }
        const i32 encounterBefore_ = m_Campaign.EncounterIndex();
        const Rn::BattlePhase phaseBefore_ = m_Campaign.GetSim().GetState().m_Phase;
        const bool tutorialPause_ = m_Tutorial.View().m_PauseSim;
        if (!tutorialPause_)
            m_Campaign.Step(frame_);
        if (m_Stage == CaptureStage::Sort) {
            if (m_StageTick - 1 >= 360)
                PlaceShieldbearerBehindHeadstone();
            else
                PlaceSortActors(m_StageTick - 1);
        }
        if (m_Stage == CaptureStage::RaiseNearProp)
            PlaceRaiseNearPropActors();
        const bool dismissed_ = m_Stage == CaptureStage::None && input_.WasActionPressed("DismissPrompt");
        m_Tutorial.Observe(m_Campaign, frame_, dismissed_);
        if (m_Campaign.CapacityIncreased()) {
            m_CapacityText_ = Rn::FormatCapacityIncrease(m_TutorialDef.m_CapacityIncrease,
                                                         m_Campaign.GetSim().GetState().m_BindingMax);
            const f32 duration_ = m_Effects.Def().m_Hud.m_ToastDuration;
            m_CapacityDuration = duration_ > 0.0f ? Rn::SecondsToTicks(duration_) : 1;
            m_CapacityTicks = m_CapacityDuration;
        }
        if (m_Campaign.EncounterIndex() != encounterBefore_ ||
            (frame_.m_Retry && phaseBefore_ != Rn::BattlePhase::Playing) || frame_.m_Retry) {
            const Rn::EncounterDef& encounter_ = m_Campaign.GetSim().GetCatalog().m_Encounter;
            m_Effects.Start(m_EffectsDef, encounter_.m_ArenaWidth, encounter_.m_ArenaHeight);
        {
            std::vector<std::string> bossIds_;
            for (const Rn::BossDefeatDef& defeat_ : m_UnitSpriteDef.m_BossDefeats.m_Units)
                bossIds_.push_back(defeat_.m_Id);
            m_Effects.SetBossDefeatIds(std::move(bossIds_));
        }
            m_Effects.SetBoltDrawDecay(m_SpriteDef.m_BoltDrawDecay);
            m_Effects.SetMuzzlePresentation(m_SpriteDef.m_MuzzleOffsetPx, m_SpriteDef.m_MuzzleRadius);
            m_Sprite.Start(m_SpriteDef);
            m_UnitSprites.Start(m_UnitSpriteDef);
            if (encounter_.m_Terrain != m_LoadedTerrain) {
                std::string terrainError_;
                if (!LoadEncounterTerrain(terrainError_)) {
                    EM_ERROR("Failed to load encounter terrain: {}", terrainError_);
                    Quit();
                    return;
                }
            }
        }
        m_Sprite.Observe(m_Campaign.GetSim().GetState(),
                         m_Stage != CaptureStage::None ? frame_.m_Aim : aim_);
        m_Sprite.Tick();
        if (m_Stage == CaptureStage::Commander && g_LifeShot.rfind("commander-sweep", 0) != 0 &&
            g_LifeShot.rfind("priestess-cast", 0) != 0 &&
            g_LifeShot.rfind("paladin-severance", 0) != 0) {
            // Keep the capture preview at its authored positions despite crowd separation.
            for (const auto& [id_, position_] : m_StagePositions) {
                m_Campaign.GetSim().DebugSetUnitPosition(id_, position_);
                if (IsBossWalkPreview(g_LifeShot))
                    m_Campaign.GetSim().DebugForceTarget(id_, 0);
            }
        }
        m_UnitSprites.Observe(m_Campaign.GetSim().GetState(), &m_Campaign.GetSim().GetCatalog());
        m_Effects.SetArrowDrawOffsets(m_UnitSprites.ArrowDrawOffsets());
        m_Effects.SetCasterPalm(m_Sprite.Palm());
        m_Effects.Observe(m_Campaign.GetSim().GetState());
        m_Effects.Tick();
        ApplyCameraFeel(dt);
        m_Aim = m_Stage != CaptureStage::None ? frame_.m_Aim : aim_;
        MaybeStageShot();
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
        if (!m_HideHud)
            DrawHud(renderer, pixels_);
        renderer.End();
    }

private:
    bool MakeGrayTexture(const std::filesystem::path& path, std::optional<Emerald::Texture>& out)
    {
        auto image_ = Emerald::Image::LoadFromFile(path);
        if (!image_)
            return false;
        GrayImage(*image_);
        Emerald::TextureOptions options_{};
        options_.Filter = Emerald::TextureFilter::Nearest;
        out = Emerald::Texture::Create(GetRenderer().GetDevice(), *image_, options_);
        return out.has_value();
    }

    bool LoadEncounterTerrain(std::string& error)
    {
        const Rn::EncounterDef& encounter_ = m_Campaign.GetSim().GetCatalog().m_Encounter;
        const auto assetRoot_ = Emerald::Paths::GetBasePath();
        const auto mapPath_ = assetRoot_ / encounter_.m_Terrain;
        const auto atlasPath_ = mapPath_.parent_path() / "burial_grounds_prop_regions.json";
        if (!Rn::LoadTerrainAtlas(atlasPath_, m_TerrainAtlas, error))
            return false;
        if (!Rn::LoadTerrainMap(mapPath_, m_TerrainAtlas, m_TerrainMap, error))
            return false;
        if (m_TerrainMap.PixelWidth() != encounter_.m_ArenaWidth ||
            m_TerrainMap.PixelHeight() != encounter_.m_ArenaHeight) {
            error = "terrain pixel size must match the arena";
            return false;
        }
        Emerald::TextureOptions texOpts_{};
        texOpts_.Filter = Emerald::TextureFilter::Nearest;
        const std::filesystem::path atlasRel_ =
            std::filesystem::path(encounter_.m_Terrain).parent_path() / m_TerrainAtlas.m_Image;
        m_TerrainTex = GetAssets().Load<Emerald::Texture>(atlasRel_.generic_string(), texOpts_);
        if (!m_TerrainTex) {
            error = "failed to load terrain atlas texture";
            return false;
        }
        auto atlasImage_ = Emerald::Image::LoadFromFile(mapPath_.parent_path() / m_TerrainAtlas.m_Image);
        if (!atlasImage_) {
            error = "failed to read terrain atlas image";
            return false;
        }
        Emerald::Image baked_{};
        baked_.Width = static_cast<i32>(m_TerrainMap.PixelWidth());
        baked_.Height = static_cast<i32>(m_TerrainMap.PixelHeight());
        baked_.Pixels.assign(static_cast<usize>(baked_.Width * baked_.Height * 4), 0);
        for (i32 row_ = 0; row_ < m_TerrainMap.m_Height; ++row_) {
            for (i32 col_ = 0; col_ < m_TerrainMap.m_Width; ++col_) {
                const usize index_ = static_cast<usize>(row_ * m_TerrainMap.m_Width + col_);
                BlitTile(*atlasImage_, baked_, m_TerrainMap.m_Floor[index_],
                         col_ * m_TerrainMap.m_TileWidth, row_ * m_TerrainMap.m_TileHeight);
            }
        }
        for (i32 row_ = 0; row_ < m_TerrainMap.m_Height; ++row_) {
            for (i32 col_ = 0; col_ < m_TerrainMap.m_Width; ++col_) {
                const usize index_ = static_cast<usize>(row_ * m_TerrainMap.m_Width + col_);
                BlitTile(*atlasImage_, baked_, m_TerrainMap.m_Overlays[index_],
                         col_ * m_TerrainMap.m_TileWidth, row_ * m_TerrainMap.m_TileHeight);
            }
        }
        m_FloorTex = Emerald::Texture::Create(GetRenderer().GetDevice(), baked_, texOpts_);
        if (!m_FloorTex) {
            error = "failed to bake terrain floor";
            return false;
        }
        Emerald::Image grayFloor_ = baked_;
        GrayImage(grayFloor_);
        m_FloorGrayTex = Emerald::Texture::Create(GetRenderer().GetDevice(), grayFloor_, texOpts_);
        if (!m_FloorGrayTex) {
            error = "failed to bake grayscale terrain floor";
            return false;
        }
        m_LoadedTerrain = encounter_.m_Terrain;
        if (!MakeGrayTexture(assetRoot_ / m_SpriteDef.m_Idle, m_IdleGrayTex) ||
            !MakeGrayTexture(assetRoot_ / m_SpriteDef.m_Walk, m_WalkGrayTex) ||
            !MakeGrayTexture(assetRoot_ / m_SpriteDef.m_Cast, m_CastGrayTex) ||
            !MakeGrayTexture(assetRoot_ / m_SpriteDef.m_Hit.m_Sprite, m_HitGrayTex) ||
            !MakeGrayTexture(assetRoot_ / m_SpriteDef.m_Death.m_Sprite, m_DeathGrayTex) ||
            !MakeGrayTexture(mapPath_.parent_path() / m_TerrainAtlas.m_Image, m_TerrainGrayTex) ||
            !MakeGrayUnitTextures(assetRoot_)) {
            error = "failed to build grayscale textures";
            return false;
        }
        ApplyTerrainCollision();
        return true;
    }

    void ApplyTerrainCollision()
    {
        std::vector<Rn::SolidFootprint> solids_;
        if (g_TerrainCollision) {
            for (const Rn::TerrainProp& prop_ : m_TerrainMap.m_Props) {
                if (!prop_.m_Solid)
                    continue;
                const Rn::TerrainCollision footprint_ = Rn::PropWorldFootprint(prop_);
                solids_.push_back({footprint_.m_X, footprint_.m_Y, footprint_.m_W, footprint_.m_H});
            }
        }
        m_Campaign.GetSim().SetSolidFootprints(std::move(solids_));
    }

    bool MakeGrayUnitTextures(const std::filesystem::path& assetRoot)
    {
        m_UnitGrayTex.clear();
        m_UnitWalkGrayTex.clear();
        m_UnitAttackGrayTex.clear();
        m_UnitDeathGrayTex.clear();
        m_UnitRaiseGrayTex.clear();
        for (const Rn::UnitSpriteDef& unit_ : m_UnitSpriteDef.m_Units) {
            if (!StoreGrayTexture(assetRoot / unit_.m_Idle, unit_.m_Id, m_UnitGrayTex))
                return false;
            if (!unit_.m_Walk.empty() &&
                !StoreGrayTexture(assetRoot / unit_.m_Walk, unit_.m_Id, m_UnitWalkGrayTex))
                return false;
            if (unit_.m_Attack.Enabled() &&
                !StoreGrayTexture(assetRoot / unit_.m_Attack.m_Sprite, unit_.m_Id, m_UnitAttackGrayTex))
                return false;
            if (!unit_.m_Death.empty() &&
                !StoreGrayTexture(assetRoot / unit_.m_Death, unit_.m_Id, m_UnitDeathGrayTex))
                return false;
            if (!unit_.m_Raise.empty() &&
                !StoreGrayTexture(assetRoot / unit_.m_Raise, unit_.m_Id, m_UnitRaiseGrayTex))
                return false;
        }
        return true;
    }

    bool StoreGrayTexture(const std::filesystem::path& path, const std::string& id,
                          std::unordered_map<std::string, std::optional<Emerald::Texture>>& out)
    {
        std::optional<Emerald::Texture> texture_;
        if (!MakeGrayTexture(path, texture_))
            return false;
        out[id] = std::move(texture_);
        return true;
    }

    const Emerald::Texture* UnitSheetTexture(
        const std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>>& color,
        const std::unordered_map<std::string, std::optional<Emerald::Texture>>& gray,
        const std::string& id) const
    {
        if (m_Grayscale) {
            const auto grayIt_ = gray.find(id);
            if (grayIt_ != gray.end() && grayIt_->second)
                return &*grayIt_->second;
        }
        const auto colorIt_ = color.find(id);
        if (colorIt_ != color.end() && colorIt_->second)
            return &*colorIt_->second;
        return nullptr;
    }

    void RequestShot(const std::string& path)
    {
        GetRenderer().RequestScreenshot(path);
    }

    void ShowToast(const char* text)
    {
        m_Toast = text;
        const f32 duration_ = m_Effects.Def().m_Hud.m_ToastDuration;
        m_ToastTicks = duration_ > 0.0f ? Rn::SecondsToTicks(duration_) : 1;
    }

    Rn::InputFrame StageInput()
    {
        Rn::Sim& sim_ = m_Campaign.GetSim();
        Rn::InputFrame frame_;
        const Rn::Unit* player_ = sim_.Player();
        if (player_ != nullptr)
            frame_.m_Aim = player_->m_Position + Rn::Vec2{80.0f, 0.0f};

        if (m_Stage == CaptureStage::Raise) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({400.0f, 360.0f});
                const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {448.0f, 360.0f});
                sim_.DebugDamage(enemy_, 100);
            }
            if (!sim_.GetState().m_Corpses.empty() && !m_StageRaised) {
                const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
                sim_.DebugSetPlayerPosition({corpse_.x - 28.0f, corpse_.y});
                frame_.m_Raise = true;
                frame_.m_Aim = corpse_;
                m_StageRaised = true;
                m_StageRiseAt = m_StageTick;
                m_StageShotAt = m_StageTick + g_RiseShotTicks;
            }
        } else if (m_Stage == CaptureStage::RaiseV2) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({400.0f, 360.0f});
                const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {448.0f, 360.0f});
                sim_.DebugDamage(enemy_, 100);
                m_StageShotAt = g_RiseShotTicks;
            }
            if (m_StageTick >= 17 && !sim_.GetState().m_Corpses.empty() && !m_StageRaised) {
                const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
                sim_.DebugSetPlayerPosition({corpse_.x - 28.0f, corpse_.y});
                frame_.m_Raise = true;
                frame_.m_Aim = corpse_;
                m_StageRaised = true;
                m_StageRiseAt = m_StageTick;
            }
        } else if (m_Stage == CaptureStage::Battle) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({360.0f, 360.0f});
                for (int i_ = 0; i_ < 18; ++i_) {
                    sim_.DebugSpawn("undead_infantry",
                                    {400.0f + static_cast<f32>(i_ % 6) * 22.0f,
                                     300.0f + static_cast<f32>(i_ / 6) * 22.0f});
                }
                for (int i_ = 0; i_ < 12; ++i_) {
                    sim_.DebugSpawn(i_ % 3 == 0 ? "crown_archer" : "crown_infantry",
                                    {820.0f + static_cast<f32>(i_ % 4) * 26.0f,
                                     220.0f + static_cast<f32>(i_ / 4) * 30.0f});
                }
                frame_.m_Assault = true;
                frame_.m_Aim = {860.0f, 340.0f};
                m_StageShotAt = 90;
            }
            frame_.m_Fire = (m_StageTick % 10) == 0;
            frame_.m_Aim = {860.0f, 340.0f};
        } else if (m_Stage == CaptureStage::Release) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({400.0f, 360.0f});
                const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {450.0f, 360.0f});
                sim_.DebugDamage(enemy_, 100);
            }
            for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                    sim_.DebugDamage(unit_.m_Id, 100);
            }
            if (!sim_.GetState().m_Corpses.empty() && sim_.CountLiving(Rn::Faction::Ally) == 0 &&
                !m_StageRaised) {
                const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
                sim_.DebugSetPlayerPosition({corpse_.x - 28.0f, corpse_.y});
                frame_.m_Raise = true;
                frame_.m_Aim = corpse_;
                m_StageRaised = true;
            }
            if (m_StageRaised && sim_.GetState().m_Phase == Rn::BattlePhase::Victory &&
                sim_.CountLiving(Rn::Faction::Ally) > 0 && !m_StageReleased) {
                bool rising_ = false;
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_Alive && unit_.m_State == Rn::UnitState::Rising)
                        rising_ = true;
                }
                if (!rising_) {
                    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally) {
                            frame_.m_Release = true;
                            frame_.m_Aim = unit_.m_Position;
                            m_StageReleased = true;
                            m_StageShotAt = m_StageTick + 6;
                            m_StageWaitBanner = true;
                            break;
                        }
                    }
                }
            }
        } else if (m_Stage == CaptureStage::Player &&
                   (g_Pose == CapturePose::Hit || g_Pose == CapturePose::Death)) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({640.0f, 360.0f});
                m_Sprite.Reset();
                m_Sprite.Start(m_SpriteDef);
            }
            if (player_ != nullptr) {
                frame_.m_Aim = {player_->m_Position.x + 260.0f, player_->m_Position.y + 180.0f};
                if (m_StageTick < 6) {
                    frame_.m_MoveX = dir_.x;
                    frame_.m_MoveY = dir_.y;
                }
                if (m_StageTick == 10 && player_->m_Alive) {
                    sim_.DebugSetArrow(player_->m_Position, {}, 1.0f, Rn::Faction::Enemy, 10);
                    m_StageShotAt = m_StageTick;
                }
                if (g_Pose == CapturePose::Death && m_StageTick == 12 && player_->m_Alive)
                    sim_.DebugDamage(player_->m_Id, player_->m_Health);
            }
        } else if (m_Stage == CaptureStage::Player) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({640.0f, 360.0f});
                m_Sprite.Reset();
                m_Sprite.Start(m_SpriteDef);
            }
            for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                    sim_.DebugDamage(unit_.m_Id, 100);
            }
            if (player_ != nullptr)
                frame_.m_Aim = player_->m_Position + dir_ * 80.0f;
            if (g_Pose == CapturePose::Walk) {
                frame_.m_MoveX = dir_.x;
                frame_.m_MoveY = dir_.y;
                if (m_StageTick == 18)
                    m_StageShotAt = m_StageTick;
            } else {
                if (m_StageTick == 2) {
                    frame_.m_Fire = true;
                    m_StageShotAt = m_StageTick + 1;
                }
            }
        } else if (m_Stage == CaptureStage::Infantry) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({640.0f, 400.0f});
                sim_.DebugSpawn("undead_infantry", {600.0f, 430.0f});
                sim_.DebugSpawn("undead_infantry", {640.0f, 448.0f});
                sim_.DebugSpawn("undead_infantry", {680.0f, 430.0f});
                sim_.DebugSpawn("undead_infantry", {612.0f, 392.0f});
                sim_.DebugSpawn("undead_infantry", {668.0f, 392.0f});
                sim_.DebugSpawn("undead_infantry", {640.0f, 368.0f});
                sim_.DebugSpawn("crown_infantry", {640.0f, 250.0f});
                sim_.DebugSpawn("crown_infantry", {500.0f, 400.0f});
                sim_.DebugSpawn("crown_infantry", {780.0f, 400.0f});
                sim_.DebugSpawn("crown_infantry", {640.0f, 540.0f});
                sim_.DebugSpawn("crown_infantry", {520.0f, 280.0f});
                sim_.DebugSpawn("crown_infantry", {760.0f, 280.0f});
                sim_.DebugSpawn("crown_archer", {900.0f, 220.0f});
                sim_.DebugSpawn("crown_shieldbearer", {900.0f, 500.0f});
                sim_.DebugSpawn("undead_archer", {380.0f, 500.0f});
                sim_.DebugSpawn("undead_shieldbearer", {380.0f, 260.0f});
                frame_.m_Assault = true;
                frame_.m_Aim = {640.0f, 360.0f};
                m_StageShotAt = 72;
            }
            frame_.m_Aim = {700.0f, 300.0f};
            if ((m_StageTick % 12) == 0)
                frame_.m_Fire = true;
        } else if (m_Stage == CaptureStage::ArcherWalk) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                const Rn::Vec2 start_{640.0f - dir_.x * 40.0f, 380.0f - dir_.y * 40.0f};
                sim_.DebugSetPlayerPosition({640.0f + dir_.x * 320.0f, 380.0f + dir_.y * 320.0f});
                const u32 crown_ = sim_.DebugSpawn("crown_archer", {start_.x, start_.y - 28.0f});
                const u32 undead_ = sim_.DebugSpawn("undead_archer", {start_.x, start_.y + 28.0f});
                sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
                sim_.DebugForceTarget(undead_, sim_.GetState().m_PlayerId);
                m_StageShotAt = g_RiseShotTicks > 0 ? g_RiseShotTicks : 24;
            }
        } else if (m_Stage == CaptureStage::InfantryWalk) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                const Rn::Vec2 start_{640.0f - dir_.x * 80.0f, 380.0f - dir_.y * 80.0f};
                sim_.DebugSetPlayerPosition({640.0f + dir_.x * 220.0f, 380.0f + dir_.y * 220.0f});
                const u32 crown_ = sim_.DebugSpawn("crown_infantry", {start_.x, start_.y - 28.0f});
                const u32 undead_ = sim_.DebugSpawn("undead_infantry", {start_.x, start_.y + 28.0f});
                sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
                sim_.DebugForceTarget(undead_, sim_.GetState().m_PlayerId);
                m_StageShotAt = 90;
            }
        } else if (m_Stage == CaptureStage::Lifecycle) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({400.0f, 360.0f});
                if (g_LifeShot == "death" || g_LifeShot == "deathgone") {
                    sim_.DebugSpawn("undead_infantry", {448.0f, 360.0f});
                    m_StageShotAt = g_LifeShot == "death" ? 6 : 52;
                } else {
                    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {448.0f, 360.0f});
                    sim_.DebugDamage(enemy_, 100);
                    if (g_LifeShot == "corpse")
                        m_StageShotAt = 16;
                    else if (g_LifeShot == "raisefall")
                        m_StageShotAt = 3;
                    else
                        m_StageShotAt = 2;
                }
            }
            if ((g_LifeShot == "death" || g_LifeShot == "deathgone") && m_StageTick == 2) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_Alive && unit_.m_DefId == "undead_infantry")
                        sim_.DebugDamage(unit_.m_Id, 100);
                }
            }
            if (g_LifeShot == "raisefall" && !sim_.GetState().m_Corpses.empty() && !m_StageRaised) {
                const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
                sim_.DebugSetPlayerPosition({corpse_.x - 28.0f, corpse_.y});
                frame_.m_Raise = true;
                frame_.m_Aim = corpse_;
                m_StageRaised = true;
            }
        } else if (m_Stage == CaptureStage::Archer &&
                   (g_LifeShot == "arrow-flight-crown" || g_LifeShot == "arrow-flight-undead")) {
            if (m_StageTick == 0) {
                constexpr std::array<Rn::Vec2, 8> directions_{{Rn::Vec2{1.0f, 0.0f}, Rn::Vec2{1.0f, -1.0f},
                    Rn::Vec2{0.0f, -1.0f}, Rn::Vec2{-1.0f, -1.0f}, Rn::Vec2{-1.0f, 0.0f},
                    Rn::Vec2{-1.0f, 1.0f}, Rn::Vec2{0.0f, 1.0f}, Rn::Vec2{1.0f, 1.0f}}};
                const bool undead_ = g_LifeShot == "arrow-flight-undead";
                sim_.DebugSetPlayerPosition({640.0f, 445.0f});
                frame_.m_Assault = true;
                frame_.m_Aim = {640.0f, 445.0f};
                for (i32 i_ = 0; i_ < 8; ++i_) {
                    const Rn::Vec2 center_{160.0f + static_cast<f32>(i_ % 4) * 320.0f,
                                           280.0f + static_cast<f32>(i_ / 4) * 290.0f};
                    const Rn::Vec2 dir_ = Rn::Normalize(directions_[static_cast<Rn::usize>(i_)]);
                    const u32 archer_ = sim_.DebugSpawn(undead_ ? "undead_archer" : "crown_archer",
                                                        center_ - dir_ * 65.0f);
                    const u32 target_ = sim_.DebugSpawn(undead_ ? "crown_shieldbearer" : "undead_shieldbearer",
                                                        center_ + dir_ * 85.0f);
                    sim_.DebugForceTarget(archer_, target_);
                    sim_.DebugForceTarget(target_, 0);
                }
                m_StageShotAt = 25;
            }
        } else if (m_Stage == CaptureStage::Archer && g_LifeShot == "archer-attack") {
            // Each faction gets its own straight firing lane.
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            const Rn::Vec2 side_{-dir_.y, dir_.x};
            const Rn::Vec2 crown_{Rn::Vec2{640.0f, 380.0f} - dir_ * 75.0f - side_ * 110.0f};
            const Rn::Vec2 undead_{Rn::Vec2{640.0f, 380.0f} - dir_ * 75.0f + side_ * 110.0f};
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition(undead_ - dir_ * 125.0f);
                frame_.m_Assault = true;
                frame_.m_Aim = undead_ - dir_ * 170.0f + side_ * 170.0f;
                const u32 a_ = sim_.DebugSpawn("crown_archer", crown_);
                const u32 b_ = sim_.DebugSpawn("undead_archer", undead_);
                const u32 at_ = sim_.DebugSpawn("undead_shieldbearer", crown_ + dir_ * 150.0f);
                const u32 bt_ = sim_.DebugSpawn("crown_shieldbearer", undead_ + dir_ * 150.0f);
                sim_.DebugForceTarget(a_, at_);
                sim_.DebugForceTarget(b_, bt_);
                sim_.DebugForceTarget(at_, 0);
                sim_.DebugForceTarget(bt_, 0);
                m_StageShotAt = 17;
            }
        } else if (m_Stage == CaptureStage::Archer) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({520.0f, 460.0f});
                frame_.m_Assault = true;
                frame_.m_Aim = {600.0f + dir_.x * 110.0f, 375.0f + dir_.y * 110.0f};
                if (g_Melee == CaptureMelee::Crowd) {
                    sim_.DebugSpawn("crown_archer", {700.0f, 300.0f});
                    sim_.DebugSpawn("crown_infantry", {680.0f, 340.0f});
                    sim_.DebugSpawn("undead_archer", {560.0f, 400.0f});
                    sim_.DebugSpawn("undead_infantry", {580.0f, 430.0f});
                    sim_.DebugSpawn("crown_shieldbearer", {740.0f, 380.0f});
                    frame_.m_Assault = true;
                    frame_.m_Aim = {700.0f, 340.0f};
                    m_StageShotAt = 50;
                } else if (g_Melee == CaptureMelee::Repeat) {
                    const u32 archer_ = sim_.DebugSpawn("crown_archer", {560.0f, 360.0f});
                    const u32 undead_ = sim_.DebugSpawn("undead_archer", {560.0f, 410.0f});
                    const u32 foe_ = sim_.DebugSpawn("crown_shieldbearer", {700.0f, 385.0f});
                    sim_.DebugForceTarget(archer_, foe_);
                    sim_.DebugForceTarget(undead_, foe_);
                    m_StageShotAt = 20;
                } else {
                    const u32 crown_ = sim_.DebugSpawn("crown_archer", {600.0f, 340.0f});
                    const u32 undead_ = sim_.DebugSpawn("undead_archer", {600.0f, 410.0f});
                    const u32 foe_ = sim_.DebugSpawn(
                        "crown_shieldbearer", {600.0f + dir_.x * 110.0f, 375.0f + dir_.y * 110.0f});
                    sim_.DebugForceTarget(crown_, foe_);
                    sim_.DebugForceTarget(undead_, foe_);
                    m_StageShotAt = 36;
                }
            }
            if (g_Melee != CaptureMelee::Crowd && g_Melee != CaptureMelee::Repeat) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_DefId == "crown_archer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {600.0f, 340.0f});
                    else if (unit_.m_DefId == "undead_archer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {600.0f, 410.0f});
                    else if (unit_.m_DefId == "crown_shieldbearer")
                        sim_.DebugSetUnitPosition(
                            unit_.m_Id, {600.0f + dir_.x * 110.0f, 375.0f + dir_.y * 110.0f});
                }
            }
        } else if (m_Stage == CaptureStage::ShieldbearerLife || m_Stage == CaptureStage::ArcherLife) {
            const bool archerLife_ = m_Stage == CaptureStage::ArcherLife;
            const std::string crownLife_ = archerLife_ ? "crown_archer" : "crown_shieldbearer";
            const std::string undeadLife_ = archerLife_ ? "undead_archer" : "undead_shieldbearer";
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({400.0f, 360.0f});
                if (g_LifeShot == "crowd") {
                    sim_.DebugSetPlayerPosition({220.0f, 560.0f});
                    sim_.DebugSpawn(crownLife_, {500.0f, 300.0f});
                    sim_.DebugSpawn("crown_infantry", {580.0f, 340.0f});
                    if (archerLife_) {
                        sim_.DebugSpawn("crown_archer", {440.0f, 350.0f});
                        sim_.DebugSpawn("crown_shieldbearer", {580.0f, 290.0f});
                    }
                    sim_.DebugSpawn(undeadLife_, {500.0f, 400.0f});
                    sim_.DebugSpawn("undead_infantry", {580.0f, 440.0f});
                    m_StageShotAt = 18;
                } else if (g_LifeShot == "death" || g_LifeShot == "deathgone") {
                    sim_.DebugSpawn(undeadLife_, {520.0f, 360.0f});
                    m_StageShotAt = g_LifeShot == "death" ? 8 : 54;
                } else {
                    const u32 enemy_ = sim_.DebugSpawn(crownLife_, {520.0f, 360.0f});
                    sim_.DebugDamage(enemy_, 100);
                    m_StageShotAt = g_LifeShot == "corpse" ? 16 : 36;
                }
            }
            if (g_LifeShot == "crowd" && m_StageTick == 2) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_Alive && unit_.m_Faction != Rn::Faction::Player)
                        sim_.DebugDamage(unit_.m_Id, 100);
                }
            }
            if ((g_LifeShot == "death" || g_LifeShot == "deathgone") && m_StageTick == 2) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_Alive && unit_.m_DefId == undeadLife_)
                        sim_.DebugDamage(unit_.m_Id, 100);
                }
            }
            if (g_LifeShot == "raise" && m_StageTick >= 12 && !sim_.GetState().m_Corpses.empty() &&
                !m_StageRaised) {
                const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
                sim_.DebugSetPlayerPosition({corpse_.x - 56.0f, corpse_.y});
                frame_.m_Raise = true;
                frame_.m_Aim = corpse_;
                m_StageRaised = true;
            }
        } else if (m_Stage == CaptureStage::ShieldbearerMelee) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({640.0f, 540.0f});
                if (g_Melee == CaptureMelee::Crowd) {
                    sim_.DebugSpawn("crown_shieldbearer", {620.0f, 330.0f});
                    sim_.DebugSpawn("crown_infantry", {660.0f, 318.0f});
                    sim_.DebugSpawn("crown_archer", {700.0f, 290.0f});
                    sim_.DebugSpawn("undead_shieldbearer", {620.0f, 390.0f});
                    sim_.DebugSpawn("undead_infantry", {660.0f, 406.0f});
                    sim_.DebugSpawn("undead_archer", {580.0f, 430.0f});
                    frame_.m_Assault = true;
                    frame_.m_Aim = {640.0f, 360.0f};
                    m_StageShotAt = 56;
                } else {
                    const Rn::Vec2 crownPos_ = g_Facing == CaptureFacing::East    ? Rn::Vec2{600.0f, 330.0f}
                                               : g_Facing == CaptureFacing::West  ? Rn::Vec2{700.0f, 330.0f}
                                               : g_Facing == CaptureFacing::North ? Rn::Vec2{600.0f, 420.0f}
                                                                                 : Rn::Vec2{600.0f, 310.0f};
                    const Rn::Vec2 undeadPos_ = g_Facing == CaptureFacing::East    ? Rn::Vec2{600.0f, 410.0f}
                                                : g_Facing == CaptureFacing::West  ? Rn::Vec2{700.0f, 410.0f}
                                                : g_Facing == CaptureFacing::North ? Rn::Vec2{700.0f, 420.0f}
                                                                                  : Rn::Vec2{700.0f, 310.0f};
                    const Rn::Vec2 crownFoe_{crownPos_.x + dir_.x * 28.0f, crownPos_.y + dir_.y * 28.0f};
                    const Rn::Vec2 undeadFoe_{undeadPos_.x + dir_.x * 28.0f, undeadPos_.y + dir_.y * 28.0f};
                    const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", crownPos_);
                    const u32 undead_ = sim_.DebugSpawn("undead_shieldbearer", undeadPos_);
                    const u32 crownFoeId_ = sim_.DebugSpawn("undead_infantry", crownFoe_);
                    const u32 undeadFoeId_ = sim_.DebugSpawn("crown_infantry", undeadFoe_);
                    sim_.DebugForceTarget(crown_, crownFoeId_);
                    sim_.DebugForceTarget(undead_, undeadFoeId_);
                    m_StageShotAt = 24;
                }
            }
            if (g_Melee != CaptureMelee::Crowd) {
                const Rn::Vec2 crownPos_ = g_Facing == CaptureFacing::East    ? Rn::Vec2{600.0f, 330.0f}
                                           : g_Facing == CaptureFacing::West  ? Rn::Vec2{700.0f, 330.0f}
                                           : g_Facing == CaptureFacing::North ? Rn::Vec2{600.0f, 420.0f}
                                                                             : Rn::Vec2{600.0f, 310.0f};
                const Rn::Vec2 undeadPos_ = g_Facing == CaptureFacing::East    ? Rn::Vec2{600.0f, 410.0f}
                                            : g_Facing == CaptureFacing::West  ? Rn::Vec2{700.0f, 410.0f}
                                            : g_Facing == CaptureFacing::North ? Rn::Vec2{700.0f, 420.0f}
                                                                              : Rn::Vec2{700.0f, 310.0f};
                const Rn::Vec2 crownFoe_{crownPos_.x + dir_.x * 28.0f, crownPos_.y + dir_.y * 28.0f};
                const Rn::Vec2 undeadFoe_{undeadPos_.x + dir_.x * 28.0f, undeadPos_.y + dir_.y * 28.0f};
                bool crownStrike_ = false;
                bool undeadStrike_ = false;
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_DefId == "crown_shieldbearer") {
                        sim_.DebugSetUnitPosition(unit_.m_Id, crownPos_);
                        crownStrike_ = m_UnitSprites.AttackColumn(unit_.m_Id) == 1;
                    } else if (unit_.m_DefId == "undead_shieldbearer") {
                        sim_.DebugSetUnitPosition(unit_.m_Id, undeadPos_);
                        undeadStrike_ = m_UnitSprites.AttackColumn(unit_.m_Id) == 1;
                    } else if (unit_.m_DefId == "undead_infantry") {
                        sim_.DebugSetUnitPosition(unit_.m_Id, crownFoe_);
                    } else if (unit_.m_DefId == "crown_infantry") {
                        sim_.DebugSetUnitPosition(unit_.m_Id, undeadFoe_);
                    }
                }
                if (crownStrike_ && undeadStrike_)
                    m_StageShotAt = m_StageTick;
            }
        } else if (m_Stage == CaptureStage::ShieldbearerWalk) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                const Rn::Vec2 start_{640.0f - dir_.x * 40.0f, 380.0f - dir_.y * 40.0f};
                sim_.DebugSetPlayerPosition({640.0f + dir_.x * 320.0f, 380.0f + dir_.y * 320.0f});
                const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", {start_.x, start_.y - 28.0f});
                const u32 undead_ = sim_.DebugSpawn("undead_shieldbearer", {start_.x, start_.y + 28.0f});
                sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
                sim_.DebugForceTarget(undead_, sim_.GetState().m_PlayerId);
                m_StageShotAt = 36;
            }
        } else if (m_Stage == CaptureStage::Shieldbearer) {
            const Rn::Vec2 dir_ = FacingDelta(g_Facing);
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({520.0f, 500.0f});
                if (g_Melee == CaptureMelee::Crowd) {
                    sim_.DebugSpawn("crown_shieldbearer", {668.0f, 328.0f});
                    sim_.DebugSpawn("crown_infantry", {636.0f, 318.0f});
                    sim_.DebugSpawn("crown_archer", {700.0f, 292.0f});
                    sim_.DebugSpawn("crown_shieldbearer", {700.0f, 348.0f});
                    sim_.DebugSpawn("undead_shieldbearer", {612.0f, 392.0f});
                    sim_.DebugSpawn("undead_infantry", {644.0f, 408.0f});
                    sim_.DebugSpawn("undead_archer", {580.0f, 430.0f});
                    sim_.DebugSpawn("undead_shieldbearer", {668.0f, 388.0f});
                    frame_.m_Assault = true;
                    frame_.m_Aim = {656.0f, 356.0f};
                    m_StageShotAt = 72;
                } else if (g_Melee == CaptureMelee::West) {
                    const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", {720.0f, 340.0f});
                    const u32 undead_ = sim_.DebugSpawn("undead_shieldbearer", {720.0f, 400.0f});
                    const u32 foe_ = sim_.DebugSpawn("crown_infantry", {560.0f, 370.0f});
                    sim_.DebugForceTarget(crown_, foe_);
                    sim_.DebugForceTarget(undead_, foe_);
                    m_StageShotAt = 40;
                } else if (g_Melee == CaptureMelee::Interrupt) {
                    const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", {560.0f, 340.0f});
                    const u32 undead_ = sim_.DebugSpawn("undead_shieldbearer", {560.0f, 400.0f});
                    sim_.DebugSetPlayerPosition({900.0f, 370.0f});
                    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
                    sim_.DebugForceTarget(undead_, sim_.GetState().m_PlayerId);
                    m_StageShotAt = 96;
                } else {
                    const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", {640.0f, 420.0f});
                    const u32 undead_ = sim_.DebugSpawn("undead_shieldbearer", {700.0f, 420.0f});
                    sim_.DebugSpawn("crown_infantry", {600.0f, 450.0f});
                    sim_.DebugSpawn("undead_infantry", {740.0f, 450.0f});
                    sim_.DebugSpawn("crown_archer", {580.0f, 470.0f});
                    sim_.DebugSpawn("undead_archer", {760.0f, 470.0f});
                    m_StageNorthFoe = sim_.DebugSpawn(
                        "crown_infantry", {670.0f + dir_.x * 20.0f, 420.0f + dir_.y * 140.0f});
                    sim_.DebugForceTarget(crown_, m_StageNorthFoe);
                    sim_.DebugForceTarget(undead_, m_StageNorthFoe);
                    m_StageShotAt = 48;
                }
            }
            if (g_Melee == CaptureMelee::West) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_DefId == "crown_shieldbearer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {720.0f, 340.0f});
                    else if (unit_.m_DefId == "undead_shieldbearer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {720.0f, 400.0f});
                    else if (unit_.m_DefId == "crown_infantry")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {560.0f, 370.0f});
                }
            } else if (g_Melee == CaptureMelee::Interrupt) {
                if (m_StageTick == 40) {
                    sim_.DebugSetPlayerPosition({220.0f, 370.0f});
                    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                        if (unit_.m_DefId == "crown_shieldbearer" ||
                            unit_.m_DefId == "undead_shieldbearer")
                            sim_.DebugForceTarget(unit_.m_Id, sim_.GetState().m_PlayerId);
                    }
                }
                if (m_StageTick == 72) {
                    m_StageHeld = true;
                    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                        if (unit_.m_DefId == "crown_shieldbearer")
                            m_StageHoldCrown = unit_.m_Position;
                        else if (unit_.m_DefId == "undead_shieldbearer")
                            m_StageHoldUndead = unit_.m_Position;
                    }
                }
                if (m_StageHeld) {
                    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                        if (unit_.m_DefId == "crown_shieldbearer")
                            sim_.DebugSetUnitPosition(unit_.m_Id, m_StageHoldCrown);
                        else if (unit_.m_DefId == "undead_shieldbearer")
                            sim_.DebugSetUnitPosition(unit_.m_Id, m_StageHoldUndead);
                    }
                }
            } else if (g_Melee != CaptureMelee::Crowd) {
                const Rn::Vec2 foePos_{670.0f + dir_.x * 20.0f, 420.0f + dir_.y * 140.0f};
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_Id == m_StageNorthFoe) {
                        sim_.DebugSetUnitPosition(unit_.m_Id, foePos_);
                        continue;
                    }
                    if (unit_.m_DefId == "crown_shieldbearer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {640.0f, 420.0f});
                    else if (unit_.m_DefId == "undead_shieldbearer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {700.0f, 420.0f});
                    else if (unit_.m_DefId == "crown_infantry")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {600.0f, 450.0f});
                    else if (unit_.m_DefId == "undead_infantry")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {740.0f, 450.0f});
                    else if (unit_.m_DefId == "crown_archer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {580.0f, 470.0f});
                    else if (unit_.m_DefId == "undead_archer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {760.0f, 470.0f});
                    if (m_StageNorthFoe != 0 && unit_.m_Faction != Rn::Faction::Player)
                        sim_.DebugForceTarget(unit_.m_Id, m_StageNorthFoe);
                }
            }
        } else if (m_Stage == CaptureStage::Commander) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({150.0f, 680.0f});
                struct Placement {
                    const char* m_Unit;
                    f32 m_X;
                    f32 m_Y;
                };
                std::vector<Placement> placements_;
                if (g_LifeShot.rfind("boss-defeat", 0) == 0) {
                    if (g_LifeShot == "boss-defeat-crowd") {
                        placements_ = {
                            {"royal_commander", 560.0f, 372.0f},
                            {"royal_priestess", 640.0f, 366.0f},
                            {"first_paladin", 720.0f, 374.0f},
                            {"crown_infantry", 530.0f, 350.0f},
                            {"undead_infantry", 590.0f, 344.0f},
                            {"crown_shieldbearer", 676.0f, 346.0f},
                            {"undead_shieldbearer", 748.0f, 352.0f},
                            {"crown_archer", 546.0f, 404.0f},
                            {"undead_infantry", 606.0f, 410.0f},
                            {"undead_archer", 664.0f, 402.0f},
                            {"crown_infantry", 724.0f, 412.0f},
                            {"undead_shieldbearer", 770.0f, 396.0f},
                        };
                    } else {
                        const char* boss_ = g_LifeShot.rfind("boss-defeat-priestess", 0) == 0
                                                ? "royal_priestess"
                                                : (g_LifeShot.rfind("boss-defeat-paladin", 0) == 0
                                                       ? "first_paladin"
                                                       : "royal_commander");
                        placements_ = {{boss_, 620.0f, 380.0f}};
                    }
                } else if (g_LifeShot == "lineup") {
                    placements_ = {
                        {"crown_infantry", 484.0f, 400.0f},
                        {"crown_archer", 528.0f, 400.0f},
                        {"crown_shieldbearer", 572.0f, 400.0f},
                        {"royal_commander", 624.0f, 400.0f},
                        {"undead_infantry", 676.0f, 400.0f},
                        {"undead_archer", 720.0f, 400.0f},
                        {"undead_shieldbearer", 764.0f, 400.0f},
                    };
                } else if (g_LifeShot == "behind" || g_LifeShot == "front") {
                    const f32 offset_ = g_LifeShot == "behind" ? -12.0f : 12.0f;
                    // Spawn the Commander first in one case and last in the other;
                    // foot position, not spawn order, must determine draw order.
                    if (g_LifeShot == "behind")
                        placements_.push_back({"royal_commander", 620.0f, 380.0f});
                    placements_.push_back({"crown_infantry", 606.0f, 380.0f + offset_});
                    placements_.push_back({"undead_shieldbearer", 636.0f, 380.0f + offset_});
                    if (g_LifeShot == "front")
                        placements_.push_back({"royal_commander", 620.0f, 380.0f});
                } else {
                    // 620,380 center. "dense" packs the same army closer together.
                    const f32 spacing_ = g_LifeShot == "dense" ? 0.52f : 0.70f;
                    const std::vector<Placement> crowd_ = {
                        {"crown_archer", -56.0f, -58.0f},
                        {"undead_shieldbearer", 0.0f, -66.0f},
                        {"crown_infantry", 56.0f, -58.0f},
                        {"crown_shieldbearer", -88.0f, -22.0f},
                        {"crown_infantry", -32.0f, -30.0f},
                        {"undead_archer", 34.0f, -30.0f},
                        {"undead_infantry", 88.0f, -22.0f},
                        {"undead_archer", -104.0f, 12.0f},
                        {"crown_archer", -48.0f, 2.0f},
                        {"royal_commander", 0.0f, 0.0f},
                        {"crown_infantry", 48.0f, 2.0f},
                        {"undead_shieldbearer", 104.0f, 12.0f},
                        {"undead_infantry", -76.0f, 36.0f},
                        {"crown_shieldbearer", -26.0f, 40.0f},
                        {"undead_shieldbearer", 28.0f, 38.0f},
                        {"crown_archer", 78.0f, 36.0f},
                    };
                    for (const Placement& placement_ : crowd_)
                        placements_.push_back({placement_.m_Unit, 620.0f + spacing_ * placement_.m_X,
                                               380.0f + spacing_ * placement_.m_Y});
                }
                if (g_LifeShot == "priestess-crowd") {
                    placements_ = {
                        {"crown_archer", 570.0f, 334.0f},
                        {"undead_shieldbearer", 606.0f, 328.0f},
                        {"crown_infantry", 644.0f, 326.0f},
                        {"crown_shieldbearer", 534.0f, 366.0f},
                        {"crown_infantry", 573.0f, 364.0f},
                        {"undead_archer", 620.0f, 352.0f},
                        {"undead_infantry", 680.0f, 350.0f},
                        {"undead_archer", 532.0f, 400.0f},
                        {"royal_priestess", 600.0f, 380.0f},
                        {"royal_commander", 646.0f, 376.0f},
                        {"crown_infantry", 688.0f, 388.0f},
                        {"undead_infantry", 558.0f, 414.0f},
                        {"crown_shieldbearer", 604.0f, 420.0f},
                        {"undead_shieldbearer", 648.0f, 416.0f},
                        {"crown_archer", 690.0f, 424.0f},
                    };
                } else if (g_LifeShot == "priestess-dense") {
                    placements_ = {
                        {"crown_archer", 566.0f, 344.0f},
                        {"undead_shieldbearer", 598.0f, 340.0f},
                        {"crown_infantry", 632.0f, 338.0f},
                        {"crown_shieldbearer", 546.0f, 370.0f},
                        {"crown_infantry", 578.0f, 366.0f},
                        {"undead_archer", 622.0f, 356.0f},
                        {"undead_infantry", 668.0f, 360.0f},
                        {"royal_priestess", 600.0f, 380.0f},
                        {"royal_commander", 642.0f, 378.0f},
                        {"undead_archer", 552.0f, 394.0f},
                        {"crown_infantry", 594.0f, 394.0f},
                        {"undead_shieldbearer", 616.0f, 392.0f},
                        {"undead_infantry", 570.0f, 416.0f},
                        {"crown_shieldbearer", 606.0f, 422.0f},
                        {"crown_archer", 650.0f, 408.0f},
                    };
                } else if (g_LifeShot == "priestess-lineup") {
                    placements_ = {
                        {"crown_infantry", 470.0f, 400.0f},
                        {"crown_archer", 514.0f, 400.0f},
                        {"crown_shieldbearer", 558.0f, 400.0f},
                        {"royal_priestess", 604.0f, 400.0f},
                        {"royal_commander", 656.0f, 400.0f},
                        {"undead_infantry", 706.0f, 400.0f},
                        {"undead_archer", 750.0f, 400.0f},
                        {"undead_shieldbearer", 794.0f, 400.0f},
                    };
                } else if (g_LifeShot == "priestess-behind") {
                    placements_ = {
                        {"royal_priestess", 600.0f, 380.0f},
                        {"crown_infantry", 588.0f, 368.0f},
                        {"undead_shieldbearer", 612.0f, 368.0f},
                        {"royal_commander", 656.0f, 380.0f},
                    };
                } else if (g_LifeShot == "priestess-front") {
                    placements_ = {
                        {"crown_infantry", 588.0f, 392.0f},
                        {"undead_shieldbearer", 612.0f, 392.0f},
                        {"royal_priestess", 600.0f, 380.0f},
                        {"royal_commander", 656.0f, 380.0f},
                    };
                }
                const bool sweepScene_ = g_LifeShot.rfind("commander-sweep", 0) == 0;
                if (sweepScene_) {
                    const Rn::Vec2 dir_ =
                        FacingDelta(g_FacingSpecified ? g_Facing : CaptureFacing::South);
                    const Rn::Vec2 center_{620.0f, 380.0f};
                    placements_ = {{"royal_commander", center_.x, center_.y}};
                    const bool crowd_ = g_LifeShot == "commander-sweep-crowd";
                    const f32 angles_[] = {-80.0f, -50.0f, -20.0f, 15.0f, 45.0f, 75.0f,
                                           105.0f, 140.0f, 180.0f, -120.0f};
                    const f32 dists_[] = {40.0f, 58.0f, 36.0f, 62.0f, 44.0f, 60.0f,
                                          40.0f, 50.0f, 36.0f, 70.0f};
                    const char* kinds_[] = {"undead_infantry", "undead_infantry", "undead_shieldbearer",
                                            "undead_infantry", "undead_archer", "undead_infantry",
                                            "undead_infantry", "undead_infantry", "undead_shieldbearer",
                                            "undead_infantry"};
                    if (crowd_) {
                        const f32 base_ = std::atan2(dir_.y, dir_.x);
                        for (usize i_ = 0; i_ < std::size(angles_); ++i_) {
                            const f32 a_ = base_ + angles_[i_] * 3.14159265f / 180.0f;
                            placements_.push_back({kinds_[i_], center_.x + std::cos(a_) * dists_[i_],
                                                   center_.y + std::sin(a_) * dists_[i_]});
                        }
                        placements_.push_back({"crown_infantry", center_.x + dir_.x * 30.0f - dir_.y * 18.0f,
                                               center_.y + dir_.y * 30.0f + dir_.x * 18.0f});
                        placements_.push_back({"crown_shieldbearer", center_.x + dir_.x * 34.0f + dir_.y * 20.0f,
                                               center_.y + dir_.y * 34.0f - dir_.x * 20.0f});
                    } else {
                        placements_.push_back({"undead_infantry", center_.x + dir_.x * 40.0f,
                                               center_.y + dir_.y * 40.0f});
                    }
                } else if (g_LifeShot.rfind("paladin-severance", 0) == 0) {
                    const Rn::Vec2 dir_ =
                        FacingDelta(g_FacingSpecified ? g_Facing : CaptureFacing::South);
                    const Rn::Vec2 center_{620.0f, 400.0f};
                    placements_ = {{"first_paladin", center_.x, center_.y}};
                    if (g_LifeShot == "paladin-severance-crowd") {
                        const f32 angles_[] = {0.0f, 50.0f, 110.0f, 170.0f, 230.0f, 290.0f, 20.0f, 200.0f};
                        const f32 dists_[] = {40.0f, 62.0f, 55.0f, 70.0f, 48.0f, 66.0f, 104.0f, 112.0f};
                        const char* kinds_[] = {"undead_infantry", "undead_shieldbearer", "undead_infantry",
                                                "undead_archer", "undead_infantry", "undead_shieldbearer",
                                                "undead_infantry", "undead_infantry"};
                        for (usize i_ = 0; i_ < std::size(angles_); ++i_) {
                            const f32 a_ = angles_[i_] * 3.14159265f / 180.0f;
                            placements_.push_back({kinds_[i_], center_.x + std::cos(a_) * dists_[i_],
                                                   center_.y + std::sin(a_) * dists_[i_]});
                        }
                        placements_.push_back({"crown_infantry", center_.x - 24.0f, center_.y - 40.0f});
                        placements_.push_back({"crown_shieldbearer", center_.x + 30.0f, center_.y + 36.0f});
                    } else {
                        placements_.push_back({"undead_infantry", center_.x + dir_.x * 50.0f,
                                               center_.y + dir_.y * 50.0f});
                    }
                } else if (g_LifeShot.rfind("priestess-cast", 0) == 0) {
                    const Rn::Vec2 dir_ =
                        FacingDelta(g_FacingSpecified ? g_Facing : CaptureFacing::South);
                    const Rn::Vec2 center_{620.0f, 380.0f};
                    placements_ = {{"royal_priestess", center_.x, center_.y}};
                    // The locked point is the target's position, placed ahead in the facing.
                    const Rn::Vec2 point_ = center_ + dir_ * 70.0f;
                    if (g_LifeShot == "priestess-cast-crowd") {
                        const f32 angles_[] = {0.0f, 50.0f, 110.0f, 170.0f, 230.0f, 290.0f, 25.0f, 200.0f};
                        const f32 dists_[] = {6.0f, 30.0f, 36.0f, 28.0f, 40.0f, 34.0f, 62.0f, 70.0f};
                        const char* kinds_[] = {"undead_infantry", "undead_shieldbearer", "undead_infantry",
                                                "undead_archer", "undead_infantry", "undead_shieldbearer",
                                                "undead_infantry", "undead_infantry"};
                        for (usize i_ = 0; i_ < std::size(angles_); ++i_) {
                            const f32 a_ = angles_[i_] * 3.14159265f / 180.0f;
                            placements_.push_back({kinds_[i_], point_.x + std::cos(a_) * dists_[i_],
                                                   point_.y + std::sin(a_) * dists_[i_]});
                        }
                        placements_.push_back({"crown_infantry", point_.x - dir_.y * 22.0f,
                                               point_.y + dir_.x * 22.0f});
                        placements_.push_back({"crown_shieldbearer", point_.x + dir_.x * 20.0f + dir_.y * 26.0f,
                                               point_.y + dir_.y * 20.0f - dir_.x * 26.0f});
                    } else {
                        placements_.push_back({"undead_infantry", point_.x, point_.y});
                    }
                } else if (IsBossWalkPreview(g_LifeShot)) {
                    const Rn::Vec2 initial_ =
                        FacingDelta(g_FacingSpecified ? g_Facing : CaptureFacing::South);
                    const bool stopTurn_ = g_LifeShot.find("-stop-turn") != std::string::npos;
                    const Rn::Vec2 start_ = Rn::Vec2{620.0f, 380.0f} -
                                            (stopTurn_ ? Rn::Vec2{} : initial_ * 56.0f);
                    placements_ = {{g_LifeShot.rfind("priestess-", 0) == 0
                                        ? "royal_priestess" : "royal_commander",
                                    start_.x, start_.y}};
                }
                for (const Placement& placement_ : placements_) {
                    const Rn::Vec2 position_{std::round(placement_.m_X), std::round(placement_.m_Y)};
                    const u32 id_ = sim_.DebugSpawn(placement_.m_Unit, position_);
                    m_StagePositions[id_] = position_;
                    if (g_LifeShot.rfind("paladin-severance", 0) == 0) {
                        if (std::string(placement_.m_Unit) == "first_paladin")
                            m_StageSeveranceCaster = id_;
                        else if (m_StageSeveranceTarget == 0 &&
                                 std::string(placement_.m_Unit).rfind("undead_", 0) == 0)
                            m_StageSeveranceTarget = id_;
                        sim_.DebugForceTarget(id_, 0);
                    }
                    if (g_LifeShot.rfind("priestess-cast", 0) == 0) {
                        if (std::string(placement_.m_Unit) == "royal_priestess")
                            m_StageGroundCaster = id_;
                        else if (m_StageGroundTarget == 0 &&
                                 std::string(placement_.m_Unit).rfind("undead_", 0) == 0)
                            m_StageGroundTarget = id_;
                        sim_.DebugForceTarget(id_, 0);
                    }
                    if (sweepScene_) {
                        if (std::string(placement_.m_Unit) == "royal_commander")
                            m_StageSweepCommander = id_;
                        else if (std::string(placement_.m_Unit).rfind("undead_", 0) == 0) {
                            const Rn::Vec2 want_ =
                                FacingDelta(g_FacingSpecified ? g_Facing : CaptureFacing::South);
                            const Rn::Vec2 to_ = position_ - Rn::Vec2{620.0f, 380.0f};
                            const f32 score_ = Rn::Dot(Rn::Normalize(to_), want_);
                            if (score_ > m_StageSweepScore) {
                                m_StageSweepScore = score_;
                                m_StageSweepTarget = id_;
                            }
                        }
                        sim_.DebugForceTarget(id_, 0);
                    }
                }
                m_StageShotAt = 40;
            }
            const Rn::Vec2 dir_ =
                FacingDelta(g_FacingSpecified ? g_Facing : CaptureFacing::South);
            if (g_LifeShot.rfind("paladin-severance", 0) == 0) {
                for (const auto& [id_, position_] : m_StagePositions) {
                    const Rn::Unit* unit_ = sim_.FindUnit(id_);
                    sim_.DebugForceTarget(id_, id_ == m_StageSeveranceCaster ? m_StageSeveranceTarget : 0);
                    if (unit_ != nullptr)
                        std::fprintf(stderr, "SEVER %d %u %s %.3f %.3f %d %d %d %d %.3f %.3f %d %d\n",
                                     m_StageTick, id_, unit_->m_DefId.c_str(), unit_->m_Position.x,
                                     unit_->m_Position.y, unit_->m_Health,
                                     static_cast<int>(unit_->m_SeverancePhase), unit_->m_SeveranceTicks,
                                     unit_->m_DormantTicks, unit_->m_SeveranceCenter.x,
                                     unit_->m_SeveranceCenter.y, unit_->m_SeveranceCooldown,
                                     sim_.GetState().m_SpecialLockTicks);
                }
            } else if (g_LifeShot.rfind("priestess-cast", 0) == 0) {
                for (const auto& [id_, position_] : m_StagePositions) {
                    const Rn::Unit* unit_ = sim_.FindUnit(id_);
                    sim_.DebugForceTarget(id_, id_ == m_StageGroundCaster ? m_StageGroundTarget : 0);
                    if (unit_ != nullptr)
                        std::fprintf(stderr, "GROUND %d %u %s %.3f %.3f %d %d %d %d %.3f %.3f %u\n",
                                     m_StageTick, id_, unit_->m_DefId.c_str(), unit_->m_Position.x,
                                     unit_->m_Position.y, unit_->m_Health,
                                     static_cast<int>(unit_->m_CastPhase), unit_->m_CastTicks,
                                     unit_->m_ZoneActive ? 1 : 0, unit_->m_CastPoint.x,
                                     unit_->m_CastPoint.y, unit_->m_ZonePulses);
                }
            } else if (g_LifeShot.rfind("commander-sweep", 0) == 0) {
                for (const auto& [id_, position_] : m_StagePositions) {
                    const Rn::Unit* unit_ = sim_.FindUnit(id_);
                    sim_.DebugForceTarget(id_, id_ == m_StageSweepCommander ? m_StageSweepTarget : 0);
                    if (unit_ != nullptr)
                        std::fprintf(stderr, "SWEEP %d %u %s %.3f %.3f %d %d %d %.3f %.3f\n", m_StageTick,
                                     id_, unit_->m_DefId.c_str(), unit_->m_Position.x, unit_->m_Position.y,
                                     unit_->m_Health, static_cast<int>(unit_->m_SweepPhase),
                                     unit_->m_SweepTicks, unit_->m_SweepDirection.x,
                                     unit_->m_SweepDirection.y);
                }
            } else if (g_LifeShot.rfind("boss-defeat", 0) == 0) {
                constexpr i32 kDefeatTick = 30;
                constexpr i32 kTransitionTick = 150;
                const Rn::Vec2 bossDir_ =
                    FacingDelta(g_FacingSpecified ? g_Facing : CaptureFacing::South);
                for (const auto& [id_, position_] : m_StagePositions) {
                    sim_.DebugSetUnitPosition(id_, position_);
                    const Rn::Unit* unit_ = sim_.FindUnit(id_);
                    if (unit_ == nullptr)
                        continue;
                    const bool boss_ = unit_->m_DefId == "royal_commander" ||
                                       unit_->m_DefId == "royal_priestess" ||
                                       unit_->m_DefId == "first_paladin";
                    if (!boss_)
                        continue;
                    if (unit_->m_Alive)
                        m_UnitSprites.DebugAttack(id_, position_, position_ + bossDir_);
                    if (m_StageTick == kDefeatTick && unit_->m_Alive)
                        sim_.DebugDamage(id_, unit_->m_Health);
                    const Rn::Unit* after_ = sim_.FindUnit(id_);
                    std::fprintf(stderr, "BOSS %d %u %s %.3f %.3f %d %d %zu\n", m_StageTick, id_,
                                 unit_->m_DefId.c_str(), unit_->m_Position.x, unit_->m_Position.y,
                                 after_ != nullptr && after_->m_Alive ? 1 : 0,
                                 static_cast<int>(sim_.GetState().m_Phase),
                                 sim_.GetState().m_Corpses.size());
                }
                if (m_StageTick == kTransitionTick)
                    m_UnitSprites.BeginActTransition(sim_.GetState().m_Tick);
            } else if (IsBossWalkPreview(g_LifeShot)) {
                // Only this capture stage moves the preview; Observe derives the animation.
                constexpr i32 kWalkTicks = 8;
                constexpr i32 kTurnTick = 16;
                constexpr i32 kSegmentTicks = 24;
                const bool stopTurn_ = g_LifeShot.find("-stop-turn") != std::string::npos;
                const i32 facing_ = static_cast<i32>(g_FacingSpecified ? g_Facing : CaptureFacing::South);
                for (auto& [id_, position_] : m_StagePositions) {
                    sim_.DebugForceTarget(id_, 0);
                    if (m_StageTick == 0) {
                        m_UnitSprites.DebugAttack(id_, position_, position_ + dir_);
                    } else {
                        bool moving_ = true;
                        Rn::Vec2 move_ = dir_;
                        if (stopTurn_) {
                            const i32 segment_ = (m_StageTick - 1) / kSegmentTicks;
                            const i32 phase_ = (m_StageTick - 1) % kSegmentTicks;
                            move_ = FacingDelta(static_cast<CaptureFacing>((facing_ + segment_) % 4));
                            moving_ = phase_ < kWalkTicks;
                            if (phase_ == kTurnTick) {
                                const Rn::Vec2 next_ = FacingDelta(
                                    static_cast<CaptureFacing>((facing_ + segment_ + 1) % 4));
                                m_UnitSprites.DebugAttack(id_, position_, position_ + next_);
                            }
                        }
                        if (moving_)
                            position_ += move_ * (m_StagePreviewSpeed / static_cast<f32>(Rn::kSimHz));
                    }
                    sim_.DebugSetUnitPosition(id_, position_);
                }
            } else {
                for (const auto& [id_, position_] : m_StagePositions) {
                    sim_.DebugSetUnitPosition(id_, position_);
                    m_UnitSprites.DebugAttack(id_, position_, position_ + dir_);
                }
            }
        } else if (m_Stage == CaptureStage::InfantryMelee) {
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({640.0f, 520.0f});
                if (g_Melee == CaptureMelee::Crowd) {
                    sim_.DebugSpawn("crown_infantry", {600.0f, 340.0f});
                    sim_.DebugSpawn("crown_infantry", {640.0f, 328.0f});
                    sim_.DebugSpawn("crown_infantry", {680.0f, 340.0f});
                    sim_.DebugSpawn("undead_infantry", {600.0f, 390.0f});
                    sim_.DebugSpawn("undead_infantry", {640.0f, 402.0f});
                    sim_.DebugSpawn("undead_infantry", {680.0f, 390.0f});
                    frame_.m_Assault = true;
                    frame_.m_Aim = {640.0f, 360.0f};
                    m_StageShotAt = 48;
                } else if (g_Melee == CaptureMelee::Invuln) {
                    const u32 a_ = sim_.DebugSpawn("crown_infantry", {620.0f, 500.0f});
                    const u32 b_ = sim_.DebugSpawn("undead_infantry", {660.0f, 500.0f});
                    sim_.DebugForceTarget(a_, sim_.GetState().m_PlayerId);
                    sim_.DebugForceTarget(b_, sim_.GetState().m_PlayerId);
                    m_StageShotAt = 2;
                } else if (g_Melee == CaptureMelee::West) {
                    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {700.0f, 360.0f});
                    const u32 undead_ = sim_.DebugSpawn("undead_infantry", {700.0f, 410.0f});
                    const u32 foe_ = sim_.DebugSpawn("crown_shieldbearer", {640.0f, 410.0f});
                    sim_.DebugForceTarget(crown_, foe_);
                    sim_.DebugForceTarget(undead_, foe_);
                    m_StageShotAt = 40;
                } else {
                    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {600.0f, 360.0f});
                    const u32 undead_ = sim_.DebugSpawn("undead_infantry", {600.0f, 410.0f});
                    const u32 foe_ = sim_.DebugSpawn("crown_shieldbearer", {640.0f, 385.0f});
                    sim_.DebugForceTarget(crown_, foe_);
                    sim_.DebugForceTarget(undead_, foe_);
                    m_StageShotAt = g_Melee == CaptureMelee::Repeat ? 70
                                    : (g_Melee == CaptureMelee::Interrupt ? 16 : 8);
                }
            }
            if (g_Melee == CaptureMelee::Interrupt && m_StageTick == 10) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_DefId == "crown_shieldbearer")
                        sim_.DebugSetUnitPosition(unit_.m_Id, {900.0f, 385.0f});
                }
                m_StageShotAt = 14;
            }
            if (g_Melee == CaptureMelee::First || g_Melee == CaptureMelee::West ||
                g_Melee == CaptureMelee::Invuln) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if ((unit_.m_DefId == "crown_infantry" || unit_.m_DefId == "undead_infantry") &&
                        m_UnitSprites.AttackColumn(unit_.m_Id) ==
                            (g_Melee == CaptureMelee::Invuln ? 0 : 1))
                        m_StageShotAt = m_StageTick;
                }
            }
            if (g_Melee == CaptureMelee::Repeat) {
                for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                    if (unit_.m_DefId == "undead_infantry" &&
                        m_UnitSprites.AttackColumn(unit_.m_Id) == 0 && unit_.m_LastHitTick >= 0)
                        m_StageShotAt = m_StageTick;
                }
            }
        } else if (m_Stage == CaptureStage::Sort) {
            if (m_StageTick == 0)
                m_StageUnit = sim_.DebugSpawn("crown_infantry", {208.0f, 140.0f});
            if (m_StageTick == 360) {
                if (m_StageUnit != 0)
                    sim_.DebugDamage(m_StageUnit, 100);
                m_StageShield = sim_.DebugSpawn("crown_shieldbearer", {208.0f, 142.0f});
            }
            for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy &&
                    unit_.m_Id != m_StageUnit && unit_.m_Id != m_StageShield)
                    sim_.DebugDamage(unit_.m_Id, 100);
            }
            if (m_StageTick >= 360)
                PlaceShieldbearerBehindHeadstone();
            else
                PlaceSortActors(m_StageTick);
            if (m_StageTick == 12)
                m_StageShotAt = m_StageTick;
        } else if (m_Stage == CaptureStage::Markers) {
            const Rn::TerrainProp* prop_ = FindSortProp(m_StageTick);
            const f32 propX_ = prop_ != nullptr ? prop_->m_TiledX : 208.0f;
            const f32 propY_ = prop_ != nullptr ? prop_->m_BaseLine : 146.0f;
            if (m_StageTick == 0) {
                sim_.DebugSetPlayerPosition({propX_ - 36.0f, propY_ + 28.0f});
                sim_.DebugSpawn("undead_infantry", {propX_ + 28.0f, propY_ + 36.0f});
                sim_.DebugSpawn("undead_archer", {propX_ + 56.0f, propY_ + 48.0f});
                const u32 corpseA_ = sim_.DebugSpawn("crown_infantry", {propX_ + 18.0f, propY_ + 10.0f});
                const u32 corpseB_ = sim_.DebugSpawn("crown_archer", {propX_ - 22.0f, propY_ + 42.0f});
                sim_.DebugDamage(corpseA_, 100);
                sim_.DebugDamage(corpseB_, 100);
            }
            for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                    sim_.DebugDamage(unit_.m_Id, 100);
            }
            if (m_StageTick == 10 && !sim_.GetState().m_Corpses.empty() && !m_StageRaised) {
                const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
                frame_.m_Raise = true;
                frame_.m_Aim = corpse_;
                m_StageRaised = true;
            }
            if (m_StageTick == 16)
                m_StageShotAt = m_StageTick;
        } else if (m_Stage == CaptureStage::Map) {
            if (m_StageTick == 0)
                sim_.DebugSetPlayerPosition({64.0f, 680.0f});
            for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                    sim_.DebugDamage(unit_.m_Id, 100);
            }
            if (m_StageTick == 8)
                m_StageShotAt = m_StageTick;
        } else if (m_Stage == CaptureStage::RaiseNearProp) {
            if (m_StageTick == 0)
                m_StageUnit = sim_.DebugSpawn("crown_infantry", {208.0f, 142.0f});
            for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy &&
                    unit_.m_Id != m_StageUnit)
                    sim_.DebugDamage(unit_.m_Id, 100);
            }
            PlaceRaiseNearPropActors();
            if (m_StageTick == 2 && m_StageUnit != 0)
                sim_.DebugDamage(m_StageUnit, 100);
            if (m_StageTick >= 24 && !sim_.GetState().m_Corpses.empty() && !m_StageRaised) {
                const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
                frame_.m_Raise = true;
                frame_.m_Aim = corpse_;
                m_StageRaised = true;
                m_StageRiseAt = m_StageTick;
                m_StageShotAt = m_StageTick + 10;
            }
        } else if (m_Stage == CaptureStage::Tutorial) {
            if (m_StageTick >= 2 && sim_.CountLiving(Rn::Faction::Enemy) > 0)
                m_StageShotAt = m_StageTick;
        } else if (m_Stage == CaptureStage::Capacity) {
            for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                    sim_.DebugDamage(unit_.m_Id, 1000);
            }
            if (sim_.GetState().m_Phase == Rn::BattlePhase::Victory &&
                m_Campaign.EncounterIndex() == 0) {
                frame_.m_Continue = true;
                m_StageShotAt = m_StageTick + 4;
            }
        }
        ++m_StageTick;
        return frame_;
    }

    void PlaceShieldbearerBehindHeadstone()
    {
        Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::TerrainProp* stone_ = FindSortProp(0);
        if (stone_ == nullptr || m_StageShield == 0)
            return;
        sim_.DebugSetUnitPosition(m_StageShield, {stone_->m_TiledX, stone_->m_BaseLine - 4.0f});
        sim_.DebugSetPlayerPosition({64.0f, 680.0f});
    }

    void PlaceRaiseNearPropActors()
    {
        Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::TerrainProp* stone_ = FindSortProp(0);
        if (stone_ == nullptr)
            return;
        sim_.DebugSetPlayerPosition({stone_->m_TiledX - 28.0f, stone_->m_BaseLine + 22.0f});
        if (m_StageUnit != 0)
            sim_.DebugSetUnitPosition(m_StageUnit, {stone_->m_TiledX, stone_->m_BaseLine - 4.0f});
    }

    void PlaceSortActors(i32 tick)
    {
        Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::TerrainProp* target_ = FindSortProp(tick);
        if (target_ == nullptr || m_StageUnit == 0)
            return;
        const f32 spread_ = target_->m_Width >= 40.0f ? 16.0f
                            : (target_->m_Width >= 28.0f ? 12.0f : 7.0f);
        const bool mausoleum_ = target_->m_Asset == "mausoleum";
        f32 footY_ = target_->m_BaseLine - (mausoleum_ ? 26.0f : 4.0f);
        if (tick >= 150) {
            const i32 phaseTick_ = (tick - 150) % 70;
            const f32 t_ = static_cast<f32>(phaseTick_) / 69.0f;
            const f32 back_ = target_->m_BaseLine - (mausoleum_ ? 26.0f : 10.0f);
            const f32 front_ = target_->m_BaseLine + 12.0f;
            footY_ = back_ + t_ * (front_ - back_);
        } else if ((tick % 48) >= 24) {
            footY_ = target_->m_BaseLine + 10.0f;
        }
        sim_.DebugSetUnitPosition(m_StageUnit, {target_->m_TiledX - spread_, footY_});
        sim_.DebugSetPlayerPosition({target_->m_TiledX + spread_, footY_});
    }

    const Rn::TerrainProp* FindSortProp(i32 tick) const
    {
        const char* names_[] = {"headstone_round", "wall_low", "mausoleum"};
        i32 phase_ = 0;
        if (m_Stage == CaptureStage::Sort) {
            if (tick >= 150)
                phase_ = (tick - 150) / 70;
            else
                phase_ = tick / 48;
        }
        const char* want_ = names_[phase_ < 3 ? phase_ : 2];
        const Rn::TerrainProp* best_ = nullptr;
        for (const Rn::TerrainProp& prop_ : m_TerrainMap.m_Props) {
            if (prop_.m_Asset != want_)
                continue;
            if (best_ == nullptr)
                best_ = &prop_;
            if (prop_.m_Asset == "headstone_round" && prop_.m_TiledX > 200.0f &&
                prop_.m_TiledX < 220.0f)
                return &prop_;
            if (prop_.m_Asset == "wall_low" && prop_.m_TiledX > 110.0f && prop_.m_TiledX < 130.0f)
                return &prop_;
            if (prop_.m_Asset == "mausoleum")
                return &prop_;
        }
        return best_;
    }

    void MaybeStageShot()
    {
        if (m_Stage == CaptureStage::None || m_StageShotDone)
            return;
        if (g_ShotTick < 0 && m_StageShotAt < 0)
            return;
        const i32 shotAt_ = g_ShotTick >= 0 ? g_ShotTick : m_StageShotAt;
        // StageInput applies tick N and then increments m_StageTick, so --shot-tick N
        // is ready only after that increment has moved past N.
        if (g_ShotTick >= 0) {
            if (m_StageTick <= shotAt_)
                return;
        } else if (m_StageTick < shotAt_) {
            return;
        }
        if (m_StageWaitBanner && m_Effects.Hud().m_BannerFade < 1.0f)
            return;
        const std::string path_ = m_ShotPath.empty() ? "effects-stage.png" : m_ShotPath;
        RequestShot(path_);
        m_StageShotDone = true;
        if (!g_HoldStage)
            m_QuitAfterShot = 3;
    }

    // Presentation only: world px to show above the arena top so every live unit keeps its
    // sheet's topClearance above its ground anchor. The view grows upward by that much and is
    // letterboxed at the sides to keep pixels square. Reads the simulation, never writes it.
    f32 ApplyTopClearance()
    {
        const Rn::EncounterDef& encounter_ = m_Campaign.GetSim().GetCatalog().m_Encounter;
        f32 extra_ = 0.0f;
        for (const Rn::Unit& unit_ : m_Campaign.GetSim().GetState().m_Units) {
            const Rn::UnitSpriteDef* sprite_ = unit_.m_Alive ? m_UnitSpriteDef.Find(unit_.m_DefId) : nullptr;
            if (sprite_ != nullptr && sprite_->m_TopClearance > 0)
                extra_ = std::max(extra_, static_cast<f32>(sprite_->m_TopClearance) - unit_.m_Position.y);
        }
        extra_ = std::ceil(std::max(0.0f, extra_));
        m_Camera.SetViewSize({encounter_.m_ArenaWidth, encounter_.m_ArenaHeight + extra_});
        return extra_;
    }

    void ApplyCameraFeel(f32 dt)
    {
        const Rn::EncounterDef& encounter_ = m_Campaign.GetSim().GetCatalog().m_Encounter;
        const Rn::HudJuice& hud_ = m_Effects.Hud();
        const f32 extra_ = ApplyTopClearance();
        m_Camera.SetPosition({encounter_.m_ArenaWidth * 0.5f + hud_.m_CameraKickX,
                              (encounter_.m_ArenaHeight - extra_) * 0.5f + hud_.m_CameraKickY});
        if (m_ShakeOn && !m_ReduceFx && hud_.m_Trauma > m_LastTrauma)
            m_Camera.AddTrauma(hud_.m_Trauma);
        m_LastTrauma = hud_.m_Trauma;
        m_Camera.Update(dt);
        if (m_QuitAfterShot > 0) {
            --m_QuitAfterShot;
            if (m_QuitAfterShot == 0)
                Quit();
        }
    }

    void DrawWorld(Emerald::Renderer2D& renderer)
    {
        const Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::Catalog& catalog_ = sim_.GetCatalog();
        const Rn::SimState& state_ = sim_.GetState();
        DrawTerrainLayers(renderer);
        DrawAmbient(renderer);

        const Rn::Unit* player_ = sim_.Player();
        const bool hideMarks_ = m_Stage == CaptureStage::Map || m_Stage == CaptureStage::Sort;
        if (!hideMarks_ && player_ != nullptr && player_->m_Alive) {
            const bool inRange_ =
                Rn::Distance(player_->m_Position, m_Aim) <= catalog_.m_Combat.m_Raise.m_CastRange;
            const Emerald::Vec4 ring_ =
                Paint(inRange_ ? Emerald::Vec4{0.45f, 0.85f, 0.55f, 0.85f}
                               : Emerald::Vec4{0.55f, 0.35f, 0.30f, 0.55f});
            renderer.DrawCircle(ToEmerald(m_Aim), catalog_.m_Combat.m_Raise.m_Radius, ring_, 28);
        }

        if (!hideMarks_ && state_.m_HasAssaultPoint) {
            const Emerald::Vec4 assault_ = Paint({0.95f, 0.55f, 0.20f, 1.0f});
            renderer.DrawCircle(ToEmerald(state_.m_AssaultPoint), 18.0f, assault_, 20);
            renderer.DrawLine(ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{-10.0f, 0.0f},
                              ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{10.0f, 0.0f}, assault_);
            renderer.DrawLine(ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{0.0f, -10.0f},
                              ToEmerald(state_.m_AssaultPoint) + Emerald::Vec2{0.0f, 10.0f}, assault_);
        }

        DrawGroundEffects(renderer);
        DrawSweepEffects(renderer);
        DrawGroundZones(renderer);
        DrawSeverance(renderer);

        DrawYSortedWorld(renderer, sim_, catalog_, state_);
        DrawTrails(renderer);
        DrawProjectiles(renderer, state_);
        DrawAirEffects(renderer);

        if (m_Debug)
            DrawDebugWorld(renderer);
    }

    const Emerald::Texture* TerrainAtlasTexture() const
    {
        if (m_Grayscale && m_TerrainGrayTex)
            return &*m_TerrainGrayTex;
        return m_TerrainTex ? &*m_TerrainTex : nullptr;
    }

    void DrawTerrainLayers(Emerald::Renderer2D& renderer)
    {
        const Emerald::Texture* floor_ = nullptr;
        if (m_Grayscale && m_FloorGrayTex)
            floor_ = &*m_FloorGrayTex;
        else if (m_FloorTex)
            floor_ = &*m_FloorTex;
        if (floor_ == nullptr)
            return;
        Emerald::Sprite sprite_ = Emerald::Sprite::FromTexture(*floor_);
        Emerald::SpriteOptions options_{};
        options_.Origin = {0.0f, 0.0f};
        options_.PixelSnap = true;
        renderer.DrawSprite(sprite_, {0.0f, 0.0f}, options_);
    }

    void DrawTerrainProp(Emerald::Renderer2D& renderer, const Rn::TerrainProp& prop)
    {
        const Emerald::Texture* atlas_ = TerrainAtlasTexture();
        if (atlas_ == nullptr)
            return;
        Emerald::Sprite sprite_ =
            Emerald::Sprite::FromTexture(*atlas_)
                .Crop({static_cast<f32>(prop.m_Atlas.m_X), static_cast<f32>(prop.m_Atlas.m_Y)},
                      {static_cast<f32>(prop.m_Atlas.m_W), static_cast<f32>(prop.m_Atlas.m_H)});
        Emerald::SpriteOptions options_{};
        options_.Origin = {0.0f, 0.0f};
        options_.FlipX = prop.m_FlipX;
        options_.FlipY = prop.m_FlipY;
        options_.PixelSnap = true;
        const Rn::Vec2 origin_ = Rn::PropDrawOrigin(prop);
        renderer.DrawSprite(sprite_, ToEmerald(origin_), options_);
    }

    void DrawYSortedWorld(Emerald::Renderer2D& renderer, const Rn::Sim& sim, const Rn::Catalog& catalog,
                          const Rn::SimState& state)
    {
        m_DrawItems.clear();
        i32 order_ = 0;
        for (Rn::usize i_ = 0; i_ < m_TerrainMap.m_Props.size(); ++i_) {
            m_DrawItems.push_back({m_TerrainMap.m_Props[i_].m_BaseLine, Rn::DrawKind::Prop,
                                   static_cast<Rn::i32>(i_), order_++});
        }
        for (Rn::usize i_ = 0; i_ < state.m_Corpses.size(); ++i_) {
            const Rn::Corpse& corpse_ = state.m_Corpses[i_];
            if (corpse_.m_Consumed || m_UnitSprites.CorpseHiddenByRise(state, corpse_))
                continue;
            Rn::SpritePose corpsePose_{};
            const bool spriteCorpse_ =
                m_UnitSprites.CorpsePose(corpse_, state.m_Tick, corpsePose_) &&
                UnitSheetTexture(m_UnitDeathTex, m_UnitDeathGrayTex, corpse_.m_SourceUnit) != nullptr;
            // Keep the live unit's foot line so a death just behind a prop cannot
            // pop the corpse in front of that prop.
            const f32 footY_ = spriteCorpse_ ? corpse_.m_Position.y : corpse_.m_Position.y + 8.0f;
            m_DrawItems.push_back({footY_, Rn::DrawKind::Corpse, static_cast<Rn::i32>(i_), order_++});
        }
        for (Rn::usize i_ = 0; i_ < state.m_Units.size(); ++i_) {
            const Rn::Unit& unit_ = state.m_Units[i_];
            if (!m_Sprite.ShowsUnit(unit_))
                continue;
            if (unit_.m_Faction == Rn::Faction::Player) {
                m_DrawItems.push_back({unit_.m_Position.y, Rn::DrawKind::Player,
                                       static_cast<Rn::i32>(i_), order_++});
            } else if (m_UnitSprites.HasSprite(unit_.m_DefId)) {
                m_DrawItems.push_back({unit_.m_Position.y, Rn::DrawKind::Unit,
                                       static_cast<Rn::i32>(i_), order_++});
            } else {
                m_DrawItems.push_back({unit_.m_Position.y + unit_.m_Radius, Rn::DrawKind::Unit,
                                       static_cast<Rn::i32>(i_), order_++});
            }
        }
        // Fallen boss bodies sort with the living units and props by their unchanged ground position.
        const std::vector<Rn::BossDefeatBody>& bossBodies_ = m_UnitSprites.BossBodies();
        for (Rn::usize i_ = 0; i_ < bossBodies_.size(); ++i_) {
            m_DrawItems.push_back({bossBodies_[i_].m_Position.y, Rn::DrawKind::BossBody,
                                   static_cast<Rn::i32>(i_), order_++});
        }
        std::vector<Rn::u32> deathIds_;
        m_UnitSprites.CollectUndeadDeaths(deathIds_);
        std::sort(deathIds_.begin(), deathIds_.end());
        for (Rn::u32 id_ : deathIds_) {
            m_DrawItems.push_back({m_UnitSprites.UndeadDeathPosition(id_).y, Rn::DrawKind::Death,
                                   static_cast<Rn::i32>(id_), order_++});
        }
        if (m_Effects.Enabled()) {
            const auto& particles_ = m_Effects.Particles();
            for (Rn::usize i_ = 0; i_ < particles_.size(); ++i_) {
                if (!particles_[i_].m_Alive || particles_[i_].m_Kind == Rn::ParticleKind::Rise)
                    continue;
                m_DrawItems.push_back({particles_[i_].m_Position.y, Rn::DrawKind::Fx,
                                       static_cast<Rn::i32>(i_), order_++});
            }
        }
        Rn::SortDrawItems(m_DrawItems);
        Emerald::BlendMode blend_ = Emerald::BlendMode::Alpha;
        for (const Rn::DrawItem& item_ : m_DrawItems) {
            const Emerald::BlendMode want_ =
                item_.m_Kind == Rn::DrawKind::Fx ? Emerald::BlendMode::Additive
                                                 : Emerald::BlendMode::Alpha;
            if (want_ != blend_) {
                renderer.SetBlendMode(want_);
                blend_ = want_;
            }
            if (item_.m_Kind == Rn::DrawKind::Prop) {
                DrawTerrainProp(renderer, m_TerrainMap.m_Props[static_cast<Rn::usize>(item_.m_Index)]);
            } else if (item_.m_Kind == Rn::DrawKind::Corpse) {
                const Rn::Corpse& corpse_ = state.m_Corpses[static_cast<Rn::usize>(item_.m_Index)];
                const bool inRaise_ = sim.CountRaiseableNear(m_Aim) > 0 &&
                                      Rn::Distance(corpse_.m_Position, m_Aim) <=
                                          catalog.m_Combat.m_Raise.m_Radius;
                const bool hover_ = Rn::Distance(corpse_.m_Position, m_Aim) <= 28.0f;
                DrawCorpse(renderer, corpse_, inRaise_ || hover_, catalog);
            } else if (item_.m_Kind == Rn::DrawKind::Fx) {
                DrawSortedParticle(renderer, m_Effects.Particles()[static_cast<Rn::usize>(item_.m_Index)]);
            } else if (item_.m_Kind == Rn::DrawKind::Death) {
                DrawUndeadDeath(renderer, static_cast<Rn::u32>(item_.m_Index));
            } else if (item_.m_Kind == Rn::DrawKind::BossBody) {
                DrawBossDefeat(renderer, bossBodies_[static_cast<Rn::usize>(item_.m_Index)]);
            } else {
                DrawUnit(renderer, state.m_Units[static_cast<Rn::usize>(item_.m_Index)]);
            }
        }
        if (blend_ != Emerald::BlendMode::Alpha)
            renderer.SetBlendMode(Emerald::BlendMode::Alpha);
    }

    void DrawSortedParticle(Emerald::Renderer2D& renderer, const Rn::Particle& particle)
    {
        if (!particle.m_Alive || particle.m_Kind == Rn::ParticleKind::Rise)
            return;
        f32 fade_ =
            particle.m_MaxLife > 0.0f ? Rn::Clamp(particle.m_Life / particle.m_MaxLife, 0.0f, 1.0f)
                                      : 0.0f;
        f32 size_ = particle.m_Size;
        const f32 dim_ = RiseFxScaleAt(particle.m_Position);
        fade_ *= dim_;
        size_ *= dim_ < 1.0f ? (0.45f + 0.55f * dim_) : 1.0f;
        if (fade_ <= 0.0f || size_ <= 0.0f)
            return;
        const Emerald::Vec2 p_ = ToEmerald(particle.m_Position);
        renderer.FillRect(p_ + Emerald::Vec2{-size_ * 0.5f, -size_ * 0.5f}, {size_, size_},
                          ToColor(particle.m_Color, fade_));
        renderer.DrawCircle(p_, size_ * 0.85f, ToColor(particle.m_Color, fade_ * 0.8f), 8);
    }

    void DrawProjectiles(Emerald::Renderer2D& renderer, const Rn::SimState& state)
    {
        for (const Rn::Projectile& bolt_ : state.m_Projectiles) {
            if (bolt_.m_Kind == Rn::ProjectileKind::Arrow) {
                const Rn::UnitSpriteDef* source_ = m_UnitSprites.ArrowSource(bolt_);
                if (source_ != nullptr) {
                    const auto tex_ = m_ArrowTex.find(source_->m_Id);
                    if (tex_ == m_ArrowTex.end() || !tex_->second)
                        continue;
                    const Rn::ArrowSpriteDef& arrow_ = source_->m_RangedAttack.m_Arrow;
                    const f32 w_ = static_cast<f32>(arrow_.m_CellWidth);
                    const f32 h_ = static_cast<f32>(arrow_.m_CellHeight);
                    const f32 scale_ = static_cast<f32>(m_UnitSpriteDef.m_Scale);
                    const Emerald::Sprite sprite_ = Emerald::Sprite::FromTexture(*tex_->second).Crop(
                        {static_cast<f32>(m_UnitSprites.ArrowColumn(bolt_)) * w_, 0.0f}, {w_, h_});
                    Emerald::SpriteOptions options_{};
                    options_.Scale = {scale_, scale_};
                    options_.Origin = {static_cast<f32>(arrow_.m_PivotX) / w_,
                                       static_cast<f32>(arrow_.m_PivotY) / h_};
                    options_.PixelSnap = true;
                    renderer.DrawSprite(sprite_, ToEmerald(m_UnitSprites.ArrowDrawPosition(bolt_)), options_);
                } else {
                    // Fallback for units or factions without configured arrow art.
                    const Emerald::Vec2 p_ = ToEmerald(m_UnitSprites.ArrowDrawPosition(bolt_));
                    const Emerald::Vec2 dir_ = Emerald::Vec2{bolt_.m_Velocity.x, bolt_.m_Velocity.y};
                    const f32 len_ = std::sqrt(dir_.x * dir_.x + dir_.y * dir_.y);
                    const Emerald::Vec2 n_ = len_ > 0.0f ? dir_ * (1.0f / len_) : Emerald::Vec2{1.0f, 0.0f};
                    const Emerald::Vec4 color_ = Paint(bolt_.m_Faction == Rn::Faction::Enemy
                                                           ? Emerald::Vec4{0.95f, 0.78f, 0.32f, 1.0f}
                                                           : Emerald::Vec4{0.55f, 0.95f, 0.78f, 1.0f});
                    renderer.DrawLine(p_ - n_ * 8.0f, p_ + n_ * 8.0f, color_);
                }
            } else {
                const Rn::Vec2 drawn_ = m_Effects.SoulBoltDrawPosition(bolt_.m_Id, bolt_.m_Position);
                renderer.FillRect(ToEmerald(drawn_) + Emerald::Vec2{-5.0f, -5.0f}, {10.0f, 10.0f},
                                  Paint({0.55f, 0.95f, 0.70f, 1.0f}));
            }
        }
    }

    void DrawAmbient(Emerald::Renderer2D& renderer)
    {
        if (!m_Effects.Enabled() || !m_Effects.AmbientEnabled())
            return;
        const Rn::AmbientFxDef& ambient_ = m_Effects.Def().m_Ambient;
        for (const Rn::FogPuff& puff_ : m_Effects.Fog()) {
            Emerald::Vec4 fog_ = ToColor(ambient_.m_FogColor, ambient_.m_FogAlpha);
            renderer.DrawCircle(ToEmerald(puff_.m_Position), puff_.m_Radius, fog_, 20);
            renderer.DrawCircle(ToEmerald(puff_.m_Position), puff_.m_Radius * 0.62f,
                                ToColor(ambient_.m_FogColor, ambient_.m_FogAlpha * 0.7f), 16);
        }
    }

    // Sanctified Ground: ivory/gold floor marker at the locked point. The warning shows during
    // gather and invocation; the active zone uses a different outline until it expires.
    // Divine Severance: amber/ivory full ring warning around the Paladin, a brief release pulse,
    // and a broken-link glyph over dormant Undead. The ring uses the locked simulation center.
    void DrawSeverance(Emerald::Renderer2D& renderer)
    {
        const Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::SimState& state_ = sim_.GetState();
        const f32 reduce_ = m_ReduceFx ? 0.7f : 1.0f;
        constexpr f32 kPi = 3.14159265f;
        for (const Rn::Unit& unit_ : state_.m_Units) {
            const Rn::UnitDef* def_ = sim_.GetCatalog().FindUnit(unit_.m_DefId);
            if (def_ == nullptr || !def_->m_Severance || !unit_.m_Alive)
                continue;
            const Rn::SeveranceDef& severance_ = *def_->m_Severance;
            const Rn::SeverancePhase phase_ = unit_.m_SeverancePhase;
            if (phase_ != Rn::SeverancePhase::Gather && phase_ != Rn::SeverancePhase::Channel)
                continue;
            const i32 warning_ = severance_.m_GatherTicks + severance_.m_ChannelTicks;
            const i32 elapsed_ = phase_ == Rn::SeverancePhase::Gather
                                     ? severance_.m_GatherTicks - unit_.m_SeveranceTicks
                                     : severance_.m_GatherTicks + severance_.m_ChannelTicks -
                                           unit_.m_SeveranceTicks;
            const f32 t_ = std::clamp(static_cast<f32>(elapsed_) / static_cast<f32>(std::max(1, warning_)),
                                      0.0f, 1.0f);
            const f32 eased_ = t_ * t_ * (3.0f - 2.0f * t_);
            const Emerald::Vec2 c_ = ToEmerald(unit_.m_SeveranceCenter);
            const f32 radius_ = severance_.m_Radius;
            const Emerald::Vec4 ivory_{0.97f, 0.94f, 0.84f, (0.45f + 0.5f * eased_) * reduce_};
            const Emerald::Vec4 amber_{0.95f, 0.70f, 0.25f, (0.40f + 0.55f * eased_) * reduce_};
            renderer.DrawCircle(c_, radius_, ivory_, 64);
            // Angular radial ray markers.
            for (i32 i_ = 0; i_ < 8; ++i_) {
                const f32 a_ = static_cast<f32>(i_) * kPi * 0.25f;
                const Emerald::Vec2 d_{std::cos(a_), std::sin(a_)};
                renderer.DrawLine(c_ + d_ * (radius_ - 6.0f), c_ + d_ * (radius_ + 4.0f), amber_);
            }
            // Progress ring that fills clockwise from the top through the warning.
            std::vector<Emerald::Vec2> progress_;
            const i32 steps_ = std::max(1, static_cast<i32>(64.0f * t_));
            for (i32 k_ = 0; k_ <= steps_; ++k_) {
                const f32 a_ = -kPi * 0.5f + 2.0f * kPi * t_ * static_cast<f32>(k_) / static_cast<f32>(steps_);
                progress_.push_back(c_ + Emerald::Vec2{std::cos(a_), std::sin(a_)} * (radius_ - 4.0f));
            }
            if (progress_.size() > 1)
                renderer.DrawPolyline(progress_, amber_);
        }
        for (const Rn::Unit& unit_ : state_.m_Units) {
            if (!unit_.m_Alive || !Rn::IsDormant(unit_))
                continue;
            // Broken-link glyph above the unit: two separated chain halves, with a dark outline.
            // It sits above the sprite, so the ally ownership ring at the feet stays visible.
            const Rn::SeveranceGlyphDef& glyph_ = m_UnitSpriteDef.m_SeveranceGlyph;
            const f32 k_ = glyph_.m_Scale;
            const Emerald::Vec2 g_ = ToEmerald(unit_.m_Position) + Emerald::Vec2{0.0f, glyph_.m_OffsetY};
            const Emerald::Vec4 ivory_{0.97f, 0.94f, 0.84f, 0.95f * reduce_};
            const Emerald::Vec4 amber_{0.95f, 0.70f, 0.25f, 0.95f * reduce_};
            const Emerald::Vec4 dark_{0.06f, 0.05f, 0.04f, 0.95f * reduce_};
            const Emerald::Vec2 seg_[][2] = {
                {{-9.0f, -3.0f}, {-4.0f, -3.0f}}, {{-9.0f, 3.0f}, {-4.0f, 3.0f}},
                {{-9.0f, -3.0f}, {-9.0f, 3.0f}},  {{-4.0f, -3.0f}, {-3.0f, -1.0f}},
                {{4.0f, -3.0f}, {9.0f, -3.0f}},   {{4.0f, 3.0f}, {9.0f, 3.0f}},
                {{9.0f, -3.0f}, {9.0f, 3.0f}},    {{4.0f, 3.0f}, {3.0f, 1.0f}},
            };
            for (i32 pass_ = glyph_.m_OutlinePx > 0 ? 0 : 1; pass_ < 2; ++pass_) {
                for (usize i_ = 0; i_ < std::size(seg_); ++i_) {
                    const Emerald::Vec2 a_ = g_ + seg_[i_][0] * k_;
                    const Emerald::Vec2 b_ = g_ + seg_[i_][1] * k_;
                    const Emerald::Vec4 color_ = pass_ == 0 ? dark_ : (i_ < 4 ? ivory_ : amber_);
                    if (pass_ == 1) {
                        renderer.DrawLine(a_, b_, color_);
                        continue;
                    }
                    const f32 o_ = static_cast<f32>(glyph_.m_OutlinePx);
                    for (i32 dy_ = -1; dy_ <= 1; ++dy_)
                        for (i32 dx_ = -1; dx_ <= 1; ++dx_)
                            renderer.DrawLine(a_ + Emerald::Vec2{dx_ * o_, dy_ * o_},
                                              b_ + Emerald::Vec2{dx_ * o_, dy_ * o_}, color_);
                }
            }
        }
    }

    void DrawGroundZones(Emerald::Renderer2D& renderer)
    {
        const Rn::Sim& sim_ = m_Campaign.GetSim();
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            const Rn::UnitDef* def_ = sim_.GetCatalog().FindUnit(unit_.m_DefId);
            if (def_ == nullptr || !def_->m_Ground)
                continue;
            const f32 radius = def_->m_Ground->m_Radius;
            const f32 reduce_ = m_ReduceFx ? 0.75f : 1.0f;
            const bool warning_ = unit_.m_Alive && (unit_.m_CastPhase == Rn::GroundPhase::Gather ||
                                                    unit_.m_CastPhase == Rn::GroundPhase::Invocation);
            if (warning_) {
                const bool invocation_ = unit_.m_CastPhase == Rn::GroundPhase::Invocation;
                DrawGroundMarker(renderer, unit_.m_CastPoint, radius, false, invocation_, reduce_);
            }
            if (unit_.m_ZoneActive) {
                const i32 lifetime_ = def_->m_Ground->m_LifetimeTicks;
                const f32 fade_ = unit_.m_ZoneAge > lifetime_ - 24
                                      ? static_cast<f32>(lifetime_ - unit_.m_ZoneAge) / 24.0f
                                      : 1.0f;
                DrawGroundMarker(renderer, unit_.m_CastPoint, radius, true, false, reduce_ * fade_);
            }
            if (unit_.m_Alive && unit_.m_CastPhase == Rn::GroundPhase::Release)
                DrawReleaseLight(renderer, unit_, reduce_);
        }
    }

    void DrawGroundMarker(Emerald::Renderer2D& renderer, Rn::Vec2 center, f32 radius, bool active,
                          bool bright, f32 alpha)
    {
        const Emerald::Vec2 c_ = ToEmerald(center);
        const Emerald::Vec4 ivory_ = {0.97f, 0.94f, 0.84f, (bright ? 0.95f : 0.8f) * alpha};
        const Emerald::Vec4 gold_ = {0.93f, 0.74f, 0.28f, (bright ? 0.9f : 0.7f) * alpha};
        constexpr f32 kPi = 3.14159265f;
        auto at_ = [&](f32 angle, f32 r) {
            return Emerald::Vec2{c_.x + std::cos(angle) * r, c_.y + std::sin(angle) * r};
        };
        if (!active) {
            // Warning: thin circle, four radial sun marks, broken inner ring.
            renderer.DrawCircle(c_, radius, ivory_, 48);
            renderer.DrawCircle(c_, radius - 1.0f, gold_, 48);
            for (i32 i_ = 0; i_ < 4; ++i_) {
                const f32 a_ = static_cast<f32>(i_) * kPi * 0.5f + kPi * 0.25f;
                renderer.DrawLine(at_(a_, radius + 2.0f), at_(a_, radius + 8.0f), gold_);
            }
            for (i32 i_ = 0; i_ < 8; ++i_) {
                const f32 a0_ = static_cast<f32>(i_) * kPi * 0.25f + 0.12f;
                const f32 a1_ = a0_ + kPi * 0.25f - 0.24f;
                std::vector<Emerald::Vec2> seg_;
                for (i32 k_ = 0; k_ <= 6; ++k_)
                    seg_.push_back(at_(a0_ + (a1_ - a0_) * static_cast<f32>(k_) / 6.0f, radius * 0.62f));
                renderer.DrawPolyline(seg_, ivory_);
            }
        } else {
            // Active: double gold ring with inward ticks, distinct from the warning pattern.
            renderer.DrawCircle(c_, radius, gold_, 48);
            renderer.DrawCircle(c_, radius - 3.0f, ivory_, 48);
            for (i32 i_ = 0; i_ < 12; ++i_) {
                const f32 a_ = static_cast<f32>(i_) * kPi / 6.0f;
                renderer.DrawLine(at_(a_, radius - 3.0f), at_(a_, radius - 8.0f), gold_);
            }
        }
    }

    // Decorative light at the staff ring on release, from the contract's effect anchors.
    void DrawReleaseLight(Emerald::Renderer2D& renderer, const Rn::Unit& unit, f32 reduce)
    {
        Rn::SpritePose pose_ = m_UnitSprites.Pose(unit.m_Id);
        pose_.m_Column = 3; // Release.
        const Rn::SpritePoint anchor_ = Rn::GroundCastRingAnchor(pose_);
        const Emerald::Vec2 p_{unit.m_Position.x + static_cast<float>(anchor_.m_X) - 32.0f,
                               unit.m_Position.y + static_cast<float>(anchor_.m_Y) - 63.0f};
        renderer.DrawCircle(p_, 4.0f, {0.98f, 0.90f, 0.55f, 0.9f * reduce}, 12);
        renderer.DrawCircle(p_, 2.0f, {1.0f, 0.97f, 0.88f, 0.95f * reduce}, 10);
    }

    // Telegraph and arc for sweep attacks. Both use the sector the simulation hits with.
    void DrawSweepEffects(Emerald::Renderer2D& renderer)
    {
        const Rn::Sim& sim_ = m_Campaign.GetSim();
        const Rn::SimState& state_ = sim_.GetState();
        for (const Rn::Unit& unit_ : state_.m_Units) {
            if (!unit_.m_Alive || unit_.m_SweepPhase == Rn::SweepPhase::None)
                continue;
            const Rn::UnitDef* def_ = sim_.GetCatalog().FindUnit(unit_.m_DefId);
            if (def_ == nullptr || !def_->m_Sweep)
                continue;
            const Rn::SweepDef& sweep_ = *def_->m_Sweep;
            const Rn::SweepTelegraph telegraph_ = Rn::GetSweepTelegraph(unit_, sweep_, m_ReduceFx);
            const Rn::SweepSector& sector_ = telegraph_.m_Sector;
            const f32 reduce_ = m_ReduceFx ? 0.7f : 1.0f;
            if (unit_.m_SweepPhase == Rn::SweepPhase::Brace ||
                unit_.m_SweepPhase == Rn::SweepPhase::Windup) {
                DrawSweepSector(renderer, sector_, {0.96f, 0.93f, 0.82f, telegraph_.m_EdgeAlpha},
                                {0.95f, 0.72f, 0.30f, telegraph_.m_FillAlpha});
            } else if (unit_.m_SweepPhase == Rn::SweepPhase::Sweep) {
                const f32 total_ = static_cast<f32>(std::max(1, sweep_.m_SweepTicks));
                const f32 t_ = std::clamp(1.0f - static_cast<f32>(unit_.m_SweepTicks) / total_, 0.0f, 1.0f);
                DrawSweepArc(renderer, sector_, t_, reduce_);
            }
        }
    }

    static Rn::Vec2 SweepPoint(const Rn::SweepSector& sector, f32 angle, f32 radius)
    {
        const f32 base_ = std::atan2(sector.m_Direction.y, sector.m_Direction.x);
        return {sector.m_Origin.x + std::cos(base_ + angle) * radius,
                sector.m_Origin.y + std::sin(base_ + angle) * radius};
    }

    void DrawSweepSector(Emerald::Renderer2D& renderer, const Rn::SweepSector& sector,
                         Emerald::Vec4 edge, Emerald::Vec4 fill)
    {
        constexpr i32 kSegments = 36;
        const f32 half_ = sector.m_ArcDegrees * 0.5f * 3.14159265f / 180.0f;
        const Emerald::Vec2 origin_ = ToEmerald(sector.m_Origin);
        std::vector<Emerald::Vec2> arc_;
        for (i32 i_ = 0; i_ <= kSegments; ++i_) {
            const f32 a_ = -half_ + 2.0f * half_ * static_cast<f32>(i_) / static_cast<f32>(kSegments);
            arc_.push_back(ToEmerald(SweepPoint(sector, a_, sector.m_Radius)));
        }
        // Fill as thin radial lines from the origin to the arc.
        for (i32 i_ = 0; i_ <= kSegments * 2; ++i_) {
            const f32 a_ = -half_ + 2.0f * half_ * static_cast<f32>(i_) / static_cast<f32>(kSegments * 2);
            renderer.DrawLine(origin_, ToEmerald(SweepPoint(sector, a_, sector.m_Radius)), fill);
        }
        renderer.DrawPolyline(arc_, edge);
        renderer.DrawLine(origin_, arc_.front(), edge);
        renderer.DrawLine(origin_, arc_.back(), edge);
        for (const Emerald::Vec2& o_ : {Emerald::Vec2{1.0f, 0.0f}, Emerald::Vec2{0.0f, 1.0f}}) {
            std::vector<Emerald::Vec2> outer_;
            for (const Emerald::Vec2& p_ : arc_)
                outer_.push_back(p_ + o_);
            renderer.DrawPolyline(outer_, edge);
        }
    }

    void DrawSweepArc(Emerald::Renderer2D& renderer, const Rn::SweepSector& sector, f32 t, f32 reduce)
    {
        constexpr i32 kSegments = 36;
        const f32 half_ = sector.m_ArcDegrees * 0.5f * 3.14159265f / 180.0f;
        const f32 fade_ = (1.0f - 0.6f * t) * reduce;
        // The leading edge sweeps from one side of the sector to the other.
        const f32 lead_ = -half_ + 2.0f * half_ * std::min(1.0f, t * 1.25f);
        for (i32 band_ = 0; band_ < 3; ++band_) {
            const f32 radius_ = sector.m_Radius - static_cast<f32>(band_) * 3.0f;
            std::vector<Emerald::Vec2> arc_;
            for (i32 i_ = 0; i_ <= kSegments; ++i_) {
                const f32 a_ = -half_ + (lead_ + half_) * static_cast<f32>(i_) / static_cast<f32>(kSegments);
                arc_.push_back(ToEmerald(SweepPoint(sector, a_, radius_)));
            }
            const f32 alpha_ = (band_ == 0 ? 0.95f : 0.6f) * fade_;
            renderer.DrawPolyline(arc_, band_ == 0 ? Emerald::Vec4{0.97f, 0.94f, 0.84f, alpha_}
                                                   : Emerald::Vec4{0.95f, 0.74f, 0.32f, alpha_});
        }
        renderer.DrawLine(ToEmerald(sector.m_Origin), ToEmerald(SweepPoint(sector, lead_, sector.m_Radius)),
                          {0.97f, 0.94f, 0.84f, 0.8f * fade_});
        // Keep the sector edges visible through the strike so the width stays readable.
        for (const f32 side_ : {-half_, half_})
            renderer.DrawLine(ToEmerald(sector.m_Origin), ToEmerald(SweepPoint(sector, side_, sector.m_Radius)),
                              {0.95f, 0.72f, 0.30f, 0.55f * reduce});
    }

    void DrawGroundEffects(Emerald::Renderer2D& renderer)
    {
        if (!m_Effects.Enabled())
            return;
        renderer.SetBlendMode(Emerald::BlendMode::Additive);
        const f32 runeScale_ = m_Effects.RuneScale();
        for (const Rn::TimedMark& rune_ : m_Effects.Runes()) {
            f32 fade_ = MarkFade(rune_) * runeScale_;
            fade_ *= RiseFxScaleAt(rune_.m_Position);
            const Emerald::Vec2 p_ = ToEmerald(rune_.m_Position);
            for (int t_ = 0; t_ < 5; ++t_) {
                renderer.DrawCircle(p_, rune_.m_Radius - static_cast<f32>(t_),
                                    ToColor(rune_.m_Color, fade_), 32);
                renderer.DrawCircle(p_, rune_.m_Radius * 0.62f - static_cast<f32>(t_) * 0.6f,
                                    ToColor(rune_.m_Color, fade_ * 0.85f), 24);
            }
            for (int i_ = 0; i_ < 8; ++i_) {
                const f32 a_ = rune_.m_Angle + static_cast<f32>(i_) * 0.7853982f;
                const Emerald::Vec2 d_{std::cos(a_), std::sin(a_)};
                renderer.DrawLine(p_ + d_ * (rune_.m_Radius * 0.28f), p_ + d_ * rune_.m_Radius,
                                  ToColor(rune_.m_Color, fade_));
            }
        }
        for (const Rn::Unit& unit_ : m_Campaign.GetSim().GetState().m_Units) {
            if (!unit_.m_Alive || unit_.m_State != Rn::UnitState::Rising)
                continue;
            const f32 flash_ = m_Effects.RaiseFlash(unit_.m_Id) * RiseFxScale(unit_);
            if (flash_ <= 0.0f)
                continue;
            const f32 radius_ = (unit_.m_Radius + 8.0f) * RiseFxScale(unit_);
            renderer.DrawCircle(ToEmerald(unit_.m_Position), radius_,
                                ToColor(m_Effects.Def().m_Raise.m_FlashColor, flash_), 18);
        }
        for (const Rn::Particle& particle_ : m_Effects.Particles()) {
            if (!particle_.m_Alive || particle_.m_Kind != Rn::ParticleKind::Rise)
                continue;
            f32 fade_ =
                particle_.m_MaxLife > 0.0f ? Rn::Clamp(particle_.m_Life / particle_.m_MaxLife, 0.0f, 1.0f)
                                           : 0.0f;
            f32 size_ = particle_.m_Size;
            const f32 dim_ = RiseFxScaleAt(particle_.m_Position);
            fade_ *= dim_;
            size_ *= dim_;
            if (fade_ <= 0.02f || size_ <= 0.4f)
                continue;
            const Emerald::Vec2 p_ = ToEmerald(particle_.m_Position);
            renderer.FillRect(p_ + Emerald::Vec2{-size_ * 0.5f, -size_ * 0.5f}, {size_, size_},
                              ToColor(particle_.m_Color, fade_));
            renderer.DrawCircle(p_, size_ * 0.85f, ToColor(particle_.m_Color, fade_ * 0.8f), 8);
        }
        for (const Rn::TimedMark& ring_ : m_Effects.Rings()) {
            const f32 fade_ = MarkFade(ring_) * runeScale_;
            const f32 grow_ = ring_.m_Radius * (1.15f - fade_ * 0.35f);
            renderer.DrawCircle(ToEmerald(ring_.m_Position), grow_, ToColor(ring_.m_Color, fade_), 28);
            renderer.DrawCircle(ToEmerald(ring_.m_Position), grow_ - 1.5f, ToColor(ring_.m_Color, fade_ * 0.7f),
                                28);
        }
        renderer.SetBlendMode(Emerald::BlendMode::Alpha);
    }

    void DrawTrails(Emerald::Renderer2D& renderer)
    {
        if (!m_Effects.Enabled())
            return;
        renderer.SetBlendMode(Emerald::BlendMode::Additive);
        const auto& trails_ = m_Effects.Trails();
        const f32 trailScale_ = m_Effects.TrailScale();
        for (usize i_ = 1; i_ < trails_.size(); ++i_) {
            const Rn::TrailPoint& a_ = trails_[i_ - 1];
            const Rn::TrailPoint& b_ = trails_[i_];
            if (a_.m_ProjectileId != b_.m_ProjectileId)
                continue;
            const f32 fade_ = (a_.m_MaxLife > 0.0f ? Rn::Clamp(a_.m_Life / a_.m_MaxLife, 0.0f, 1.0f) : 0.0f) *
                              trailScale_;
            const Emerald::Vec2 pa_ = ToEmerald(a_.m_Position);
            const Emerald::Vec2 pb_ = ToEmerald(b_.m_Position);
            const f32 width_ = std::max(1.0f, a_.m_Width);
            renderer.DrawLine(pa_, pb_, ToColor(a_.m_Color, fade_));
            const i32 extra_ = static_cast<i32>(width_ * 0.5f);
            for (i32 t_ = 1; t_ <= extra_; ++t_) {
                const f32 o_ = static_cast<f32>(t_);
                renderer.DrawLine(pa_ + Emerald::Vec2{0.0f, o_}, pb_ + Emerald::Vec2{0.0f, o_},
                                  ToColor(a_.m_Color, fade_ * 0.7f));
                renderer.DrawLine(pa_ + Emerald::Vec2{0.0f, -o_}, pb_ + Emerald::Vec2{0.0f, -o_},
                                  ToColor(a_.m_Color, fade_ * 0.7f));
            }
        }
        renderer.SetBlendMode(Emerald::BlendMode::Alpha);
    }

    void DrawAirEffects(Emerald::Renderer2D& renderer)
    {
        if (!m_Effects.Enabled())
            return;
        renderer.SetBlendMode(Emerald::BlendMode::Additive);
        for (const Rn::TimedMark& cast_ : m_Effects.Casts()) {
            const f32 fade_ = MarkFade(cast_) * RiseFxScaleAt(cast_.m_Position);
            const Emerald::Vec2 from_ = ToEmerald(cast_.m_From);
            const Emerald::Vec2 to_ = ToEmerald(cast_.m_Position);
            renderer.DrawLine(from_, to_, ToColor(cast_.m_Color, fade_));
            renderer.DrawLine(from_ + Emerald::Vec2{0.0f, 1.5f}, to_ + Emerald::Vec2{0.0f, 1.5f},
                              ToColor(cast_.m_Color, fade_ * 0.75f));
            renderer.DrawLine(from_ + Emerald::Vec2{0.0f, -1.5f}, to_ + Emerald::Vec2{0.0f, -1.5f},
                              ToColor(cast_.m_Color, fade_ * 0.75f));
        }
        for (const Rn::TimedMark& glint_ : m_Effects.Glints()) {
            const f32 fade_ = MarkFade(glint_);
            renderer.DrawCircle(ToEmerald(glint_.m_Position), glint_.m_Radius,
                                ToColor(glint_.m_Color, fade_), 16);
        }
        renderer.SetBlendMode(Emerald::BlendMode::Alpha);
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

    void DrawBossDefeat(Emerald::Renderer2D& renderer, const Rn::BossDefeatBody& body)
    {
        const Rn::BossDefeatDef* def_ = m_UnitSpriteDef.m_BossDefeats.Find(body.m_DefId);
        const auto tex_ = m_BossDefeatTex.find(body.m_DefId);
        Rn::BossDefeatPose pose_{};
        if (def_ == nullptr || tex_ == m_BossDefeatTex.end() || !tex_->second ||
            !m_UnitSprites.BossBodyPose(body, m_Campaign.GetSim().GetState().m_Tick, pose_))
            return;
        const f32 cellW_ = static_cast<f32>(def_->m_Cell.m_Width);
        const f32 cellH_ = static_cast<f32>(def_->m_Cell.m_Height);
        Emerald::Sprite sprite_ = Emerald::Sprite::FromTexture(*tex_->second)
                                      .Crop({static_cast<f32>(pose_.m_Column) * cellW_, 0.0f}, {cellW_, cellH_});
        Emerald::SpriteOptions options_{};
        const Rn::Vec2 origin_ = Rn::SpriteOriginNorm(def_->m_Cell);
        options_.Origin = {origin_.x, origin_.y};
        options_.FlipX = pose_.m_FlipX;
        options_.PixelSnap = true;
        options_.Tint = {1.0f, 1.0f, 1.0f, pose_.m_Alpha};
        renderer.DrawSprite(sprite_, ToEmerald(body.m_Position), options_);
    }

    void DrawUndeadDeath(Emerald::Renderer2D& renderer, Rn::u32 id)
    {
        const Emerald::Texture* deathTex_ = UnitSheetTexture(
            m_UnitDeathTex, m_UnitDeathGrayTex, m_UnitSprites.UndeadDeathDefId(id));
        if (deathTex_ == nullptr)
            return;
        Rn::SpritePose pose_{};
        if (!m_UnitSprites.UndeadDeathPose(id, pose_))
            return;
        const Rn::SpriteCell cell_ = m_UnitSprites.LifecycleCell(m_UnitSprites.UndeadDeathDefId(id));
        Emerald::Sprite sprite_ = Emerald::Sprite::FromTexture(*deathTex_)
                                      .Crop({0.0f, 0.0f}, {static_cast<f32>(cell_.m_Width),
                                                           static_cast<f32>(cell_.m_Height)});
        Emerald::SpriteOptions options_{};
        options_.Scale = {1.0f, 1.0f};
        const Rn::Vec2 origin_ = Rn::SpriteOriginNorm(cell_);
        options_.Origin = {origin_.x, origin_.y};
        options_.PixelSnap = true;
        renderer.DrawSprite(sprite_, ToEmerald(m_UnitSprites.UndeadDeathPosition(id)), options_);
    }

    void DrawCorpse(Emerald::Renderer2D& renderer, const Rn::Corpse& corpse, bool highlight,
                    const Rn::Catalog& catalog)
    {
        const Emerald::Vec2 p_ = ToEmerald(corpse.m_Position);
        if (m_Effects.CorpseGlow(corpse.m_Id)) {
            const Rn::DeathFxDef& death_ = m_Effects.Def().m_Death;
            renderer.DrawCircle(p_, death_.m_GlowRadius, ToColor(death_.m_CorpseColor, death_.m_CorpseGlow),
                                20);
            renderer.DrawCircle(p_, death_.m_GlowInnerRadius,
                                ToColor(death_.m_CorpseColor, death_.m_CorpseGlow * 0.7f), 16);
        }
        const Emerald::Vec4 fill_ =
            Paint(highlight ? Emerald::Vec4{0.62f, 0.70f, 0.48f, 0.95f}
                            : Emerald::Vec4{0.42f, 0.40f, 0.36f, 0.95f});
        const Emerald::Vec4 edge_ =
            Paint(highlight ? Emerald::Vec4{0.85f, 0.95f, 0.55f, 1.0f}
                            : Emerald::Vec4{0.22f, 0.20f, 0.18f, 1.0f});
        const Rn::UnitDef* raised_ = catalog.FindUnit(corpse.m_RaisesTo);
        const Rn::UnitRole role_ = raised_ != nullptr ? raised_->m_Role : Rn::UnitRole::Infantry;
        Rn::SpritePose corpsePose_{};
        const Emerald::Texture* deathTex_ =
            UnitSheetTexture(m_UnitDeathTex, m_UnitDeathGrayTex, corpse.m_SourceUnit);
        if (m_UnitSprites.CorpsePose(corpse, m_Campaign.GetSim().GetState().m_Tick, corpsePose_) &&
            deathTex_ != nullptr) {
            const Rn::SpriteCell cell_ = m_UnitSprites.LifecycleCell(corpse.m_SourceUnit);
            const f32 cellW_ = static_cast<f32>(cell_.m_Width);
            const f32 cellH_ = static_cast<f32>(cell_.m_Height);
            Emerald::Sprite sprite_ = Emerald::Sprite::FromTexture(*deathTex_)
                                          .Crop({static_cast<f32>(corpsePose_.m_Column) * cellW_, 0.0f},
                                                {cellW_, cellH_});
            Emerald::SpriteOptions options_{};
            options_.Scale = {1.0f, 1.0f};
            const Rn::Vec2 origin_ = Rn::SpriteOriginNorm(cell_);
            options_.Origin = {origin_.x, origin_.y};
            options_.PixelSnap = true;
            renderer.DrawSprite(sprite_, p_, options_);
        } else {
            renderer.FillRect(p_ + Emerald::Vec2{-18.0f, -8.0f}, {36.0f, 16.0f}, fill_);
            renderer.FillRect(p_ + Emerald::Vec2{-8.0f, -14.0f}, {16.0f, 10.0f}, fill_);
            renderer.DrawRect(p_ + Emerald::Vec2{-18.0f, -8.0f}, {36.0f, 16.0f}, edge_);
            renderer.DrawCircle(p_ + Emerald::Vec2{0.0f, -10.0f}, 7.0f, edge_, 12);
            DrawRoleMark(renderer, p_ + Emerald::Vec2{0.0f, 2.0f}, role_, edge_, 1.0f);
        }
        if (highlight) {
            const char* label_ = role_ == Rn::UnitRole::Archer           ? "ARCHER"
                                 : role_ == Rn::UnitRole::Shieldbearer ? "SHIELD"
                                                                      : "INFANTRY";
            Emerald::DrawDebugText(renderer, p_ + Emerald::Vec2{-22.0f, 14.0f}, label_,
                                   Paint({0.90f, 0.95f, 0.62f, 1.0f}), 1);
        }
    }

    void DrawUnit(Emerald::Renderer2D& renderer, const Rn::Unit& unit)
    {
        // The fallen necromancer is a retained body only: no marker or health bar.
        if (unit.m_Faction == Rn::Faction::Player && !unit.m_Alive) {
            if (m_Sprite.ShowsUnit(unit))
                DrawPlayerSprite(renderer, unit, 0.0f);
            return;
        }
        const f32 scale_ = 1.55f;
        const f32 r_ = unit.m_Radius * scale_;
        Emerald::Vec4 fill_ = Paint({0.8f, 0.8f, 0.8f, 1.0f});
        Emerald::Vec4 edge_ = Paint({0.1f, 0.1f, 0.1f, 1.0f});
        if (unit.m_Faction == Rn::Faction::Player) {
            fill_ = Paint({0.86f, 0.62f, 0.38f, 1.0f});
            edge_ = Paint({0.35f, 0.20f, 0.10f, 1.0f});
        } else if (unit.m_Faction == Rn::Faction::Enemy) {
            fill_ = Paint({0.78f, 0.28f, 0.22f, 1.0f});
            edge_ = Paint({0.85f, 0.70f, 0.28f, 1.0f});
        } else {
            fill_ = Paint({0.32f, 0.78f, 0.58f, 1.0f});
            edge_ = Paint({0.55f, 0.95f, 0.78f, 1.0f});
        }
        if (unit.m_State == Rn::UnitState::Rising)
            fill_.w = 0.55f;
        const f32 hit_ = m_Effects.HitFlash(unit.m_Id);
        const f32 rise_ = m_Effects.RaiseFlash(unit.m_Id);
        if (hit_ > 0.0f) {
            const Rn::FxColor flash_ = m_Effects.HitFlashColor(unit.m_Id);
            fill_.x = fill_.x + (flash_.m_R - fill_.x) * hit_;
            fill_.y = fill_.y + (flash_.m_G - fill_.y) * hit_;
            fill_.z = fill_.z + (flash_.m_B - fill_.z) * hit_;
        }
        if (rise_ > 0.0f) {
            fill_.x = fill_.x + (1.0f - fill_.x) * rise_;
            fill_.y = fill_.y + (1.0f - fill_.y) * rise_;
            fill_.z = fill_.z + (0.92f - fill_.z) * rise_;
        }

        const Emerald::Vec2 p_ = ToEmerald(unit.m_Position);
        const Rn::UnitSpriteDef* spriteDef_ = m_UnitSpriteDef.Find(unit.m_DefId);
        if (unit.m_Faction == Rn::Faction::Player) {
            DrawPlayerSprite(renderer, unit, hit_);
        } else if (spriteDef_ != nullptr) {
            DrawInfantrySprite(renderer, unit, *spriteDef_, hit_);
        } else {
            if (unit.m_Faction == Rn::Faction::Ally)
                DrawAllyRing(renderer, unit);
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
            if (unit.m_State == Rn::UnitState::Windup)
                DrawWindupRing(renderer, unit);
        }

        const bool showBar_ = unit.m_Faction == Rn::Faction::Player ||
                              m_UnitSprites.ShowHealthBar(unit.m_Health, unit.m_MaxHealth);
        if (!showBar_)
            return;
        const f32 hp_ = unit.m_MaxHealth > 0
                            ? static_cast<f32>(unit.m_Health) / static_cast<f32>(unit.m_MaxHealth)
                            : 0.0f;
        f32 meterY_ = p_.y - r_ - 14.0f;
        f32 meterW_ = 32.0f;
        f32 meterH_ = 5.0f;
        if (unit.m_Faction == Rn::Faction::Player) {
            meterY_ = Rn::HealthBarY(p_.y, m_SpriteDef.m_CharacterHeight, m_SpriteDef.m_HealthBarPad,
                                     m_SpriteDef.m_Scale);
        } else {
            meterW_ = static_cast<f32>(m_UnitSpriteDef.m_HealthBarWidth);
            meterH_ = static_cast<f32>(m_UnitSpriteDef.m_HealthBarHeight);
            if (spriteDef_ != nullptr) {
                meterY_ = Rn::HealthBarY(p_.y, spriteDef_->m_CharacterHeight,
                                         m_UnitSpriteDef.m_HealthBarPad, m_UnitSpriteDef.m_Scale);
            }
        }
        renderer.DrawMeter(Emerald::Vec2{p_.x - meterW_ * 0.5f, meterY_}, {meterW_, meterH_}, hp_,
                           Paint(fill_));
    }

    [[nodiscard]] f32 RiseFxScale(const Rn::Unit& unit) const
    {
        if (unit.m_State != Rn::UnitState::Rising)
            return 1.0f;
        return m_UnitSprites.Rise(unit, m_Catalog.m_Combat.m_Raise.m_RiseTicks).m_FxScale;
    }

    [[nodiscard]] f32 RiseFxScaleAt(const Rn::Vec2& position) const
    {
        for (const Rn::Unit& unit_ : m_Campaign.GetSim().GetState().m_Units) {
            if (!unit_.m_Alive || unit_.m_State != Rn::UnitState::Rising)
                continue;
            if (Rn::Distance(unit_.m_Position, position) <= unit_.m_Radius + 28.0f)
                return RiseFxScale(unit_);
        }
        return 1.0f;
    }

    void DrawAllyRing(Emerald::Renderer2D& renderer, const Rn::Unit& unit)
    {
        const Rn::UnitRingDef& ring_ = m_UnitSpriteDef.m_AllyRing;
        const f32 radius_ = unit.m_Radius * ring_.m_RadiusScale + ring_.m_RadiusPad;
        renderer.DrawCircle(ToEmerald(unit.m_Position), radius_,
                            Paint({ring_.m_Color.m_R, ring_.m_Color.m_G, ring_.m_Color.m_B, ring_.m_Color.m_A}),
                            18);
    }

    void DrawWindupRing(Emerald::Renderer2D& renderer, const Rn::Unit& unit)
    {
        const Rn::UnitRingDef& ring_ = m_UnitSpriteDef.m_WindupRing;
        const f32 t_ = unit.m_WindupDuration > 0
                           ? 1.0f - static_cast<f32>(unit.m_WindupTicks) /
                                        static_cast<f32>(unit.m_WindupDuration)
                           : 1.0f;
        const f32 radius_ = unit.m_Radius * ring_.m_RadiusScale + ring_.m_RadiusPad + t_ * ring_.m_RadiusGrow;
        renderer.DrawCircle(ToEmerald(unit.m_Position), radius_,
                            Paint({ring_.m_Color.m_R, ring_.m_Color.m_G, ring_.m_Color.m_B, ring_.m_Color.m_A}),
                            16);
    }

    void DrawInfantrySprite(Emerald::Renderer2D& renderer, const Rn::Unit& unit,
                            const Rn::UnitSpriteDef& spriteDef, f32 hit)
    {
        Rn::SpritePose pose_ = m_UnitSprites.Pose(unit.m_Id);
        const Emerald::Texture* texture_ = nullptr;
        const bool lifecycleRise_ =
            m_UnitSprites.RaisePose(unit, m_Catalog.m_Combat.m_Raise.m_RiseTicks, pose_);
        const Rn::SpriteCell cell_ = m_UnitSpriteDef.CellFor(spriteDef, pose_.m_Sheet);
        if (lifecycleRise_) {
            texture_ = UnitSheetTexture(m_UnitRaiseTex, m_UnitRaiseGrayTex, spriteDef.m_Id);
        } else if (pose_.m_Sheet == Rn::SpriteSheet::Sweep) {
            const auto sweepIt_ = m_UnitSweepTex.find(spriteDef.m_Id);
            texture_ = sweepIt_ != m_UnitSweepTex.end() && sweepIt_->second ? &*sweepIt_->second : nullptr;
        } else if (pose_.m_Sheet == Rn::SpriteSheet::Severance) {
            const auto severanceIt_ = m_UnitSeveranceTex.find(spriteDef.m_Id);
            texture_ = severanceIt_ != m_UnitSeveranceTex.end() && severanceIt_->second
                           ? &*severanceIt_->second
                           : nullptr;
        } else if (pose_.m_Sheet == Rn::SpriteSheet::GroundCast) {
            const auto castIt_ = m_UnitGroundCastTex.find(spriteDef.m_Id);
            texture_ = castIt_ != m_UnitGroundCastTex.end() && castIt_->second ? &*castIt_->second : nullptr;
        } else if (pose_.m_Sheet == Rn::SpriteSheet::Attack) {
            texture_ = UnitSheetTexture(m_UnitAttackTex, m_UnitAttackGrayTex, spriteDef.m_Id);
        } else if (pose_.m_Sheet == Rn::SpriteSheet::Walk) {
            texture_ = UnitSheetTexture(m_UnitWalkTex, m_UnitWalkGrayTex, spriteDef.m_Id);
        } else {
            texture_ = UnitSheetTexture(m_UnitTex, m_UnitGrayTex, spriteDef.m_Id);
        }
        if (texture_ == nullptr)
            return;
        const f32 cellW_ = static_cast<f32>(cell_.m_Width);
        const f32 cellH_ = static_cast<f32>(cell_.m_Height);
        const Rn::RisePresentation rise_ =
            m_UnitSprites.Rise(unit, m_Catalog.m_Combat.m_Raise.m_RiseTicks);
        f32 visible_ = cellH_;
        f32 cropY_ = 0.0f;
        if (rise_.m_Active && !lifecycleRise_) {
            visible_ = std::max(1.0f, std::floor(rise_.m_Reveal * cellH_ + 0.5f));
            if (visible_ > cellH_)
                visible_ = cellH_;
            cropY_ = cellH_ - visible_;
        }
        Emerald::Sprite sprite_ = Emerald::Sprite::FromTexture(*texture_).Crop(
            {static_cast<f32>(pose_.m_Column) * cellW_,
             static_cast<f32>(pose_.m_Row) * cellH_ + cropY_},
            {cellW_, visible_});
        Emerald::SpriteOptions options_{};
        const f32 scale_ = static_cast<f32>(cell_.m_Scale);
        options_.Scale = {scale_, scale_};
        const Rn::Vec2 origin_ = Rn::SpriteOriginNorm(cell_);
        options_.Origin = {origin_.x, visible_ > 0.0f ? (visible_ - 1.0f) / visible_ : 1.0f};
        if (!rise_.m_Active || lifecycleRise_)
            options_.Origin = {origin_.x, origin_.y};
        options_.FlipX = pose_.m_FlipX;
        options_.PixelSnap = true;
        options_.Tint = {1.0f, 1.0f, 1.0f, lifecycleRise_ ? 1.0f : rise_.m_Alpha};
        const Emerald::Vec2 foot_ = ToEmerald(unit.m_Position);
        if (unit.m_Faction == Rn::Faction::Ally) {
            if (unit.m_DefId == "undead_infantry" && m_UnitSpriteDef.m_UndeadTint.m_Enabled) {
                const Rn::UnitTintDef& tint_ = m_UnitSpriteDef.m_UndeadTint;
                renderer.DrawCircle(foot_, tint_.m_Radius,
                                    Paint({tint_.m_Color.m_R, tint_.m_Color.m_G, tint_.m_Color.m_B,
                                           tint_.m_Color.m_A}),
                                    16);
            }
            DrawAllyRing(renderer, unit);
        }
        renderer.DrawSprite(sprite_, foot_, options_);
        if (hit > 0.0f) {
            const Rn::FxColor flash_ = m_Effects.HitFlashColor(unit.m_Id);
            Emerald::SpriteOptions flashOpts_ = options_;
            flashOpts_.Tint = Paint({flash_.m_R, flash_.m_G, flash_.m_B, hit * rise_.m_Alpha});
            renderer.SetBlendMode(Emerald::BlendMode::Additive);
            renderer.DrawSprite(sprite_, foot_, flashOpts_);
            renderer.SetBlendMode(Emerald::BlendMode::Alpha);
        }
        if (unit.m_State == Rn::UnitState::Windup)
            DrawWindupRing(renderer, unit);
    }

    void DrawPlayerSprite(Emerald::Renderer2D& renderer, const Rn::Unit& unit, f32 hit)
    {
        const Rn::SpritePose pose_ = m_Sprite.Pose();
        const Emerald::Texture* texture_ = nullptr;
        if (pose_.m_Sheet == Rn::SpriteSheet::Hit)
            texture_ = (m_Grayscale && m_HitGrayTex) ? &*m_HitGrayTex
                                                    : (m_HitTex ? &*m_HitTex : nullptr);
        else if (pose_.m_Sheet == Rn::SpriteSheet::Death)
            texture_ = (m_Grayscale && m_DeathGrayTex) ? &*m_DeathGrayTex
                                                      : (m_DeathTex ? &*m_DeathTex : nullptr);
        else if (pose_.m_Sheet == Rn::SpriteSheet::Walk)
            texture_ = (m_Grayscale && m_WalkGrayTex) ? &*m_WalkGrayTex
                                                     : (m_WalkTex ? &*m_WalkTex : nullptr);
        else if (pose_.m_Sheet == Rn::SpriteSheet::Cast)
            texture_ = (m_Grayscale && m_CastGrayTex) ? &*m_CastGrayTex
                                                     : (m_CastTex ? &*m_CastTex : nullptr);
        else
            texture_ = (m_Grayscale && m_IdleGrayTex) ? &*m_IdleGrayTex
                                                     : (m_IdleTex ? &*m_IdleTex : nullptr);
        if (texture_ == nullptr)
            return;
        const f32 cellW_ = static_cast<f32>(m_SpriteDef.m_CellWidth);
        const f32 cellH_ = static_cast<f32>(m_SpriteDef.m_CellHeight);
        Emerald::Sprite sprite_ = Emerald::Sprite::FromTexture(*texture_).Crop(
            {static_cast<f32>(pose_.m_Column) * cellW_, static_cast<f32>(pose_.m_Row) * cellH_},
            {cellW_, cellH_});
        Emerald::SpriteOptions options_{};
        const f32 scale_ = static_cast<f32>(m_SpriteDef.m_Scale);
        options_.Scale = {scale_, scale_};
        const Rn::Vec2 origin_ = Rn::SpriteOriginNorm(m_Sprite.PoseCell());
        options_.Origin = {origin_.x, origin_.y};
        options_.FlipX = pose_.m_FlipX;
        options_.PixelSnap = true;
        const Rn::Vec2 position_ = m_Sprite.Dead() ? m_Sprite.Foot() : unit.m_Position;
        if (m_SpriteDef.m_Marker.m_Enabled && !m_Sprite.Dead()) {
            const Rn::PlayerMarkerDef& marker_ = m_SpriteDef.m_Marker;
            f32 alpha_ = marker_.m_Color.m_A;
            if (m_Effects.Reduce())
                alpha_ *= marker_.m_ReduceAlpha;
            renderer.DrawCircle(ToEmerald(unit.m_Position), marker_.m_Radius * scale_,
                                Paint({marker_.m_Color.m_R, marker_.m_Color.m_G, marker_.m_Color.m_B, alpha_}),
                                20);
        }
        renderer.DrawSprite(sprite_, ToEmerald(position_), options_);
        if (hit > 0.0f && !m_Sprite.Dead()) {
            const Rn::FxColor flash_ = m_Effects.HitFlashColor(unit.m_Id);
            Emerald::SpriteOptions flashOpts_ = options_;
            flashOpts_.Tint = Paint({flash_.m_R, flash_.m_G, flash_.m_B, hit});
            renderer.SetBlendMode(Emerald::BlendMode::Additive);
            renderer.DrawSprite(sprite_, ToEmerald(position_), flashOpts_);
            renderer.SetBlendMode(Emerald::BlendMode::Alpha);
        }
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
            renderer.DrawCircle(ToEmerald(player_->m_Position), player_->m_Radius,
                                {0.95f, 0.85f, 0.35f, 0.8f}, 16);
            renderer.DrawCircle(ToEmerald(m_Sprite.Foot()), 2.0f, {0.95f, 0.95f, 0.40f, 1.0f}, 8);
            renderer.DrawCircle(ToEmerald(m_Sprite.Palm()), 2.5f, {0.45f, 0.95f, 0.85f, 1.0f}, 8);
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
            renderer.DrawCircle(ToEmerald(unit_.m_Position), unit_.m_Radius,
                                {0.95f, 0.85f, 0.35f, 0.55f}, 16);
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
        for (const Rn::TerrainProp& prop_ : m_TerrainMap.m_Props) {
            if (!prop_.m_Solid)
                continue;
            const Rn::TerrainCollision footprint_ = Rn::PropWorldFootprint(prop_);
            renderer.DrawRect({footprint_.m_X, footprint_.m_Y}, {footprint_.m_W, footprint_.m_H},
                              {0.95f, 0.35f, 0.25f, 0.95f});
        }
        if (!g_TerrainCollision) {
            // Collision is off in normal play: show the non-solid candidate footprints faintly.
            for (const Rn::TerrainProp& prop_ : m_TerrainMap.m_Props) {
                if (prop_.m_Solid)
                    continue;
                const Rn::TerrainCollision footprint_ = Rn::PropWorldFootprint(prop_);
                renderer.DrawRect({footprint_.m_X, footprint_.m_Y}, {footprint_.m_W, footprint_.m_H},
                                  {0.55f, 0.55f, 0.60f, 0.45f});
            }
        }
        for (const Rn::TerrainProp& prop_ : m_TerrainMap.m_Props) {
            renderer.DrawLine({prop_.m_Left, prop_.m_BaseLine},
                              {prop_.m_Left + prop_.m_Width, prop_.m_BaseLine},
                              {0.95f, 0.85f, 0.25f, 0.9f});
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
        const Rn::HudJuice& juice_ = m_Effects.Hud();
        const bool jitter_ = m_ShakeOn && !m_ReduceFx;
        const f32 shake_ =
            jitter_ ? juice_.m_HealthShake * m_Effects.Def().m_Hud.m_HealthShake * m_Effects.HudPulseScale()
                    : 0.0f;
        const f32 hx_ = 28.0f + ((state_.m_Tick & 1) != 0 ? shake_ : -shake_);

        if (m_Effects.Enabled() && m_Effects.AmbientEnabled()) {
            const f32 vig_ = m_Effects.Def().m_Ambient.m_Vignette;
            const f32 w_ = static_cast<f32>(pixels.x);
            const f32 h_ = static_cast<f32>(pixels.y);
            renderer.FillRect({0.0f, 0.0f}, {w_, 36.0f}, {0.02f, 0.02f, 0.02f, vig_});
            renderer.FillRect({0.0f, h_ - 36.0f}, {w_, 36.0f}, {0.02f, 0.02f, 0.02f, vig_});
            renderer.FillRect({0.0f, 0.0f}, {36.0f, h_}, {0.02f, 0.02f, 0.02f, vig_});
            renderer.FillRect({w_ - 36.0f, 0.0f}, {36.0f, h_}, {0.02f, 0.02f, 0.02f, vig_});
        }

        renderer.FillPanel({16.0f, 16.0f}, {340.0f, 168.0f}, {0.07f, 0.08f, 0.07f, 0.82f},
                           {0.35f, 0.40f, 0.32f, 1.0f});
        Emerald::DrawDebugText(renderer, {28.0f, 26.0f}, "HEALTH", {0.90f, 0.86f, 0.74f, 1.0f}, 2);
        Emerald::Vec4 hpColor_{0.82f, 0.32f, 0.28f, 1.0f};
        if (juice_.m_HealthFlash > 0.0f) {
            const f32 flash_ = juice_.m_HealthFlash * m_Effects.HudPulseScale();
            hpColor_ = {0.82f + 0.16f * flash_, 0.32f - 0.10f * flash_, 0.28f - 0.10f * flash_, 1.0f};
        }
        renderer.DrawMeter({hx_, 48.0f}, {180.0f, 14.0f}, hp_, hpColor_);

        const std::string slots_ = "SLOTS " + std::to_string(state_.m_BindingUsed) + "/" +
                                   std::to_string(state_.m_BindingMax);
        Emerald::Vec4 slotColor_{0.70f, 0.90f, 0.74f, 1.0f};
        if (juice_.m_SlotPulse > 0.0f) {
            const f32 pulse_ = juice_.m_SlotPulse * m_Effects.HudPulseScale();
            slotColor_ = {0.70f + 0.16f * pulse_, 0.90f + 0.10f * pulse_, 0.74f + 0.04f * pulse_, 1.0f};
        }
        Emerald::DrawDebugText(renderer, {28.0f, 70.0f}, slots_, slotColor_, 2);
        const std::string undead_ =
            "UNDEAD " + std::to_string(sim_.CountLiving(Rn::Faction::Ally));
        Emerald::DrawDebugText(renderer, {200.0f, 70.0f}, undead_, {0.70f, 0.90f, 0.74f, 1.0f}, 2);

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
                raiseText_ = "ARMY AT CAPACITY";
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
        const i32 stripLines_ = m_ShowControls ? 3 : 0;
        const f32 stripTop_ =
            static_cast<f32>(pixels.y) - margin_ - static_cast<f32>(stripLines_) * lineH_;
        const bool deathPlaying_ = state_.m_Phase == Rn::BattlePhase::Defeat && m_Sprite.Dead() &&
                                   !m_Sprite.DefeatScreenReady();
        if (state_.m_FeedbackTicks > 0 && !deathPlaying_) {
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
            Emerald::DrawDebugText(renderer, {16.0f, stripTop_ + lineH_ * 2.0f},
                                   "F5 SHOT  F6 SHAKE  F7 REDUCE FX  F8 AMBIENT",
                                   {0.90f, 0.92f, 0.84f, 1.0f}, 2);
        }

        if (m_Paused) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 40.0f, 40.0f},
                                   "PAUSED", {1.0f, 1.0f, 1.0f, 1.0f}, 3);
            Rn::DrawTutorialPause(renderer, pixels, m_Tutorial);
        }
        if (!m_Paused)
            Rn::DrawTutorialPrompt(renderer, pixels, m_Tutorial.View(), m_TutorialDef.m_Panel);
        Rn::DrawCapacityIncrease(renderer, pixels, m_CapacityText_, m_CapacityTicks, m_CapacityDuration);
        const f32 banner_ = m_Effects.Enabled() ? juice_.m_BannerFade : 1.0f;
        if (state_.m_Phase == Rn::BattlePhase::Victory) {
            const char* title_ = m_Campaign.CampaignComplete() ? "CAMPAIGN COMPLETE" : "VICTORY";
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 90.0f, 48.0f}, title_,
                                   {0.55f, 0.95f, 0.62f, banner_}, 3);
            if (!m_Campaign.CampaignComplete()) {
                Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 120.0f, 78.0f},
                                       "ENTER CONTINUE   F RELEASE", {0.85f, 0.92f, 0.70f, banner_}, 2);
            }
        }
        if (state_.m_Phase == Rn::BattlePhase::Defeat && !deathPlaying_) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 70.0f, 48.0f},
                                   "DEFEAT", {0.95f, 0.40f, 0.32f, banner_}, 3);
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 70.0f, 78.0f},
                                   "R RETRY", {0.95f, 0.70f, 0.55f, banner_}, 2);
        }

        if (m_ToastTicks > 0) {
            Emerald::DrawDebugText(renderer, {static_cast<f32>(pixels.x) * 0.5f - 70.0f, 108.0f},
                                   m_Toast, {0.92f, 0.94f, 0.82f, 1.0f}, 2);
        }

        if (m_Debug) {
            const std::string line_ =
                "TICK " + std::to_string(state_.m_Tick) + "  HASH " + std::to_string(sim_.Hash()) +
                "  ENEMY " + std::to_string(sim_.CountLiving(Rn::Faction::Enemy)) + "  ALLY " +
                std::to_string(sim_.CountLiving(Rn::Faction::Ally)) + "  FX " +
                std::to_string(m_Effects.LiveParticles()) + "/" +
                std::to_string(m_Effects.ParticleCap());
            Emerald::DrawDebugText(renderer, {16.0f, 220.0f}, line_, {0.75f, 0.80f, 0.78f, 1.0f}, 1);
        }
    }

    Rn::Catalog m_Catalog;
    Rn::Campaign m_Campaign;
    Rn::TutorialDef m_TutorialDef;
    Rn::TutorialDirector m_Tutorial;
    std::string m_CapacityText_;
    i32 m_CapacityTicks = 0;
    i32 m_CapacityDuration = 1;
    Rn::EffectsDef m_EffectsDef;
    Rn::Effects m_Effects;
    Rn::PlayerSpriteDef m_SpriteDef;
    Rn::PlayerSprite m_Sprite;
    Rn::UnitSpriteAtlasDef m_UnitSpriteDef;
    Rn::UnitSprites m_UnitSprites;
    Emerald::AssetHandle<Emerald::Texture> m_IdleTex;
    Emerald::AssetHandle<Emerald::Texture> m_WalkTex;
    Emerald::AssetHandle<Emerald::Texture> m_CastTex;
    Emerald::AssetHandle<Emerald::Texture> m_HitTex;
    Emerald::AssetHandle<Emerald::Texture> m_DeathTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitWalkTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitAttackTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_ArrowTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitSweepTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitGroundCastTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitSeveranceTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitDeathTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_UnitRaiseTex;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_BossDefeatTex;
    std::unordered_map<std::string, std::optional<Emerald::Texture>> m_UnitGrayTex;
    std::unordered_map<std::string, std::optional<Emerald::Texture>> m_UnitWalkGrayTex;
    std::unordered_map<std::string, std::optional<Emerald::Texture>> m_UnitAttackGrayTex;
    std::unordered_map<std::string, std::optional<Emerald::Texture>> m_UnitDeathGrayTex;
    std::unordered_map<std::string, std::optional<Emerald::Texture>> m_UnitRaiseGrayTex;
    Emerald::AssetHandle<Emerald::Texture> m_TerrainTex;
    std::optional<Emerald::Texture> m_FloorTex;
    std::optional<Emerald::Texture> m_FloorGrayTex;
    std::optional<Emerald::Texture> m_IdleGrayTex;
    std::optional<Emerald::Texture> m_WalkGrayTex;
    std::optional<Emerald::Texture> m_CastGrayTex;
    std::optional<Emerald::Texture> m_HitGrayTex;
    std::optional<Emerald::Texture> m_DeathGrayTex;
    std::optional<Emerald::Texture> m_TerrainGrayTex;
    std::string m_LoadedTerrain;
    Rn::TerrainAtlas m_TerrainAtlas;
    Rn::TerrainMap m_TerrainMap;
    std::vector<Rn::DrawItem> m_DrawItems;
    Emerald::Camera2D m_Camera{{1280.0f, 720.0f}};
    Rn::Vec2 m_Aim{640.0f, 360.0f};
    bool m_Paused = false;
    bool m_Debug = false;
    bool m_ShowControls = true;
    bool m_ShakeOn = true;
    bool m_ReduceFx = false;
    bool m_Grayscale = false;
    bool m_HideHud = false;
    bool m_AmbientOn = true;
    CaptureStage m_Stage = CaptureStage::None;
    std::string m_ShotPath;
    i32 m_StageTick = 0;
    i32 m_StageShotAt = -1;
    bool m_StageRaised = false;
    bool m_StageHeld = false;
    Rn::Vec2 m_StageHoldCrown{};
    Rn::Vec2 m_StageHoldUndead{};
    u32 m_StageNorthFoe = 0;
    std::unordered_map<u32, Rn::Vec2> m_StagePositions;
    u32 m_StageSweepCommander = 0;
    u32 m_StageSweepTarget = 0;
    f32 m_StageSweepScore = -2.0f;
    u32 m_StageGroundCaster = 0;
    u32 m_StageSeveranceCaster = 0;
    u32 m_StageSeveranceTarget = 0;
    u32 m_StageGroundTarget = 0;
    f32 m_StagePreviewSpeed = 0.0f;
    u32 m_StageUnit = 0;
    u32 m_StageShield = 0;
    i32 m_StageRiseAt = -1;
    bool m_StageReleased = false;
    bool m_StageShotDone = false;
    bool m_StageWaitBanner = false;
    i32 m_QuitAfterShot = 0;
    f32 m_LastTrauma = 0.0f;
    std::string m_Toast;
    i32 m_ToastTicks = 0;
};

} // namespace

int main(int argc, char** argv)
{
    for (int i_ = 1; i_ < argc; ++i_) {
        if (std::strcmp(argv[i_], "--stage") == 0 && i_ + 1 < argc) {
            const char* name_ = argv[++i_];
            if (std::strcmp(name_, "raise") == 0)
                g_Stage = CaptureStage::Raise;
            else if (std::strcmp(name_, "raisev2") == 0)
                g_Stage = CaptureStage::RaiseV2;
            else if (std::strcmp(name_, "battle") == 0)
                g_Stage = CaptureStage::Battle;
            else if (std::strcmp(name_, "release") == 0)
                g_Stage = CaptureStage::Release;
            else if (std::strcmp(name_, "player") == 0)
                g_Stage = CaptureStage::Player;
            else if (std::strcmp(name_, "infantry") == 0)
                g_Stage = CaptureStage::Infantry;
            else if (std::strcmp(name_, "infantrywalk") == 0)
                g_Stage = CaptureStage::InfantryWalk;
            else if (std::strcmp(name_, "archerwalk") == 0)
                g_Stage = CaptureStage::ArcherWalk;
            else if (std::strcmp(name_, "infantrymelee") == 0)
                g_Stage = CaptureStage::InfantryMelee;
            else if (std::strcmp(name_, "archer") == 0)
                g_Stage = CaptureStage::Archer;
            else if (std::strcmp(name_, "lifecycle") == 0)
                g_Stage = CaptureStage::Lifecycle;
            else if (std::strcmp(name_, "shieldbearer") == 0)
                g_Stage = CaptureStage::Shieldbearer;
            else if (std::strcmp(name_, "shieldbearerwalk") == 0)
                g_Stage = CaptureStage::ShieldbearerWalk;
            else if (std::strcmp(name_, "shieldbearermelee") == 0)
                g_Stage = CaptureStage::ShieldbearerMelee;
            else if (std::strcmp(name_, "shieldbearerlife") == 0)
                g_Stage = CaptureStage::ShieldbearerLife;
            else if (std::strcmp(name_, "archerlife") == 0)
                g_Stage = CaptureStage::ArcherLife;
            else if (std::strcmp(name_, "commander") == 0)
                g_Stage = CaptureStage::Commander;
            else if (std::strcmp(name_, "sort") == 0)
                g_Stage = CaptureStage::Sort;
            else if (std::strcmp(name_, "markers") == 0)
                g_Stage = CaptureStage::Markers;
            else if (std::strcmp(name_, "map") == 0)
                g_Stage = CaptureStage::Map;
            else if (std::strcmp(name_, "raisenearprop") == 0)
                g_Stage = CaptureStage::RaiseNearProp;
            else if (std::strcmp(name_, "tutorial") == 0)
                g_Stage = CaptureStage::Tutorial;
            else if (std::strcmp(name_, "capacity") == 0)
                g_Stage = CaptureStage::Capacity;
        } else if (std::strcmp(argv[i_], "--melee") == 0 && i_ + 1 < argc) {
            const char* name_ = argv[++i_];
            if (std::strcmp(name_, "repeat") == 0)
                g_Melee = CaptureMelee::Repeat;
            else if (std::strcmp(name_, "invuln") == 0)
                g_Melee = CaptureMelee::Invuln;
            else if (std::strcmp(name_, "interrupt") == 0)
                g_Melee = CaptureMelee::Interrupt;
            else if (std::strcmp(name_, "crowd") == 0)
                g_Melee = CaptureMelee::Crowd;
            else if (std::strcmp(name_, "west") == 0)
                g_Melee = CaptureMelee::West;
            else
                g_Melee = CaptureMelee::First;
        } else if (std::strcmp(argv[i_], "--pose") == 0 && i_ + 1 < argc) {
            const char* name_ = argv[++i_];
            if (std::strcmp(name_, "cast") == 0)
                g_Pose = CapturePose::Cast;
            else if (std::strcmp(name_, "hit") == 0)
                g_Pose = CapturePose::Hit;
            else if (std::strcmp(name_, "death") == 0)
                g_Pose = CapturePose::Death;
            else
                g_Pose = CapturePose::Walk;
        } else if (std::strcmp(argv[i_], "--facing") == 0 && i_ + 1 < argc) {
            const char* name_ = argv[++i_];
            g_FacingSpecified = true;
            if (std::strcmp(name_, "s") == 0 || std::strcmp(name_, "south") == 0)
                g_Facing = CaptureFacing::South;
            else if (std::strcmp(name_, "n") == 0 || std::strcmp(name_, "north") == 0)
                g_Facing = CaptureFacing::North;
            else if (std::strcmp(name_, "w") == 0 || std::strcmp(name_, "west") == 0)
                g_Facing = CaptureFacing::West;
            else
                g_Facing = CaptureFacing::East;
        } else if (std::strcmp(argv[i_], "--life") == 0 && i_ + 1 < argc) {
            g_LifeShot = argv[++i_];
        } else if (std::strcmp(argv[i_], "--risetick") == 0 && i_ + 1 < argc) {
            g_RiseShotTicks = std::atoi(argv[++i_]);
        } else if (std::strcmp(argv[i_], "--shot") == 0 && i_ + 1 < argc) {
            g_ShotPath = argv[++i_];
        } else if (std::strcmp(argv[i_], "--shot-tick") == 0 && i_ + 1 < argc) {
            g_ShotTick = std::atoi(argv[++i_]);
        } else if (std::strcmp(argv[i_], "--reduce") == 0 ||
                   std::strcmp(argv[i_], "--reduce-fx") == 0) {
            g_ReduceFx = true;
        } else if (std::strcmp(argv[i_], "--hold") == 0) {
            g_HoldStage = true;
        } else if (std::strcmp(argv[i_], "--grayscale") == 0) {
            g_Grayscale = true;
        } else if (std::strcmp(argv[i_], "--hide-hud") == 0) {
            g_HideHud = true;
        } else if (std::strcmp(argv[i_], "--terrain-collision") == 0) {
            g_TerrainCollision = true;
        }
    }

    Emerald::ApplicationSpec spec_;
    spec_.Window.Title = "The Reluctant Necromancer";
    spec_.Window.Width = kWindowWidth;
    spec_.Window.Height = kWindowHeight;
    spec_.ClearColor = {0.07f, 0.08f, 0.07f, 1.0f};
    spec_.FixedUpdateRate = 60.0;
    spec_.ShaderFormats = Emerald::ShaderFormatFromMask(EMERALD_SHADER_FORMATS);
    spec_.Args = {argv, static_cast<Rn::usize>(argc)};
    return Game{spec_}.Run();
}
