#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Rn {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using f32 = float;
using f64 = double;
using usize = std::size_t;

inline constexpr i32 kSimHz = 60;
inline constexpr f32 kSimDt = 1.0f / static_cast<f32>(kSimHz);

struct Vec2 {
    f32 x = 0.0f;
    f32 y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(f32 x, f32 y)
    {
        this->x = x;
        this->y = y;
    }

    constexpr Vec2& operator+=(const Vec2& o)
    {
        x += o.x;
        y += o.y;
        return *this;
    }
    constexpr Vec2& operator-=(const Vec2& o)
    {
        x -= o.x;
        y -= o.y;
        return *this;
    }
    constexpr Vec2& operator*=(f32 s)
    {
        x *= s;
        y *= s;
        return *this;
    }
};

[[nodiscard]] constexpr Vec2 operator+(Vec2 a, const Vec2& b) { return a += b; }
[[nodiscard]] constexpr Vec2 operator-(Vec2 a, const Vec2& b) { return a -= b; }
[[nodiscard]] constexpr Vec2 operator-(const Vec2& v) { return {-v.x, -v.y}; }
[[nodiscard]] constexpr Vec2 operator*(Vec2 v, f32 s) { return v *= s; }
[[nodiscard]] constexpr Vec2 operator*(f32 s, Vec2 v) { return v *= s; }
[[nodiscard]] constexpr f32 Dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
[[nodiscard]] constexpr f32 LengthSquared(const Vec2& v) { return Dot(v, v); }
[[nodiscard]] inline f32 Length(const Vec2& v) { return std::sqrt(LengthSquared(v)); }
[[nodiscard]] inline f32 Distance(const Vec2& a, const Vec2& b) { return Length(b - a); }
[[nodiscard]] inline Vec2 Normalize(const Vec2& v)
{
    const f32 len_ = Length(v);
    return len_ > 0.0f ? v * (1.0f / len_) : Vec2{};
}
[[nodiscard]] constexpr f32 Clamp(f32 v, f32 lo, f32 hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}
[[nodiscard]] constexpr i32 MaxI(i32 a, i32 b) { return a > b ? a : b; }
[[nodiscard]] constexpr i32 MinI(i32 a, i32 b) { return a < b ? a : b; }

[[nodiscard]] inline i32 SecondsToTicks(f32 seconds)
{
    if (seconds <= 0.0f)
        return 0;
    const f32 ticks_ = seconds * static_cast<f32>(kSimHz);
    const i32 rounded_ = static_cast<i32>(ticks_ + 0.5f);
    return MaxI(1, rounded_);
}

enum class Faction : u8 { Player, Enemy, Ally };
enum class UnitRole : u8 { Player, Infantry, Archer, Shieldbearer };
enum class OrderKind : u8 { Recall, Assault };
enum class BattlePhase : u8 { Playing, Victory, Defeat };
enum class UnitState : u8 { Idle, Seek, Attack, Windup, Reposition, Regroup, Hold, Rising, Dead };
enum class ProjectileKind : u8 { SoulBolt, Arrow };

enum class SweepPhase : u8 { None, Brace, Windup, Sweep, Recovery };

// Frontal sweep attack. Timings are in simulation ticks.
struct SweepDef {
    f32 m_Radius = 54.0f;
    f32 m_ArcDegrees = 180.0f;
    i32 m_Damage = 18;
    i32 m_BraceTicks = 11;
    i32 m_WindupTicks = 28;
    i32 m_SweepTicks = 7;
    i32 m_RecoveryTicks = 42;
    f32 m_Knockback = 7.0f;
};

enum class GroundPhase : u8 { None, Gather, Invocation, Release, Recovery };

// Sanctified Ground cast. Timings are in simulation ticks.
struct GroundDef {
    f32 m_Radius = 48.0f;
    i32 m_Damage = 3;
    i32 m_TickIntervalTicks = 24;
    i32 m_LifetimeTicks = 144;
    i32 m_GatherTicks = 10;
    i32 m_InvocationTicks = 32;
    i32 m_ReleaseTicks = 6;
    i32 m_RecoveryTicks = 18;
};

enum class SeverancePhase : u8 { None, Gather, Channel, Release, Recovery };

// Divine Severance cast. Timings are in simulation ticks. No damage.
struct SeveranceDef {
    f32 m_Radius = 80.0f;
    i32 m_StunTicks = 120;
    i32 m_CooldownTicks = 720;
    i32 m_GatherTicks = 12;
    i32 m_ChannelTicks = 60;
    i32 m_ReleaseTicks = 7;
    i32 m_RecoveryTicks = 27;
};

struct AttackTypeDef {
    std::string m_Id;
    SweepDef m_Sweep;
    std::optional<GroundDef> m_Ground;
    std::optional<SeveranceDef> m_Severance;
};

// The hit area and the telegraph share this geometry.
struct SweepSector {
    Vec2 m_Origin;
    Vec2 m_Direction{0.0f, 1.0f};
    f32 m_Radius = 0.0f;
    f32 m_ArcDegrees = 180.0f;
};

// The target's center is inside the radius, and within half the arc of the direction.
// A target exactly on the side edge counts as hit.
[[nodiscard]] inline bool InSweepSector(const SweepSector& sector, const Vec2& point)
{
    const Vec2 d_ = point - sector.m_Origin;
    const f32 reach_ = sector.m_Radius;
    if (LengthSquared(d_) > reach_ * reach_)
        return false;
    const f32 dist_ = Length(d_);
    if (dist_ <= 0.0001f)
        return true;
    const f32 half_ = sector.m_ArcDegrees * 0.5f * 3.14159265358979f / 180.0f;
    return Dot(d_ * (1.0f / dist_), sector.m_Direction) >= std::cos(half_) - 0.0001f;
}

struct PresenceDef {
    // Center-to-center distance in pixels; strength is a fraction of the yielding soldier's speed.
    f32 m_Radius = 0.0f;
    f32 m_Strength = 0.0f;
};

struct UnitDef {
    std::string m_Id;
    UnitRole m_Role = UnitRole::Infantry;
    Faction m_Faction = Faction::Enemy;
    i32 m_Health = 1;
    f32 m_Speed = 0.0f;
    f32 m_Radius = 10.0f;
    i32 m_AttackDamage = 0;
    f32 m_AttackRange = 0.0f;
    i32 m_AttackIntervalTicks = 0;
    f32 m_AggroRange = 0.0f;
    std::string m_RaisesTo;
    i32 m_SlotCost = 1;
    f32 m_ProjectileSpeed = 0.0f;
    f32 m_ProjectileRadius = 0.0f;
    i32 m_WindupTicks = 0;
    f32 m_PreferredRange = 0.0f;
    f32 m_MinRange = 0.0f;
    f32 m_RepositionDistance = 0.0f;
    f32 m_Hysteresis = 0.0f;
    std::optional<PresenceDef> m_Presence;
    std::optional<SweepDef> m_Sweep;
    std::optional<GroundDef> m_Ground;
    std::optional<SeveranceDef> m_Severance;
    // Boss defeat: not raisable, and death stops its attacks, telegraphs and zone.
    bool m_BossDefeat = false;
};

struct SoulBoltDef {
    i32 m_Damage = 12;
    i32 m_IntervalTicks = 39;
    f32 m_Speed = 420.0f;
    f32 m_Radius = 4.0f;
    f32 m_Range = 280.0f;
};

struct RaiseDef {
    f32 m_CastRange = 220.0f;
    f32 m_Radius = 70.0f;
    i32 m_MaxPerCast = 3;
    i32 m_CooldownTicks = 90;
    i32 m_RiseTicks = 24;
};

struct PlayerCombatDef {
    i32 m_HitInvulnTicks = 12;
};

struct OrderDef {
    f32 m_RecallFollow = 36.0f;
    f32 m_RecallLeash = 140.0f;
    f32 m_AssaultHold = 48.0f;
    f32 m_AssaultEngage = 180.0f;
};

struct CrowdDef {
    f32 m_PlayerPassPush = 1.35f;
    f32 m_AllySoftPush = 18.0f;
};

struct ArrowDef {
    f32 m_RangePadding = 40.0f;
};

struct CarryDef {
    f32 m_OffsetX = 40.0f;
    f32 m_OffsetY = -48.0f;
    f32 m_Spacing = 28.0f;
    i32 m_Columns = 6;
};

struct StuckDef {
    i32 m_Ticks = 36;
    f32 m_MinProgress = 1.5f;
    f32 m_Sidestep = 32.0f;
};

struct CombatDef {
    SoulBoltDef m_SoulBolt;
    RaiseDef m_Raise;
    PlayerCombatDef m_Player;
    OrderDef m_Orders;
    CrowdDef m_Crowd;
    ArrowDef m_Arrows;
    CarryDef m_Carry;
    StuckDef m_Stuck;
};

struct RosterMember {
    u32 m_Identity = 0;
    std::string m_DefId;
    UnitRole m_Role = UnitRole::Infantry;
};

enum class RaiseBlock : u8 {
    None,
    NoCorpse,
    OutOfRange,
    Cooldown,
    SlotsFull,
    NoPlayer
};

struct SpawnDef {
    std::string m_Unit;
    Vec2 m_Position;
};

struct WaveDef {
    i32 m_DelayTicks = 0;
    bool m_RequireRaise = false;
    i32 m_RaiseTimeoutTicks = 0;
    std::string m_Side;
    std::vector<SpawnDef> m_Spawns;
};

struct EncounterDef {
    std::string m_Id;
    std::string m_Title;
    bool m_Placeholder = false;
    std::string m_Objective = "eliminate";
    f32 m_ArenaWidth = 960.0f;
    f32 m_ArenaHeight = 540.0f;
    std::string m_PlayerUnit;
    Vec2 m_PlayerPosition;
    i32 m_BindingSlots = 3;
    std::string m_Terrain;
    std::vector<WaveDef> m_Waves;
};

struct Catalog {
    std::vector<UnitDef> m_Units;
    // Named attack types from units.json. Units opt in with "attackType".
    std::vector<AttackTypeDef> m_AttackTypes;
    CombatDef m_Combat;
    EncounterDef m_Encounter;
    std::vector<EncounterDef> m_Encounters;

    [[nodiscard]] const UnitDef* FindUnit(const std::string& id) const
    {
        for (const UnitDef& unit_ : m_Units) {
            if (unit_.m_Id == id)
                return &unit_;
        }
        return nullptr;
    }
};

// Axis-aligned solid ground footprint, in world pixels. Supplied by the game when the
// terrain-collision playtest switch is on.
struct SolidFootprint {
    f32 m_X = 0.0f;
    f32 m_Y = 0.0f;
    f32 m_W = 0.0f;
    f32 m_H = 0.0f;
};

struct InputFrame {
    f32 m_MoveX = 0.0f;
    f32 m_MoveY = 0.0f;
    Vec2 m_Aim;
    bool m_Fire = false;
    bool m_Raise = false;
    bool m_Assault = false;
    bool m_Recall = false;
    bool m_Release = false;
    bool m_Retry = false;
    bool m_Continue = false;
};

} // namespace Rn
