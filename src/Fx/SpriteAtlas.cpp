#include "SpriteAtlas.h"

#include <algorithm>
#include <cmath>

namespace Rn {

SpriteFacing FacingFromDelta(const Vec2& delta, SpriteFacing fallback)
{
    if (std::fabs(delta.x) > kSpriteMoveEpsilon)
        return delta.x > 0.0f ? SpriteFacing::East : SpriteFacing::West;
    if (std::fabs(delta.y) > kSpriteMoveEpsilon)
        return delta.y > 0.0f ? SpriteFacing::South : SpriteFacing::North;
    return fallback;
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

RisePresentation RiseIn(i32 riseTicks, i32 riseDuration, f32 startAlpha, f32 liftPx)
{
    RisePresentation rise_;
    if (riseDuration <= 0 || riseTicks <= 0) {
        rise_.m_Alpha = 1.0f;
        rise_.m_OffsetY = 0.0f;
        rise_.m_Active = false;
        return rise_;
    }
    const i32 clamped_ = riseTicks > riseDuration ? riseDuration : riseTicks;
    const f32 t_ = 1.0f - static_cast<f32>(clamped_) / static_cast<f32>(riseDuration);
    const f32 alpha0_ = Clamp(startAlpha, 0.0f, 1.0f);
    rise_.m_Alpha = alpha0_ + (1.0f - alpha0_) * t_;
    rise_.m_OffsetY = liftPx * (1.0f - t_);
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
