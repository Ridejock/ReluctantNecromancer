#pragma once

#include "Sim/Types.h"

#include <string>
#include <vector>

namespace Rn {

inline constexpr u32 kTileFlipH = 0x80000000u;
inline constexpr u32 kTileFlipV = 0x40000000u;
inline constexpr u32 kTileFlipD = 0x20000000u;
inline constexpr u32 kTileGidMask = 0x1FFFFFFFu;

struct TerrainRect {
    i32 m_X = 0;
    i32 m_Y = 0;
    i32 m_W = 0;
    i32 m_H = 0;
};

struct TerrainAtlasRegion {
    std::string m_Id;
    TerrainRect m_Rect;
};

struct TerrainPropDef {
    std::string m_Id;
    TerrainRect m_Rect;
    i32 m_AnchorX = 0;
    i32 m_BaseLine = 0;
    TerrainRect m_Footprint;
    bool m_Solid = false;
};

struct TerrainTile {
    u32 m_Gid = 0;
    bool m_FlipX = false;
    bool m_FlipY = false;
    TerrainRect m_Atlas;
};

struct TerrainProp {
    i32 m_ObjectId = 0;
    std::string m_Asset;
    f32 m_TiledX = 0.0f;
    f32 m_TiledY = 0.0f;
    f32 m_Left = 0.0f;
    f32 m_Top = 0.0f;
    f32 m_Width = 0.0f;
    f32 m_Height = 0.0f;
    f32 m_BaseLine = 0.0f;
    TerrainRect m_Atlas;
    TerrainRect m_Footprint;
    bool m_Solid = false;
    bool m_FlipX = false;
    bool m_FlipY = false;
};

struct TerrainCollision {
    i32 m_ObjectId = 0;
    i32 m_PropObjectId = 0;
    std::string m_Name;
    f32 m_X = 0.0f;
    f32 m_Y = 0.0f;
    f32 m_W = 0.0f;
    f32 m_H = 0.0f;
};

enum class DrawKind : u8 { Prop, Corpse, Unit, Player, Fx, Death, BossBody };

struct DrawItem {
    f32 m_BaseLine = 0.0f;
    DrawKind m_Kind = DrawKind::Unit;
    i32 m_Index = 0;
    i32 m_Order = 0;
};

struct TerrainAtlas {
    std::string m_Image;
    std::string m_ResolvedImage;
    i32 m_Grid = 16;
    i32 m_Width = 0;
    i32 m_Height = 0;
    i32 m_Margin = 0;
    i32 m_Spacing = 0;
    std::vector<TerrainAtlasRegion> m_GroundTiles;
    std::vector<TerrainAtlasRegion> m_Overlays;
    std::vector<TerrainPropDef> m_Props;

    [[nodiscard]] const TerrainPropDef* FindProp(const std::string& id) const;
    [[nodiscard]] const TerrainAtlasRegion* FindGroundByRect(const TerrainRect& rect) const;
    [[nodiscard]] bool OverlayContains(const TerrainRect& cell) const;
};

struct TerrainMap {
    i32 m_Width = 0;
    i32 m_Height = 0;
    i32 m_TileWidth = 0;
    i32 m_TileHeight = 0;
    std::string m_AtlasImage;
    std::vector<TerrainTile> m_Floor;
    std::vector<TerrainTile> m_Overlays;
    std::vector<TerrainProp> m_Props;
    std::vector<TerrainCollision> m_CollisionCandidates;

    [[nodiscard]] f32 PixelWidth() const
    {
        return static_cast<f32>(m_Width) * static_cast<f32>(m_TileWidth);
    }
    [[nodiscard]] f32 PixelHeight() const
    {
        return static_cast<f32>(m_Height) * static_cast<f32>(m_TileHeight);
    }
};

// Tiled stores a tile object's y as the bottom edge. The last pixel row is y-1.
[[nodiscard]] constexpr f32 TiledBottomToBaseLine(f32 tiledY)
{
    return tiledY - 1.0f;
}

[[nodiscard]] f32 PropWorldBaseLine(const TerrainProp& prop, const TerrainPropDef& def);
[[nodiscard]] Vec2 PropDrawOrigin(const TerrainProp& prop);
// World-space ground footprint of a placed prop, honouring horizontal flips.
[[nodiscard]] TerrainCollision PropWorldFootprint(const TerrainProp& prop);

void SortDrawItems(std::vector<DrawItem>& items);

} // namespace Rn
