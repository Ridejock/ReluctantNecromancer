#include "SpriteAtlas.h"

#include <algorithm>
#include <cmath>

namespace Rn {

SpriteFacing FacingFromDelta(const Vec2& delta, SpriteFacing fallback)
{
    return FacingFromDeltaAxis(delta, fallback, 0.0f);
}

SpriteFacing FacingFromDeltaAxis(const Vec2& delta, SpriteFacing fallback, f32 axisRatio)
{
    const f32 ax_ = std::fabs(delta.x);
    const f32 ay_ = std::fabs(delta.y);
    const f32 ratio_ = axisRatio > 0.0f ? axisRatio : 0.0f;
    if (ax_ > kSpriteMoveEpsilon && ax_ > ratio_ * ay_)
        return delta.x > 0.0f ? SpriteFacing::East : SpriteFacing::West;
    if (ay_ > kSpriteMoveEpsilon)
        return delta.y > 0.0f ? SpriteFacing::South : SpriteFacing::North;
    return fallback;
}

bool CombatFacingValid(const Vec2& delta, SpriteFacing facing, f32 axisRatio, f32 bandLow,
                       f32 bandHigh)
{
    if (facing == FacingFromDeltaAxis(delta, facing, axisRatio))
        return true;
    const f32 ax_ = std::fabs(delta.x);
    const f32 ay_ = std::fabs(delta.y);
    if (ay_ <= kSpriteMoveEpsilon)
        return false;
    const f32 ratio_ = ax_ / ay_;
    if (ratio_ < bandLow || ratio_ > bandHigh)
        return false;
    switch (facing) {
    case SpriteFacing::East:
        return delta.x > 0.0f;
    case SpriteFacing::West:
        return delta.x < 0.0f;
    case SpriteFacing::South:
        return delta.y > 0.0f;
    case SpriteFacing::North:
        return delta.y < 0.0f;
    }
    return false;
}

bool SpriteFlipX(SpriteFacing facing)
{
    return facing == SpriteFacing::West;
}

i32 IdleAtlasColumn(SpriteFacing facing)
{
    if (facing == SpriteFacing::East || facing == SpriteFacing::West)
        return 1;
    if (facing == SpriteFacing::North)
        return 2;
    return 0;
}

i32 FacingAtlasRow(SpriteFacing facing)
{
    return IdleAtlasColumn(facing);
}

SpritePose IdleSpritePose(SpriteFacing facing)
{
    SpritePose pose_;
    pose_.m_Sheet = SpriteSheet::Idle;
    pose_.m_Column = IdleAtlasColumn(facing);
    pose_.m_Row = 0;
    pose_.m_FlipX = SpriteFlipX(facing);
    return pose_;
}

SpritePose WalkSpritePose(SpriteFacing facing, i32 frame)
{
    SpritePose pose_;
    pose_.m_Sheet = SpriteSheet::Walk;
    pose_.m_Column = frame;
    pose_.m_Row = FacingAtlasRow(facing);
    pose_.m_FlipX = SpriteFlipX(facing);
    return pose_;
}

SpritePose AttackSpritePose(SpriteFacing facing, i32 column)
{
    SpritePose pose_;
    pose_.m_Sheet = SpriteSheet::Attack;
    pose_.m_Column = column;
    pose_.m_Row = FacingAtlasRow(facing);
    pose_.m_FlipX = SpriteFlipX(facing);
    return pose_;
}

void AdvanceWalk(f32& distance, i32& frame, bool& moving, f32 dist, f32 pixelsPerFrame, i32 frames,
                 f32 minDistance)
{
    const f32 gate_ = minDistance > kSpriteMoveEpsilon ? minDistance : kSpriteMoveEpsilon;
    moving = dist >= gate_;
    if (!moving)
        return;
    distance += dist;
    if (pixelsPerFrame > 0.0f) {
        const i32 count_ = frames > 0 ? frames : 1;
        const i32 steps_ = static_cast<i32>(distance / pixelsPerFrame);
        frame = steps_ % count_;
    }
}

i32 MirrorLocalX(i32 x, i32 cellWidth)
{
    return (cellWidth - 1) - x;
}

Vec2 SpriteOriginNorm(const SpriteCell& cell)
{
    const f32 w_ = cell.m_Width > 0 ? static_cast<f32>(cell.m_Width) : 1.0f;
    const f32 h_ = cell.m_Height > 0 ? static_cast<f32>(cell.m_Height) : 1.0f;
    return {static_cast<f32>(cell.m_AnchorX) / w_, static_cast<f32>(cell.m_AnchorY) / h_};
}

Vec2 LocalToWorld(const Vec2& foot, i32 localX, i32 localY, const SpriteCell& cell)
{
    const f32 scale_ = static_cast<f32>(cell.m_Scale);
    return {foot.x + (static_cast<f32>(localX) - static_cast<f32>(cell.m_AnchorX)) * scale_,
            foot.y + (static_cast<f32>(localY) - static_cast<f32>(cell.m_AnchorY)) * scale_};
}

Vec2 SpriteCellTopLeft(const Vec2& foot, const SpriteCell& cell)
{
    const f32 scale_ = static_cast<f32>(cell.m_Scale);
    return {foot.x - static_cast<f32>(cell.m_AnchorX) * scale_,
            foot.y - static_cast<f32>(cell.m_AnchorY) * scale_};
}

f32 HealthBarY(f32 footY, i32 characterHeight, i32 healthBarPad, i32 scale)
{
    return footY - static_cast<f32>((characterHeight + healthBarPad) * scale);
}

RisePresentation RiseIn(i32 riseTicks, i32 riseDuration, f32 startAlpha, f32 startReveal, f32 fxDim,
                        f32 readFraction)
{
    RisePresentation rise_;
    if (riseDuration <= 0 || riseTicks <= 0) {
        rise_.m_Alpha = 1.0f;
        rise_.m_Reveal = 1.0f;
        rise_.m_FxScale = 1.0f;
        rise_.m_Active = false;
        return rise_;
    }
    const i32 clamped_ = riseTicks > riseDuration ? riseDuration : riseTicks;
    const f32 t_ = 1.0f - static_cast<f32>(clamped_) / static_cast<f32>(riseDuration);
    const f32 alpha0_ = Clamp(startAlpha, 0.0f, 1.0f);
    const f32 reveal0_ = Clamp(startReveal, 0.0f, 1.0f);
    const f32 dim0_ = Clamp(fxDim, 0.0f, 1.0f);
    const f32 read_ = readFraction > 0.0f ? readFraction : 1.0f;
    const f32 u_ = Clamp(t_ / read_, 0.0f, 1.0f);
    rise_.m_Alpha = alpha0_ + (1.0f - alpha0_) * t_;
    rise_.m_Reveal = reveal0_ + (1.0f - reveal0_) * t_;
    (void)u_;
    rise_.m_FxScale = dim0_;
    rise_.m_Active = true;
    return rise_;
}

void SortUnitsByFeet(std::vector<SpriteDrawItem>& items)
{
    std::stable_sort(items.begin(), items.end(), [](const SpriteDrawItem& a, const SpriteDrawItem& b) {
        if (a.m_Player != b.m_Player)
            return !a.m_Player;
        if (a.m_FootY != b.m_FootY)
            return a.m_FootY < b.m_FootY;
        return a.m_Id < b.m_Id;
    });
}

} // namespace Rn
