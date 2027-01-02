#include "Terrain.h"

#include <algorithm>
#include <ranges>

namespace Rn {

const TerrainPropDef* TerrainAtlas::FindProp(const std::string& id) const
{
    for (const TerrainPropDef& prop_ : m_Props) {
        if (prop_.m_Id == id)
            return &prop_;
    }
    return nullptr;
}

const TerrainAtlasRegion* TerrainAtlas::FindGroundByRect(const TerrainRect& rect) const
{
    for (const TerrainAtlasRegion& tile_ : m_GroundTiles) {
        if (tile_.m_Rect.m_X == rect.m_X && tile_.m_Rect.m_Y == rect.m_Y &&
            tile_.m_Rect.m_W == rect.m_W && tile_.m_Rect.m_H == rect.m_H)
            return &tile_;
    }
    return nullptr;
}

bool TerrainAtlas::OverlayContains(const TerrainRect& cell) const
{
    for (const TerrainAtlasRegion& overlay_ : m_Overlays) {
        const TerrainRect& rect_ = overlay_.m_Rect;
        const i64 cellRight_ = static_cast<i64>(cell.m_X) + static_cast<i64>(cell.m_W);
        const i64 cellBottom_ = static_cast<i64>(cell.m_Y) + static_cast<i64>(cell.m_H);
        const i64 rectRight_ = static_cast<i64>(rect_.m_X) + static_cast<i64>(rect_.m_W);
        const i64 rectBottom_ = static_cast<i64>(rect_.m_Y) + static_cast<i64>(rect_.m_H);
        if (cell.m_X >= rect_.m_X && cell.m_Y >= rect_.m_Y && cellRight_ <= rectRight_ &&
            cellBottom_ <= rectBottom_)
            return true;
    }
    return false;
}

f32 PropWorldBaseLine(const TerrainProp& prop, const TerrainPropDef& def)
{
    return prop.m_Top + static_cast<f32>(def.m_BaseLine);
}

Vec2 PropDrawOrigin(const TerrainProp& prop)
{
    return {prop.m_Left, prop.m_Top};
}

TerrainCollision PropWorldFootprint(const TerrainProp& prop)
{
    const i32 footX_ = prop.m_FlipX ? static_cast<i32>(prop.m_Width) - prop.m_Footprint.m_X -
                                          prop.m_Footprint.m_W
                                    : prop.m_Footprint.m_X;
    TerrainCollision footprint_;
    footprint_.m_ObjectId = prop.m_ObjectId;
    footprint_.m_PropObjectId = prop.m_ObjectId;
    footprint_.m_Name = prop.m_Asset;
    footprint_.m_X = prop.m_Left + static_cast<f32>(footX_);
    footprint_.m_Y = prop.m_Top + static_cast<f32>(prop.m_Footprint.m_Y);
    footprint_.m_W = static_cast<f32>(prop.m_Footprint.m_W);
    footprint_.m_H = static_cast<f32>(prop.m_Footprint.m_H);
    return footprint_;
}

void SortDrawItems(std::vector<DrawItem>& items)
{
    std::ranges::sort(items, [](const DrawItem& a, const DrawItem& b) {
        if (a.m_BaseLine != b.m_BaseLine)
            return a.m_BaseLine < b.m_BaseLine;
        const bool aProp_ = a.m_Kind == DrawKind::Prop;
        const bool bProp_ = b.m_Kind == DrawKind::Prop;
        if (aProp_ != bProp_)
            return aProp_;
        return a.m_Order < b.m_Order;
    });
}

} // namespace Rn
