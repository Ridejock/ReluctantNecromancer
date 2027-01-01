#include "UnitSprite.h"

namespace Rn {

const UnitSpriteDef* UnitSpriteAtlasDef::Find(const std::string& id) const
{
    for (const UnitSpriteDef& unit_ : m_Units) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

SpriteCell UnitSpriteAtlasDef::Cell() const
{
    SpriteCell cell_;
    cell_.m_Width = m_CellWidth;
    cell_.m_Height = m_CellHeight;
    cell_.m_AnchorX = m_AnchorX;
    cell_.m_AnchorY = m_AnchorY;
    cell_.m_Scale = m_Scale;
    return cell_;
}

void UnitSprites::Start(const UnitSpriteAtlasDef& def)
{
    m_Def = def;
    Reset();
}

void UnitSprites::Reset()
{
    m_Poses.clear();
}

bool UnitSprites::HasSprite(const std::string& defId) const
{
    return m_Def.Find(defId) != nullptr;
}

SpriteFacing UnitSprites::Facing(u32 unitId) const
{
    const auto it_ = m_Poses.find(unitId);
    if (it_ == m_Poses.end())
        return SpriteFacing::South;
    return it_->second.m_Facing;
}

SpritePose UnitSprites::Pose(u32 unitId) const
{
    return IdleSpritePose(Facing(unitId));
}

RisePresentation UnitSprites::Rise(const Unit& unit, i32 riseDuration) const
{
    if (unit.m_State != UnitState::Rising)
        return {};
    return RiseIn(unit.m_RiseTicks, riseDuration, m_Def.m_RiseStartAlpha, m_Def.m_RiseLiftPx);
}

void UnitSprites::ApplyFacing(PoseState& pose, const Vec2& delta)
{
    pose.m_Facing = FacingFromDelta(delta, pose.m_Facing);
}

const Unit* UnitSprites::FindUnit(const SimState& state, u32 id) const
{
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

void UnitSprites::Observe(const SimState& state)
{
    std::unordered_map<u32, PoseState> next_;
    next_.reserve(state.m_Units.size());
    for (const Unit& unit_ : state.m_Units) {
        if (!unit_.m_Alive || !HasSprite(unit_.m_DefId))
            continue;
        PoseState pose_{};
        const auto prev_ = m_Poses.find(unit_.m_Id);
        if (prev_ != m_Poses.end())
            pose_ = prev_->second;

        if (!pose_.m_HasPose) {
            pose_.m_Prev = unit_.m_Position;
            pose_.m_HasPose = true;
            next_[unit_.m_Id] = pose_;
            continue;
        }

        const Vec2 moved_ = unit_.m_Position - pose_.m_Prev;
        const bool attacking_ =
            unit_.m_State == UnitState::Attack || unit_.m_State == UnitState::Windup;
        if (attacking_ && unit_.m_TargetId != 0) {
            const Unit* target_ = FindUnit(state, unit_.m_TargetId);
            if (target_ != nullptr && target_->m_Alive)
                ApplyFacing(pose_, target_->m_Position - unit_.m_Position);
            else
                ApplyFacing(pose_, moved_);
        } else {
            ApplyFacing(pose_, moved_);
        }
        pose_.m_Prev = unit_.m_Position;
        next_[unit_.m_Id] = pose_;
    }
    m_Poses.swap(next_);
}

void UnitSprites::DebugMove(u32 unitId, const Vec2& from, const Vec2& to)
{
    PoseState& pose_ = m_Poses[unitId];
    if (!pose_.m_HasPose) {
        pose_.m_Prev = from;
        pose_.m_HasPose = true;
    }
    ApplyFacing(pose_, to - from);
    pose_.m_Prev = to;
}

void UnitSprites::DebugAttack(u32 unitId, const Vec2& from, const Vec2& target)
{
    PoseState& pose_ = m_Poses[unitId];
    pose_.m_Prev = from;
    pose_.m_HasPose = true;
    ApplyFacing(pose_, target - from);
}

} // namespace Rn
