#pragma once

#include "SpriteAtlas.h"
#include "Sim/Sim.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace Rn {

struct UnitSpriteDef {
    std::string m_Id;
    std::string m_Idle;
    i32 m_CharacterHeight = 36;
};

struct UnitSpriteAtlasDef {
    i32 m_CellWidth = 48;
    i32 m_CellHeight = 48;
    i32 m_AnchorX = 24;
    i32 m_AnchorY = 47;
    i32 m_Scale = 1;
    i32 m_HealthBarPad = 3;
    f32 m_RiseStartAlpha = 0.35f;
    f32 m_RiseLiftPx = 10.0f;
    std::vector<UnitSpriteDef> m_Units;

    [[nodiscard]] const UnitSpriteDef* Find(const std::string& id) const;
    [[nodiscard]] SpriteCell Cell() const;
};

// Presentation-only infantry sprites. Reads sim snapshots and never writes sim state.
class UnitSprites {
public:
    void Start(const UnitSpriteAtlasDef& def);
    void Reset();
    void Observe(const SimState& state);

    [[nodiscard]] const UnitSpriteAtlasDef& Def() const { return m_Def; }
    [[nodiscard]] bool HasSprite(const std::string& defId) const;
    [[nodiscard]] SpriteFacing Facing(u32 unitId) const;
    [[nodiscard]] SpritePose Pose(u32 unitId) const;
    [[nodiscard]] RisePresentation Rise(const Unit& unit, i32 riseDuration) const;

    // Test helper that still goes through the same facing rule.
    void DebugMove(u32 unitId, const Vec2& from, const Vec2& to);
    void DebugAttack(u32 unitId, const Vec2& from, const Vec2& target);

private:
    struct PoseState {
        SpriteFacing m_Facing = SpriteFacing::South;
        Vec2 m_Prev;
        bool m_HasPose = false;
    };

    void ApplyFacing(PoseState& pose, const Vec2& delta);
    [[nodiscard]] const Unit* FindUnit(const SimState& state, u32 id) const;

    UnitSpriteAtlasDef m_Def;
    std::unordered_map<u32, PoseState> m_Poses;
};

} // namespace Rn
