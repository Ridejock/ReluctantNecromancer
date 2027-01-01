#include "Hash.h"

#include "Sim.h"

#include <cstring>

namespace Rn {
namespace {

void Mix(u64& hash, u64 value)
{
    hash ^= value;
    hash *= 1099511628211ull;
}

void MixI(u64& hash, i32 value)
{
    Mix(hash, static_cast<u64>(static_cast<u32>(value)));
}

void MixF(u64& hash, f32 value)
{
    u32 bits_ = 0;
    static_assert(sizeof(bits_) == sizeof(value));
    std::memcpy(&bits_, &value, sizeof(bits_));
    Mix(hash, bits_);
}

void MixS(u64& hash, const std::string& text)
{
    for (unsigned char ch_ : text)
        Mix(hash, ch_);
    Mix(hash, 0xffu);
}

} // namespace

u64 HashState(const SimState& state)
{
    u64 hash_ = 14695981039346656037ull;
    MixI(hash_, state.m_Tick);
    MixI(hash_, static_cast<i32>(state.m_Phase));
    MixI(hash_, static_cast<i32>(state.m_Order));
    MixF(hash_, state.m_AssaultPoint.x);
    MixF(hash_, state.m_AssaultPoint.y);
    MixI(hash_, state.m_HasAssaultPoint ? 1 : 0);
    MixI(hash_, state.m_BindingUsed);
    MixI(hash_, state.m_BindingMax);
    MixI(hash_, state.m_SoulBoltCooldown);
    MixI(hash_, state.m_RaiseCooldown);
    MixI(hash_, state.m_PlayerInvuln);
    MixI(hash_, state.m_WaveIndex);
    MixI(hash_, state.m_WaveWait);
    MixI(hash_, state.m_RaiseWait);
    MixI(hash_, state.m_WaveSpawned ? 1 : 0);
    MixI(hash_, state.m_HasRaised ? 1 : 0);
    MixI(hash_, static_cast<i32>(state.m_NextId));
    MixI(hash_, static_cast<i32>(state.m_PlayerId));
    if (state.m_SpecialLockTicks != 0)
        MixI(hash_, state.m_SpecialLockTicks);

    for (const Unit& unit_ : state.m_Units) {
        MixI(hash_, static_cast<i32>(unit_.m_Id));
        MixI(hash_, static_cast<i32>(unit_.m_Identity));
        MixS(hash_, unit_.m_DefId);
        MixI(hash_, static_cast<i32>(unit_.m_Faction));
        MixI(hash_, static_cast<i32>(unit_.m_Role));
        MixF(hash_, unit_.m_Position.x);
        MixF(hash_, unit_.m_Position.y);
        MixI(hash_, unit_.m_Health);
        MixI(hash_, unit_.m_AttackCooldown);
        MixI(hash_, static_cast<i32>(unit_.m_State));
        MixI(hash_, static_cast<i32>(unit_.m_TargetId));
        MixI(hash_, unit_.m_RiseTicks);
        MixI(hash_, unit_.m_WindupTicks);
        MixI(hash_, unit_.m_StuckTicks);
        MixF(hash_, unit_.m_StuckGoalDist);
        MixI(hash_, unit_.m_RecoverTicks);
        MixF(hash_, unit_.m_RecoverSign);
        MixF(hash_, unit_.m_RecoverDir.x);
        MixF(hash_, unit_.m_RecoverDir.y);
        MixF(hash_, unit_.m_StuckAnchor.x);
        MixF(hash_, unit_.m_StuckAnchor.y);
        MixI(hash_, unit_.m_Repositioning ? 1 : 0);
        MixI(hash_, unit_.m_Alive ? 1 : 0);
        if (unit_.m_SweepPhase != SweepPhase::None || unit_.m_SweepSerial != 0) {
            MixI(hash_, static_cast<i32>(unit_.m_SweepPhase));
            MixI(hash_, unit_.m_SweepTicks);
            MixF(hash_, unit_.m_SweepDirection.x);
            MixF(hash_, unit_.m_SweepDirection.y);
            MixI(hash_, unit_.m_SweepStruck ? 1 : 0);
            MixI(hash_, static_cast<i32>(unit_.m_SweepSerial));
        }
        if (unit_.m_CastPhase != GroundPhase::None || unit_.m_CastSerial != 0 || unit_.m_ZoneActive) {
            MixI(hash_, static_cast<i32>(unit_.m_CastPhase));
            MixI(hash_, unit_.m_CastTicks);
            MixF(hash_, unit_.m_CastPoint.x);
            MixF(hash_, unit_.m_CastPoint.y);
            MixF(hash_, unit_.m_CastDirection.x);
            MixF(hash_, unit_.m_CastDirection.y);
            MixI(hash_, static_cast<i32>(unit_.m_CastSerial));
            MixI(hash_, unit_.m_ZoneActive ? 1 : 0);
            MixI(hash_, unit_.m_ZoneAge);
            MixI(hash_, static_cast<i32>(unit_.m_ZonePulses));
        }
        if (unit_.m_SeverancePhase != SeverancePhase::None || unit_.m_SeveranceSerial != 0 ||
            unit_.m_SeveranceCooldown != 0 || unit_.m_DormantTicks != 0) {
            MixI(hash_, static_cast<i32>(unit_.m_SeverancePhase));
            MixI(hash_, unit_.m_SeveranceTicks);
            MixF(hash_, unit_.m_SeveranceCenter.x);
            MixF(hash_, unit_.m_SeveranceCenter.y);
            MixF(hash_, unit_.m_SeveranceDirection.x);
            MixF(hash_, unit_.m_SeveranceDirection.y);
            MixI(hash_, unit_.m_SeveranceCooldown);
            MixI(hash_, static_cast<i32>(unit_.m_SeveranceSerial));
            MixI(hash_, unit_.m_DormantTicks);
        }
    }
    for (const Corpse& corpse_ : state.m_Corpses) {
        MixI(hash_, static_cast<i32>(corpse_.m_Id));
        MixS(hash_, corpse_.m_SourceUnit);
        MixF(hash_, corpse_.m_Position.x);
        MixF(hash_, corpse_.m_Position.y);
        MixI(hash_, corpse_.m_Consumed ? 1 : 0);
    }
    for (const Projectile& bolt_ : state.m_Projectiles) {
        MixI(hash_, static_cast<i32>(bolt_.m_Id));
        MixF(hash_, bolt_.m_Position.x);
        MixF(hash_, bolt_.m_Position.y);
        MixF(hash_, bolt_.m_Velocity.x);
        MixF(hash_, bolt_.m_Velocity.y);
        MixF(hash_, bolt_.m_RemainingRange);
        MixI(hash_, static_cast<i32>(bolt_.m_Faction));
        MixI(hash_, static_cast<i32>(bolt_.m_Kind));
        MixI(hash_, bolt_.m_Alive ? 1 : 0);
    }
    return hash_;
}

} // namespace Rn
