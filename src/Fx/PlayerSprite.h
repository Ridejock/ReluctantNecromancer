#pragma once

#include "SpriteAtlas.h"
#include "Sim/Sim.h"

#include <string>

namespace Rn {

struct PlayerMarkerDef {
    bool m_Enabled = true;
    f32 m_Radius = 14.0f;
    f32 m_ReduceAlpha = 0.35f;
    SpriteColor m_Color{0.95f, 0.82f, 0.42f, 0.55f};
};

struct PlayerHitDef {
    std::string m_Sprite;
    i32 m_AnchorX = 0;
    i32 m_AnchorY = 0;
    i32 m_RecoilMs = 0;
    i32 m_RecoverMs = 0;
};

struct PlayerDeathDef {
    std::string m_Sprite;
    i32 m_AnchorX = 0;
    i32 m_AnchorY = 0;
    i32 m_FalterMs = 0;
    i32 m_KneesMs = 0;
    i32 m_HoldMs = 0;
    bool m_MirrorEast = false;
};

struct PlayerSpriteDef {
    std::string m_Idle;
    std::string m_Walk;
    std::string m_Cast;
    PlayerHitDef m_Hit;
    PlayerDeathDef m_Death;
    i32 m_CellWidth = 48;
    i32 m_CellHeight = 48;
    i32 m_AnchorX = 24;
    i32 m_AnchorY = 47;
    i32 m_Scale = 1;
    i32 m_CharacterHeight = 36;
    i32 m_HealthBarPad = 3;
    i32 m_WalkFrames = 4;
    f32 m_WalkPixelsPerFrame = 7.5f;
    f32 m_CastFps = 12.0f;
    f32 m_BoltDrawDecay = 0.72f;
    f32 m_MuzzleOffsetPx = 8.0f;
    f32 m_MuzzleRadius = 7.0f;
    SpritePoint m_PalmSouth{13, 35};
    SpritePoint m_PalmEast{35, 35};
    SpritePoint m_PalmNorth{38, 27};
    SpritePoint m_PalmWest{12, 35};
    PlayerMarkerDef m_Marker;

    [[nodiscard]] SpriteCell Cell() const;
};

// Presentation-only protagonist animation. Reads sim snapshots and never writes sim state.
class PlayerSprite {
public:
    void Start(const PlayerSpriteDef& def);
    void Reset();
    void Observe(const SimState& state, const Vec2& aim);
    void Tick();

    [[nodiscard]] const PlayerSpriteDef& Def() const { return m_Def; }
    [[nodiscard]] SpriteFacing Facing() const { return m_Facing; }
    [[nodiscard]] SpriteFacing MoveFacing() const { return m_MoveFacing; }
    [[nodiscard]] bool Casting() const { return m_Casting; }
    [[nodiscard]] i32 CastColumn() const { return m_CastColumn; }
    [[nodiscard]] i32 WalkFrame() const { return m_WalkFrame; }
    [[nodiscard]] f32 WalkDistance() const { return m_WalkDistance; }
    [[nodiscard]] bool Moving() const { return m_Moving; }
    [[nodiscard]] Vec2 Foot() const { return m_Foot; }
    [[nodiscard]] Vec2 Palm() const;
    [[nodiscard]] SpritePose Pose() const;
    [[nodiscard]] SpriteCell PoseCell() const;
    [[nodiscard]] bool Dead() const { return m_Dead; }
    [[nodiscard]] bool ShowsUnit(const Unit& unit) const;
    [[nodiscard]] bool DefeatScreenReady() const;
    [[nodiscard]] SpritePoint PalmLocal(SpriteFacing facing) const;
    [[nodiscard]] Vec2 PalmWorld(const Vec2& foot, SpriteFacing facing) const;

    // Test helpers that still go through the same facing, walk and cast rules.
    void DebugMove(const Vec2& from, const Vec2& to);
    void DebugCast(const Vec2& aimFrom, const Vec2& aim);
    void DebugRaise(const Vec2& aimFrom, const Vec2& aim);

private:
    void ApplyDisplacement(const Vec2& delta);
    void BeginCast(const Vec2& direction);
    void BeginDeath(const Unit& player);

    PlayerSpriteDef m_Def;
    SpriteFacing m_Facing = SpriteFacing::South;
    SpriteFacing m_MoveFacing = SpriteFacing::South;
    SpriteFacing m_CastFacing = SpriteFacing::South;
    bool m_HasPose = false;
    bool m_Moving = false;
    bool m_Casting = false;
    bool m_CastHold = false;
    i32 m_WalkFrame = 0;
    i32 m_CastColumn = 1;
    f32 m_WalkDistance = 0.0f;
    f32 m_CastTime = 0.0f;
    Vec2 m_PrevPosition;
    Vec2 m_Foot;
    i32 m_PrevBoltCooldown = 0;
    i32 m_PrevRaiseCooldown = 0;
    u32 m_PrevNewestBolt = 0;
    i32 m_PrevRising = 0;
    i32 m_PrevHealth = 0;
    i32 m_PrevInvuln = 0;
    bool m_HurtActive = false;
    bool m_HurtStart = false;
    i32 m_HurtTicks = 0;
    bool m_Dead = false;
    bool m_DeathStart = false;
    bool m_DeathFlip = false;
    i32 m_DeathTicks = 0;
    u32 m_DeadId = 0;
    Vec2 m_DeathPosition;
};

} // namespace Rn
