#include "Sim.h"

#include "Hash.h"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <string_view>
#include <tuple>

namespace Rn {
namespace {

constexpr i32 kFeedbackDuration = 90;

// Earliest t in [0, 1] where a moving circle hits a static circle. Negative if none.
f32 SweepCircle(const Vec2& start, const Vec2& delta, f32 radius, const Vec2& center,
                f32 otherRadius)
{
    const f32 reach_ = radius + otherRadius;
    const Vec2 offset_ = start - center;
    const f32 c_ = LengthSquared(offset_) - reach_ * reach_;
    if (c_ <= 0.0f)
        return 0.0f;
    const f32 a_ = LengthSquared(delta);
    if (a_ <= 0.0000001f)
        return -1.0f;
    const f32 b_ = 2.0f * Dot(offset_, delta);
    const f32 disc_ = b_ * b_ - 4.0f * a_ * c_;
    if (disc_ < 0.0f)
        return -1.0f;
    const f32 t_ = (-b_ - std::sqrt(disc_)) / (2.0f * a_);
    if (t_ < 0.0f || t_ > 1.0f)
        return -1.0f;
    return t_;
}

} // namespace

bool Sim::Start(const Catalog& catalog, std::string& error)
{
    return StartWithRoster(catalog, {}, error);
}

bool Sim::StartWithRoster(const Catalog& catalog, const std::vector<RosterMember>& roster,
                          std::string& error)
{
    m_Catalog = catalog;
    const UnitDef* playerDef_ = m_Catalog.FindUnit(m_Catalog.m_Encounter.m_PlayerUnit);
    if (playerDef_ == nullptr) {
        error = "encounter.player.unit: unresolved unit reference '" +
                m_Catalog.m_Encounter.m_PlayerUnit + "'";
        return false;
    }
    i32 carriedSlots_ = 0;
    for (const RosterMember& member_ : roster) {
        const UnitDef* def_ = m_Catalog.FindUnit(member_.m_DefId);
        if (def_ == nullptr) {
            error = "roster: unresolved unit reference '" + member_.m_DefId + "'";
            return false;
        }
        if (def_->m_Faction != Faction::Ally) {
            error = "roster: '" + member_.m_DefId + "' is not an ally";
            return false;
        }
        if (member_.m_Role != def_->m_Role) {
            error = "roster: role mismatch for '" + member_.m_DefId + "'";
            return false;
        }
        carriedSlots_ += def_->m_SlotCost;
    }
    if (carriedSlots_ > m_Catalog.m_Encounter.m_BindingSlots) {
        error = "roster: carried slots exceed encounter binding capacity";
        return false;
    }
    Reset();
    SpawnCarriedArmy(roster);
    m_Start = m_State;
    m_Started = true;
    return true;
}

void Sim::Reset()
{
    m_State = {};
    m_State.m_BindingMax = m_Catalog.m_Encounter.m_BindingSlots;
    m_State.m_Order = OrderKind::Recall;
    m_State.m_HasAssaultPoint = false;
    const UnitDef* playerDef_ = m_Catalog.FindUnit(m_Catalog.m_Encounter.m_PlayerUnit);
    if (playerDef_ != nullptr) {
        m_State.m_PlayerId =
            SpawnUnit(*playerDef_, m_Catalog.m_Encounter.m_PlayerPosition, Faction::Player);
    }
    if (!m_Catalog.m_Encounter.m_Waves.empty())
        m_State.m_WaveWait = m_Catalog.m_Encounter.m_Waves.front().m_DelayTicks;
    m_Start = m_State;
}

std::vector<RosterMember> Sim::LivingBoundRoster() const
{
    std::vector<RosterMember> roster_;
    for (const Unit& unit_ : m_State.m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Faction::Ally)
            continue;
        roster_.push_back({unit_.m_Identity, unit_.m_DefId, unit_.m_Role});
    }
    return roster_;
}

void Sim::Step(const InputFrame& input)
{
    if (!m_Started)
        return;
    if (input.m_Retry) {
        m_State = m_Start;
        return;
    }
    if (m_State.m_Phase == BattlePhase::Victory) {
        TickTimers();
        TryRaise(input);
        TryRelease(input);
        ++m_State.m_Tick;
        return;
    }
    if (m_State.m_Phase != BattlePhase::Playing) {
        if (m_State.m_FeedbackTicks > 0)
            --m_State.m_FeedbackTicks;
        ++m_State.m_Tick;
        return;
    }

    TickTimers();
    ApplyPlayerInput(input);
    TryFire(input);
    TryRaise(input);
    TryOrders(input);
    TryRelease(input);
    UpdateAi();
    RecoverStuck();
    MoveUnits();
    SeparateUnits();
    ResolveAttacks();
    UpdateProjectiles();
    ResolveDeaths();
    UpdateWaves();
    CheckEnd();
    ++m_State.m_Tick;
}

u64 Sim::Hash() const
{
    return HashState(m_State);
}

const Unit* Sim::FindUnit(u32 id) const
{
    for (const Unit& unit_ : m_State.m_Units) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

const Unit* Sim::Player() const
{
    return FindUnit(m_State.m_PlayerId);
}

i32 Sim::CountLiving(Faction faction) const
{
    i32 count_ = 0;
    for (const Unit& unit_ : m_State.m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == faction)
            ++count_;
    }
    return count_;
}

i32 Sim::CountEligibleCorpses() const
{
    i32 count_ = 0;
    for (const Corpse& corpse_ : m_State.m_Corpses) {
        if (!corpse_.m_Consumed)
            ++count_;
    }
    return count_;
}

i32 Sim::CountRaiseableNear(const Vec2& cursor) const
{
    const Unit* player_ = Player();
    if (player_ == nullptr || !player_->m_Alive)
        return 0;
    if (Distance(player_->m_Position, cursor) > m_Catalog.m_Combat.m_Raise.m_CastRange)
        return 0;
    i32 count_ = 0;
    for (const Corpse& corpse_ : m_State.m_Corpses) {
        if (!corpse_.m_Consumed &&
            Distance(corpse_.m_Position, cursor) <= m_Catalog.m_Combat.m_Raise.m_Radius)
            ++count_;
    }
    return count_;
}

RaiseBlock Sim::QueryRaise(const Vec2& cursor) const
{
    const Unit* player_ = Player();
    if (player_ == nullptr || !player_->m_Alive)
        return RaiseBlock::NoPlayer;
    if (m_State.m_Phase == BattlePhase::Defeat)
        return RaiseBlock::NoPlayer;
    if (m_State.m_RaiseCooldown > 0)
        return RaiseBlock::Cooldown;
    if (Distance(player_->m_Position, cursor) > m_Catalog.m_Combat.m_Raise.m_CastRange)
        return RaiseBlock::OutOfRange;
    const i32 freeSlots_ = m_State.m_BindingMax - m_State.m_BindingUsed;
    bool sawCorpse_ = false;
    bool sawAffordable_ = false;
    for (const Corpse& corpse_ : m_State.m_Corpses) {
        if (corpse_.m_Consumed ||
            Distance(corpse_.m_Position, cursor) > m_Catalog.m_Combat.m_Raise.m_Radius)
            continue;
        sawCorpse_ = true;
        const UnitDef* raised_ = m_Catalog.FindUnit(corpse_.m_RaisesTo);
        if (raised_ != nullptr && raised_->m_SlotCost <= freeSlots_)
            sawAffordable_ = true;
    }
    if (!sawCorpse_)
        return RaiseBlock::NoCorpse;
    if (!sawAffordable_ || freeSlots_ <= 0)
        return RaiseBlock::SlotsFull;
    return RaiseBlock::None;
}

i32 Sim::WaveCount() const
{
    return static_cast<i32>(m_Catalog.m_Encounter.m_Waves.size());
}

i32 Sim::NextWaveTicks() const
{
    if (m_State.m_Phase != BattlePhase::Playing)
        return 0;
    if (m_State.m_WaveIndex >= WaveCount() || m_State.m_WaveSpawned)
        return 0;
    if (m_State.m_WaveIndex > 0 && !WaveCleared())
        return 0;
    const WaveDef& wave_ = m_Catalog.m_Encounter.m_Waves[static_cast<usize>(m_State.m_WaveIndex)];
    i32 ticks_ = MaxI(0, m_State.m_WaveWait);
    if (wave_.m_RequireRaise && !m_State.m_HasRaised && wave_.m_RaiseTimeoutTicks > 0)
        ticks_ += MaxI(0, wave_.m_RaiseTimeoutTicks - m_State.m_RaiseWait);
    return ticks_;
}

i32 Sim::UpcomingWaveNumber() const
{
    if (m_State.m_WaveIndex >= WaveCount())
        return WaveCount();
    return m_State.m_WaveIndex + 1;
}

bool Sim::WavesComplete() const
{
    return m_State.m_Phase == BattlePhase::Victory || m_State.m_WaveIndex >= WaveCount();
}

i32 Sim::DisplayedWaveNumber() const
{
    if (WavesComplete())
        return WaveCount();
    if (m_State.m_WaveSpawned)
        return UpcomingWaveNumber();
    return MaxI(1, UpcomingWaveNumber() - (m_State.m_WaveIndex > 0 ? 1 : 0));
}

bool Sim::CurrentWaveSpawned() const
{
    return m_State.m_WaveSpawned;
}

u32 Sim::DebugSpawn(const std::string& unitId, const Vec2& position)
{
    const UnitDef* def_ = m_Catalog.FindUnit(unitId);
    if (def_ == nullptr)
        return 0;
    return SpawnUnit(*def_, position, def_->m_Faction);
}

void Sim::DebugSetPlayerPosition(const Vec2& position)
{
    if (Unit* player_ = FindPlayerMut())
        player_->m_Position = ClampToArena(position, player_->m_Radius);
}

void Sim::DebugSetUnitPosition(u32 id, const Vec2& position)
{
    if (Unit* unit_ = FindUnitMut(id))
        unit_->m_Position = ClampToArena(position, unit_->m_Radius);
}

void Sim::DebugDamage(u32 id, i32 amount)
{
    Unit* unit_ = FindUnitMut(id);
    if (unit_ == nullptr || !unit_->m_Alive)
        return;
    unit_->m_Health -= amount;
    if (unit_->m_Health <= 0)
        KillUnit(*unit_);
    RecountSlots();
    CheckEnd();
}

void Sim::DebugForceTarget(u32 unitId, u32 targetId)
{
    if (Unit* unit_ = FindUnitMut(unitId)) {
        unit_->m_TargetId = targetId;
        unit_->m_DebugLockTarget = true;
    }
}

void Sim::DebugSetUnitIdentity(u32 id, u32 identity)
{
    if (Unit* unit_ = FindUnitMut(id))
        unit_->m_Identity = identity;
}

void Sim::DebugSetLastProjectileFaction(Faction faction)
{
    if (!m_State.m_Projectiles.empty())
        m_State.m_Projectiles.back().m_Faction = faction;
}

void Sim::DebugSetProjectile(const Vec2& position, const Vec2& velocity, f32 remainingRange)
{
    Projectile bolt_;
    bolt_.m_Id = m_State.m_NextId++;
    bolt_.m_Position = position;
    bolt_.m_Velocity = velocity;
    bolt_.m_Radius = m_Catalog.m_Combat.m_SoulBolt.m_Radius;
    bolt_.m_Damage = m_Catalog.m_Combat.m_SoulBolt.m_Damage;
    bolt_.m_RemainingRange = remainingRange;
    bolt_.m_Faction = Faction::Player;
    bolt_.m_Kind = ProjectileKind::SoulBolt;
    bolt_.m_Alive = true;
    m_State.m_Projectiles.push_back(bolt_);
}

void Sim::DebugSetArrow(const Vec2& position, const Vec2& velocity, f32 remainingRange,
                        Faction faction, i32 damage)
{
    Projectile arrow_;
    arrow_.m_Id = m_State.m_NextId++;
    arrow_.m_Position = position;
    arrow_.m_Velocity = velocity;
    arrow_.m_Radius = 4.0f;
    arrow_.m_Damage = damage;
    arrow_.m_RemainingRange = remainingRange;
    arrow_.m_Faction = faction;
    arrow_.m_Kind = ProjectileKind::Arrow;
    arrow_.m_Alive = true;
    m_State.m_Projectiles.push_back(arrow_);
}

void Sim::SetFeedback(std::string text)
{
    m_State.m_Feedback = std::move(text);
    m_State.m_FeedbackTicks = kFeedbackDuration;
}

void Sim::TickTimers()
{
    if (m_State.m_SoulBoltCooldown > 0)
        --m_State.m_SoulBoltCooldown;
    if (m_State.m_RaiseCooldown > 0)
        --m_State.m_RaiseCooldown;
    if (m_State.m_PlayerInvuln > 0)
        --m_State.m_PlayerInvuln;
    if (m_State.m_FeedbackTicks > 0)
        --m_State.m_FeedbackTicks;
    if (m_State.m_SpecialLockTicks > 0)
        --m_State.m_SpecialLockTicks;
    for (Unit& unit_ : m_State.m_Units) {
        // A dormant unit keeps its attack cooldown frozen.
        if (unit_.m_AttackCooldown > 0 && !IsDormant(unit_))
            --unit_.m_AttackCooldown;
        if (unit_.m_SweepPhase != SweepPhase::None && unit_.m_SweepTicks > 0)
            --unit_.m_SweepTicks;
        if (unit_.m_CastPhase != GroundPhase::None && unit_.m_CastTicks > 0)
            --unit_.m_CastTicks;
        if (unit_.m_SeverancePhase != SeverancePhase::None && unit_.m_SeveranceTicks > 0)
            --unit_.m_SeveranceTicks;
        if (unit_.m_SeveranceCooldown > 0)
            --unit_.m_SeveranceCooldown;
        if (unit_.m_DormantTicks > 0)
            --unit_.m_DormantTicks;
        if (unit_.m_ZoneActive)
            ++unit_.m_ZoneAge;
        if (unit_.m_Alive && unit_.m_State == UnitState::Rising) {
            if (unit_.m_RiseTicks > 0)
                --unit_.m_RiseTicks;
            if (unit_.m_RiseTicks <= 0)
                unit_.m_State = UnitState::Idle;
        }
    }
}

void Sim::ApplyPlayerInput(const InputFrame& input)
{
    Unit* player_ = FindPlayerMut();
    if (player_ == nullptr || !player_->m_Alive)
        return;
    Vec2 move_{input.m_MoveX, input.m_MoveY};
    if (LengthSquared(move_) > 1.0f)
        move_ = Normalize(move_);
    player_->m_Velocity = move_ * player_->m_Speed;
}

void Sim::TryFire(const InputFrame& input)
{
    if (!input.m_Fire || m_State.m_SoulBoltCooldown > 0)
        return;
    Unit* player_ = FindPlayerMut();
    if (player_ == nullptr || !player_->m_Alive)
        return;
    Vec2 dir_ = input.m_Aim - player_->m_Position;
    if (LengthSquared(dir_) < 0.0001f)
        dir_ = {1.0f, 0.0f};
    else
        dir_ = Normalize(dir_);

    Projectile bolt_;
    bolt_.m_Id = m_State.m_NextId++;
    bolt_.m_Position = player_->m_Position + dir_ * (player_->m_Radius + 2.0f);
    bolt_.m_Velocity = dir_ * m_Catalog.m_Combat.m_SoulBolt.m_Speed;
    bolt_.m_Radius = m_Catalog.m_Combat.m_SoulBolt.m_Radius;
    bolt_.m_Damage = m_Catalog.m_Combat.m_SoulBolt.m_Damage;
    bolt_.m_RemainingRange = m_Catalog.m_Combat.m_SoulBolt.m_Range;
    bolt_.m_Faction = Faction::Player;
    bolt_.m_Kind = ProjectileKind::SoulBolt;
    bolt_.m_Alive = true;
    m_State.m_Projectiles.push_back(bolt_);
    m_State.m_SoulBoltCooldown = m_Catalog.m_Combat.m_SoulBolt.m_IntervalTicks;
}

void Sim::TryRaise(const InputFrame& input)
{
    if (!input.m_Raise)
        return;
    Unit* player_ = FindPlayerMut();
    if (player_ == nullptr || !player_->m_Alive)
        return;
    if (m_State.m_RaiseCooldown > 0) {
        SetFeedback("RAISE IS RECOVERING");
        return;
    }
    if (Distance(player_->m_Position, input.m_Aim) > m_Catalog.m_Combat.m_Raise.m_CastRange) {
        SetFeedback("RAISE OUT OF RANGE");
        return;
    }

    const i32 freeSlots_ = m_State.m_BindingMax - m_State.m_BindingUsed;
    if (freeSlots_ <= 0) {
        SetFeedback("ARMY AT CAPACITY");
        return;
    }

    struct Candidate {
        usize m_Index = 0;
        f32 m_Dist = 0.0f;
        u32 m_Id = 0;
    };
    std::vector<Candidate> candidates_;
    for (usize i_ = 0; i_ < m_State.m_Corpses.size(); ++i_) {
        const Corpse& corpse_ = m_State.m_Corpses[i_];
        if (corpse_.m_Consumed)
            continue;
        const f32 dist_ = Distance(corpse_.m_Position, input.m_Aim);
        if (dist_ <= m_Catalog.m_Combat.m_Raise.m_Radius)
            candidates_.push_back({i_, dist_, corpse_.m_Id});
    }
    std::sort(candidates_.begin(), candidates_.end(), [](const Candidate& a, const Candidate& b) {
        if (a.m_Dist != b.m_Dist)
            return a.m_Dist < b.m_Dist;
        return a.m_Id < b.m_Id;
    });
    if (candidates_.empty()) {
        SetFeedback("NO CORPSE IN THE RAISE AREA");
        return;
    }

    const i32 limit_ = MinI(m_Catalog.m_Combat.m_Raise.m_MaxPerCast, freeSlots_);
    i32 raised_ = 0;
    for (const Candidate& candidate_ : candidates_) {
        if (raised_ >= limit_)
            break;
        Corpse& corpse_ = m_State.m_Corpses[candidate_.m_Index];
        const UnitDef* raisedDef_ = m_Catalog.FindUnit(corpse_.m_RaisesTo);
        if (raisedDef_ == nullptr)
            continue;
        if (m_State.m_BindingUsed + raisedDef_->m_SlotCost > m_State.m_BindingMax)
            continue;
        corpse_.m_Consumed = true;
        const u32 allyId_ = SpawnUnit(*raisedDef_, corpse_.m_Position, Faction::Ally);
        if (Unit* ally_ = FindUnitMut(allyId_)) {
            ally_->m_State = UnitState::Rising;
            ally_->m_RiseTicks = m_Catalog.m_Combat.m_Raise.m_RiseTicks;
        }
        ++raised_;
    }
    if (raised_ == 0) {
        SetFeedback("ARMY AT CAPACITY");
        return;
    }
    RecountSlots();
    m_State.m_HasRaised = true;
    m_State.m_RaiseCooldown = m_Catalog.m_Combat.m_Raise.m_CooldownTicks;
    SetFeedback(raised_ == 1 ? "RAISED 1 ALLY" : "RAISED ALLIES");
}

void Sim::TryOrders(const InputFrame& input)
{
    if (input.m_Recall) {
        m_State.m_Order = OrderKind::Recall;
        m_State.m_HasAssaultPoint = false;
        SetFeedback("ORDER: RECALL");
    }
    if (input.m_Assault) {
        const f32 w_ = m_Catalog.m_Encounter.m_ArenaWidth;
        const f32 h_ = m_Catalog.m_Encounter.m_ArenaHeight;
        if (input.m_Aim.x < 0.0f || input.m_Aim.y < 0.0f || input.m_Aim.x > w_ ||
            input.m_Aim.y > h_) {
            SetFeedback("ASSAULT POINT INVALID");
            return;
        }
        m_State.m_Order = OrderKind::Assault;
        m_State.m_AssaultPoint = input.m_Aim;
        m_State.m_HasAssaultPoint = true;
        SetFeedback("ORDER: ASSAULT");
    }
}

void Sim::TryRelease(const InputFrame& input)
{
    if (!input.m_Release)
        return;
    if (m_State.m_Phase != BattlePhase::Victory) {
        SetFeedback("RELEASE ONLY AFTER BATTLE");
        return;
    }
    Unit* best_ = nullptr;
    f32 bestDist_ = 0.0f;
    for (Unit& unit_ : m_State.m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Faction::Ally)
            continue;
        const f32 dist_ = Distance(unit_.m_Position, input.m_Aim);
        if (best_ == nullptr || dist_ < bestDist_ ||
            (dist_ == bestDist_ && unit_.m_Id < best_->m_Id)) {
            best_ = &unit_;
            bestDist_ = dist_;
        }
    }
    if (best_ == nullptr) {
        SetFeedback("NO ALLY TO RELEASE");
        return;
    }
    best_->m_Alive = false;
    best_->m_State = UnitState::Dead;
    best_->m_Health = 0;
    RecountSlots();
    SetFeedback("ALLY RELEASED");
}

void Sim::UpdateAi()
{
    const Unit* player_ = Player();
    for (Unit& unit_ : m_State.m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction == Faction::Player)
            continue;
        if (unit_.m_State == UnitState::Rising) {
            unit_.m_Velocity = {};
            unit_.m_TargetId = 0;
            continue;
        }
        if (unit_.m_SweepPhase != SweepPhase::None) {
            // Committed: planted, and the aim stays locked.
            unit_.m_Velocity = {};
            continue;
        }
        if (unit_.m_CastPhase != GroundPhase::None) {
            // Committed cast: planted.
            unit_.m_Velocity = {};
            continue;
        }
        if (unit_.m_SeverancePhase != SeverancePhase::None) {
            // Committed cast: planted.
            unit_.m_Velocity = {};
            continue;
        }
        if (IsDormant(unit_)) {
            // Severed: no movement, attacks or autonomous actions until the stun ends.
            unit_.m_Velocity = {};
            continue;
        }

        if (unit_.m_DebugLockTarget) {
            // Test hook: keep a forced target so friendly-fire guards can be asserted.
        } else if (unit_.m_Faction == Faction::Enemy) {
            unit_.m_TargetId = PickEnemyTarget(unit_);
        } else {
            unit_.m_TargetId = PickAllyTarget(unit_);
        }

        if (unit_.m_Role == UnitRole::Archer) {
            UpdateArcher(unit_);
            continue;
        }

        const Unit* target_ = unit_.m_TargetId != 0 ? FindUnit(unit_.m_TargetId) : nullptr;
        if (target_ != nullptr && target_->m_Alive) {
            const f32 dist_ = Distance(unit_.m_Position, target_->m_Position);
            const UnitDef* def_ = m_Catalog.FindUnit(unit_.m_DefId);
            if (def_ != nullptr && def_->m_Severance && unit_.m_SeveranceCooldown == 0 &&
                !SpecialAttacksBlocked() && HasBoundUndead() && dist_ <= unit_.m_AggroRange) {
                // Lock the ring center on the Paladin at cast start.
                unit_.m_SeveranceCenter = unit_.m_Position;
                const Vec2 aim_ = target_->m_Position - unit_.m_Position;
                unit_.m_SeveranceDirection = Length(aim_) > 0.0001f ? Normalize(aim_) : Vec2{0.0f, 1.0f};
                unit_.m_SeverancePhase = SeverancePhase::Gather;
                unit_.m_SeveranceTicks = def_->m_Severance->m_GatherTicks;
                ++unit_.m_SeveranceSerial;
                unit_.m_State = UnitState::Attack;
                unit_.m_Velocity = {};
                continue;
            }
            if (def_ != nullptr && def_->m_Ground && unit_.m_AttackCooldown == 0 && !unit_.m_ZoneActive &&
                !SpecialAttacksBlocked() && dist_ <= unit_.m_AggroRange) {
                // Lock the ground point at cast start; it does not follow the target.
                unit_.m_CastPoint = target_->m_Position;
                const Vec2 aim_ = target_->m_Position - unit_.m_Position;
                unit_.m_CastDirection = Length(aim_) > 0.0001f ? Normalize(aim_) : Vec2{0.0f, 1.0f};
                unit_.m_CastPhase = GroundPhase::Gather;
                unit_.m_CastTicks = def_->m_Ground->m_GatherTicks;
                ++unit_.m_CastSerial;
                unit_.m_State = UnitState::Attack;
                unit_.m_Velocity = {};
                continue;
            }
            if (def_ != nullptr && def_->m_Sweep && unit_.m_AttackCooldown == 0 &&
                !SpecialAttacksBlocked() &&
                dist_ <= def_->m_Sweep->m_Radius + target_->m_Radius) {
                const Vec2 aim_ = target_->m_Position - unit_.m_Position;
                unit_.m_SweepDirection = Length(aim_) > 0.0001f ? Normalize(aim_) : Vec2{0.0f, 1.0f};
                unit_.m_SweepPhase = SweepPhase::Brace;
                unit_.m_SweepTicks = def_->m_Sweep->m_BraceTicks;
                unit_.m_SweepStruck = false;
                ++unit_.m_SweepSerial;
                unit_.m_State = UnitState::Attack;
                unit_.m_Velocity = {};
            } else if (dist_ <= unit_.m_AttackRange + target_->m_Radius) {
                unit_.m_State = UnitState::Attack;
                unit_.m_Velocity = {};
            } else {
                unit_.m_State = UnitState::Seek;
                unit_.m_Velocity = Normalize(target_->m_Position - unit_.m_Position) * unit_.m_Speed;
            }
            continue;
        }

        if (unit_.m_Faction == Faction::Ally && player_ != nullptr) {
            if (m_State.m_Order == OrderKind::Recall) {
                const f32 dist_ = Distance(unit_.m_Position, player_->m_Position);
                if (dist_ > m_Catalog.m_Combat.m_Orders.m_RecallFollow) {
                    unit_.m_State = UnitState::Regroup;
                    unit_.m_Velocity =
                        Normalize(player_->m_Position - unit_.m_Position) * unit_.m_Speed;
                } else {
                    unit_.m_State = UnitState::Idle;
                    unit_.m_Velocity = {};
                }
            } else if (m_State.m_HasAssaultPoint) {
                const f32 dist_ = Distance(unit_.m_Position, m_State.m_AssaultPoint);
                if (dist_ > m_Catalog.m_Combat.m_Orders.m_AssaultHold) {
                    unit_.m_State = UnitState::Seek;
                    unit_.m_Velocity =
                        Normalize(m_State.m_AssaultPoint - unit_.m_Position) * unit_.m_Speed;
                } else {
                    unit_.m_State = UnitState::Hold;
                    unit_.m_Velocity = {};
                }
            }
        } else {
            unit_.m_State = UnitState::Idle;
            unit_.m_Velocity = {};
        }
    }
}

void Sim::UpdateArcher(Unit& unit)
{
    const Unit* player_ = Player();
    const Unit* target_ = unit.m_TargetId != 0 ? FindUnit(unit.m_TargetId) : nullptr;
    const bool ally_ = unit.m_Faction == Faction::Ally;
    const bool recall_ = ally_ && m_State.m_Order == OrderKind::Recall;
    const f32 leash_ = m_Catalog.m_Combat.m_Orders.m_RecallLeash;

    auto regroup_ = [&]() {
        unit.m_WindupTicks = 0;
        unit.m_Repositioning = false;
        if (player_ == nullptr) {
            unit.m_State = UnitState::Idle;
            unit.m_Velocity = {};
            return;
        }
        const f32 dist_ = Distance(unit.m_Position, player_->m_Position);
        if (dist_ > m_Catalog.m_Combat.m_Orders.m_RecallFollow) {
            unit.m_State = UnitState::Regroup;
            unit.m_Velocity = Normalize(player_->m_Position - unit.m_Position) * unit.m_Speed;
        } else {
            unit.m_State = UnitState::Idle;
            unit.m_Velocity = {};
        }
    };

    auto gatherAssault_ = [&]() {
        unit.m_WindupTicks = 0;
        unit.m_Repositioning = false;
        if (!m_State.m_HasAssaultPoint) {
            unit.m_State = UnitState::Idle;
            unit.m_Velocity = {};
            return;
        }
        const f32 dist_ = Distance(unit.m_Position, m_State.m_AssaultPoint);
        if (dist_ > m_Catalog.m_Combat.m_Orders.m_AssaultHold) {
            unit.m_State = UnitState::Seek;
            unit.m_Velocity = Normalize(m_State.m_AssaultPoint - unit.m_Position) * unit.m_Speed;
        } else {
            unit.m_State = UnitState::Hold;
            unit.m_Velocity = {};
        }
    };

    if (recall_ && player_ != nullptr && Distance(unit.m_Position, player_->m_Position) > leash_) {
        unit.m_TargetId = 0;
        regroup_();
        return;
    }

    if (target_ == nullptr || !target_->m_Alive) {
        if (ally_ && recall_)
            regroup_();
        else if (ally_)
            gatherAssault_();
        else {
            unit.m_State = UnitState::Idle;
            unit.m_Velocity = {};
            unit.m_WindupTicks = 0;
        }
        return;
    }

    const f32 dist_ = Distance(unit.m_Position, target_->m_Position);
    const f32 shootRange_ = unit.m_AttackRange + target_->m_Radius;
    const bool inShootRange_ = dist_ <= shootRange_;

    if (recall_ && !inShootRange_) {
        // Recall archers shoot from inside the leash and do not chase out of formation.
        unit.m_TargetId = 0;
        regroup_();
        return;
    }

    const f32 leaveRange_ = unit.m_MinRange + unit.m_Hysteresis;
    if (unit.m_Repositioning) {
        if (dist_ >= leaveRange_)
            unit.m_Repositioning = false;
    } else if (dist_ < unit.m_MinRange) {
        unit.m_Repositioning = true;
    }

    if (unit.m_Repositioning) {
        unit.m_WindupTicks = 0;
        unit.m_State = UnitState::Reposition;
        Vec2 away_ = unit.m_Position - target_->m_Position;
        if (LengthSquared(away_) < 0.0001f)
            away_ = {1.0f, 0.0f};
        Vec2 dest_ = unit.m_Position + Normalize(away_) * unit.m_RepositionDistance;
        if (recall_ && player_ != nullptr) {
            const Vec2 fromPlayer_ = dest_ - player_->m_Position;
            if (Length(fromPlayer_) > leash_)
                dest_ = player_->m_Position + Normalize(fromPlayer_) * leash_;
        }
        dest_ = ClampToArena(dest_, unit.m_Radius);
        unit.m_Velocity = Normalize(dest_ - unit.m_Position) * unit.m_Speed;
        return;
    }

    if (inShootRange_) {
        unit.m_Velocity = {};
        if (unit.m_AttackCooldown > 0) {
            unit.m_State = UnitState::Attack;
            unit.m_WindupTicks = 0;
            return;
        }
        if (unit.m_WindupTicks <= 0 && unit.m_State != UnitState::Windup)
            unit.m_WindupTicks = unit.m_WindupDuration;
        unit.m_State = UnitState::Windup;
        if (unit.m_WindupTicks > 0)
            --unit.m_WindupTicks;
        if (unit.m_WindupTicks <= 0) {
            FireArrow(unit, *target_);
            unit.m_AttackCooldown = unit.m_AttackIntervalTicks;
            unit.m_State = UnitState::Attack;
        }
        return;
    }

    unit.m_WindupTicks = 0;
    unit.m_State = UnitState::Seek;
    Vec2 goal_ = target_->m_Position;
    const Vec2 toTarget_ = target_->m_Position - unit.m_Position;
    if (Length(toTarget_) > 0.001f)
        goal_ = target_->m_Position - Normalize(toTarget_) * unit.m_PreferredRange;
    if (ally_ && m_State.m_Order == OrderKind::Assault && m_State.m_HasAssaultPoint) {
        const f32 fromPoint_ = Distance(unit.m_Position, m_State.m_AssaultPoint);
        if (fromPoint_ > m_Catalog.m_Combat.m_Orders.m_AssaultEngage)
            goal_ = m_State.m_AssaultPoint;
    }
    unit.m_Velocity = Normalize(goal_ - unit.m_Position) * unit.m_Speed;
}

void Sim::FireArrow(Unit& unit, const Unit& target)
{
    Vec2 dir_ = target.m_Position - unit.m_Position;
    if (LengthSquared(dir_) < 0.0001f)
        dir_ = {1.0f, 0.0f};
    else
        dir_ = Normalize(dir_);
    Projectile arrow_;
    arrow_.m_Id = m_State.m_NextId++;
    arrow_.m_Position = unit.m_Position + dir_ * (unit.m_Radius + 2.0f);
    arrow_.m_Velocity = dir_ * unit.m_ProjectileSpeed;
    arrow_.m_Radius = unit.m_ProjectileRadius;
    arrow_.m_Damage = unit.m_AttackDamage;
    arrow_.m_RemainingRange = unit.m_AttackRange + m_Catalog.m_Combat.m_Arrows.m_RangePadding;
    arrow_.m_Faction = unit.m_Faction;
    arrow_.m_Kind = ProjectileKind::Arrow;
    arrow_.m_Alive = true;
    m_State.m_Projectiles.push_back(arrow_);
    unit.m_LastArrowId = arrow_.m_Id;
    unit.m_LastArrowShooter = unit.m_Position;
}

void Sim::SetSolidFootprints(std::vector<SolidFootprint> solids)
{
    m_Solids = std::move(solids);
    ResolveSolids();
}

bool Sim::HitsSolid(const Vec2& position, f32 radius) const
{
    for (const SolidFootprint& solid_ : m_Solids) {
        const f32 closestX_ = Clamp(position.x, solid_.m_X, solid_.m_X + solid_.m_W);
        const f32 closestY_ = Clamp(position.y, solid_.m_Y, solid_.m_Y + solid_.m_H);
        const f32 dx_ = position.x - closestX_;
        const f32 dy_ = position.y - closestY_;
        if (dx_ * dx_ + dy_ * dy_ < radius * radius - 0.001f)
            return true;
    }
    return false;
}

void Sim::PushOutOfSolids(Unit& unit)
{
    for (i32 pass_ = 0; pass_ < 4; ++pass_) {
        bool moved_ = false;
        for (const SolidFootprint& solid_ : m_Solids) {
            const f32 left_ = solid_.m_X;
            const f32 right_ = solid_.m_X + solid_.m_W;
            const f32 top_ = solid_.m_Y;
            const f32 bottom_ = solid_.m_Y + solid_.m_H;
            const f32 closestX_ = Clamp(unit.m_Position.x, left_, right_);
            const f32 closestY_ = Clamp(unit.m_Position.y, top_, bottom_);
            const f32 dx_ = unit.m_Position.x - closestX_;
            const f32 dy_ = unit.m_Position.y - closestY_;
            const f32 distSq_ = dx_ * dx_ + dy_ * dy_;
            const bool inside_ = dx_ == 0.0f && dy_ == 0.0f;
            if (!inside_ && distSq_ >= unit.m_Radius * unit.m_Radius - 0.001f)
                continue;
            if (inside_) {
                const f32 toLeft_ = unit.m_Position.x - left_;
                const f32 toRight_ = right_ - unit.m_Position.x;
                const f32 toTop_ = unit.m_Position.y - top_;
                const f32 toBottom_ = bottom_ - unit.m_Position.y;
                const f32 nearest_ = std::min(std::min(toLeft_, toRight_), std::min(toTop_, toBottom_));
                if (nearest_ == toTop_)
                    unit.m_Position.y = top_ - unit.m_Radius;
                else if (nearest_ == toBottom_)
                    unit.m_Position.y = bottom_ + unit.m_Radius;
                else if (nearest_ == toLeft_)
                    unit.m_Position.x = left_ - unit.m_Radius;
                else
                    unit.m_Position.x = right_ + unit.m_Radius;
            } else {
                const f32 dist_ = std::sqrt(distSq_);
                const f32 push_ = unit.m_Radius - dist_;
                unit.m_Position.x += dx_ / dist_ * push_;
                unit.m_Position.y += dy_ / dist_ * push_;
            }
            moved_ = true;
        }
        unit.m_Position = ClampToArena(unit.m_Position, unit.m_Radius);
        if (!moved_)
            break;
    }
}

void Sim::MoveAgainstSolids(Unit& unit, const Vec2& start)
{
    const Vec2 proposed_ = unit.m_Position;
    if (!HitsSolid(proposed_, unit.m_Radius)) {
        PushOutOfSolids(unit);
        return;
    }
    const Vec2 delta_ = proposed_ - start;
    Vec2 slid_ = start;
    const Vec2 tryX_{start.x + delta_.x, start.y};
    if (!HitsSolid(tryX_, unit.m_Radius))
        slid_.x = tryX_.x;
    const Vec2 tryY_{slid_.x, start.y + delta_.y};
    if (!HitsSolid(tryY_, unit.m_Radius))
        slid_.y = tryY_.y;

    const f32 wanted_ = Length(delta_);
    if (wanted_ > 0.001f && Length(slid_ - start) < wanted_ * 0.5f) {
        // Head-on into a footprint: walk along it toward the nearer side.
        const SolidFootprint* hit_ = nullptr;
        for (const SolidFootprint& solid_ : m_Solids) {
            const f32 closestX_ = Clamp(proposed_.x, solid_.m_X, solid_.m_X + solid_.m_W);
            const f32 closestY_ = Clamp(proposed_.y, solid_.m_Y, solid_.m_Y + solid_.m_H);
            const f32 dx_ = proposed_.x - closestX_;
            const f32 dy_ = proposed_.y - closestY_;
            if (dx_ * dx_ + dy_ * dy_ < unit.m_Radius * unit.m_Radius - 0.001f) {
                hit_ = &solid_;
                break;
            }
        }
        if (hit_ != nullptr) {
            Vec2 tangent_{};
            if (std::fabs(delta_.y) >= std::fabs(delta_.x)) {
                const f32 centerX_ = hit_->m_X + hit_->m_W * 0.5f;
                f32 side_ = start.x < centerX_ ? -1.0f : 1.0f;
                if (start.x == centerX_)
                    side_ = (unit.m_Id % 2 == 0) ? -1.0f : 1.0f;
                tangent_ = {side_, 0.0f};
            } else {
                const f32 centerY_ = hit_->m_Y + hit_->m_H * 0.5f;
                f32 side_ = start.y < centerY_ ? -1.0f : 1.0f;
                if (start.y == centerY_)
                    side_ = (unit.m_Id % 2 == 0) ? -1.0f : 1.0f;
                tangent_ = {0.0f, side_};
            }
            for (i32 attempt_ = 0; attempt_ < 2; ++attempt_) {
                const Vec2 steered_ = ClampToArena(start + tangent_ * wanted_, unit.m_Radius);
                if (!HitsSolid(steered_, unit.m_Radius)) {
                    slid_ = steered_;
                    break;
                }
                tangent_ = tangent_ * -1.0f;
            }
        }
    }
    unit.m_Position = ClampToArena(slid_, unit.m_Radius);
    PushOutOfSolids(unit);
}

void Sim::ResolveSolids()
{
    if (m_Solids.empty())
        return;
    for (Unit& unit_ : m_State.m_Units) {
        if (unit_.m_Alive)
            PushOutOfSolids(unit_);
    }
}

void Sim::MoveUnits()
{
    const bool presence_ = std::ranges::any_of(
        m_Catalog.m_Units, [](const UnitDef& def) { return def.m_Presence.has_value(); });
    if (presence_) {
        m_MoveStarts.resize(m_State.m_Units.size());
        for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_)
            m_MoveStarts[i_] = m_State.m_Units[i_].m_Position;
    } else {
        m_MoveStarts.clear();
    }
    for (Unit& unit_ : m_State.m_Units) {
        if (!unit_.m_Alive)
            continue;
        const Vec2 start_ = unit_.m_Position;
        unit_.m_Position += unit_.m_Velocity * kSimDt;
        unit_.m_Position = ClampToArena(unit_.m_Position, unit_.m_Radius);
        if (!m_Solids.empty())
            MoveAgainstSolids(unit_, start_);
    }
}

void Sim::ApplyPresence()
{
    struct Source {
        Vec2 m_Position;
        const Unit* m_Unit;
        PresenceDef m_Presence;
    };
    m_PresenceActive.assign(m_State.m_Units.size(), false);
    std::vector<Source> sources_;
    std::vector<const UnitDef*> defs_(m_State.m_Units.size(), nullptr);
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        const Unit& unit_ = m_State.m_Units[i_];
        defs_[i_] = m_Catalog.FindUnit(unit_.m_DefId);
        if (unit_.m_Alive && unit_.m_Faction == Faction::Enemy &&
            defs_[i_] != nullptr && defs_[i_]->m_Presence) {
            sources_.push_back({unit_.m_Position, &unit_, *defs_[i_]->m_Presence});
        }
    }
    if (sources_.empty())
        return;
    std::ranges::sort(sources_, [](const Source& a, const Source& b) {
        return std::tuple(a.m_Position.x, a.m_Position.y, std::string_view(a.m_Unit->m_DefId),
                          a.m_Presence.m_Radius, a.m_Presence.m_Strength) <
               std::tuple(b.m_Position.x, b.m_Position.y, std::string_view(b.m_Unit->m_DefId),
                          b.m_Presence.m_Radius, b.m_Presence.m_Strength);
    });

    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        Unit& unit_ = m_State.m_Units[i_];
        if (!unit_.m_Alive || unit_.m_Faction != Faction::Enemy ||
            (defs_[i_] != nullptr && defs_[i_]->m_Presence))
            continue;

        const Vec2 start_ = m_MoveStarts[i_];
        Vec2 move_ = unit_.m_Position - start_;
        Vec2 avoid_{};
        bool active_ = false;
        for (const Source& source_ : sources_) {
            if (source_.m_Unit == &unit_ || source_.m_Unit->m_Faction != unit_.m_Faction)
                continue;
            const f32 radius_ = source_.m_Presence.m_Radius;
            if (Distance(start_, source_.m_Position) >= radius_ &&
                Distance(unit_.m_Position, source_.m_Position) >= radius_)
                continue;

            active_ = true;
            const f32 distance_ = Distance(start_, source_.m_Position);
            const Vec2 away_ = distance_ >= 0.001f
                                   ? (start_ - source_.m_Position) * (1.0f / distance_)
                                   : Vec2{1.0f, 0.0f};
            const f32 inward_ = -Dot(move_, away_);
            const f32 allowed_ = std::max(0.0f, distance_ - radius_);
            if (inward_ > allowed_) {
                // Redirect inward walking around the superior while continuing at normal speed.
                const f32 blocked_ = inward_ - allowed_;
                Vec2 tangent_{-away_.y, away_.x};
                if (Dot(move_, tangent_) < 0.0f)
                    tangent_ = -tangent_;
                move_ += away_ * blocked_ + tangent_ * blocked_;
            }
            const f32 remaining_ = std::max(0.0f, radius_ - distance_);
            const f32 step_ = std::min(remaining_,
                                       unit_.m_Speed * source_.m_Presence.m_Strength * kSimDt);
            avoid_ += away_ * step_;
        }
        if (!active_)
            continue;

        const f32 maxStep_ = unit_.m_Speed * kSimDt;
        move_ += avoid_;
        if (Length(move_) > maxStep_)
            move_ = Normalize(move_) * maxStep_;
        const Vec2 proposed_ = ClampToArena(start_ + move_, unit_.m_Radius);

        // Do not make room by walking into the player's army or the player.
        bool blockedByOpponent_ = false;
        for (const Unit& other_ : m_State.m_Units) {
            if (!other_.m_Alive || other_.m_Faction == unit_.m_Faction)
                continue;
            const f32 next_ = Distance(proposed_, other_.m_Position);
            if (next_ < unit_.m_Radius + other_.m_Radius &&
                next_ < Distance(unit_.m_Position, other_.m_Position)) {
                blockedByOpponent_ = true;
                break;
            }
        }
        if (blockedByOpponent_)
            continue;

        unit_.m_Position = proposed_;
        unit_.m_Velocity = move_ * static_cast<f32>(kSimHz);
        m_PresenceActive[i_] = true;
    }
}

void Sim::LimitPresenceMovement()
{
    for (usize i_ = 0; i_ < m_PresenceActive.size(); ++i_) {
        if (!m_PresenceActive[i_])
            continue;
        Unit& unit_ = m_State.m_Units[i_];
        const Vec2 delta_ = unit_.m_Position - m_MoveStarts[i_];
        const f32 maxStep_ = unit_.m_Speed * kSimDt;
        if (Length(delta_) > maxStep_) {
            unit_.m_Position =
                ClampToArena(m_MoveStarts[i_] + Normalize(delta_) * maxStep_, unit_.m_Radius);
        }
    }
}

void Sim::SeparateUnits()
{
    const bool presence_ = !m_MoveStarts.empty();
    if (presence_)
        ApplyPresence();
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        Unit& a_ = m_State.m_Units[i_];
        if (!a_.m_Alive)
            continue;
        for (usize j_ = i_ + 1; j_ < m_State.m_Units.size(); ++j_) {
            Unit& b_ = m_State.m_Units[j_];
            if (!b_.m_Alive)
                continue;
            Vec2 delta_ = b_.m_Position - a_.m_Position;
            f32 dist_ = Length(delta_);
            const f32 minDist_ = a_.m_Radius + b_.m_Radius;
            if (dist_ >= minDist_)
                continue;
            if (dist_ < 0.001f) {
                delta_ = {1.0f, 0.0f};
                dist_ = 1.0f;
            }
            const Vec2 push_ = delta_ * ((minDist_ - dist_) * 0.5f / dist_);
            const f32 pass_ = m_Catalog.m_Combat.m_Crowd.m_PlayerPassPush;
            // A committed sweep stays planted; the other unit takes the full push.
            const bool pinA_ = a_.m_SweepPhase != SweepPhase::None || a_.m_CastPhase != GroundPhase::None ||
                       a_.m_SeverancePhase != SeverancePhase::None || IsDormant(a_);
            const bool pinB_ = b_.m_SweepPhase != SweepPhase::None || b_.m_CastPhase != GroundPhase::None ||
                       b_.m_SeverancePhase != SeverancePhase::None || IsDormant(b_);
            if (pinA_ != pinB_) {
                if (pinA_)
                    b_.m_Position += push_ * 2.0f;
                else
                    a_.m_Position -= push_ * 2.0f;
                a_.m_Position = ClampToArena(a_.m_Position, a_.m_Radius);
                b_.m_Position = ClampToArena(b_.m_Position, b_.m_Radius);
                continue;
            }
            // Allies yield to the player so they never trap the necromancer.
            if (a_.m_Faction == Faction::Player) {
                b_.m_Position += push_ * (2.0f * pass_);
            } else if (b_.m_Faction == Faction::Player) {
                a_.m_Position -= push_ * (2.0f * pass_);
            } else {
                a_.m_Position -= push_;
                b_.m_Position += push_;
            }
            a_.m_Position = ClampToArena(a_.m_Position, a_.m_Radius);
            b_.m_Position = ClampToArena(b_.m_Position, b_.m_Radius);
        }
    }
    SoftPushAlliesFromPlayer();
    if (presence_)
        LimitPresenceMovement();
    ResolveSolids();
}

void Sim::DebugSetStuckRecovery(bool enabled)
{
    m_StuckRecovery = enabled;
}

void Sim::RecoverStuck()
{
    if (!m_StuckRecovery)
        return;
    const Unit* player_ = Player();
    const StuckDef& stuck_ = m_Catalog.m_Combat.m_Stuck;
    const f32 arenaW_ = m_Catalog.m_Encounter.m_ArenaWidth;
    const f32 arenaH_ = m_Catalog.m_Encounter.m_ArenaHeight;
    const f32 nudge_ = stuck_.m_Sidestep / static_cast<f32>(stuck_.m_Ticks);

    auto againstWall_ = [&](const Unit& unit) {
        const f32 pad_ = unit.m_Radius + 1.0f;
        return unit.m_Position.x <= pad_ || unit.m_Position.y <= pad_ ||
               unit.m_Position.x >= arenaW_ - pad_ || unit.m_Position.y >= arenaH_ - pad_;
    };

    for (Unit& unit_ : m_State.m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Faction::Ally) {
            unit_.m_StuckTicks = 0;
            unit_.m_StuckGoalDist = 0.0f;
            unit_.m_RecoverTicks = 0;
            continue;
        }

        if (unit_.m_RecoverTicks > 0) {
            const Vec2 next_ = unit_.m_Position + unit_.m_RecoverDir * nudge_;
            const Vec2 clamped_ = ClampToArena(next_, unit_.m_Radius);
            const bool hitsWall_ = Distance(next_, clamped_) > 0.01f;
            bool hitsPlayer_ = false;
            if (player_ != nullptr && player_->m_Alive) {
                const f32 minDist_ = player_->m_Radius + unit_.m_Radius;
                hitsPlayer_ = Distance(clamped_, player_->m_Position) < minDist_;
            }
            if (!hitsWall_ && !hitsPlayer_)
                unit_.m_Velocity += unit_.m_RecoverDir * (nudge_ / kSimDt);
            --unit_.m_RecoverTicks;
            continue;
        }

        const bool moving_ = unit_.m_State == UnitState::Seek || unit_.m_State == UnitState::Regroup ||
                             unit_.m_State == UnitState::Reposition;
        Vec2 goal_ = unit_.m_Position;
        if (unit_.m_TargetId != 0) {
            if (const Unit* target_ = FindUnit(unit_.m_TargetId))
                goal_ = target_->m_Position;
        } else if (unit_.m_State == UnitState::Regroup && player_ != nullptr) {
            goal_ = player_->m_Position;
        } else if (m_State.m_HasAssaultPoint) {
            goal_ = m_State.m_AssaultPoint;
        }
        const Vec2 intoWall_ = goal_ - unit_.m_Position;
        const f32 pad_ = unit_.m_Radius + 1.0f;
        const bool pushingOut_ =
            (unit_.m_Position.x <= pad_ && intoWall_.x < -0.5f) ||
            (unit_.m_Position.x >= arenaW_ - pad_ && intoWall_.x > 0.5f) ||
            (unit_.m_Position.y <= pad_ && intoWall_.y < -0.5f) ||
            (unit_.m_Position.y >= arenaH_ - pad_ && intoWall_.y > 0.5f);
        if (!moving_ || !againstWall_(unit_) || !pushingOut_) {
            unit_.m_StuckTicks = 0;
            unit_.m_StuckGoalDist = 0.0f;
            unit_.m_StuckAnchor = unit_.m_Position;
            continue;
        }
        const f32 dist_ = Distance(unit_.m_Position, goal_);
        const f32 drifted_ = Distance(unit_.m_Position, unit_.m_StuckAnchor);
        if (unit_.m_StuckGoalDist <= 0.0f || dist_ + stuck_.m_MinProgress < unit_.m_StuckGoalDist ||
            drifted_ >= stuck_.m_MinProgress) {
            unit_.m_StuckGoalDist = dist_;
            unit_.m_StuckAnchor = unit_.m_Position;
            unit_.m_StuckTicks = 0;
            continue;
        }
        ++unit_.m_StuckTicks;
        if (unit_.m_StuckTicks < stuck_.m_Ticks)
            continue;

        Vec2 dir_ = goal_ - unit_.m_Position;
        if (LengthSquared(dir_) < 0.0001f)
            dir_ = {1.0f, 0.0f};
        else
            dir_ = Normalize(dir_);
        if (unit_.m_RecoverSign == 0.0f)
            unit_.m_RecoverSign = (unit_.m_Id & 1u) != 0 ? 1.0f : -1.0f;
        Vec2 side_{-dir_.y * unit_.m_RecoverSign, dir_.x * unit_.m_RecoverSign};
        const Vec2 probe_ = unit_.m_Position + side_ * stuck_.m_Sidestep;
        const Vec2 clampedProbe_ = ClampToArena(probe_, unit_.m_Radius);
        bool bad_ = Distance(probe_, clampedProbe_) > 0.01f;
        if (!bad_ && player_ != nullptr && player_->m_Alive &&
            Distance(clampedProbe_, player_->m_Position) < player_->m_Radius + unit_.m_Radius)
            bad_ = true;
        if (bad_) {
            unit_.m_RecoverSign = -unit_.m_RecoverSign;
            side_ = {-dir_.y * unit_.m_RecoverSign, dir_.x * unit_.m_RecoverSign};
        }
        unit_.m_RecoverDir = side_;
        unit_.m_RecoverTicks = stuck_.m_Ticks;
        unit_.m_StuckTicks = 0;
        unit_.m_StuckGoalDist = dist_;
    }
}

void Sim::SoftPushAlliesFromPlayer()
{
    Unit* player_ = FindPlayerMut();
    if (player_ == nullptr || !player_->m_Alive)
        return;
    const f32 reach_ = player_->m_Radius + m_Catalog.m_Combat.m_Crowd.m_AllySoftPush;
    for (Unit& unit_ : m_State.m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Faction::Ally)
            continue;
        Vec2 delta_ = unit_.m_Position - player_->m_Position;
        f32 dist_ = Length(delta_);
        const f32 minDist_ = player_->m_Radius + unit_.m_Radius;
        if (dist_ >= reach_ && dist_ >= minDist_)
            continue;
        if (dist_ < 0.001f) {
            delta_ = {1.0f, 0.0f};
            dist_ = 1.0f;
        }
        const f32 push_ = (minDist_ > dist_ ? minDist_ - dist_ : (reach_ - dist_) * 0.35f);
        unit_.m_Position += Normalize(delta_) * push_;
        unit_.m_Position = ClampToArena(unit_.m_Position, unit_.m_Radius);
    }
}

namespace {

struct SweepOrder {
    usize m_Index = 0;
    Vec2 m_Position;
    std::string_view m_DefId;
    u32 m_Identity = 0;
    u32 m_Id = 0;
};

// Position first, then identity, so ordering never depends on spawn order alone.
bool Before(const SweepOrder& a, const SweepOrder& b)
{
    return std::tuple(a.m_Position.x, a.m_Position.y, a.m_DefId, a.m_Identity, a.m_Id) <
           std::tuple(b.m_Position.x, b.m_Position.y, b.m_DefId, b.m_Identity, b.m_Id);
}

SweepOrder OrderOf(const std::vector<Unit>& units, usize index)
{
    const Unit& unit_ = units[index];
    return {index, unit_.m_Position, unit_.m_DefId, unit_.m_Identity, unit_.m_Id};
}

} // namespace

void Sim::UpdateSweeps()
{
    std::vector<SweepOrder> order_;
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        if (m_State.m_Units[i_].m_SweepPhase != SweepPhase::None)
            order_.push_back(OrderOf(m_State.m_Units, i_));
    }
    std::ranges::sort(order_, Before);
    for (const SweepOrder& item_ : order_) {
        Unit& unit_ = m_State.m_Units[item_.m_Index];
        if (!unit_.m_Alive) {
            unit_.m_SweepPhase = SweepPhase::None;
            unit_.m_SweepTicks = 0;
            continue;
        }
        if (unit_.m_SweepTicks > 0)
            continue;
        const UnitDef* def_ = m_Catalog.FindUnit(unit_.m_DefId);
        if (def_ == nullptr || !def_->m_Sweep) {
            unit_.m_SweepPhase = SweepPhase::None;
            continue;
        }
        const SweepDef& sweep_ = *def_->m_Sweep;
        switch (unit_.m_SweepPhase) {
        case SweepPhase::Brace:
            unit_.m_SweepPhase = SweepPhase::Windup;
            unit_.m_SweepTicks = sweep_.m_WindupTicks;
            break;
        case SweepPhase::Windup:
            unit_.m_SweepPhase = SweepPhase::Sweep;
            unit_.m_SweepTicks = sweep_.m_SweepTicks;
            StrikeSweep(unit_, sweep_);
            break;
        case SweepPhase::Sweep:
            unit_.m_SweepPhase = SweepPhase::Recovery;
            unit_.m_SweepTicks = sweep_.m_RecoveryTicks;
            break;
        case SweepPhase::Recovery:
            unit_.m_SweepPhase = SweepPhase::None;
            unit_.m_AttackCooldown = unit_.m_AttackIntervalTicks;
            break;
        case SweepPhase::None:
            break;
        }
    }
}

void Sim::StrikeSweep(Unit& unit, const SweepDef& sweep)
{
    if (unit.m_SweepStruck)
        return;
    unit.m_SweepStruck = true;
    unit.m_LastHitTick = m_State.m_Tick;
    const SweepSector sector_{unit.m_Position, unit.m_SweepDirection, sweep.m_Radius,
                              sweep.m_ArcDegrees};

    std::vector<SweepOrder> victims_;
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        const Unit& other_ = m_State.m_Units[i_];
        if (!other_.m_Alive || other_.m_Id == unit.m_Id || other_.m_Faction == unit.m_Faction)
            continue;
        if (unit.m_Faction == Faction::Enemy && other_.m_Faction == Faction::Enemy)
            continue;
        if (other_.m_State == UnitState::Rising)
            continue;
        if (!InSweepSector(sector_, other_.m_Position))
            continue;
        victims_.push_back(OrderOf(m_State.m_Units, i_));
    }
    std::ranges::sort(victims_, Before);

    for (const SweepOrder& item_ : victims_) {
        Unit& victim_ = m_State.m_Units[item_.m_Index];
        if (victim_.m_Faction == Faction::Player && m_State.m_PlayerInvuln > 0)
            continue;
        victim_.m_Health -= sweep.m_Damage;
        if (victim_.m_Faction == Faction::Player)
            m_State.m_PlayerInvuln = m_Catalog.m_Combat.m_Player.m_HitInvulnTicks;
        if (victim_.m_Health > 0 && victim_.m_Faction == Faction::Ally && sweep.m_Knockback > 0.0f) {
            Vec2 away_ = victim_.m_Position - unit.m_Position;
            away_ = Length(away_) > 0.0001f ? Normalize(away_) : unit.m_SweepDirection;
            KnockBack(victim_, away_, sweep.m_Knockback);
        }
    }
}

void Sim::KnockBack(Unit& victim, const Vec2& direction, f32 distance)
{
    // Move in small steps and stop at the first blocked step, so the victim never passes
    // through another unit or leaves the arena.
    constexpr f32 kStep = 0.5f;
    f32 moved_ = 0.0f;
    while (moved_ < distance) {
        const f32 step_ = std::min(kStep, distance - moved_);
        const Vec2 next_ = victim.m_Position + direction * step_;
        const Vec2 clamped_ = ClampToArena(next_, victim.m_Radius);
        if (Distance(clamped_, next_) > 0.0001f)
            return;
        for (const Unit& other_ : m_State.m_Units) {
            if (!other_.m_Alive || other_.m_Id == victim.m_Id)
                continue;
            const f32 minDist_ = victim.m_Radius + other_.m_Radius;
            const f32 before_ = Distance(victim.m_Position, other_.m_Position);
            const f32 after_ = Distance(next_, other_.m_Position);
            if (after_ < minDist_ && after_ < before_)
                return;
        }
        if (!m_Solids.empty() && HitsSolid(next_, victim.m_Radius))
            return;
        victim.m_Position = next_;
        moved_ += step_;
    }
}

void Sim::UpdateGroundZones()
{
    std::vector<SweepOrder> order_;
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        if (m_State.m_Units[i_].m_ZoneActive)
            order_.push_back(OrderOf(m_State.m_Units, i_));
    }
    std::ranges::sort(order_, Before);
    for (const SweepOrder& item_ : order_) {
        Unit& caster_ = m_State.m_Units[item_.m_Index];
        const UnitDef* def_ = m_Catalog.FindUnit(caster_.m_DefId);
        if (def_ == nullptr || !def_->m_Ground) {
            caster_.m_ZoneActive = false;
            continue;
        }
        const GroundDef& ground_ = *def_->m_Ground;
        if (caster_.m_ZoneAge >= ground_.m_LifetimeTicks) {
            caster_.m_ZoneActive = false;
            continue;
        }
        // Damage only on the interval ticks strictly before expiry: no expiration tick.
        if (caster_.m_ZoneAge > 0 && caster_.m_ZoneAge % ground_.m_TickIntervalTicks == 0)
            PulseGroundZone(caster_, ground_);
    }
}

void Sim::PulseGroundZone(Unit& caster, const GroundDef& ground)
{
    ++caster.m_ZonePulses;
    std::vector<SweepOrder> victims_;
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        const Unit& other_ = m_State.m_Units[i_];
        // Raised Undead only: Crown units and the necromancer are never damaged.
        if (!other_.m_Alive || other_.m_Faction != Faction::Ally || other_.m_State == UnitState::Rising)
            continue;
        if (Distance(other_.m_Position, caster.m_CastPoint) > ground.m_Radius)
            continue;
        victims_.push_back(OrderOf(m_State.m_Units, i_));
    }
    std::ranges::sort(victims_, Before);
    for (const SweepOrder& item_ : victims_)
        m_State.m_Units[item_.m_Index].m_Health -= ground.m_Damage;
}

void Sim::UpdateGroundCasts()
{
    std::vector<SweepOrder> order_;
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        if (m_State.m_Units[i_].m_CastPhase != GroundPhase::None)
            order_.push_back(OrderOf(m_State.m_Units, i_));
    }
    std::ranges::sort(order_, Before);
    for (const SweepOrder& item_ : order_) {
        Unit& unit_ = m_State.m_Units[item_.m_Index];
        if (!unit_.m_Alive || unit_.m_Health <= 0) {
            // Death or interruption before release cancels the pending zone.
            unit_.m_CastPhase = GroundPhase::None;
            unit_.m_CastTicks = 0;
            continue;
        }
        if (unit_.m_CastTicks > 0)
            continue;
        const UnitDef* def_ = m_Catalog.FindUnit(unit_.m_DefId);
        if (def_ == nullptr || !def_->m_Ground) {
            unit_.m_CastPhase = GroundPhase::None;
            continue;
        }
        const GroundDef& ground_ = *def_->m_Ground;
        switch (unit_.m_CastPhase) {
        case GroundPhase::Gather:
            unit_.m_CastPhase = GroundPhase::Invocation;
            unit_.m_CastTicks = ground_.m_InvocationTicks;
            break;
        case GroundPhase::Invocation:
            unit_.m_CastPhase = GroundPhase::Release;
            unit_.m_CastTicks = ground_.m_ReleaseTicks;
            // Authoritative activation on entry to release.
            unit_.m_ZoneActive = true;
            unit_.m_ZoneAge = 0;
            unit_.m_ZonePulses = 0;
            break;
        case GroundPhase::Release:
            unit_.m_CastPhase = GroundPhase::Recovery;
            unit_.m_CastTicks = ground_.m_RecoveryTicks;
            break;
        case GroundPhase::Recovery:
            unit_.m_CastPhase = GroundPhase::None;
            unit_.m_AttackCooldown = unit_.m_AttackIntervalTicks;
            break;
        case GroundPhase::None:
            break;
        }
    }
}

bool Sim::HasBoundUndead() const
{
    for (const Unit& unit_ : m_State.m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Faction::Ally && unit_.m_State != UnitState::Rising)
            return true;
    }
    return false;
}

void Sim::UpdateSeverances()
{
    std::vector<SweepOrder> order_;
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        if (m_State.m_Units[i_].m_SeverancePhase != SeverancePhase::None)
            order_.push_back(OrderOf(m_State.m_Units, i_));
    }
    std::ranges::sort(order_, Before);
    for (const SweepOrder& item_ : order_) {
        Unit& unit_ = m_State.m_Units[item_.m_Index];
        if (!unit_.m_Alive || unit_.m_Health <= 0) {
            // Death before release cancels the pending pulse.
            unit_.m_SeverancePhase = SeverancePhase::None;
            unit_.m_SeveranceTicks = 0;
            continue;
        }
        if (unit_.m_SeveranceTicks > 0)
            continue;
        const UnitDef* def_ = m_Catalog.FindUnit(unit_.m_DefId);
        if (def_ == nullptr || !def_->m_Severance) {
            unit_.m_SeverancePhase = SeverancePhase::None;
            continue;
        }
        const SeveranceDef& severance_ = *def_->m_Severance;
        switch (unit_.m_SeverancePhase) {
        case SeverancePhase::Gather:
            unit_.m_SeverancePhase = SeverancePhase::Channel;
            unit_.m_SeveranceTicks = severance_.m_ChannelTicks;
            break;
        case SeverancePhase::Channel:
            unit_.m_SeverancePhase = SeverancePhase::Release;
            unit_.m_SeveranceTicks = severance_.m_ReleaseTicks;
            // Authoritative release on entry to the release phase.
            ReleaseSeverance(unit_, severance_);
            break;
        case SeverancePhase::Release:
            unit_.m_SeverancePhase = SeverancePhase::Recovery;
            unit_.m_SeveranceTicks = severance_.m_RecoveryTicks;
            break;
        case SeverancePhase::Recovery:
            unit_.m_SeverancePhase = SeverancePhase::None;
            unit_.m_AttackCooldown = unit_.m_AttackIntervalTicks;
            break;
        case SeverancePhase::None:
            break;
        }
    }
}

void Sim::ReleaseSeverance(Unit& caster, const SeveranceDef& severance)
{
    caster.m_SeveranceCooldown = severance.m_CooldownTicks;
    m_State.m_SpecialLockTicks = std::max(m_State.m_SpecialLockTicks, severance.m_StunTicks);
    std::vector<SweepOrder> victims_;
    for (usize i_ = 0; i_ < m_State.m_Units.size(); ++i_) {
        const Unit& other_ = m_State.m_Units[i_];
        // Raised Undead only: Crown units and the necromancer are never affected.
        if (!other_.m_Alive || other_.m_Faction != Faction::Ally || other_.m_State == UnitState::Rising)
            continue;
        if (Distance(other_.m_Position, caster.m_SeveranceCenter) > severance.m_Radius)
            continue;
        victims_.push_back(OrderOf(m_State.m_Units, i_));
    }
    std::ranges::sort(victims_, Before);
    for (const SweepOrder& item_ : victims_) {
        Unit& victim_ = m_State.m_Units[item_.m_Index];
        // Once per target: an existing stun is neither stacked nor refreshed.
        if (!IsDormant(victim_))
            victim_.m_DormantTicks = severance.m_StunTicks;
    }
}

void Sim::ResolveAttacks()
{
    UpdateSweeps();
    UpdateGroundZones();
    UpdateGroundCasts();
    UpdateSeverances();
    for (Unit& unit_ : m_State.m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction == Faction::Player)
            continue;
        if (unit_.m_Role == UnitRole::Archer || unit_.m_SweepPhase != SweepPhase::None ||
            unit_.m_CastPhase != GroundPhase::None ||
            unit_.m_SeverancePhase != SeverancePhase::None || IsDormant(unit_))
            continue;
        if (unit_.m_State != UnitState::Attack || unit_.m_AttackCooldown > 0)
            continue;
        Unit* target_ = FindUnitMut(unit_.m_TargetId);
        if (target_ == nullptr || !target_->m_Alive)
            continue;
        if (unit_.m_Faction == Faction::Ally && target_->m_Faction != Faction::Enemy)
            continue;
        if (unit_.m_Faction == Faction::Enemy && target_->m_Faction == Faction::Enemy)
            continue;
        const f32 dist_ = Distance(unit_.m_Position, target_->m_Position);
        if (dist_ > unit_.m_AttackRange + target_->m_Radius)
            continue;
        if (target_->m_Faction == Faction::Player && m_State.m_PlayerInvuln > 0)
            continue;
        target_->m_Health -= unit_.m_AttackDamage;
        unit_.m_LastHitTick = m_State.m_Tick;
        unit_.m_AttackCooldown = unit_.m_AttackIntervalTicks;
        if (target_->m_Faction == Faction::Player)
            m_State.m_PlayerInvuln = m_Catalog.m_Combat.m_Player.m_HitInvulnTicks;
    }
}

void Sim::UpdateProjectiles()
{
    for (Projectile& bolt_ : m_State.m_Projectiles) {
        if (!bolt_.m_Alive)
            continue;
        Vec2 step_ = bolt_.m_Velocity * kSimDt;
        f32 travel_ = Length(step_);
        if (travel_ > bolt_.m_RemainingRange && travel_ > 0.0f) {
            step_ = step_ * (bolt_.m_RemainingRange / travel_);
            travel_ = bolt_.m_RemainingRange;
        }
        Unit* hit_ = nullptr;
        f32 bestT_ = 2.0f;
        for (Unit& unit_ : m_State.m_Units) {
            if (!unit_.m_Alive)
                continue;
            bool eligible_ = false;
            if (bolt_.m_Faction == Faction::Enemy)
                eligible_ = unit_.m_Faction == Faction::Player || unit_.m_Faction == Faction::Ally;
            else
                eligible_ = unit_.m_Faction == Faction::Enemy;
            if (!eligible_)
                continue;
            if (unit_.m_Faction == Faction::Player && m_State.m_PlayerInvuln > 0)
                continue;
            const f32 t_ =
                SweepCircle(bolt_.m_Position, step_, bolt_.m_Radius, unit_.m_Position, unit_.m_Radius);
            if (t_ < 0.0f)
                continue;
            if (hit_ == nullptr || t_ < bestT_ || (t_ == bestT_ && unit_.m_Id < hit_->m_Id)) {
                hit_ = &unit_;
                bestT_ = t_;
            }
        }
        if (hit_ != nullptr) {
            bolt_.m_Position += step_ * bestT_;
            hit_->m_Health -= bolt_.m_Damage;
            if (hit_->m_Faction == Faction::Player)
                m_State.m_PlayerInvuln = m_Catalog.m_Combat.m_Player.m_HitInvulnTicks;
            bolt_.m_Alive = false;
            continue;
        }
        bolt_.m_Position += step_;
        bolt_.m_RemainingRange -= travel_;
        if (bolt_.m_RemainingRange <= 0.0f)
            bolt_.m_Alive = false;
    }
    m_State.m_Projectiles.erase(std::remove_if(m_State.m_Projectiles.begin(),
                                              m_State.m_Projectiles.end(),
                                              [](const Projectile& bolt) { return !bolt.m_Alive; }),
                               m_State.m_Projectiles.end());
}

void Sim::ResolveDeaths()
{
    for (Unit& unit_ : m_State.m_Units) {
        if (unit_.m_Alive && unit_.m_Health <= 0)
            KillUnit(unit_);
    }
    RecountSlots();
}

void Sim::UpdateWaves()
{
    if (m_State.m_WaveIndex >= static_cast<i32>(m_Catalog.m_Encounter.m_Waves.size()))
        return;
    const WaveDef& wave_ = m_Catalog.m_Encounter.m_Waves[static_cast<usize>(m_State.m_WaveIndex)];
    if (!m_State.m_WaveSpawned) {
        if (m_State.m_WaveIndex > 0 && !WaveCleared())
            return;
        if (m_State.m_WaveWait > 0) {
            --m_State.m_WaveWait;
            return;
        }
        if (wave_.m_RequireRaise && !m_State.m_HasRaised) {
            if (wave_.m_RaiseTimeoutTicks <= 0)
                return;
            if (m_State.m_RaiseWait < wave_.m_RaiseTimeoutTicks) {
                ++m_State.m_RaiseWait;
                return;
            }
        }
        SpawnWave(wave_);
        m_State.m_WaveSpawned = true;
        return;
    }
    if (WaveCleared()) {
        ++m_State.m_WaveIndex;
        m_State.m_WaveSpawned = false;
        if (m_State.m_WaveIndex < static_cast<i32>(m_Catalog.m_Encounter.m_Waves.size())) {
            m_State.m_WaveWait =
                m_Catalog.m_Encounter.m_Waves[static_cast<usize>(m_State.m_WaveIndex)].m_DelayTicks;
            m_State.m_RaiseWait = 0;
        }
    }
}

void Sim::CheckEnd()
{
    const Unit* player_ = Player();
    if (player_ == nullptr || !player_->m_Alive || player_->m_Health <= 0) {
        m_State.m_Phase = BattlePhase::Defeat;
        SetFeedback("YOU FELL  -  R TO RETRY");
        return;
    }
    if (m_State.m_Phase != BattlePhase::Playing)
        return;
    const bool wavesDone_ =
        m_State.m_WaveIndex >= static_cast<i32>(m_Catalog.m_Encounter.m_Waves.size());
    if (wavesDone_ && CountLiving(Faction::Enemy) == 0) {
        m_State.m_Phase = BattlePhase::Victory;
        SetFeedback("VICTORY  -  ENTER CONTINUE  F RELEASE  R RETRY");
    }
}

void Sim::SpawnWave(const WaveDef& wave)
{
    for (const SpawnDef& spawn_ : wave.m_Spawns) {
        const UnitDef* def_ = m_Catalog.FindUnit(spawn_.m_Unit);
        if (def_ != nullptr)
            SpawnUnit(*def_, spawn_.m_Position, Faction::Enemy);
    }
}

u32 Sim::SpawnUnit(const UnitDef& def, const Vec2& position, Faction faction, u32 identity)
{
    Unit unit_;
    unit_.m_Id = m_State.m_NextId++;
    unit_.m_Identity = identity != 0 ? identity : unit_.m_Id;
    if (identity >= m_State.m_NextId)
        m_State.m_NextId = identity + 1;
    unit_.m_DefId = def.m_Id;
    unit_.m_Faction = faction;
    unit_.m_Role = def.m_Role;
    unit_.m_Position = ClampToArena(position, def.m_Radius);
    unit_.m_Health = def.m_Health;
    unit_.m_MaxHealth = def.m_Health;
    unit_.m_Radius = def.m_Radius;
    unit_.m_Speed = def.m_Speed;
    unit_.m_AttackDamage = def.m_AttackDamage;
    unit_.m_AttackRange = def.m_AttackRange;
    unit_.m_AttackIntervalTicks = def.m_AttackIntervalTicks;
    unit_.m_AggroRange = def.m_AggroRange;
    unit_.m_SlotCost = def.m_SlotCost;
    unit_.m_ProjectileSpeed = def.m_ProjectileSpeed;
    unit_.m_ProjectileRadius = def.m_ProjectileRadius;
    unit_.m_WindupDuration = def.m_WindupTicks;
    unit_.m_PreferredRange = def.m_PreferredRange;
    unit_.m_MinRange = def.m_MinRange;
    unit_.m_RepositionDistance = def.m_RepositionDistance;
    unit_.m_Hysteresis = def.m_Hysteresis;
    unit_.m_Alive = true;
    unit_.m_State = UnitState::Idle;
    m_State.m_Units.push_back(unit_);
    if (!m_Solids.empty())
        PushOutOfSolids(m_State.m_Units.back());
    RecountSlots();
    return unit_.m_Id;
}

void Sim::SpawnCarriedArmy(const std::vector<RosterMember>& roster)
{
    const Unit* player_ = Player();
    if (player_ == nullptr)
        return;
    i32 index_ = 0;
    for (const RosterMember& member_ : roster) {
        const UnitDef* def_ = m_Catalog.FindUnit(member_.m_DefId);
        if (def_ == nullptr || def_->m_Faction != Faction::Ally)
            continue;
        const i32 columns_ = m_Catalog.m_Combat.m_Carry.m_Columns;
        const i32 col_ = index_ % columns_;
        const i32 row_ = index_ / columns_;
        const Vec2 slot_{player_->m_Position.x + m_Catalog.m_Combat.m_Carry.m_OffsetX +
                             static_cast<f32>(col_) * m_Catalog.m_Combat.m_Carry.m_Spacing,
                         player_->m_Position.y + m_Catalog.m_Combat.m_Carry.m_OffsetY +
                             static_cast<f32>(row_) * m_Catalog.m_Combat.m_Carry.m_Spacing};
        SpawnUnit(*def_, slot_, Faction::Ally, member_.m_Identity);
        ++index_;
    }
}

void Sim::KillUnit(Unit& unit)
{
    if (!unit.m_Alive)
        return;
    unit.m_Alive = false;
    unit.m_Health = 0;
    unit.m_State = UnitState::Dead;
    unit.m_Velocity = {};
    const UnitDef* def_ = m_Catalog.FindUnit(unit.m_DefId);
    if (def_ != nullptr && def_->m_Severance) {
        // Defeating a Divine Severance caster ends every active Severance stun and the
        // special-attack lock at once. Woken Undead follow the current army command.
        for (Unit& other_ : m_State.m_Units)
            other_.m_DormantTicks = 0;
        m_State.m_SpecialLockTicks = 0;
    }
    if (def_ != nullptr && def_->m_BossDefeat) {
        // A defeated boss leaves no corpse and stops every attack, telegraph and zone at once.
        unit.m_SweepPhase = SweepPhase::None;
        unit.m_SweepTicks = 0;
        unit.m_CastPhase = GroundPhase::None;
        unit.m_CastTicks = 0;
        unit.m_ZoneActive = false;
        // Cancel pending Divine Severance immediately.
        unit.m_SeverancePhase = SeverancePhase::None;
        unit.m_SeveranceTicks = 0;
        unit.m_SeveranceCenter = {};
        unit.m_SeveranceDirection = {0.0f, 1.0f};
        unit.m_SeveranceCooldown = 0;
        unit.m_SeveranceSerial = 0;
        unit.m_WindupTicks = 0;
        unit.m_TargetId = 0;
        return;
    }
    if (unit.m_Faction == Faction::Enemy) {
        Corpse corpse_;
        corpse_.m_Id = m_State.m_NextId++;
        corpse_.m_SourceUnit = unit.m_DefId;
        corpse_.m_RaisesTo = def_ != nullptr ? def_->m_RaisesTo : std::string{};
        corpse_.m_Position = unit.m_Position;
        corpse_.m_Consumed = false;
        if (!corpse_.m_RaisesTo.empty())
            m_State.m_Corpses.push_back(corpse_);
    }
}

void Sim::RecountSlots()
{
    i32 used_ = 0;
    for (const Unit& unit_ : m_State.m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Faction::Ally)
            used_ += unit_.m_SlotCost;
    }
    m_State.m_BindingUsed = used_;
}

Unit* Sim::FindUnitMut(u32 id)
{
    for (Unit& unit_ : m_State.m_Units) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

Unit* Sim::FindPlayerMut()
{
    return FindUnitMut(m_State.m_PlayerId);
}

bool Sim::WaveCleared() const
{
    return CountLiving(Faction::Enemy) == 0;
}

Vec2 Sim::ClampToArena(const Vec2& position, f32 radius) const
{
    return {Clamp(position.x, radius, m_Catalog.m_Encounter.m_ArenaWidth - radius),
            Clamp(position.y, radius, m_Catalog.m_Encounter.m_ArenaHeight - radius)};
}

u32 Sim::PickEnemyTarget(const Unit& unit) const
{
    const Unit* best_ = nullptr;
    f32 bestScore_ = 0.0f;
    for (const Unit& other_ : m_State.m_Units) {
        if (!other_.m_Alive)
            continue;
        if (other_.m_Faction != Faction::Player && other_.m_Faction != Faction::Ally)
            continue;
        const f32 dist_ = Distance(unit.m_Position, other_.m_Position);
        if (dist_ > unit.m_AggroRange)
            continue;
        // Prefer a nearby ally over the player so the army draws pressure.
        const f32 score_ = other_.m_Faction == Faction::Ally ? dist_ * 0.75f : dist_;
        if (best_ == nullptr || score_ < bestScore_ ||
            (score_ == bestScore_ && other_.m_Id < best_->m_Id)) {
            best_ = &other_;
            bestScore_ = score_;
        }
    }
    if (best_ != nullptr)
        return best_->m_Id;
    const Unit* player_ = Player();
    return player_ != nullptr && player_->m_Alive ? player_->m_Id : 0;
}

u32 Sim::PickAllyTarget(const Unit& unit) const
{
    const Unit* player_ = Player();
    const Unit* best_ = nullptr;
    f32 bestDist_ = 0.0f;
    for (const Unit& other_ : m_State.m_Units) {
        if (!other_.m_Alive || other_.m_Faction != Faction::Enemy)
            continue;
        const f32 dist_ = Distance(unit.m_Position, other_.m_Position);
        bool eligible_ = false;
        if (m_State.m_Order == OrderKind::Recall) {
            // Recall leashes fights to the necromancer so distant allies disengage and return.
            eligible_ = player_ != nullptr &&
                        Distance(player_->m_Position, other_.m_Position) <=
                            m_Catalog.m_Combat.m_Orders.m_RecallLeash;
        } else {
            const f32 fromPoint_ = m_State.m_HasAssaultPoint
                                       ? Distance(m_State.m_AssaultPoint, other_.m_Position)
                                       : dist_;
            eligible_ = dist_ <= m_Catalog.m_Combat.m_Orders.m_AssaultEngage ||
                        fromPoint_ <= m_Catalog.m_Combat.m_Orders.m_AssaultEngage;
        }
        if (!eligible_)
            continue;
        if (best_ == nullptr || dist_ < bestDist_ ||
            (dist_ == bestDist_ && other_.m_Id < best_->m_Id)) {
            best_ = &other_;
            bestDist_ = dist_;
        }
    }
    return best_ != nullptr ? best_->m_Id : 0;
}

} // namespace Rn
