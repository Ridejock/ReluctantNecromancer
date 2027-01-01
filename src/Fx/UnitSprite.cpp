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
    m_Falls.clear();
    m_UndeadDeaths.clear();
    m_PrevUndead.clear();
    m_HavePhase = false;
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
    if (it_->second.m_AttackColumn >= 0)
        return AttackSpritePose(it_->second.m_Facing, it_->second.m_AttackColumn);
    if (it_->second.m_Walking && it_->second.m_HasWalk && !it_->second.m_HoldIdle)
        return WalkSpritePose(it_->second.m_Facing, it_->second.m_WalkFrame);
    return IdleSpritePose(it_->second.m_Facing);
}

i32 UnitSprites::AttackColumn(u32 unitId) const
{
    const auto it_ = m_Poses.find(unitId);
    if (it_ == m_Poses.end())
        return -1;
    return it_->second.m_AttackColumn;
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

void UnitSprites::ApplyAttack(PoseState& pose, const Unit& unit, const SimState& state,
                              const UnitSpriteDef& sprite)
{
    if (!sprite.m_Attack.Enabled() || unit.m_State == UnitState::Rising ||
        unit.m_State == UnitState::Dead) {
        pose.m_AttackColumn = -1;
        pose.m_AttackTicks = 0;
        return;
    }

    const Unit* target_ = unit.m_TargetId != 0 ? FindUnit(state, unit.m_TargetId) : nullptr;
    const bool engaged_ = (unit.m_State == UnitState::Attack || unit.m_State == UnitState::Rising ||
                           unit.m_State == UnitState::Dead) &&
                          target_ != nullptr && target_->m_Alive &&
                          Distance(unit.m_Position, target_->m_Position) <=
                              unit.m_AttackRange + target_->m_Radius;
    if (!engaged_) {
        pose.m_AttackColumn = -1;
        pose.m_AttackTicks = 0;
        return;
    }

    const bool hit_ = unit.m_LastHitTick >= 0 && unit.m_LastHitTick != pose.m_SeenHitTick;
    if (hit_)
        pose.m_SeenHitTick = unit.m_LastHitTick;

    const i32 strikeTicks_ = SecondsToTicks(static_cast<f32>(sprite.m_Attack.m_StrikeMs) / 1000.0f);
    const i32 recoveryTicks_ =
        SecondsToTicks(static_cast<f32>(sprite.m_Attack.m_RecoveryMs) / 1000.0f);
    const i32 windupTicks_ = SecondsToTicks(static_cast<f32>(sprite.m_Attack.m_WindupMs) / 1000.0f);

    if (hit_) {
        pose.m_AttackColumn = 1;
        pose.m_AttackTicks = strikeTicks_;
        return;
    }
    if (pose.m_AttackColumn == 1 || pose.m_AttackColumn == 2) {
        if (pose.m_AttackTicks > 1) {
            --pose.m_AttackTicks;
            return;
        }
        if (pose.m_AttackColumn == 1) {
            pose.m_AttackColumn = 2;
            pose.m_AttackTicks = recoveryTicks_;
            return;
        }
        pose.m_AttackColumn = -1;
        pose.m_AttackTicks = 0;
    }

    // Cooldown 0 while engaged means the sim is still waiting to land the hit
    // (first contact already resolved, or an invulnerable target held it).
    if (unit.m_AttackCooldown == 0 || unit.m_AttackCooldown <= windupTicks_) {
        pose.m_AttackColumn = 0;
        pose.m_AttackTicks = 0;
    }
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
        } else {
        const Vec2 moved_ = unit_.m_Position - pose_.m_Prev;
        ApplyWalk(pose_, Length(moved_));
        const bool attacking_ =
            unit_.m_State == UnitState::Attack || unit_.m_State == UnitState::Windup ||
            pose_.m_AttackColumn >= 0;
        const Unit* faceTarget_ =
            attacking_ && unit_.m_TargetId != 0 ? FindUnit(state, unit_.m_TargetId) : nullptr;
        if (faceTarget_ != nullptr && faceTarget_->m_Alive) {
            pose_.m_FaceDelta = {};
            pose_.m_FaceTarget = unit_.m_TargetId;
            pose_.m_CombatFacing = true;
            // Attack poses face the target immediately. Hold and confirm stay on walk facing.
            ApplyFacing(pose_, faceTarget_->m_Position - unit_.m_Position, true, true);
        } else if (pose_.m_CombatFacing) {
            // Keep the attack facing. Movement must pass the normal hold and confirm.
            pose_.m_CombatFacing = false;
            pose_.m_HoldTicks = HoldTicks();
            pose_.m_PendingTicks = 0;
            pose_.m_FaceDelta = {};
        } else {
            pose_.m_FaceDelta += moved_;
            if (Length(pose_.m_FaceDelta) >= m_Def.m_FacingMinDistance || pose_.m_PendingTicks > 0) {
                ApplyFacing(pose_, pose_.m_FaceDelta, false);
                pose_.m_FaceDelta = {};
            } else if (pose_.m_HoldTicks > 0) {
                --pose_.m_HoldTicks;
            }
        }
        }
        const UnitSpriteDef* sprite_ = m_Def.Find(unit_.m_DefId);
        if (sprite_ != nullptr) {
            pose_.m_HasWalk = !sprite_->m_Walk.empty();
            pose_.m_HoldIdle = !sprite_->m_Attack.Enabled() &&
                               (unit_.m_State == UnitState::Windup || unit_.m_State == UnitState::Attack);
            ApplyAttack(pose_, unit_, state, *sprite_);
        }
        pose_.m_Prev = unit_.m_Position;
        next_[unit_.m_Id] = pose_;
    }
    m_Poses.swap(next_);
    ObserveLifecycle(state);
}

SpriteCell UnitSprites::LifecycleCell() const
{
    SpriteCell cell_ = m_Def.Cell();
    cell_.m_AnchorX = m_Def.m_LifecycleAnchorX;
    cell_.m_AnchorY = m_Def.m_LifecycleAnchorY;
    return cell_;
}

bool UnitSprites::RaisePose(const Unit& unit, i32 riseDuration, SpritePose& pose) const
{
    const UnitSpriteDef* sprite_ = m_Def.Find(unit.m_DefId);
    if (sprite_ == nullptr || sprite_->m_Raise.empty() || unit.m_State != UnitState::Rising ||
        riseDuration <= 0)
        return false;
    const i32 elapsedTicks_ = riseDuration - unit.m_RiseTicks;
    const i32 elapsedMs_ = elapsedTicks_ > 0 ? (elapsedTicks_ * 1000) / kSimHz : 0;
    pose = {};
    pose.m_Sheet = SpriteSheet::Raise;
    pose.m_Column = elapsedMs_ < m_Def.m_RaiseLowMs ? 0 : 1;
    pose.m_Row = 0;
    pose.m_FlipX = false;
    return true;
}

bool UnitSprites::CorpsePose(const Corpse& corpse, i32 tick, SpritePose& pose) const
{
    if (corpse.m_Consumed || corpse.m_SourceUnit != "crown_infantry")
        return false;
    const UnitSpriteDef* sprite_ = m_Def.Find("crown_infantry");
    if (sprite_ == nullptr || sprite_->m_Death.empty())
        return false;
    pose = {};
    pose.m_Sheet = SpriteSheet::Death;
    pose.m_Row = 0;
    pose.m_FlipX = false;
    const auto fall_ = m_Falls.find(corpse.m_Id);
    const i32 fallTicks_ = SecondsToTicks(static_cast<f32>(m_Def.m_FallMs) / 1000.0f);
    if (fall_ != m_Falls.end() && fall_->second.m_Active && tick - fall_->second.m_StartTick < fallTicks_)
        pose.m_Column = 0;
    else
        pose.m_Column = 1;
    return true;
}

bool UnitSprites::UndeadDeathPose(u32 unitId, SpritePose& pose) const
{
    if (m_UndeadDeaths.find(unitId) == m_UndeadDeaths.end())
        return false;
    pose = {};
    pose.m_Sheet = SpriteSheet::Death;
    pose.m_Column = 0;
    pose.m_Row = 0;
    pose.m_FlipX = false;
    return true;
}

bool UnitSprites::HasUndeadDeath(u32 unitId) const
{
    return m_UndeadDeaths.find(unitId) != m_UndeadDeaths.end();
}

void UnitSprites::CollectUndeadDeaths(std::vector<u32>& ids) const
{
    ids.clear();
    for (const auto& entry_ : m_UndeadDeaths)
        ids.push_back(entry_.first);
}

Vec2 UnitSprites::UndeadDeathPosition(u32 unitId) const
{
    const auto it_ = m_UndeadDeaths.find(unitId);
    if (it_ == m_UndeadDeaths.end())
        return {};
    return it_->second.m_Position;
}

bool UnitSprites::CorpseHiddenByRise(const SimState& state, const Corpse& corpse) const
{
    for (const Unit& unit_ : state.m_Units) {
        if (!unit_.m_Alive || unit_.m_State != UnitState::Rising)
            continue;
        if (Distance(unit_.m_Position, corpse.m_Position) <= unit_.m_Radius)
            return true;
    }
    return false;
}

void UnitSprites::ObserveLifecycle(const SimState& state)
{
    const bool release_ = m_HavePhase && m_PrevPhase != BattlePhase::Victory &&
                          state.m_Phase == BattlePhase::Victory;
    std::unordered_map<u32, Vec2> liveUndead_;
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Alive && unit_.m_DefId == "undead_infantry")
            liveUndead_[unit_.m_Id] = unit_.m_Position;
    }
    for (auto it_ = m_UndeadDeaths.begin(); it_ != m_UndeadDeaths.end();) {
        if (it_->second.m_TicksLeft <= 1)
            it_ = m_UndeadDeaths.erase(it_);
        else {
            --it_->second.m_TicksLeft;
            ++it_;
        }
    }
    if (!release_ && state.m_Phase != BattlePhase::Victory) {
        const i32 deathTicks_ = SecondsToTicks(static_cast<f32>(m_Def.m_UndeadDeathMs) / 1000.0f);
        for (const auto& prev_ : m_PrevUndead) {
            if (liveUndead_.find(prev_.first) != liveUndead_.end())
                continue;
            DeathState death_;
            death_.m_Position = prev_.second;
            death_.m_TicksLeft = deathTicks_;
            m_UndeadDeaths[prev_.first] = death_;
        }
    }
    m_PrevUndead.swap(liveUndead_);

    for (const Corpse& corpse_ : state.m_Corpses) {
        if (corpse_.m_SourceUnit != "crown_infantry")
            continue;
        auto fall_ = m_Falls.find(corpse_.m_Id);
        if (fall_ == m_Falls.end()) {
            FallState started_;
            started_.m_StartTick = state.m_Tick;
            started_.m_Position = corpse_.m_Position;
            started_.m_Active = !corpse_.m_Consumed;
            m_Falls.emplace(corpse_.m_Id, started_);
            continue;
        }
        if (corpse_.m_Consumed)
            fall_->second.m_Active = false;
    }
    m_PrevPhase = state.m_Phase;
    m_HavePhase = true;
}

void UnitSprites::DebugMove(u32 unitId, const Vec2& from, const Vec2& to)
{
    PoseState& pose_ = m_Poses[unitId];
    pose_.m_HasWalk = true;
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
