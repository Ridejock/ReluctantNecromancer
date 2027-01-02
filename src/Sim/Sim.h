#pragma once

#include "Types.h"

#include <string>
#include <vector>

namespace Rn {

struct Unit {
    u32 m_Id = 0;
    u32 m_Identity = 0;
    std::string m_DefId;
    Faction m_Faction = Faction::Enemy;
    UnitRole m_Role = UnitRole::Infantry;
    Vec2 m_Position;
    Vec2 m_Velocity;
    i32 m_Health = 0;
    i32 m_MaxHealth = 0;
    f32 m_Radius = 10.0f;
    f32 m_Speed = 0.0f;
    i32 m_AttackDamage = 0;
    f32 m_AttackRange = 0.0f;
    i32 m_AttackIntervalTicks = 0;
    i32 m_AttackCooldown = 0;
    // Presentation signal only. Not mixed into HashState.
    i32 m_LastHitTick = -1;
    f32 m_AggroRange = 0.0f;
    i32 m_SlotCost = 1;
    UnitState m_State = UnitState::Idle;
    u32 m_TargetId = 0;
    i32 m_RiseTicks = 0;
    i32 m_WindupTicks = 0;
    i32 m_StuckTicks = 0;
    f32 m_StuckGoalDist = 0.0f;
    i32 m_RecoverTicks = 0;
    f32 m_RecoverSign = 0.0f;
    Vec2 m_RecoverDir;
    Vec2 m_StuckAnchor;
    bool m_Repositioning = false;
    f32 m_ProjectileSpeed = 0.0f;
    f32 m_ProjectileRadius = 0.0f;
    i32 m_WindupDuration = 0;
    f32 m_PreferredRange = 0.0f;
    f32 m_MinRange = 0.0f;
    f32 m_RepositionDistance = 0.0f;
    f32 m_Hysteresis = 0.0f;
    bool m_Alive = true;
    bool m_DebugLockTarget = false;
    // Sweep attack state. Only units whose definition has a sweep use it.
    SweepPhase m_SweepPhase = SweepPhase::None;
    i32 m_SweepTicks = 0;
    Vec2 m_SweepDirection{0.0f, 1.0f};
    bool m_SweepStruck = false;
    u32 m_SweepSerial = 0;
    // Sanctified Ground state. Only units whose definition has a ground cast use it.
    GroundPhase m_CastPhase = GroundPhase::None;
    i32 m_CastTicks = 0;
    Vec2 m_CastPoint;
    Vec2 m_CastDirection{0.0f, 1.0f};
    u32 m_CastSerial = 0;
    bool m_ZoneActive = false;
    i32 m_ZoneAge = 0;
    u32 m_ZonePulses = 0;
    // Divine Severance state. Only units whose definition has a severance use it.
    SeverancePhase m_SeverancePhase = SeverancePhase::None;
    i32 m_SeveranceTicks = 0;
    Vec2 m_SeveranceCenter;
    Vec2 m_SeveranceDirection{0.0f, 1.0f};
    i32 m_SeveranceCooldown = 0;
    u32 m_SeveranceSerial = 0;
    // Dormant stun from Divine Severance. Ticks left; 0 means awake.
    i32 m_DormantTicks = 0;
    // Presentation signal only, written when this unit spawns an arrow. Not mixed into HashState.
    // Kept on the shooter even if the arrow hits and disappears in the same tick.
    u32 m_LastArrowId = 0;
    Vec2 m_LastArrowShooter;
};

[[nodiscard]] inline bool IsDormant(const Unit& unit) { return unit.m_DormantTicks > 0; }

struct Corpse {
    u32 m_Id = 0;
    std::string m_SourceUnit;
    std::string m_RaisesTo;
    Vec2 m_Position;
    bool m_Consumed = false;
};

struct Projectile {
    u32 m_Id = 0;
    Vec2 m_Position;
    Vec2 m_Velocity;
    f32 m_Radius = 4.0f;
    i32 m_Damage = 0;
    f32 m_RemainingRange = 0.0f;
    Faction m_Faction = Faction::Player;
    ProjectileKind m_Kind = ProjectileKind::SoulBolt;
    bool m_Alive = true;
};

struct SimState {
    i32 m_Tick = 0;
    BattlePhase m_Phase = BattlePhase::Playing;
    OrderKind m_Order = OrderKind::Recall;
    Vec2 m_AssaultPoint;
    bool m_HasAssaultPoint = false;
    i32 m_BindingUsed = 0;
    i32 m_BindingMax = 3;
    i32 m_SoulBoltCooldown = 0;
    i32 m_RaiseCooldown = 0;
    i32 m_PlayerInvuln = 0;
    i32 m_WaveIndex = 0;
    i32 m_WaveWait = 0;
    i32 m_RaiseWait = 0;
    bool m_WaveSpawned = false;
    bool m_HasRaised = false;
    u32 m_NextId = 1;
    u32 m_PlayerId = 0;
    std::string m_Feedback;
    i32 m_FeedbackTicks = 0;
    // Ticks left in which no special attack may start, after a Divine Severance release.
    i32 m_SpecialLockTicks = 0;
    std::vector<Unit> m_Units;
    std::vector<Corpse> m_Corpses;
    std::vector<Projectile> m_Projectiles;
};

class Sim {
public:
    [[nodiscard]] bool Start(const Catalog& catalog, std::string& error);
    [[nodiscard]] bool StartWithRoster(const Catalog& catalog, const std::vector<RosterMember>& roster,
                                       std::string& error);
    void Reset();
    void Step(const InputFrame& input);
    [[nodiscard]] std::vector<RosterMember> LivingBoundRoster() const;

    [[nodiscard]] const SimState& GetState() const { return m_State; }
    [[nodiscard]] const Catalog& GetCatalog() const { return m_Catalog; }
    [[nodiscard]] u64 Hash() const;

    [[nodiscard]] const Unit* FindUnit(u32 id) const;
    [[nodiscard]] const Unit* Player() const;
    [[nodiscard]] i32 CountLiving(Faction faction) const;
    [[nodiscard]] i32 CountEligibleCorpses() const;
    [[nodiscard]] i32 CountRaiseableNear(const Vec2& cursor) const;
    [[nodiscard]] RaiseBlock QueryRaise(const Vec2& cursor) const;
    [[nodiscard]] i32 WaveCount() const;
    [[nodiscard]] i32 NextWaveTicks() const;
    [[nodiscard]] i32 UpcomingWaveNumber() const;
    [[nodiscard]] i32 DisplayedWaveNumber() const;
    [[nodiscard]] bool WavesComplete() const;
    [[nodiscard]] bool CurrentWaveSpawned() const;

    // Test helpers: still go through the same spawn/damage rules as play.
    u32 DebugSpawn(const std::string& unitId, const Vec2& position);
    void DebugSetPlayerPosition(const Vec2& position);
    void DebugSetUnitPosition(u32 id, const Vec2& position);
    void DebugDamage(u32 id, i32 amount);
    void DebugSetProjectile(const Vec2& position, const Vec2& velocity, f32 remainingRange);
    void DebugSetArrow(const Vec2& position, const Vec2& velocity, f32 remainingRange, Faction faction,
                       i32 damage);
    void DebugForceTarget(u32 unitId, u32 targetId);
    void DebugSetUnitIdentity(u32 id, u32 identity);
    void DebugSetLastProjectileFaction(Faction faction);
    void DebugSetStuckRecovery(bool enabled);

    // Opt-in terrain collision for playtests. Empty (the default) leaves movement unchanged.
    // Kept across Start/Retry because it is configuration, not battle state.
    void SetSolidFootprints(std::vector<SolidFootprint> solids);
    [[nodiscard]] const std::vector<SolidFootprint>& SolidFootprints() const { return m_Solids; }

private:
    void SetFeedback(std::string text);
    void TickTimers();
    void ApplyPlayerInput(const InputFrame& input);
    void TryFire(const InputFrame& input);
    void TryRaise(const InputFrame& input);
    void TryOrders(const InputFrame& input);
    void TryRelease(const InputFrame& input);
    void UpdateAi();
    void UpdateArcher(Unit& unit);
    void FireArrow(Unit& unit, const Unit& target);
    void MoveUnits();
    void SeparateUnits();
    void ApplyPresence();
    void LimitPresenceMovement();
    void SoftPushAlliesFromPlayer();
    void RecoverStuck();
    void ResolveAttacks();
    void UpdateSweeps();
    void StrikeSweep(Unit& unit, const SweepDef& sweep);
    void UpdateGroundCasts();
    void UpdateGroundZones();
    void PulseGroundZone(Unit& caster, const GroundDef& ground);
    void UpdateSeverances();
    void ReleaseSeverance(Unit& caster, const SeveranceDef& severance);
    [[nodiscard]] bool SpecialAttacksBlocked() const { return m_State.m_SpecialLockTicks > 0; }
    [[nodiscard]] bool HasBoundUndead() const;
    void KnockBack(Unit& victim, const Vec2& direction, f32 distance);
    void UpdateProjectiles();
    void ResolveDeaths();
    void UpdateWaves();
    void CheckEnd();
    void SpawnWave(const WaveDef& wave);
    u32 SpawnUnit(const UnitDef& def, const Vec2& position, Faction faction, u32 identity = 0);
    void SpawnCarriedArmy(const std::vector<RosterMember>& roster);
    void KillUnit(Unit& unit);
    void RecountSlots();
    [[nodiscard]] Unit* FindUnitMut(u32 id);
    [[nodiscard]] Unit* FindPlayerMut();
    [[nodiscard]] bool WaveCleared() const;
    [[nodiscard]] Vec2 ClampToArena(const Vec2& position, f32 radius) const;
    [[nodiscard]] bool HitsSolid(const Vec2& position, f32 radius) const;
    void PushOutOfSolids(Unit& unit);
    void MoveAgainstSolids(Unit& unit, const Vec2& start);
    void ResolveSolids();
    [[nodiscard]] u32 PickEnemyTarget(const Unit& unit) const;
    [[nodiscard]] u32 PickAllyTarget(const Unit& unit) const;

    Catalog m_Catalog;
    SimState m_State;
    SimState m_Start;
    bool m_Started = false;
    // Scratch data for the separation step; only used when a unit definition has presence.
    std::vector<Vec2> m_MoveStarts;
    std::vector<bool> m_PresenceActive;
    std::vector<SolidFootprint> m_Solids;
    bool m_StuckRecovery = true;
};

} // namespace Rn
