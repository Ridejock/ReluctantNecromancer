#pragma once

#include "SpriteAtlas.h"
#include "Sim/Sim.h"

#include <array>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace Rn {

struct UnitAttackDef {
    std::string m_Sprite;
    i32 m_WindupMs = 0;
    i32 m_StrikeMs = 0;
    i32 m_RecoveryMs = 0;

    [[nodiscard]] bool Enabled() const { return !m_Sprite.empty(); }
};

// Eight horizontal cells: E, NE, N, NW, W, SW, S, SE.
inline constexpr i32 kArrowDirections = 8;
struct ArrowSpriteDef {
    std::string m_Sprite;
    i32 m_CellWidth = 16;
    i32 m_CellHeight = 16;
    i32 m_PivotX = 8;
    i32 m_PivotY = 8;

    [[nodiscard]] bool Enabled() const { return !m_Sprite.empty(); }
};

// Screen space has +y downward. Exact sector boundaries go to the next cell counterclockwise.
[[nodiscard]] i32 ArrowDirectionColumn(const Vec2& velocity, i32 fallback);

// Four-column ranged attack: nock, full draw, release, recovery. West mirrors East.
struct UnitRangedAttackDef {
    std::string m_Sprite;
    i32 m_NockMs = 0;
    i32 m_FullDrawMs = 0;
    i32 m_ReleaseMs = 0;
    i32 m_RecoveryMs = 0;
    i32 m_ArrowAlignMs = 0;
    // South, East, North local cells.
    std::array<SpritePoint, 3> m_ReleaseAnchors{};
    ArrowSpriteDef m_Arrow;

    [[nodiscard]] bool Enabled() const { return !m_Sprite.empty(); }
};

struct UnitSpriteDef {
    std::string m_Id;
    Faction m_Faction = Faction::Enemy;
    std::string m_Idle;
    std::string m_Walk;
    std::string m_Death;
    std::string m_Raise;
    std::string m_Sweep;
    i32 m_SweepWindupFrameMs = 235;
    std::string m_GroundCast;
    i32 m_CastInvocationFrameMs = 270;
    std::string m_Severance;
    i32 m_SeveranceChannelFrameMs = 500;
    i32 m_TopClearance = 0;
    UnitAttackDef m_Attack;
    UnitRangedAttackDef m_RangedAttack;
    i32 m_CharacterHeight = 36;
    // Per-unit override; empty uses the atlas default.
    std::optional<f32> m_WalkPixelsPerFrame;
    // Resolved presentation geometry, indexed by SpriteSheet. Empty means use the atlas defaults.
    std::array<std::optional<SpriteCell>, static_cast<usize>(SpriteSheet::Severance) + 1> m_SheetCells{};
};

// One boss defeat sheet: buckle, then the final pose, placed by its own anchor.
struct BossDefeatDef {
    std::string m_Id;
    std::string m_Sprite;
    i32 m_BuckleMs = 180;
    SpriteCell m_Cell{64, 64, 32, 55};
    // Commander and Priestess are drawn facing screen-left; mirror once if defeated facing East.
    bool m_MirrorEast = true;
};

struct BossDefeatAtlasDef {
    i32 m_FadeMs = 600;
    std::vector<BossDefeatDef> m_Units;

    [[nodiscard]] const BossDefeatDef* Find(const std::string& id) const;
};

// A fallen boss body. Presentation only; it is not a corpse and cannot be raised or selected.
struct BossDefeatBody {
    u32 m_Id = 0;
    std::string m_DefId;
    Vec2 m_Position;
    i32 m_StartTick = 0;
    bool m_FlipX = false;
};

struct BossDefeatPose {
    i32 m_Column = 0;
    bool m_FlipX = false;
    f32 m_Alpha = 1.0f;
};

// Buckle for buckleMs (rounded to ticks), then the final pose held until the act transition fade.
// Returns false once the body has fully faded.
[[nodiscard]] bool GetBossDefeatPose(const BossDefeatBody& body, const BossDefeatDef& def, i32 tick,
                                     i32 fadeStartTick, i32 fadeMs, BossDefeatPose& pose);

// Top-left of the defeat cell so its own anchor sits on the unchanged world position.
[[nodiscard]] Vec2 BossDefeatTopLeft(const Vec2& position, const SpriteCell& cell, bool flipX);

struct UnitRingDef {
    f32 m_RadiusScale = 1.15f;
    f32 m_RadiusPad = 2.0f;
    f32 m_RadiusGrow = 0.0f;
    SpriteColor m_Color{0.45f, 0.95f, 0.72f, 0.28f};
};

// Broken-link dormancy glyph above a stunned unit. Segments are offsets from the glyph center
// at scale 1; the glyph is drawn at scale, with a dark outline of outlinePx.
struct SeveranceGlyphDef {
    f32 m_Scale = 1.0f;
    f32 m_OffsetY = -58.0f;
    i32 m_OutlinePx = 0;
};

struct UnitTintDef {
    bool m_Enabled = true;
    f32 m_Radius = 11.0f;
    SpriteColor m_Color{0.28f, 0.42f, 0.38f, 0.38f};
};

struct UnitSpriteAtlasDef {
    i32 m_CellWidth = 48;
    i32 m_CellHeight = 48;
    i32 m_AnchorX = 24;
    i32 m_AnchorY = 47;
    i32 m_Scale = 1;
    i32 m_HealthBarPad = 3;
    i32 m_HealthBarWidth = 28;
    i32 m_HealthBarHeight = 3;
    bool m_HideFullHealthBar = true;
    f32 m_FacingHold = 0.2f;
    f32 m_FacingMinSpeed = 28.0f;
    f32 m_FacingMinDistance = 6.0f;
    f32 m_FacingAxisRatio = 0.55f;
    i32 m_FacingConfirmTicks = 8;
    i32 m_CombatFacingConfirmTicks = 6;
    f32 m_CombatAxisBandLow = 0.45f;
    f32 m_CombatAxisBandHigh = 0.8f;
    i32 m_WalkFrames = 4;
    f32 m_WalkPixelsPerFrame = 7.5f;
    f32 m_WalkMinDistance = 0.75f;
    f32 m_RiseStartAlpha = 0.45f;
    f32 m_RiseStartReveal = 0.18f;
    f32 m_RiseFxDim = 0.28f;
    f32 m_RiseReadFraction = 0.5f;
    i32 m_LifecycleAnchorX = 24;
    i32 m_LifecycleAnchorY = 39;
    i32 m_FallMs = 100;
    i32 m_RaiseLowMs = 180;
    i32 m_UndeadDeathMs = 700;
    UnitRingDef m_AllyRing;
    SeveranceGlyphDef m_SeveranceGlyph;
    UnitRingDef m_WindupRing{1.15f, 3.0f, 6.0f, {0.95f, 0.90f, 0.40f, 0.70f}};
    UnitTintDef m_UndeadTint;
    std::vector<UnitSpriteDef> m_Units;
    BossDefeatAtlasDef m_BossDefeats;

    [[nodiscard]] const UnitSpriteDef* Find(const std::string& id) const;
    [[nodiscard]] SpriteCell Cell() const;
    [[nodiscard]] SpriteCell CellFor(const UnitSpriteDef& unit, SpriteSheet sheet) const;
};

// Sweep sheet columns: brace, wind-up A, wind-up B, sweep, recovery.
// Wind-up switches once from A to B, based only on the simulation's remaining wind-up ticks.
[[nodiscard]] i32 SweepSpriteColumn(const Unit& unit, const SweepDef& sweep, i32 frameMs);

// Ground cast sheet columns: gather, invocation A, invocation B, release, recovery.
// Invocation switches once from A to B, based only on the simulation's remaining invocation ticks.
[[nodiscard]] i32 GroundCastSpriteColumn(const Unit& unit, const GroundDef& ground, i32 frameMs);

// Staff ring center in the displayed cell; West is mirrored.
[[nodiscard]] SpritePoint GroundCastRingAnchor(const SpritePose& pose);

// Severance sheet columns: gather, channel A, channel B, release, recovery.
// Channel A shows from the channel start, switches once to B at the tick nearest frameMs,
// and holds B until release.
[[nodiscard]] i32 SeveranceSpriteColumn(const Unit& unit, const SeveranceDef& severance, i32 frameMs);

struct SweepTelegraph {
    SweepSector m_Sector;
    f32 m_EdgeAlpha = 0.0f;
    f32 m_FillAlpha = 0.0f;
};

// Only opacity changes during the wind-up; the sector stays the one the strike uses.
[[nodiscard]] SweepTelegraph GetSweepTelegraph(const Unit& unit, const SweepDef& sweep, bool reduced);

[[nodiscard]] SpritePoint RangedReleaseAnchor(const UnitSpriteAtlasDef& atlas, const UnitSpriteDef& sprite,
                                              SpriteFacing facing);

// Presentation-only infantry sprites. Reads sim snapshots and never writes sim state.
class UnitSprites {
public:
    void Start(const UnitSpriteAtlasDef& def);
    void Reset();
    void Observe(const SimState& state, const Catalog* catalog = nullptr);
    // Starts the boss body fade. Presentation only; nothing in the simulation waits on it.
    void BeginActTransition(i32 tick);

    [[nodiscard]] const UnitSpriteAtlasDef& Def() const { return m_Def; }
    [[nodiscard]] bool HasSprite(const std::string& defId) const;
    [[nodiscard]] SpriteFacing Facing(u32 unitId) const;
    [[nodiscard]] SpritePose Pose(u32 unitId) const;
    [[nodiscard]] i32 WalkFrame(u32 unitId) const;
    [[nodiscard]] f32 WalkDistance(u32 unitId) const;
    [[nodiscard]] bool Walking(u32 unitId) const;
    [[nodiscard]] i32 AttackColumn(u32 unitId) const;
    // Visual arrow position: starts at the bow and converges on the unchanged simulation path.
    [[nodiscard]] Vec2 ArrowDrawPosition(const Projectile& arrow) const;
    // Selects the firing unit's arrow; arrows without a firing unit use the faction's arrow.
    [[nodiscard]] const UnitSpriteDef* ArrowSource(const Projectile& arrow) const;
    [[nodiscard]] i32 ArrowColumn(const Projectile& arrow) const;
    [[nodiscard]] const std::unordered_map<u32, Vec2>& ArrowDrawOffsets() const { return m_ArrowDrawOffsets; }
    [[nodiscard]] RisePresentation Rise(const Unit& unit, i32 riseDuration) const;
    [[nodiscard]] const std::vector<BossDefeatBody>& BossBodies() const { return m_BossBodies; }
    [[nodiscard]] bool BossBodyPose(const BossDefeatBody& body, i32 tick, BossDefeatPose& pose) const;
    // Lifecycle pose for a rising undead infantry unit. Column 0 is the low pose,
    // column 1 is the kneel. Returns false when the unit is not in that rise.
    [[nodiscard]] bool RaisePose(const Unit& unit, i32 riseDuration, SpritePose& pose) const;
    // Crown fall/corpse and transient undead defeat. Corpse ids use the fall clock.
    [[nodiscard]] bool CorpsePose(const Corpse& corpse, i32 tick, SpritePose& pose) const;
    [[nodiscard]] bool UndeadDeathPose(u32 unitId, SpritePose& pose) const;
    [[nodiscard]] bool HasUndeadDeath(u32 unitId) const;
    void CollectUndeadDeaths(std::vector<u32>& ids) const;
    [[nodiscard]] Vec2 UndeadDeathPosition(u32 unitId) const;
    [[nodiscard]] std::string UndeadDeathDefId(u32 unitId) const;
    // True when this corpse is the one consumed by a raise that is still rising.
    [[nodiscard]] bool CorpseHiddenByRise(const SimState& state, const Corpse& corpse) const;
    [[nodiscard]] SpriteCell LifecycleCell() const;
    [[nodiscard]] SpriteCell LifecycleCell(const std::string& id) const;
    [[nodiscard]] bool ShowHealthBar(i32 health, i32 maxHealth) const;

    // Test helper that still goes through the same facing rule.
    void DebugMove(u32 unitId, const Vec2& from, const Vec2& to);
    void DebugAttack(u32 unitId, const Vec2& from, const Vec2& target);

private:
    struct PoseState {
        SpriteFacing m_Facing = SpriteFacing::South;
        Vec2 m_Prev;
        Vec2 m_FaceDelta;
        u32 m_FaceTarget = 0;
        SpriteFacing m_Pending = SpriteFacing::South;
        i32 m_PendingTicks = 0;
        i32 m_HoldTicks = 0;
        i32 m_WalkFrame = 0;
        std::optional<f32> m_WalkPixelsPerFrame;
        f32 m_WalkDistance = 0.0f;
        bool m_Walking = false;
        bool m_HasWalk = false;
        bool m_HoldIdle = false;
        bool m_HasPose = false;
        i32 m_SeenHitTick = -1;
        i32 m_AttackColumn = -1;
        i32 m_SweepColumn = -1;
        i32 m_GroundColumn = -1;
        i32 m_SeveranceColumn = -1;
        i32 m_AttackTicks = 0;
        bool m_CombatFacing = false;
        bool m_SwingLocked = false;
        bool m_WasWindup = false;
        u32 m_CombatTarget = 0;
        u32 m_PendingTarget = 0;
        i32 m_PendingTargetTicks = 0;
        SpriteFacing m_OlderFacing = SpriteFacing::South;
        i32 m_LastChangeTick = -100;
        bool m_HasChange = false;
        i32 m_RangedColumn = -1;
        u32 m_SeenArrowId = 0;
        i32 m_RangedReleaseTick = -1;
        SpriteFacing m_RangedReleaseFacing = SpriteFacing::South;
    };

    struct ArrowVisual {
        Vec2 m_Offset;
        i32 m_StartTick = 0;
        i32 m_AlignTicks = 1;
    };

    struct ArrowFlight {
        std::string m_DefId;
        Vec2 m_Velocity;
        i32 m_Column = 0;
    };

    struct FallState {
        i32 m_StartTick = 0;
        Vec2 m_Position;
        bool m_Active = true;
    };

    struct DeathState {
        Vec2 m_Position;
        std::string m_DefId;
        i32 m_TicksLeft = 0;
    };

    struct LiveUndead {
        Vec2 m_Position;
        std::string m_DefId;
    };

    void ApplyRangedAttack(PoseState& pose, const Unit& unit, const SimState& state,
                           const UnitSpriteDef& sprite);

    void ApplyAttack(PoseState& pose, const Unit& unit, const SimState& state,
                     const UnitSpriteDef& sprite);

    void ApplyFacing(PoseState& pose, const Vec2& delta, bool overrideHold, bool instant = false);
    void ApplyWalk(PoseState& pose, f32 dist);
    void ObserveLifecycle(const SimState& state);
    void ObserveBossDefeats(const SimState& state);
    [[nodiscard]] i32 HoldTicks() const;
    [[nodiscard]] const Unit* FindUnit(const SimState& state, u32 id) const;

    UnitSpriteAtlasDef m_Def;
    std::unordered_map<u32, PoseState> m_Poses;
    std::unordered_map<u32, ArrowVisual> m_ArrowVisuals;
    std::unordered_map<u32, Vec2> m_ArrowDrawOffsets;
    std::unordered_map<u32, ArrowFlight> m_ArrowFlights;
    std::unordered_map<u32, FallState> m_Falls;
    std::unordered_map<u32, DeathState> m_UndeadDeaths;
    std::unordered_map<u32, LiveUndead> m_PrevUndead;
    std::unordered_map<u32, u32> m_RiseCorpses;
    std::unordered_map<u32, bool> m_PrevConsumed;
    std::unordered_map<u32, bool> m_PrevRising;
    BattlePhase m_PrevPhase = BattlePhase::Playing;
    bool m_HavePhase = false;
    std::vector<BossDefeatBody> m_BossBodies;
    std::unordered_map<u32, SpriteFacing> m_BossFacings;
    i32 m_BossFadeStartTick = -1;
    i32 m_LastObserveTick = -1;
};

} // namespace Rn
