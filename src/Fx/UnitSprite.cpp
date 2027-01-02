#include "UnitSprite.h"

#include <cmath>
#include <numbers>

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

SpriteCell UnitSpriteAtlasDef::CellFor(const UnitSpriteDef& unit, SpriteSheet sheet) const
{
    const usize index_ = static_cast<usize>(sheet);
    if (index_ < unit.m_SheetCells.size() && unit.m_SheetCells[index_])
        return *unit.m_SheetCells[index_];
    SpriteCell cell_ = Cell();
    if (sheet == SpriteSheet::Death || sheet == SpriteSheet::Raise) {
        cell_.m_AnchorX = m_LifecycleAnchorX;
        cell_.m_AnchorY = m_LifecycleAnchorY;
    }
    return cell_;
}

const BossDefeatDef* BossDefeatAtlasDef::Find(const std::string& id) const
{
    for (const BossDefeatDef& def_ : m_Units) {
        if (def_.m_Id == id)
            return &def_;
    }
    return nullptr;
}

bool GetBossDefeatPose(const BossDefeatBody& body, const BossDefeatDef& def, i32 tick,
                       i32 fadeStartTick, i32 fadeMs, BossDefeatPose& pose)
{
    const i32 elapsed_ = MaxI(0, tick - body.m_StartTick);
    const i32 buckleTicks_ = SecondsToTicks(static_cast<f32>(def.m_BuckleMs) / 1000.0f);
    pose.m_Column = elapsed_ < buckleTicks_ ? 0 : 1;
    pose.m_FlipX = body.m_FlipX;
    pose.m_Alpha = 1.0f;
    if (fadeStartTick >= 0 && tick > fadeStartTick) {
        const i32 fadeTicks_ = SecondsToTicks(static_cast<f32>(fadeMs) / 1000.0f);
        const i32 faded_ = tick - fadeStartTick;
        if (faded_ >= fadeTicks_)
            return false;
        pose.m_Alpha = 1.0f - static_cast<f32>(faded_) / static_cast<f32>(fadeTicks_);
    }
    return true;
}

Vec2 BossDefeatTopLeft(const Vec2& position, const SpriteCell& cell, bool flipX)
{
    // Mirroring flips the cell about its anchor, so the anchor stays on the position either way.
    (void)flipX;
    const f32 scale_ = static_cast<f32>(cell.m_Scale);
    return {position.x - static_cast<f32>(cell.m_AnchorX) * scale_,
            position.y - static_cast<f32>(cell.m_AnchorY) * scale_};
}

void UnitSprites::Start(const UnitSpriteAtlasDef& def)
{
    m_Def = def;
    Reset();
}

void UnitSprites::Reset()
{
    m_Poses.clear();
    m_ArrowVisuals.clear();
    m_ArrowDrawOffsets.clear();
    m_ArrowFlights.clear();
    m_Falls.clear();
    m_UndeadDeaths.clear();
    m_PrevUndead.clear();
    m_RiseCorpses.clear();
    m_PrevConsumed.clear();
    m_PrevRising.clear();
    m_HavePhase = false;
    m_BossBodies.clear();
    m_BossFacings.clear();
    m_BossFadeStartTick = -1;
    m_LastObserveTick = -1;
}

void UnitSprites::BeginActTransition(i32 tick)
{
    if (m_BossFadeStartTick < 0)
        m_BossFadeStartTick = tick;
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
    if (it_->second.m_SweepColumn >= 0) {
        SpritePose pose_ = AttackSpritePose(it_->second.m_Facing, it_->second.m_SweepColumn);
        pose_.m_Sheet = SpriteSheet::Sweep;
        return pose_;
    }
    if (it_->second.m_GroundColumn >= 0) {
        SpritePose pose_ = AttackSpritePose(it_->second.m_Facing, it_->second.m_GroundColumn);
        pose_.m_Sheet = SpriteSheet::GroundCast;
        return pose_;
    }
    if (it_->second.m_SeveranceColumn >= 0) {
        SpritePose pose_ = AttackSpritePose(it_->second.m_Facing, it_->second.m_SeveranceColumn);
        pose_.m_Sheet = SpriteSheet::Severance;
        return pose_;
    }
    if (it_->second.m_RangedColumn >= 0) {
        const SpriteFacing facing_ = it_->second.m_RangedColumn >= 2 ? it_->second.m_RangedReleaseFacing
                                                                    : it_->second.m_Facing;
        return AttackSpritePose(facing_, it_->second.m_RangedColumn);
    }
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
                pose.m_WalkPixelsPerFrame.value_or(m_Def.m_WalkPixelsPerFrame),
                m_Def.m_WalkFrames, m_Def.m_WalkMinDistance);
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

namespace {
i32 TicksFromMs(i32 ms)
{
    return static_cast<i32>((static_cast<i64>(ms) * kSimHz + 500) / 1000);
}
}

SpritePoint RangedReleaseAnchor(const UnitSpriteAtlasDef& atlas, const UnitSpriteDef& sprite,
                                SpriteFacing facing)
{
    const SpriteCell cell_ = atlas.CellFor(sprite, SpriteSheet::Attack);
    SpritePoint point_ = sprite.m_RangedAttack.m_ReleaseAnchors[static_cast<usize>(FacingAtlasRow(facing))];
    if (SpriteFlipX(facing))
        point_.m_X = MirrorLocalX(point_.m_X, cell_.m_Width);
    return point_;
}

i32 ArrowDirectionColumn(const Vec2& velocity, i32 fallback)
{
    if (velocity.x == 0.0f && velocity.y == 0.0f)
        return fallback;
    constexpr f64 kSector = 360.0 / static_cast<f64>(kArrowDirections);
    f64 degrees_ = std::atan2(-static_cast<f64>(velocity.y), static_cast<f64>(velocity.x)) * 180.0 /
                   std::numbers::pi;
    if (degrees_ < 0.0)
        degrees_ += 360.0;
    return static_cast<i32>(std::floor((degrees_ + kSector * 0.5) / kSector)) % kArrowDirections;
}

const UnitSpriteDef* UnitSprites::ArrowSource(const Projectile& arrow) const
{
    if (arrow.m_Kind != ProjectileKind::Arrow)
        return nullptr;
    const auto flight_ = m_ArrowFlights.find(arrow.m_Id);
    if (flight_ != m_ArrowFlights.end() && !flight_->second.m_DefId.empty()) {
        const UnitSpriteDef* source_ = m_Def.Find(flight_->second.m_DefId);
        return source_ != nullptr && source_->m_RangedAttack.m_Arrow.Enabled() ? source_ : nullptr;
    }
    for (const UnitSpriteDef& unit_ : m_Def.m_Units) {
        if (unit_.m_RangedAttack.m_Arrow.Enabled() && unit_.m_Faction == arrow.m_Faction)
            return &unit_;
    }
    return nullptr;
}

i32 UnitSprites::ArrowColumn(const Projectile& arrow) const
{
    const auto flight_ = m_ArrowFlights.find(arrow.m_Id);
    if (flight_ == m_ArrowFlights.end())
        return ArrowDirectionColumn(arrow.m_Velocity, 0);
    if (arrow.m_Velocity.x == flight_->second.m_Velocity.x && arrow.m_Velocity.y == flight_->second.m_Velocity.y)
        return flight_->second.m_Column;
    return ArrowDirectionColumn(arrow.m_Velocity, flight_->second.m_Column);
}

Vec2 UnitSprites::ArrowDrawPosition(const Projectile& arrow) const
{
    const auto it_ = m_ArrowDrawOffsets.find(arrow.m_Id);
    return it_ == m_ArrowDrawOffsets.end() ? arrow.m_Position : arrow.m_Position + it_->second;
}

void UnitSprites::ApplyRangedAttack(PoseState& pose, const Unit& unit, const SimState& state,
                                    const UnitSpriteDef& sprite)
{
    const UnitRangedAttackDef& ranged_ = sprite.m_RangedAttack;
    const bool fired_ = unit.m_LastArrowId != 0 && unit.m_LastArrowId != pose.m_SeenArrowId;
    pose.m_SeenArrowId = unit.m_LastArrowId;
    if (!ranged_.Enabled() || unit.m_State == UnitState::Rising || unit.m_State == UnitState::Dead) {
        pose.m_RangedColumn = -1;
        return;
    }

    if (fired_) {
        pose.m_RangedColumn = 2;
        pose.m_RangedReleaseTick = state.m_Tick;
        pose.m_RangedReleaseFacing = pose.m_Facing;
        const SpriteCell cell_ = m_Def.CellFor(sprite, SpriteSheet::Attack);
        const SpritePoint anchor_ = RangedReleaseAnchor(m_Def, sprite, pose.m_Facing);
        Vec2 origin_;
        // Match the sprite renderer's pixel snapping.
        const f32 scale_ = static_cast<f32>(cell_.m_Scale);
        const Vec2 top_ = SpriteCellTopLeft(unit.m_LastArrowShooter, cell_);
        origin_ = {std::round(top_.x) + static_cast<f32>(anchor_.m_X) * scale_,
                   std::round(top_.y) + static_cast<f32>(anchor_.m_Y) * scale_};
        ArrowFlight flight_;
        flight_.m_DefId = unit.m_DefId;
        switch (pose.m_Facing) {
        case SpriteFacing::South: flight_.m_Column = 6; break;
        case SpriteFacing::East: flight_.m_Column = 0; break;
        case SpriteFacing::North: flight_.m_Column = 2; break;
        case SpriteFacing::West: flight_.m_Column = 4; break;
        }
        for (const Projectile& arrow_ : state.m_Projectiles) {
            if (arrow_.m_Id == unit.m_LastArrowId) {
                flight_.m_Velocity = arrow_.m_Velocity;
                flight_.m_Column = ArrowDirectionColumn(arrow_.m_Velocity, flight_.m_Column);
                m_ArrowFlights[arrow_.m_Id] = flight_;
                m_ArrowVisuals[arrow_.m_Id] = {origin_ - arrow_.m_Position, state.m_Tick,
                                               MaxI(1, TicksFromMs(ranged_.m_ArrowAlignMs))};
                break;
            }
        }
        return;
    }

    if (unit.m_State == UnitState::Windup) {
        const Unit* target_ = unit.m_TargetId != 0 ? FindUnit(state, unit.m_TargetId) : nullptr;
        if (target_ == nullptr || !target_->m_Alive) {
            pose.m_RangedColumn = -1;
            return;
        }
        const i64 duration_ = MaxI(1, unit.m_WindupDuration);
        const i64 total_ = static_cast<i64>(ranged_.m_NockMs) + ranged_.m_FullDrawMs;
        const i64 switch_ = (duration_ * ranged_.m_NockMs + total_ / 2) / total_;
        // The simulation decrements the wind-up on its first tick, which is displayed time zero.
        const i64 elapsed_ = MaxI(0, unit.m_WindupDuration - unit.m_WindupTicks - 1);
        pose.m_RangedColumn = elapsed_ < switch_ ? 0 : 1;
        return;
    }

    const i32 postShot_ = state.m_Tick - pose.m_RangedReleaseTick;
    // Facing was resolved above with the existing rules; only the displayed pose becomes a walk.
    if (pose.m_Walking && pose.m_RangedReleaseTick >= 0 &&
        postShot_ < MaxI(1, TicksFromMs(ranged_.m_ReleaseMs)) + MaxI(1, TicksFromMs(ranged_.m_RecoveryMs)))
        pose.m_HoldIdle = false;

    if (pose.m_RangedColumn >= 2 && !pose.m_Walking) {
        const i32 elapsed_ = state.m_Tick - pose.m_RangedReleaseTick;
        const i32 release_ = MaxI(1, TicksFromMs(ranged_.m_ReleaseMs));
        const i32 recovery_ = MaxI(1, TicksFromMs(ranged_.m_RecoveryMs));
        pose.m_RangedColumn = elapsed_ < release_ ? 2 : (elapsed_ < release_ + recovery_ ? 3 : -1);
        return;
    }
    // Cancelled wind-up, resumed movement, or no active attack.
    pose.m_RangedColumn = -1;
}

const Unit* UnitSprites::FindUnit(const SimState& state, u32 id) const
{
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

i32 SweepSpriteColumn(const Unit& unit, const SweepDef& sweep, i32 frameMs)
{
    switch (unit.m_SweepPhase) {
    case SweepPhase::Brace:
        return 0;
    case SweepPhase::Windup: {
        const i64 elapsed_ = MaxI(0, sweep.m_WindupTicks - unit.m_SweepTicks);
        // One shift to B at the switch point, rounded to the nearest tick like the sim timings.
        const i64 switch_ = (static_cast<i64>(kSimHz) * MaxI(1, frameMs) + 500) / 1000;
        return elapsed_ < switch_ ? 1 : 2;
    }
    case SweepPhase::Sweep:
        return 3;
    case SweepPhase::Recovery:
        return 4;
    case SweepPhase::None:
        break;
    }
    return -1;
}

i32 GroundCastSpriteColumn(const Unit& unit, const GroundDef& ground, i32 frameMs)
{
    switch (unit.m_CastPhase) {
    case GroundPhase::Gather:
        return 0;
    case GroundPhase::Invocation: {
        const i64 elapsed_ = MaxI(0, ground.m_InvocationTicks - unit.m_CastTicks);
        const i64 switch_ = (static_cast<i64>(kSimHz) * MaxI(1, frameMs) + 500) / 1000;
        return elapsed_ < switch_ ? 1 : 2;
    }
    case GroundPhase::Release:
        return 3;
    case GroundPhase::Recovery:
        return 4;
    case GroundPhase::None:
        break;
    }
    return -1;
}

SpritePoint GroundCastRingAnchor(const SpritePose& pose)
{
    // Rows: South, East, North. Columns follow the ground cast sheet.
    constexpr SpritePoint anchors_[3][5] = {
        {SpritePoint{21, 18}, SpritePoint{17, 12}, SpritePoint{17, 11}, SpritePoint{16, 21}, SpritePoint{22, 19}},
        {SpritePoint{48, 17}, SpritePoint{49, 12}, SpritePoint{49, 11}, SpritePoint{53, 20}, SpritePoint{47, 19}},
        {SpritePoint{43, 18}, SpritePoint{47, 12}, SpritePoint{47, 11}, SpritePoint{48, 20}, SpritePoint{42, 19}},
    };
    if (pose.m_Row < 0 || pose.m_Row >= 3 || pose.m_Column < 0 || pose.m_Column >= 5)
        return {};
    SpritePoint anchor_ = anchors_[pose.m_Row][pose.m_Column];
    if (pose.m_FlipX)
        anchor_.m_X = MirrorLocalX(anchor_.m_X, 64);
    return anchor_;
}

// Severance sheet columns: gather, channel A, channel B, release, recovery.
i32 SeveranceSpriteColumn(const Unit& unit, const SeveranceDef& severance, i32 frameMs)
{
    switch (unit.m_SeverancePhase) {
    case SeverancePhase::Gather:
        return 0;
    case SeverancePhase::Channel: {
        // Display only: A from the channel start, one switch to B at the tick nearest
        // frameMs, then B until release.
        const i64 elapsed_ = MaxI(0, severance.m_ChannelTicks - unit.m_SeveranceTicks);
        const i64 switchTick_ = (static_cast<i64>(frameMs) * kSimHz + 500) / 1000;
        return elapsed_ >= switchTick_ ? 2 : 1;
    }
    case SeverancePhase::Release:
        return 3;
    case SeverancePhase::Recovery:
        return 4;
    case SeverancePhase::None:
        break;
    }
    return -1;
}

SweepTelegraph GetSweepTelegraph(const Unit& unit, const SweepDef& sweep, bool reduced)
{
    f32 t_ = 0.0f;
    if (unit.m_SweepPhase == SweepPhase::Windup) {
        // The last wind-up tick is full strength, just before the strike.
        const i32 elapsed_ = sweep.m_WindupTicks - unit.m_SweepTicks;
        t_ = sweep.m_WindupTicks > 1
                 ? Clamp(static_cast<f32>(elapsed_) / static_cast<f32>(sweep.m_WindupTicks - 1), 0.0f,
                         1.0f)
                 : 1.0f;
    }
    f32 edge_ = 0.7f;
    f32 fill_ = 0.12f;
    if (unit.m_SweepPhase == SweepPhase::Windup) {
        // Start clearly visible, then accelerate toward full intensity (quadratic ease-in).
        const f32 eased_ = t_ * t_;
        edge_ = std::lerp(0.75f, 1.0f, eased_);
        fill_ = std::lerp(0.15f, 0.30f, eased_);
    }
    const f32 reduce_ = reduced ? 0.7f : 1.0f;
    return {SweepSector{unit.m_Position, unit.m_SweepDirection, sweep.m_Radius, sweep.m_ArcDegrees},
            edge_ * reduce_, fill_ * reduce_};
}

void UnitSprites::Observe(const SimState& state, const Catalog* catalog)
{
    m_LastObserveTick = state.m_Tick;
    std::unordered_map<u32, PoseState> next_;
    next_.reserve(state.m_Units.size());
    for (const Unit& unit_ : state.m_Units) {
        if (!unit_.m_Alive || !HasSprite(unit_.m_DefId))
            continue;
        PoseState pose_{};
        const auto prev_ = m_Poses.find(unit_.m_Id);
        if (prev_ != m_Poses.end())
            pose_ = prev_->second;

        const bool hadPose_ = pose_.m_HasPose;
        const Vec2 moved_ = hadPose_ ? unit_.m_Position - pose_.m_Prev : Vec2{};
        const UnitSpriteDef* sprite_ = m_Def.Find(unit_.m_DefId);
        pose_.m_WalkPixelsPerFrame = sprite_ != nullptr ? sprite_->m_WalkPixelsPerFrame : std::nullopt;
        if (!hadPose_) {
            pose_.m_Prev = unit_.m_Position;
            pose_.m_HasPose = true;
        } else {
            ApplyWalk(pose_, Length(moved_));
        }
        pose_.m_SweepColumn = -1;
        if (sprite_ != nullptr && !sprite_->m_Sweep.empty() && unit_.m_SweepPhase != SweepPhase::None) {
            const UnitDef* def_ = catalog != nullptr ? catalog->FindUnit(unit_.m_DefId) : nullptr;
            const SweepDef fallback_;
            const SweepDef& sweep_ = def_ != nullptr && def_->m_Sweep ? *def_->m_Sweep : fallback_;
            pose_.m_SweepColumn = SweepSpriteColumn(unit_, sweep_, sprite_->m_SweepWindupFrameMs);
            // Face the locked sector, so the pose and the hit area always agree.
            const Vec2 dir_ = unit_.m_SweepDirection;
            pose_.m_Facing = std::abs(dir_.x) > std::abs(dir_.y)
                                 ? (dir_.x > 0.0f ? SpriteFacing::East : SpriteFacing::West)
                                 : (dir_.y > 0.0f ? SpriteFacing::South : SpriteFacing::North);
        }
        pose_.m_GroundColumn = -1;
        if (sprite_ != nullptr && !sprite_->m_GroundCast.empty() && unit_.m_CastPhase != GroundPhase::None) {
            const UnitDef* def_ = catalog != nullptr ? catalog->FindUnit(unit_.m_DefId) : nullptr;
            const GroundDef fallback_;
            const GroundDef& ground_ = def_ != nullptr && def_->m_Ground ? *def_->m_Ground : fallback_;
            pose_.m_GroundColumn = GroundCastSpriteColumn(unit_, ground_, sprite_->m_CastInvocationFrameMs);
            // Face the locked cast point.
            const Vec2 dir_ = unit_.m_CastDirection;
            pose_.m_Facing = std::abs(dir_.x) > std::abs(dir_.y)
                                 ? (dir_.x > 0.0f ? SpriteFacing::East : SpriteFacing::West)
                                 : (dir_.y > 0.0f ? SpriteFacing::South : SpriteFacing::North);
        }
        pose_.m_SeveranceColumn = -1;
        if (sprite_ != nullptr && !sprite_->m_Severance.empty() &&
            unit_.m_SeverancePhase != SeverancePhase::None) {
            const UnitDef* def_ = catalog != nullptr ? catalog->FindUnit(unit_.m_DefId) : nullptr;
            const SeveranceDef fallback_;
            const SeveranceDef& severance_ =
                def_ != nullptr && def_->m_Severance ? *def_->m_Severance : fallback_;
            pose_.m_SeveranceColumn = SeveranceSpriteColumn(unit_, severance_, sprite_->m_SeveranceChannelFrameMs);
            // Face the locked target direction.
            const Vec2 dir_ = unit_.m_SeveranceDirection;
            pose_.m_Facing = std::abs(dir_.x) > std::abs(dir_.y)
                                 ? (dir_.x > 0.0f ? SpriteFacing::East : SpriteFacing::West)
                                 : (dir_.y > 0.0f ? SpriteFacing::South : SpriteFacing::North);
        }
        const i32 prevColumn_ = pose_.m_AttackColumn;
        if (sprite_ != nullptr) {
            pose_.m_HasWalk = !sprite_->m_Walk.empty();
            pose_.m_HoldIdle = !sprite_->m_Attack.Enabled() &&
                               (unit_.m_State == UnitState::Windup || unit_.m_State == UnitState::Attack);
            ApplyAttack(pose_, unit_, state, *sprite_);
        }
        const SpriteFacing facingBefore_ = pose_.m_Facing;
        if (hadPose_ && pose_.m_SweepColumn < 0 && pose_.m_GroundColumn < 0 &&
            pose_.m_SeveranceColumn < 0) {
            const bool windup_ = unit_.m_State == UnitState::Windup || pose_.m_AttackColumn == 0;
            const bool windupStart_ = (pose_.m_AttackColumn == 0 && prevColumn_ != 0) ||
                                      (unit_.m_State == UnitState::Windup && !pose_.m_WasWindup);
            // A first hit enters strike directly, with no wind-up to aim in.
            const bool strikeStart_ = pose_.m_AttackColumn == 1 && prevColumn_ != 1 &&
                                      prevColumn_ != 0 && !pose_.m_WasWindup;
            const Unit* faceTarget_ =
                unit_.m_TargetId != 0 ? FindUnit(state, unit_.m_TargetId) : nullptr;
            const bool targetAlive_ = faceTarget_ != nullptr && faceTarget_->m_Alive;
            auto bandValid_ = [&](const Unit& target) {
                return CombatFacingValid(target.m_Position - unit_.m_Position, pose_.m_Facing,
                                         m_Def.m_FacingAxisRatio, m_Def.m_CombatAxisBandLow,
                                         m_Def.m_CombatAxisBandHigh);
            };
            // A non-strike turn that would undo a facing change from fewer than 10 ticks
            // ago is held back; the strike itself still turns whenever it must.
            auto wouldReverse_ = [&](SpriteFacing want) {
                return pose_.m_HasChange && pose_.m_OlderFacing == want &&
                       state.m_Tick - pose_.m_LastChangeTick < 10;
            };
            auto faceNow_ = [&](const Unit& target) {
                pose_.m_FaceDelta = {};
                pose_.m_FaceTarget = unit_.m_TargetId;
                pose_.m_CombatTarget = unit_.m_TargetId;
                pose_.m_PendingTarget = 0;
                pose_.m_PendingTargetTicks = 0;
                pose_.m_CombatFacing = true;
                pose_.m_SwingLocked = true;
                // Keep the held axis while the target stays inside the diagonal band.
                if (!bandValid_(target))
                    ApplyFacing(pose_, target.m_Position - unit_.m_Position, true, true);
            };
            auto pointsToward_ = [&](const Unit& target) {
                const Vec2 d_ = target.m_Position - unit_.m_Position;
                switch (pose_.m_Facing) {
                case SpriteFacing::East:
                    return d_.x > 0.0f;
                case SpriteFacing::West:
                    return d_.x < 0.0f;
                case SpriteFacing::South:
                    return d_.y > 0.0f;
                case SpriteFacing::North:
                    return d_.y < 0.0f;
                }
                return false;
            };
            auto faceUnlessReversal_ = [&](const Unit& target) {
                if (pointsToward_(target) && !pose_.m_HoldIdle)
                    return;
                if (bandValid_(target))
                    return;
                const SpriteFacing want_ = FacingFromDeltaAxis(
                    target.m_Position - unit_.m_Position, pose_.m_Facing, m_Def.m_FacingAxisRatio);
                if (!wouldReverse_(want_))
                    faceNow_(target);
            };
            if (targetAlive_ && windup_ && windupStart_ && pose_.m_AttackColumn != 1 && pose_.m_HoldIdle) {
                faceNow_(*faceTarget_);
            } else if (targetAlive_ && windup_ && windupStart_ && pose_.m_AttackColumn != 1) {
                // Aim at wind-up start unless that would undo a very recent turn.
                faceUnlessReversal_(*faceTarget_);
                pose_.m_CombatFacing = true;
                pose_.m_SwingLocked = true;
            } else if (targetAlive_ && (strikeStart_ || pose_.m_AttackColumn == 1)) {
                // Strike faces the current target.
                faceNow_(*faceTarget_);
            } else if (windup_) {
                // Wind-up holds the aim set at its start. A target that leaves the band is
                // followed only after the combat confirm, so a flickering target does not
                // turn the unit back and forth; the strike still corrects at once.
                pose_.m_SwingLocked = true;
                pose_.m_CombatFacing = true;
                pose_.m_FaceDelta = {};
                // A wind-up keeps a facing that still points toward its target, unless that
                // has been off-axis for longer than the episode limit allows.
                if (targetAlive_ && !bandValid_(*faceTarget_)) {
                    const SpriteFacing want_ = FacingFromDeltaAxis(
                        faceTarget_->m_Position - unit_.m_Position, pose_.m_Facing,
                        m_Def.m_FacingAxisRatio);
                    if (pose_.m_PendingTargetTicks == 0 || pose_.m_Pending != want_) {
                        pose_.m_Pending = want_;
                        pose_.m_PendingTargetTicks = 1;
                    } else {
                        ++pose_.m_PendingTargetTicks;
                    }
                    const i32 base_ = m_Def.m_CombatFacingConfirmTicks > 0
                                          ? m_Def.m_CombatFacingConfirmTicks
                                          : 1;
                    const i32 need_ = pointsToward_(*faceTarget_) && !pose_.m_HoldIdle ? 8 : base_;
                    if (pose_.m_PendingTargetTicks >= need_ && !wouldReverse_(want_)) {
                        pose_.m_CombatTarget = unit_.m_TargetId;
                        pose_.m_FaceTarget = unit_.m_TargetId;
                        pose_.m_PendingTarget = 0;
                        pose_.m_PendingTargetTicks = 0;
                        ApplyFacing(pose_, faceTarget_->m_Position - unit_.m_Position, true, true);
                    }
                } else if (targetAlive_) {
                    pose_.m_PendingTarget = 0;
                    pose_.m_PendingTargetTicks = 0;
                }
            } else if (targetAlive_ && pose_.m_CombatFacing &&
                       unit_.m_State != UnitState::Attack && unit_.m_State != UnitState::Windup) {
                // A one-tick drop out of Attack (Seek/Regroup retarget flicker) keeps the
                // combat facing instead of chasing the momentary target.
                pose_.m_FaceDelta = {};
            } else if (targetAlive_ &&
                       (unit_.m_State == UnitState::Attack || pose_.m_AttackColumn == 2)) {
                // Between swings and during recovery, follow the current target after the
                // combat confirm.
                pose_.m_CombatFacing = true;
                pose_.m_SwingLocked = false;
                pose_.m_FaceDelta = {};
                const SpriteFacing want_ = FacingFromDeltaAxis(
                    faceTarget_->m_Position - unit_.m_Position, pose_.m_Facing, m_Def.m_FacingAxisRatio);
                if (bandValid_(*faceTarget_)) {
                    pose_.m_CombatTarget = unit_.m_TargetId;
                    pose_.m_PendingTarget = 0;
                    pose_.m_PendingTargetTicks = 0;
                } else {
                    if (pose_.m_PendingTargetTicks == 0 || pose_.m_Pending != want_) {
                        pose_.m_Pending = want_;
                        pose_.m_PendingTargetTicks = 1;
                    } else {
                        ++pose_.m_PendingTargetTicks;
                    }
                    const i32 need_ = m_Def.m_CombatFacingConfirmTicks > 0
                                          ? m_Def.m_CombatFacingConfirmTicks
                                          : 1;
                    if (pose_.m_PendingTargetTicks >= need_ && !wouldReverse_(want_)) {
                        pose_.m_CombatTarget = unit_.m_TargetId;
                        pose_.m_FaceTarget = unit_.m_TargetId;
                        pose_.m_PendingTarget = 0;
                        pose_.m_PendingTargetTicks = 0;
                        ApplyFacing(pose_, faceTarget_->m_Position - unit_.m_Position, true, true);
                    }
                }
            } else if (pose_.m_CombatFacing) {
                // Keep the attack facing. Movement must pass the normal hold and confirm.
                pose_.m_CombatFacing = false;
                pose_.m_SwingLocked = false;
                pose_.m_HoldTicks = HoldTicks();
                pose_.m_PendingTicks = 0;
                pose_.m_FaceDelta = {};
                pose_.m_PendingTarget = 0;
                pose_.m_PendingTargetTicks = 0;
            } else {
                pose_.m_SwingLocked = false;
                pose_.m_FaceDelta += moved_;
                if (Length(pose_.m_FaceDelta) >= m_Def.m_FacingMinDistance || pose_.m_PendingTicks > 0) {
                    ApplyFacing(pose_, pose_.m_FaceDelta, false);
                    pose_.m_FaceDelta = {};
                } else if (pose_.m_HoldTicks > 0) {
                    --pose_.m_HoldTicks;
                }
            }
            pose_.m_WasWindup = unit_.m_State == UnitState::Windup;
            if (pose_.m_Facing != facingBefore_) {
                pose_.m_OlderFacing = facingBefore_;
                pose_.m_LastChangeTick = state.m_Tick;
                pose_.m_HasChange = true;
            }
        }
        if (sprite_ != nullptr && (sprite_->m_RangedAttack.Enabled() || pose_.m_RangedColumn >= 0))
            ApplyRangedAttack(pose_, unit_, state, *sprite_);
        pose_.m_Prev = unit_.m_Position;
        next_[unit_.m_Id] = pose_;
        if (m_Def.m_BossDefeats.Find(unit_.m_DefId) != nullptr)
            m_BossFacings[unit_.m_Id] = pose_.m_Facing;
    }
    m_Poses.swap(next_);
    m_ArrowDrawOffsets.clear();
    std::unordered_map<u32, ArrowVisual> arrows_;
    for (const Projectile& arrow_ : state.m_Projectiles) {
        const auto it_ = m_ArrowVisuals.find(arrow_.m_Id);
        if (it_ == m_ArrowVisuals.end())
            continue;
        const i32 elapsed_ = state.m_Tick - it_->second.m_StartTick;
        if (elapsed_ < 0 || elapsed_ >= it_->second.m_AlignTicks)
            continue;
        const f32 remaining_ = 1.0f - static_cast<f32>(elapsed_) / static_cast<f32>(it_->second.m_AlignTicks);
        m_ArrowDrawOffsets[arrow_.m_Id] = it_->second.m_Offset * remaining_;
        arrows_.insert(*it_);
    }
    m_ArrowVisuals.swap(arrows_);
    std::unordered_map<u32, ArrowFlight> flights_;
    for (const Projectile& arrow_ : state.m_Projectiles) {
        if (arrow_.m_Kind != ProjectileKind::Arrow || !arrow_.m_Alive)
            continue;
        ArrowFlight flight_;
        const auto it_ = m_ArrowFlights.find(arrow_.m_Id);
        if (it_ != m_ArrowFlights.end())
            flight_ = it_->second;
        if (it_ == m_ArrowFlights.end() || flight_.m_Velocity.x != arrow_.m_Velocity.x ||
            flight_.m_Velocity.y != arrow_.m_Velocity.y) {
            flight_.m_Column = ArrowDirectionColumn(arrow_.m_Velocity, flight_.m_Column);
            flight_.m_Velocity = arrow_.m_Velocity;
        }
        flights_.emplace(arrow_.m_Id, std::move(flight_));
    }
    m_ArrowFlights.swap(flights_);
    ObserveLifecycle(state);
    ObserveBossDefeats(state);
}

SpriteCell UnitSprites::LifecycleCell() const
{
    SpriteCell cell_ = m_Def.Cell();
    cell_.m_AnchorX = m_Def.m_LifecycleAnchorX;
    cell_.m_AnchorY = m_Def.m_LifecycleAnchorY;
    return cell_;
}

SpriteCell UnitSprites::LifecycleCell(const std::string& id) const
{
    const UnitSpriteDef* sprite_ = m_Def.Find(id);
    return sprite_ != nullptr ? m_Def.CellFor(*sprite_, SpriteSheet::Death) : LifecycleCell();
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
    if (corpse.m_Consumed)
        return false;
    const UnitSpriteDef* sprite_ = m_Def.Find(corpse.m_SourceUnit);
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

std::string UnitSprites::UndeadDeathDefId(u32 unitId) const
{
    const auto it_ = m_UndeadDeaths.find(unitId);
    if (it_ == m_UndeadDeaths.end())
        return {};
    return it_->second.m_DefId;
}

bool UnitSprites::CorpseHiddenByRise(const SimState& state, const Corpse& corpse) const
{
    const auto mapped_ = m_RiseCorpses.find(corpse.m_Id);
    if (mapped_ == m_RiseCorpses.end())
        return false;
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Id == mapped_->second && unit_.m_Alive && unit_.m_State == UnitState::Rising)
            return true;
    }
    return false;
}

void UnitSprites::ObserveBossDefeats(const SimState& state)
{
    // A restarted encounter starts its ticks over; drop bodies from the previous run.
    if (m_LastObserveTick >= 0 && state.m_Tick < m_LastObserveTick) {
        m_BossBodies.clear();
        m_BossFacings.clear();
        m_BossFadeStartTick = -1;
    }
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Alive)
            continue;
        const BossDefeatDef* def_ = m_Def.m_BossDefeats.Find(unit_.m_DefId);
        if (def_ == nullptr)
            continue;
        bool known_ = false;
        for (const BossDefeatBody& body_ : m_BossBodies)
            known_ = known_ || body_.m_Id == unit_.m_Id;
        if (known_)
            continue;
        BossDefeatBody body_;
        body_.m_Id = unit_.m_Id;
        body_.m_DefId = unit_.m_DefId;
        body_.m_Position = unit_.m_Position;
        body_.m_StartTick = state.m_Tick;
        const auto facing_ = m_BossFacings.find(unit_.m_Id);
        // Chosen once, at defeat, and held through both frames.
        body_.m_FlipX = def_->m_MirrorEast && facing_ != m_BossFacings.end() &&
                        facing_->second == SpriteFacing::East;
        m_BossBodies.push_back(body_);
    }
}

bool UnitSprites::BossBodyPose(const BossDefeatBody& body, i32 tick, BossDefeatPose& pose) const
{
    const BossDefeatDef* def_ = m_Def.m_BossDefeats.Find(body.m_DefId);
    if (def_ == nullptr)
        return false;
    return GetBossDefeatPose(body, *def_, tick, m_BossFadeStartTick, m_Def.m_BossDefeats.m_FadeMs, pose);
}

void UnitSprites::ObserveLifecycle(const SimState& state)
{
    const bool release_ = m_HavePhase && m_PrevPhase != BattlePhase::Victory &&
                          state.m_Phase == BattlePhase::Victory;
    std::unordered_map<u32, LiveUndead> liveUndead_;
    for (const Unit& unit_ : state.m_Units) {
        const UnitSpriteDef* sprite_ = m_Def.Find(unit_.m_DefId);
        if (unit_.m_Alive && unit_.m_Faction == Faction::Ally && sprite_ != nullptr &&
            !sprite_->m_Death.empty()) {
            LiveUndead live_;
            live_.m_Position = unit_.m_Position;
            live_.m_DefId = unit_.m_DefId;
            liveUndead_[unit_.m_Id] = live_;
        }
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
            death_.m_Position = prev_.second.m_Position;
            death_.m_DefId = prev_.second.m_DefId;
            death_.m_TicksLeft = deathTicks_;
            m_UndeadDeaths[prev_.first] = death_;
        }
    }
    m_PrevUndead.swap(liveUndead_);

    for (const Corpse& corpse_ : state.m_Corpses) {
        const UnitSpriteDef* sprite_ = m_Def.Find(corpse_.m_SourceUnit);
        if (sprite_ == nullptr || sprite_->m_Death.empty())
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

    std::vector<const Corpse*> consumedNow_;
    std::vector<const Unit*> risingNow_;
    for (const Corpse& corpse_ : state.m_Corpses) {
        const auto prev_ = m_PrevConsumed.find(corpse_.m_Id);
        const bool wasConsumed_ = prev_ != m_PrevConsumed.end() && prev_->second;
        if (corpse_.m_Consumed && !wasConsumed_)
            consumedNow_.push_back(&corpse_);
        m_PrevConsumed[corpse_.m_Id] = corpse_.m_Consumed;
    }
    for (const Unit& unit_ : state.m_Units) {
        const bool rising_ = unit_.m_Alive && unit_.m_State == UnitState::Rising;
        const auto prev_ = m_PrevRising.find(unit_.m_Id);
        const bool wasRising_ = prev_ != m_PrevRising.end() && prev_->second;
        if (rising_ && !wasRising_)
            risingNow_.push_back(&unit_);
        m_PrevRising[unit_.m_Id] = rising_;
    }
    std::vector<char> risingUsed_(risingNow_.size(), 0);
    for (const Corpse* corpse_ : consumedNow_) {
        i32 best_ = -1;
        f32 bestDist_ = 0.0f;
        for (i32 i_ = 0; i_ < static_cast<i32>(risingNow_.size()); ++i_) {
            if (risingUsed_[static_cast<usize>(i_)])
                continue;
            const f32 dist_ = Distance(risingNow_[static_cast<usize>(i_)]->m_Position, corpse_->m_Position);
            if (best_ < 0 || dist_ < bestDist_) {
                best_ = i_;
                bestDist_ = dist_;
            }
        }
        if (best_ >= 0) {
            risingUsed_[static_cast<usize>(best_)] = 1;
            m_RiseCorpses[corpse_->m_Id] = risingNow_[static_cast<usize>(best_)]->m_Id;
        }
    }
    for (auto it_ = m_RiseCorpses.begin(); it_ != m_RiseCorpses.end();) {
        bool stillRising_ = false;
        for (const Unit& unit_ : state.m_Units) {
            if (unit_.m_Id == it_->second && unit_.m_Alive && unit_.m_State == UnitState::Rising) {
                stillRising_ = true;
                break;
            }
        }
        if (!stillRising_)
            it_ = m_RiseCorpses.erase(it_);
        else
            ++it_;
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
