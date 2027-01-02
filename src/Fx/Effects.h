#pragma once

#include "Sim/Sim.h"

#include <unordered_map>
#include <string>
#include <vector>

namespace Rn {

struct FxColor {
    f32 m_R = 1.0f;
    f32 m_G = 1.0f;
    f32 m_B = 1.0f;
    f32 m_A = 1.0f;
};

struct PoolDef {
    i32 m_Capacity = 512;
    u32 m_Seed = 1;
};

struct ReduceDef {
    f32 m_ParticleScale = 0.35f;
    f32 m_FlashScale = 0.4f;
    f32 m_RuneScale = 0.45f;
    f32 m_TrailScale = 0.4f;
    f32 m_HudPulseScale = 0.35f;
};

struct BurstDef {
    f32 m_BiasMix = 0.55f;
    f32 m_SpeedMin = 0.45f;
    f32 m_SpeedSpan = 0.7f;
    f32 m_LifeMin = 0.7f;
    f32 m_LifeSpan = 0.4f;
    f32 m_SizeMin = 0.75f;
    f32 m_SizeSpan = 0.5f;
    f32 m_RiseLift = 0.55f;
    f32 m_SparkDrag = 2.2f;
    f32 m_WispDrag = 0.8f;
};

struct RaiseFxDef {
    f32 m_RuneRadius = 22.0f;
    f32 m_RuneRadiusScale = 1.6f;
    f32 m_RuneDuration = 0.55f;
    f32 m_RuneSpin = 2.6f;
    i32 m_ParticleCount = 16;
    f32 m_ParticleLife = 0.48f;
    f32 m_ParticleSpeed = 46.0f;
    f32 m_ParticleSize = 2.4f;
    f32 m_FlashDuration = 0.4f;
    f32 m_CastDuration = 0.28f;
    i32 m_CastSparks = 6;
    f32 m_CastSparkSpeed = 70.0f;
    FxColor m_Color;
    FxColor m_FlashColor;
};

struct SoulBoltFxDef {
    f32 m_TrailLife = 0.16f;
    f32 m_TrailWidth = 3.2f;
    f32 m_MuzzleLife = 0.12f;
    f32 m_MuzzleRadius = 10.0f;
    i32 m_MuzzleSparks = 7;
    f32 m_MuzzleSpeed = 90.0f;
    i32 m_ImpactSparks = 9;
    f32 m_ImpactLife = 0.18f;
    f32 m_ImpactSpeed = 110.0f;
    i32 m_DissipateSparks = 8;
    f32 m_DissipateLife = 0.22f;
    f32 m_DissipateSpeed = 36.0f;
    f32 m_DissipatePad = 0.5f;
    f32 m_ParticleSize = 2.2f;
    FxColor m_Color;
    FxColor m_ImpactColor;
};

struct HitFxDef {
    f32 m_FlashDuration = 0.12f;
    i32 m_SparkCount = 6;
    f32 m_SparkLife = 0.16f;
    f32 m_SparkSpeed = 78.0f;
    f32 m_SparkSize = 2.0f;
    f32 m_BiasPad = 16.0f;
    f32 m_PlayerKick = 2.4f;
    f32 m_PlayerKickDuration = 0.10f;
    f32 m_PlayerTrauma = 0.16f;
    f32 m_TraumaCap = 0.35f;
    FxColor m_FlashColor;
    FxColor m_SparkColor;
};

struct DeathFxDef {
    i32 m_EnemyBurst = 12;
    f32 m_EnemyLife = 0.28f;
    f32 m_EnemySpeed = 64.0f;
    i32 m_AllyWisps = 10;
    f32 m_AllyLife = 0.55f;
    f32 m_AllySpeed = 28.0f;
    f32 m_CorpseGlow = 0.38f;
    f32 m_GlowRadius = 22.0f;
    f32 m_GlowInnerRadius = 16.0f;
    f32 m_RingPad = 8.0f;
    f32 m_ParticleSize = 2.6f;
    FxColor m_EnemyColor;
    FxColor m_AllyColor;
    FxColor m_CorpseColor;
};

struct ReleaseFxDef {
    i32 m_WispCount = 12;
    f32 m_WispLife = 0.7f;
    f32 m_WispSpeed = 34.0f;
    f32 m_WispSize = 2.8f;
    f32 m_RingLifeScale = 0.6f;
    f32 m_RingPad = 6.0f;
    FxColor m_Color;
};

struct OrderFxDef {
    f32 m_AssaultPulse = 0.45f;
    f32 m_AssaultRadius = 22.0f;
    f32 m_RecallRipple = 0.5f;
    f32 m_RecallRadius = 54.0f;
    FxColor m_AssaultColor;
    FxColor m_RecallColor;
};

struct ArrowFxDef {
    f32 m_TrailLife = 0.12f;
    f32 m_TrailWidth = 1.6f;
    i32 m_ImpactSparks = 5;
    f32 m_ImpactLife = 0.14f;
    f32 m_ImpactSpeed = 80.0f;
    f32 m_WindupLife = 0.28f;
    f32 m_WindupCooldown = 0.5f;
    f32 m_WindupPad = 6.0f;
    f32 m_SparkSize = 1.8f;
    FxColor m_EnemyColor;
    FxColor m_AllyColor;
    FxColor m_WindupColor;
};

struct AmbientFxDef {
    i32 m_MoteCount = 28;
    f32 m_MoteSpeed = 8.0f;
    f32 m_MoteSize = 1.8f;
    f32 m_MoteLifeMin = 4.0f;
    f32 m_MoteLifeSpan = 4.0f;
    f32 m_MoteDrag = 0.05f;
    f32 m_MoteVerticalScale = 0.45f;
    i32 m_FogBands = 3;
    f32 m_FogAlpha = 0.07f;
    f32 m_FogSize = 78.0f;
    f32 m_FogSpeed = 7.0f;
    f32 m_Vignette = 0.28f;
    FxColor m_MoteColor;
    FxColor m_FogColor;
};

struct HudFxDef {
    f32 m_SlotPulse = 0.28f;
    f32 m_HealthFlash = 0.22f;
    f32 m_HealthShake = 3.0f;
    f32 m_BannerFade = 0.45f;
    f32 m_ToastDuration = 1.1f;
};

struct CameraFxDef {
    f32 m_ShakeMaxOffset = 2.6f;
    f32 m_ShakeMaxAngle = 0.008f;
    f32 m_ShakeDecay = 2.4f;
};

struct EffectsDef {
    PoolDef m_Pool;
    ReduceDef m_Reduce;
    BurstDef m_Burst;
    RaiseFxDef m_Raise;
    SoulBoltFxDef m_SoulBolt;
    HitFxDef m_Hit;
    DeathFxDef m_Death;
    ReleaseFxDef m_Release;
    OrderFxDef m_Orders;
    ArrowFxDef m_Arrows;
    AmbientFxDef m_Ambient;
    HudFxDef m_Hud;
    CameraFxDef m_Camera;
};

enum class ParticleKind : u8 { Spark, Mote, Wisp, Rise };
enum class FxPriority : u8 { Low, Normal, High };

struct Particle {
    Vec2 m_Position;
    Vec2 m_Velocity;
    f32 m_Life = 0.0f;
    f32 m_MaxLife = 0.0f;
    f32 m_Size = 2.0f;
    f32 m_Drag = 1.6f;
    FxColor m_Color;
    ParticleKind m_Kind = ParticleKind::Spark;
    FxPriority m_Priority = FxPriority::Normal;
    bool m_Alive = false;
};

struct TimedMark {
    Vec2 m_Position;
    Vec2 m_From;
    f32 m_Life = 0.0f;
    f32 m_MaxLife = 0.0f;
    f32 m_Radius = 0.0f;
    f32 m_Spin = 0.0f;
    f32 m_Angle = 0.0f;
    FxColor m_Color;
    u32 m_UnitId = 0;
};

struct TrailPoint {
    Vec2 m_Position;
    f32 m_Life = 0.0f;
    f32 m_MaxLife = 0.0f;
    f32 m_Width = 2.0f;
    FxColor m_Color;
    u32 m_ProjectileId = 0;
};

struct FogPuff {
    Vec2 m_Position;
    Vec2 m_Velocity;
    f32 m_Radius = 64.0f;
};

struct HudJuice {
    f32 m_SlotPulse = 0.0f;
    f32 m_HealthFlash = 0.0f;
    f32 m_HealthShake = 0.0f;
    f32 m_BannerFade = 0.0f;
    f32 m_CameraKickX = 0.0f;
    f32 m_CameraKickY = 0.0f;
    f32 m_Trauma = 0.0f;
};

// Presentation-only effects. Observe reads sim snapshots and never writes sim state.
class Effects {
public:
    void Start(const EffectsDef& def, f32 arenaWidth, f32 arenaHeight);
    void Reset();
    void SetEnabled(bool enabled);
    void SetShakeEnabled(bool enabled);
    void SetAmbientEnabled(bool enabled);
    void SetReduce(bool reduce);
    void SetCasterPalm(const Vec2& palm);
    void ClearCasterPalm();
    void SetBoltDrawDecay(f32 decay);
    void SetArrowDrawOffsets(const std::unordered_map<u32, Vec2>& offsets) { m_ArrowDrawOffsets = offsets; }
    void SetMuzzlePresentation(f32 offsetPx, f32 radius);
    void Observe(const SimState& state);
    // Boss defeats leave a body instead of the enemy death burst and ring.
    void SetBossDefeatIds(std::vector<std::string> ids);
    void Tick();

    [[nodiscard]] bool Enabled() const { return m_Enabled; }
    [[nodiscard]] bool ShakeEnabled() const { return m_ShakeEnabled; }
    [[nodiscard]] bool AmbientEnabled() const { return m_AmbientEnabled; }
    [[nodiscard]] bool Reduce() const { return m_Reduce; }
    [[nodiscard]] const EffectsDef& Def() const { return m_Def; }
    [[nodiscard]] i32 ParticleCap() const { return m_Def.m_Pool.m_Capacity; }
    [[nodiscard]] i32 LiveParticles() const;
    [[nodiscard]] i32 LiveParticles(ParticleKind kind) const;
    [[nodiscard]] i32 LiveParticles(FxPriority priority) const;
    [[nodiscard]] i32 PeakParticles() const { return m_PeakParticles; }
    [[nodiscard]] const std::vector<Particle>& Particles() const { return m_Particles; }
    [[nodiscard]] const std::vector<TimedMark>& Runes() const { return m_Runes; }
    [[nodiscard]] const std::vector<TimedMark>& Casts() const { return m_Casts; }
    [[nodiscard]] const std::vector<TimedMark>& Flashes() const { return m_Flashes; }
    [[nodiscard]] const std::vector<TimedMark>& Rings() const { return m_Rings; }
    [[nodiscard]] const std::vector<TimedMark>& Glints() const { return m_Glints; }
    [[nodiscard]] const std::vector<TrailPoint>& Trails() const { return m_Trails; }
    [[nodiscard]] const std::vector<FogPuff>& Fog() const { return m_Fog; }
    [[nodiscard]] const HudJuice& Hud() const { return m_Hud; }
    [[nodiscard]] f32 HitFlash(u32 unitId) const;
    [[nodiscard]] f32 RaiseFlash(u32 unitId) const;
    [[nodiscard]] FxColor HitFlashColor(u32 unitId) const;
    [[nodiscard]] bool CorpseGlow(u32 corpseId) const;
    [[nodiscard]] Vec2 SoulBoltDrawPosition(u32 projectileId, const Vec2& simPosition) const;
    [[nodiscard]] Vec2 CasterPalmOr(const Vec2& fallback) const;
    [[nodiscard]] f32 FlashScale() const;
    [[nodiscard]] f32 RuneScale() const;
    [[nodiscard]] f32 TrailScale() const;
    [[nodiscard]] f32 HudPulseScale() const;

    // Test hook: try to spawn `count` particles and return how many the pool accepted.
    i32 DebugBurst(i32 count, FxPriority priority = FxPriority::Low);

private:
    struct UnitSnap {
        u32 m_Id = 0;
        i32 m_Health = 0;
        bool m_Alive = false;
        UnitState m_State = UnitState::Idle;
        Faction m_Faction = Faction::Enemy;
        Vec2 m_Position;
        f32 m_Radius = 10.0f;
        i32 m_WindupTicks = 0;
        std::string m_DefId;
    };
    struct ProjSnap {
        u32 m_Id = 0;
        Vec2 m_Position;
        Vec2 m_Velocity;
        Vec2 m_TrailFrom;
        f32 m_RemainingRange = 0.0f;
        ProjectileKind m_Kind = ProjectileKind::SoulBolt;
        Faction m_Faction = Faction::Player;
        bool m_VisualArrow = false;
    };
    struct CorpseSnap {
        u32 m_Id = 0;
        bool m_Consumed = false;
        Vec2 m_Position;
    };

    void Snapshot(const SimState& state);
    void DetectRaises(const SimState& state);
    void DetectShots(const SimState& state);
    void DetectHits(const SimState& state);
    void DetectDeaths(const SimState& state);
    void DetectRelease(const SimState& state);
    void DetectOrders(const SimState& state);
    void DetectWindup(const SimState& state);
    void DetectHud(const SimState& state);
    void FollowGlints(const SimState& state);
    void SpawnAmbient();
    void SpawnFog();
    void ClearMotes();
    void SpawnBurst(const Vec2& position, const Vec2& bias, i32 count, f32 life, f32 speed, f32 size,
                    const FxColor& color, ParticleKind kind, FxPriority priority);
    [[nodiscard]] bool SpawnParticle(const Particle& particle);
    [[nodiscard]] i32 ScaledCount(i32 count) const;
    [[nodiscard]] f32 Rand01();
    [[nodiscard]] f32 RandSigned();
    void FadeMarks(std::vector<TimedMark>& marks);
    [[nodiscard]] const UnitSnap* FindPrevUnit(u32 id) const;
    [[nodiscard]] const ProjSnap* FindPrevProj(u32 id) const;
    [[nodiscard]] Vec2 ShotOrigin(const SimState& state, const Vec2& fallback) const;
    [[nodiscard]] Vec2 MuzzleOrigin(const SimState& state, const Vec2& fallback,
                                    const Vec2& direction) const;
    [[nodiscard]] const Unit* FindUnit(const SimState& state, u32 id) const;
    [[nodiscard]] bool HasLiveGlint(u32 unitId) const;

    EffectsDef m_Def;
    bool m_Enabled = true;
    bool m_ShakeEnabled = true;
    bool m_AmbientEnabled = true;
    bool m_Reduce = false;
    bool m_HasSnapshot = false;
    bool m_HasCasterPalm = false;
    Vec2 m_CasterPalm;
    f32 m_BoltDrawDecay = 0.72f;
    f32 m_MuzzleOffsetPx = 0.0f;
    f32 m_MuzzleRadius = 0.0f;
    f32 m_ArenaWidth = 1280.0f;
    f32 m_ArenaHeight = 720.0f;
    u32 m_Rng = 1;
    i32 m_PeakParticles = 0;
    i32 m_LastTick = -1;
    i32 m_LastBinding = 0;
    i32 m_LastPlayerHealth = 0;
    OrderKind m_LastOrder = OrderKind::Recall;
    bool m_LastHasAssault = false;
    Vec2 m_LastAssault;
    BattlePhase m_LastPhase = BattlePhase::Playing;
    HudJuice m_Hud;
    std::vector<Particle> m_Particles;
    std::vector<TimedMark> m_Runes;
    std::vector<TimedMark> m_Casts;
    std::vector<TimedMark> m_Flashes;
    std::vector<TimedMark> m_Rings;
    std::vector<std::string> m_BossDefeatIds;
    std::vector<TimedMark> m_Glints;
    std::vector<TrailPoint> m_Trails;
    std::vector<FogPuff> m_Fog;
    std::vector<UnitSnap> m_PrevUnits;
    std::vector<ProjSnap> m_PrevProjectiles;
    std::vector<CorpseSnap> m_PrevCorpses;
    std::vector<u32> m_GlowCorpses;
    std::unordered_map<u32, f32> m_GlintCooldown;
    std::unordered_map<u32, Vec2> m_BoltDrawOffset;
    std::unordered_map<u32, Vec2> m_ArrowDrawOffsets;
};

} // namespace Rn
