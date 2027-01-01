#pragma once

#include "Sim/Types.h"

#include <vector>

namespace Rn {

struct SpritePoint {
    i32 m_X = 0;
    i32 m_Y = 0;
};

struct SpriteColor {
    f32 m_R = 1.0f;
    f32 m_G = 1.0f;
    f32 m_B = 1.0f;
    f32 m_A = 1.0f;
};

enum class SpriteFacing : u8 { South, East, North, West };
enum class SpriteSheet : u8 { Idle, Walk, Cast };

struct SpritePose {
    SpriteSheet m_Sheet = SpriteSheet::Idle;
    i32 m_Column = 0;
    i32 m_Row = 0;
    bool m_FlipX = false;
};

struct SpriteCell {
    i32 m_Width = 48;
    i32 m_Height = 48;
    i32 m_AnchorX = 24;
    i32 m_AnchorY = 47;
    i32 m_Scale = 1;
};

struct SpriteDrawItem {
    u32 m_Id = 0;
    f32 m_FootY = 0.0f;
    bool m_Player = false;
};

inline constexpr f32 kSpriteMoveEpsilon = 0.0001f;

// Any nonzero horizontal component faces East/West; otherwise North/South.
// A zero delta keeps `fallback`.
[[nodiscard]] SpriteFacing FacingFromDelta(const Vec2& delta, SpriteFacing fallback);

[[nodiscard]] bool SpriteFlipX(SpriteFacing facing);
[[nodiscard]] i32 IdleAtlasColumn(SpriteFacing facing);
[[nodiscard]] i32 FacingAtlasRow(SpriteFacing facing);
[[nodiscard]] SpritePose IdleSpritePose(SpriteFacing facing);

// Whole-cell FlipX of a 48-wide cell maps local x to 47 - x.
[[nodiscard]] i32 MirrorLocalX(i32 x, i32 cellWidth);

[[nodiscard]] Vec2 SpriteOriginNorm(const SpriteCell& cell);
[[nodiscard]] Vec2 LocalToWorld(const Vec2& foot, i32 localX, i32 localY, const SpriteCell& cell);

// World top-left of the unflipped cell so the fixed anchor sits on `foot`.
[[nodiscard]] Vec2 SpriteCellTopLeft(const Vec2& foot, const SpriteCell& cell);

[[nodiscard]] f32 HealthBarY(f32 footY, i32 characterHeight, i32 healthBarPad, i32 scale);

struct RisePresentation {
    f32 m_Alpha = 1.0f;
    f32 m_OffsetY = 0.0f;
    bool m_Active = false;
};

// Fade and rise-in over the remaining sim rise ticks. Completes when riseTicks
// reaches 0; never extends past the sim rise duration.
[[nodiscard]] RisePresentation RiseIn(i32 riseTicks, i32 riseDuration, f32 startAlpha, f32 liftPx);

// Non-player units Y-sorted by feet (smaller Y first). The player is always last.
void SortUnitsByFeet(std::vector<SpriteDrawItem>& items);

} // namespace Rn
