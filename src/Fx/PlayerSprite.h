#pragma once

#include "Sim/Sim.h"

#include <string>

namespace Rn {

struct SpritePoint {
    i32 m_X = 0;
    i32 m_Y = 0;
};

struct PlayerSpriteDef {
    std::string m_Idle;
    std::string m_Walk;
    std::string m_Cast;
    i32 m_CellWidth = 48;
    i32 m_CellHeight = 48;
    i32 m_AnchorX = 24;
    i32 m_AnchorY = 47;
    i32 m_Scale = 1;
    f32 m_WalkPixelsPerFrame = 7.5f;
    f32 m_CastFps = 12.0f;
    SpritePoint m_PalmSouth{13, 35};
    SpritePoint m_PalmEast{35, 35};
    SpritePoint m_PalmNorth{38, 27};
    SpritePoint m_PalmWest{12, 35};
};

enum class SpriteFacing : u8 { South, East, North, West };
enum class SpriteSheet : u8 { Idle, Walk, Cast };

struct SpritePose {
    SpriteSheet m_Sheet = SpriteSheet::Idle;
    i32 m_Column = 0;
    i32 m_Row = 0;
    bool m_FlipX = false;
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
    [[nodiscard]] SpritePoint PalmLocal(SpriteFacing facing) const;
    [[nodiscard]] Vec2 PalmWorld(const Vec2& foot, SpriteFacing facing) const;

    // Test helpers that still go through the same facing, walk and cast rules.
    void DebugMove(const Vec2& from, const Vec2& to);
    void DebugCast(const Vec2& aimFrom, const Vec2& aim);
    void DebugRaise(const Vec2& aimFrom, const Vec2& aim);

private:
    void ApplyDisplacement(const Vec2& delta);
    void BeginCast(const Vec2& from, const Vec2& aim);
    [[nodiscard]] SpriteFacing FacingFrom(const Vec2& delta, SpriteFacing fallback) const;
    [[nodiscard]] i32 FacingRow(SpriteFacing facing) const;
    [[nodiscard]] i32 IdleColumn(SpriteFacing facing) const;

    PlayerSpriteDef m_Def;
    SpriteFacing m_Facing = SpriteFacing::South;
    SpriteFacing m_MoveFacing = SpriteFacing::South;
    SpriteFacing m_CastFacing = SpriteFacing::South;
    bool m_HasPose = false;
    bool m_Moving = false;
    bool m_Casting = false;
    i32 m_WalkFrame = 0;
    i32 m_CastColumn = 1;
    f32 m_WalkDistance = 0.0f;
    f32 m_CastTime = 0.0f;
    Vec2 m_PrevPosition;
    Vec2 m_Foot;
    u32 m_PrevNewestBolt = 0;
    i32 m_PrevRising = 0;
};

} // namespace Rn
