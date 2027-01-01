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
    const auto it_ = m_Poses.find(unitId);
    if (it_ == m_Poses.end())
        return IdleSpritePose(SpriteFacing::South);
    if (it_->second.m_Walking)
        return WalkSpritePose(it_->second.m_Facing, it_->second.m_WalkFrame);
    return IdleSpritePose(it_->second.m_Facing);
}

i32 UnitSprites::WalkFrame(u32 unitId) const
{
    const auto it_ = m_Poses.find(unitId);
    if (it_ == m_Poses.end())
        return 0;
    return it_->second.m_WalkFrame;
}

f32 UnitSprites::WalkDistance(u32 unitId) const
{
    const auto it_ = m_Poses.find(unitId);
    if (it_ == m_Poses.end())
        return 0.0f;
    return it_->second.m_WalkDistance;
}

bool UnitSprites::Walking(u32 unitId) const
{
    const auto it_ = m_Poses.find(unitId);
    if (it_ == m_Poses.end())
        return false;
    return it_->second.m_Walking;
}

RisePresentation UnitSprites::Rise(const Unit& unit, i32 riseDuration) const
{
    if (unit.m_State != UnitState::Rising)
        return {};
    return RiseIn(unit.m_RiseTicks, riseDuration, m_Def.m_RiseStartAlpha, m_Def.m_RiseStartReveal,
                  m_Def.m_RiseFxDim, m_Def.m_RiseReadFraction);
}

bool UnitSprites::ShowHealthBar(i32 health, i32 maxHealth) const
{
    if (!m_Def.m_HideFullHealthBar)
        return true;
    return maxHealth <= 0 || health < maxHealth;
}

i32 UnitSprites::HoldTicks() const
{
    return SecondsToTicks(m_Def.m_FacingHold);
}

void UnitSprites::ApplyFacing(PoseState& pose, const Vec2& delta, bool overrideHold, bool instant)
{
    if (pose.m_HoldTicks > 0)
        --pose.m_HoldTicks;
    const SpriteFacing next_ =
        FacingFromDeltaAxis(delta, pose.m_Facing, m_Def.m_FacingAxisRatio);
    if (next_ == pose.m_Facing) {
        pose.m_PendingTicks = 0;
        return;
    }
    if (!overrideHold && pose.m_PendingTicks == 0) {
        const f32 speed_ = Length(delta) / kSimDt;
        if (speed_ < m_Def.m_FacingMinSpeed)
            return;
        if (Length(delta) < m_Def.m_FacingMinDistance)
            return;
        if (pose.m_HoldTicks > 0)
            return;
    }
    if (pose.m_Pending != next_) {
        pose.m_Pending = next_;
        pose.m_PendingTicks = 1;
    } else {
        ++pose.m_PendingTicks;
    }
    const i32 need_ = instant ? 1 : (m_Def.m_FacingConfirmTicks > 0 ? m_Def.m_FacingConfirmTicks : 1);
    if (pose.m_PendingTicks < need_)
        return;
    pose.m_Facing = next_;
    pose.m_HoldTicks = HoldTicks();
    pose.m_PendingTicks = 0;
}

void UnitSprites::ApplyWalk(PoseState& pose, f32 dist)
{
    AdvanceWalk(pose.m_WalkDistance, pose.m_WalkFrame, pose.m_Walking, dist,
                m_Def.m_WalkPixelsPerFrame, m_Def.m_WalkFrames, m_Def.m_WalkMinDistance);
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
        ApplyWalk(pose_, Length(moved_));
        const bool attacking_ =
            unit_.m_State == UnitState::Attack || unit_.m_State == UnitState::Windup;
        if (attacking_ && unit_.m_TargetId != 0) {
            const Unit* target_ = FindUnit(state, unit_.m_TargetId);
            if (target_ != nullptr && target_->m_Alive) {
                pose_.m_FaceDelta = {};
                const bool newTarget_ = pose_.m_FaceTarget != unit_.m_TargetId;
                pose_.m_FaceTarget = unit_.m_TargetId;
                ApplyFacing(pose_, target_->m_Position - unit_.m_Position, newTarget_);
            } else {
                pose_.m_FaceDelta += moved_;
                if (Length(pose_.m_FaceDelta) >= m_Def.m_FacingMinDistance || pose_.m_PendingTicks > 0) {
                    const SpriteFacing before_ = pose_.m_Facing;
                    ApplyFacing(pose_, pose_.m_FaceDelta, false);
                    if (pose_.m_Facing != before_)
                        pose_.m_FaceDelta = {};
                } else if (pose_.m_HoldTicks > 0) {
                    --pose_.m_HoldTicks;
                }
            }
        } else {
            pose_.m_FaceDelta += moved_;
            if (Length(pose_.m_FaceDelta) >= m_Def.m_FacingMinDistance || pose_.m_PendingTicks > 0) {
                const SpriteFacing before_ = pose_.m_Facing;
                ApplyFacing(pose_, pose_.m_FaceDelta, false);
                if (pose_.m_Facing != before_)
                    pose_.m_FaceDelta = {};
            } else if (pose_.m_HoldTicks > 0) {
                --pose_.m_HoldTicks;
            }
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
    ApplyFacing(pose_, to - from, true, true);
    ApplyWalk(pose_, Length(to - from));
    pose_.m_Prev = to;
}

void UnitSprites::DebugAttack(u32 unitId, const Vec2& from, const Vec2& target)
{
    PoseState& pose_ = m_Poses[unitId];
    pose_.m_Prev = from;
    pose_.m_HasPose = true;
    ApplyFacing(pose_, target - from, true, true);
}

} // namespace Rn
