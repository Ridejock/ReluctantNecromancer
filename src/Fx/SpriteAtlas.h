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
enum class SpriteSheet : u8 { Idle, Walk, Cast, Attack, Death, Raise, Sweep, GroundCast, Severance, Hit };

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
// A zero delta keeps `fallback`. Player facing uses this instant rule.
[[nodiscard]] SpriteFacing FacingFromDelta(const Vec2& delta, SpriteFacing fallback);

// Infantry facing: East/West only when |dx| > axisRatio * |dy|. Otherwise North/South.
[[nodiscard]] SpriteFacing FacingFromDeltaAxis(const Vec2& delta, SpriteFacing fallback,
                                               f32 axisRatio);
// Combat facing with a hysteresis band around the diagonal. The facing is valid when it is
// the facing the nominal axis rule requires, or, while |dx| / |dy| lies inside
// [bandLow, bandHigh], when it is the held facing and still points toward the target.
[[nodiscard]] bool CombatFacingValid(const Vec2& delta, SpriteFacing facing, f32 axisRatio,
                                     f32 bandLow, f32 bandHigh);

[[nodiscard]] bool SpriteFlipX(SpriteFacing facing);
[[nodiscard]] i32 IdleAtlasColumn(SpriteFacing facing);
[[nodiscard]] i32 FacingAtlasRow(SpriteFacing facing);
[[nodiscard]] SpritePose IdleSpritePose(SpriteFacing facing);
[[nodiscard]] SpritePose WalkSpritePose(SpriteFacing facing, i32 frame);
[[nodiscard]] SpritePose AttackSpritePose(SpriteFacing facing, i32 column);

// Distance-driven walk. Advances only when `dist` meets `minDistance`. Phase is
// kept when stopped; the caller shows idle while `moving` is false.
void AdvanceWalk(f32& distance, i32& frame, bool& moving, f32 dist, f32 pixelsPerFrame, i32 frames,
                 f32 minDistance);

// Whole-cell FlipX of a 48-wide cell maps local x to 47 - x.
[[nodiscard]] i32 MirrorLocalX(i32 x, i32 cellWidth);

[[nodiscard]] Vec2 SpriteOriginNorm(const SpriteCell& cell);
[[nodiscard]] Vec2 LocalToWorld(const Vec2& foot, i32 localX, i32 localY, const SpriteCell& cell);

// World top-left of the unflipped cell so the fixed anchor sits on `foot`.
[[nodiscard]] Vec2 SpriteCellTopLeft(const Vec2& foot, const SpriteCell& cell);

[[nodiscard]] f32 HealthBarY(f32 footY, i32 characterHeight, i32 healthBarPad, i32 scale);

struct RisePresentation {
    f32 m_Alpha = 1.0f;
    f32 m_Reveal = 1.0f;
    f32 m_FxScale = 1.0f;
    bool m_Active = false;
};

// Fade and reveal from the feet up over the remaining sim rise ticks. The foot
// anchor stays put. Completes when riseTicks reaches 0; never extends rise time.
[[nodiscard]] RisePresentation RiseIn(i32 riseTicks, i32 riseDuration, f32 startAlpha,
                                      f32 startReveal, f32 fxDim, f32 readFraction);

// Non-player units Y-sorted by feet (smaller Y first). The player is always last.
void SortUnitsByFeet(std::vector<SpriteDrawItem>& items);

} // namespace Rn
