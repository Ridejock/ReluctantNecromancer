#include "Effects.h"

#include <algorithm>
#include <cmath>

namespace Rn {
namespace {

constexpr f32 kDt = kSimDt;

f32 Fade(f32 life, f32 maxLife)
{
    if (maxLife <= 0.0f)
        return 0.0f;
    return Clamp(life / maxLife, 0.0f, 1.0f);
}

} // namespace

void Effects::Start(const EffectsDef& def, f32 arenaWidth, f32 arenaHeight)
{
    m_Def = def;
    m_ArenaWidth = arenaWidth;
    m_ArenaHeight = arenaHeight;
    m_Rng = m_Def.m_Pool.m_Seed == 0 ? 1u : m_Def.m_Pool.m_Seed;
    m_Particles.assign(static_cast<usize>(m_Def.m_Pool.m_Capacity), Particle{});
    Reset();
}

void Effects::Reset()
{
    for (Particle& particle_ : m_Particles)
        particle_ = {};
    m_Runes.clear();
    m_Casts.clear();
    m_Flashes.clear();
    m_Rings.clear();
    m_Glints.clear();
    m_Trails.clear();
    m_PrevUnits.clear();
    m_PrevProjectiles.clear();
    m_PrevCorpses.clear();
    m_GlowCorpses.clear();
    m_Hud = {};
    m_HasSnapshot = false;
    m_LastTick = -1;
    m_PeakParticles = 0;
}

void Effects::SetEnabled(bool enabled)
{
    m_Enabled = enabled;
    if (!m_Enabled) {
        for (Particle& particle_ : m_Particles)
            particle_.m_Alive = false;
        m_Runes.clear();
        m_Casts.clear();
        m_Flashes.clear();
        m_Rings.clear();
        m_Glints.clear();
        m_Trails.clear();
        m_Hud = {};
    }
}

void Effects::SetShakeEnabled(bool enabled)
{
    m_ShakeEnabled = enabled;
    if (!m_ShakeEnabled) {
        m_Hud.m_Trauma = 0.0f;
        m_Hud.m_CameraKickX = 0.0f;
        m_Hud.m_CameraKickY = 0.0f;
    }
}

void Effects::SetAmbientEnabled(bool enabled)
{
    m_AmbientEnabled = enabled;
}

void Effects::SetReduce(bool reduce)
{
    m_Reduce = reduce;
}

i32 Effects::LiveParticles() const
{
    i32 count_ = 0;
    for (const Particle& particle_ : m_Particles) {
        if (particle_.m_Alive)
            ++count_;
    }
    return count_;
}

f32 Effects::HitFlash(u32 unitId) const
{
    f32 best_ = 0.0f;
    for (const TimedMark& flash_ : m_Flashes) {
        if (flash_.m_UnitId == unitId)
            best_ = std::max(best_, Fade(flash_.m_Life, flash_.m_MaxLife));
    }
    return best_;
}

f32 Effects::RaiseFlash(u32 unitId) const
{
    for (const TimedMark& flash_ : m_Flashes) {
        if (flash_.m_UnitId == unitId && flash_.m_Radius < 0.0f)
            return Fade(flash_.m_Life, flash_.m_MaxLife);
    }
    return 0.0f;
}

bool Effects::CorpseGlow(u32 corpseId) const
{
    if (!m_Enabled)
        return false;
    for (u32 id_ : m_GlowCorpses) {
        if (id_ == corpseId)
            return true;
    }
    return false;
}

i32 Effects::DebugBurst(i32 count)
{
    i32 spawned_ = 0;
    for (i32 i_ = 0; i_ < count; ++i_) {
        Particle particle_;
        particle_.m_Position = {10.0f, 10.0f};
        particle_.m_Life = 1.0f;
        particle_.m_MaxLife = 1.0f;
        particle_.m_Size = 2.0f;
        particle_.m_Alive = true;
        if (!SpawnParticle(particle_))
            break;
        ++spawned_;
    }
    m_PeakParticles = std::max(m_PeakParticles, LiveParticles());
    return spawned_;
}

void Effects::Observe(const SimState& state)
{
    if (m_LastTick >= 0 && state.m_Tick < m_LastTick)
        Reset();
    if (!m_HasSnapshot) {
        Snapshot(state);
        m_HasSnapshot = true;
        m_LastTick = state.m_Tick;
        return;
    }

    if (m_Enabled) {
        DetectRaises(state);
        DetectShots(state);
        DetectHits(state);
        DetectDeaths(state);
        DetectRelease(state);
        DetectOrders(state);
        DetectWindup(state);
        DetectHud(state);
    } else {
        DetectHud(state);
        m_Hud = {};
    }

    Snapshot(state);
    m_LastTick = state.m_Tick;
}

void Effects::Tick()
{
    if (m_Enabled && m_AmbientEnabled)
        SpawnAmbient();

    for (Particle& particle_ : m_Particles) {
        if (!particle_.m_Alive)
            continue;
        particle_.m_Life -= kDt;
        if (particle_.m_Life <= 0.0f) {
            particle_.m_Alive = false;
            continue;
        }
        particle_.m_Position += particle_.m_Velocity * kDt;
        particle_.m_Velocity *= std::max(0.0f, 1.0f - particle_.m_Drag * kDt);
        if (particle_.m_Kind == ParticleKind::Mote) {
            if (particle_.m_Position.x < 0.0f)
                particle_.m_Position.x += m_ArenaWidth;
            if (particle_.m_Position.x > m_ArenaWidth)
                particle_.m_Position.x -= m_ArenaWidth;
            if (particle_.m_Position.y < 0.0f)
                particle_.m_Position.y += m_ArenaHeight;
            if (particle_.m_Position.y > m_ArenaHeight)
                particle_.m_Position.y -= m_ArenaHeight;
        }
    }

    FadeMarks(m_Runes);
    FadeMarks(m_Casts);
    FadeMarks(m_Flashes);
    FadeMarks(m_Rings);
    FadeMarks(m_Glints);
    for (TimedMark& rune_ : m_Runes)
        rune_.m_Angle += rune_.m_Spin * kDt;

    for (TrailPoint& trail_ : m_Trails)
        trail_.m_Life -= kDt;
    m_Trails.erase(std::remove_if(m_Trails.begin(), m_Trails.end(),
                                  [](const TrailPoint& trail) { return trail.m_Life <= 0.0f; }),
                   m_Trails.end());

    const f32 slotFade_ = m_Def.m_Hud.m_SlotPulse > 0.0f ? kDt / m_Def.m_Hud.m_SlotPulse : 1.0f;
    const f32 healthFade_ = m_Def.m_Hud.m_HealthFlash > 0.0f ? kDt / m_Def.m_Hud.m_HealthFlash : 1.0f;
    const f32 kickFade_ =
        m_Def.m_Hit.m_PlayerKickDuration > 0.0f ? kDt / m_Def.m_Hit.m_PlayerKickDuration : 1.0f;
    m_Hud.m_SlotPulse = std::max(0.0f, m_Hud.m_SlotPulse - slotFade_);
    m_Hud.m_HealthFlash = std::max(0.0f, m_Hud.m_HealthFlash - healthFade_);
    m_Hud.m_HealthShake = std::max(0.0f, m_Hud.m_HealthShake - healthFade_);
    m_Hud.m_CameraKickX *= std::max(0.0f, 1.0f - kickFade_);
    m_Hud.m_CameraKickY *= std::max(0.0f, 1.0f - kickFade_);
    if (m_Hud.m_Trauma > 0.0f)
        m_Hud.m_Trauma = std::max(0.0f, m_Hud.m_Trauma - m_Def.m_Camera.m_ShakeDecay * kDt);

    m_PeakParticles = std::max(m_PeakParticles, LiveParticles());
}

void Effects::Snapshot(const SimState& state)
{
    m_PrevUnits.clear();
    m_PrevUnits.reserve(state.m_Units.size());
    for (const Unit& unit_ : state.m_Units) {
        m_PrevUnits.push_back({unit_.m_Id, unit_.m_Health, unit_.m_Alive, unit_.m_State,
                               unit_.m_Faction, unit_.m_Position, unit_.m_Radius,
                               unit_.m_WindupTicks});
    }
    m_PrevProjectiles.clear();
    m_PrevProjectiles.reserve(state.m_Projectiles.size());
    for (const Projectile& bolt_ : state.m_Projectiles) {
        m_PrevProjectiles.push_back({bolt_.m_Id, bolt_.m_Position, bolt_.m_Velocity,
                                     bolt_.m_RemainingRange, bolt_.m_Kind, bolt_.m_Faction});
    }
    m_PrevCorpses.clear();
    m_GlowCorpses.clear();
    for (const Corpse& corpse_ : state.m_Corpses) {
        m_PrevCorpses.push_back({corpse_.m_Id, corpse_.m_Consumed, corpse_.m_Position});
        if (!corpse_.m_Consumed)
            m_GlowCorpses.push_back(corpse_.m_Id);
    }
    m_LastBinding = state.m_BindingUsed;
    m_LastOrder = state.m_Order;
    m_LastHasAssault = state.m_HasAssaultPoint;
    m_LastAssault = state.m_AssaultPoint;
    m_LastPhase = state.m_Phase;
    const Unit* player_ = FindUnit(state, state.m_PlayerId);
    m_LastPlayerHealth = player_ != nullptr ? player_->m_Health : 0;
}

void Effects::DetectRaises(const SimState& state)
{
    const Unit* player_ = FindUnit(state, state.m_PlayerId);
    bool raised_ = false;
    for (const Unit& unit_ : state.m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Faction::Ally || unit_.m_State != UnitState::Rising)
            continue;
        const UnitSnap* prev_ = FindPrevUnit(unit_.m_Id);
        if (prev_ != nullptr && prev_->m_Alive)
            continue;
        raised_ = true;
        TimedMark rune_;
        rune_.m_Position = unit_.m_Position;
        rune_.m_Life = m_Def.m_Raise.m_RuneDuration;
        rune_.m_MaxLife = m_Def.m_Raise.m_RuneDuration;
        rune_.m_Radius = std::max(m_Def.m_Raise.m_RuneRadius, unit_.m_Radius * 1.6f);
        rune_.m_Spin = m_Def.m_Raise.m_RuneSpin;
        rune_.m_Color = m_Def.m_Raise.m_Color;
        m_Runes.push_back(rune_);

        TimedMark flash_;
        flash_.m_Position = unit_.m_Position;
        flash_.m_Life = m_Def.m_Raise.m_FlashDuration;
        flash_.m_MaxLife = m_Def.m_Raise.m_FlashDuration;
        flash_.m_Radius = -1.0f;
        flash_.m_UnitId = unit_.m_Id;
        flash_.m_Color = m_Def.m_Raise.m_FlashColor;
        m_Flashes.push_back(flash_);

        SpawnBurst(unit_.m_Position, {0.0f, -1.0f}, ScaledCount(m_Def.m_Raise.m_ParticleCount),
                   m_Def.m_Raise.m_ParticleLife, m_Def.m_Raise.m_ParticleSpeed,
                   m_Def.m_Raise.m_ParticleSize, m_Def.m_Raise.m_Color, ParticleKind::Rise);

        if (player_ != nullptr) {
            TimedMark cast_;
            cast_.m_From = player_->m_Position;
            cast_.m_Position = unit_.m_Position;
            cast_.m_Life = m_Def.m_Raise.m_CastDuration;
            cast_.m_MaxLife = m_Def.m_Raise.m_CastDuration;
            cast_.m_Color = m_Def.m_Raise.m_Color;
            m_Casts.push_back(cast_);
            SpawnBurst(player_->m_Position, Normalize(unit_.m_Position - player_->m_Position),
                       ScaledCount(m_Def.m_Raise.m_CastSparks), m_Def.m_Raise.m_CastDuration, 70.0f,
                       m_Def.m_Raise.m_ParticleSize, m_Def.m_Raise.m_Color, ParticleKind::Spark);
        }
    }
    if (raised_)
        m_Hud.m_SlotPulse = 1.0f;
}

void Effects::DetectShots(const SimState& state)
{
    for (const Projectile& bolt_ : state.m_Projectiles) {
        if (FindPrevProj(bolt_.m_Id) != nullptr)
            continue;
        if (bolt_.m_Kind == ProjectileKind::SoulBolt) {
            const Unit* player_ = FindUnit(state, state.m_PlayerId);
            const Vec2 origin_ = player_ != nullptr ? player_->m_Position : bolt_.m_Position;
            TimedMark muzzle_;
            muzzle_.m_Position = origin_;
            muzzle_.m_Life = m_Def.m_SoulBolt.m_MuzzleLife;
            muzzle_.m_MaxLife = m_Def.m_SoulBolt.m_MuzzleLife;
            muzzle_.m_Radius = 10.0f;
            muzzle_.m_Color = m_Def.m_SoulBolt.m_Color;
            m_Rings.push_back(muzzle_);
            SpawnBurst(origin_, Normalize(bolt_.m_Velocity), ScaledCount(m_Def.m_SoulBolt.m_MuzzleSparks),
                       m_Def.m_SoulBolt.m_MuzzleLife, 90.0f, m_Def.m_SoulBolt.m_ParticleSize,
                       m_Def.m_SoulBolt.m_Color, ParticleKind::Spark);
        }
    }

    for (const ProjSnap& prev_ : m_PrevProjectiles) {
        bool alive_ = false;
        Vec2 now_ = prev_.m_Position;
        for (const Projectile& bolt_ : state.m_Projectiles) {
            if (bolt_.m_Id == prev_.m_Id) {
                alive_ = true;
                now_ = bolt_.m_Position;
                break;
            }
        }
        const bool soul_ = prev_.m_Kind == ProjectileKind::SoulBolt;
        TrailPoint trail_;
        trail_.m_Position = now_;
        trail_.m_Life = soul_ ? m_Def.m_SoulBolt.m_TrailLife : m_Def.m_Arrows.m_TrailLife;
        trail_.m_MaxLife = trail_.m_Life;
        trail_.m_Width = soul_ ? m_Def.m_SoulBolt.m_TrailWidth : m_Def.m_Arrows.m_TrailWidth;
        if (soul_)
            trail_.m_Color = m_Def.m_SoulBolt.m_Color;
        else
            trail_.m_Color = prev_.m_Faction == Faction::Enemy ? m_Def.m_Arrows.m_EnemyColor
                                                              : m_Def.m_Arrows.m_AllyColor;
        m_Trails.push_back(trail_);
        TrailPoint tail_ = trail_;
        tail_.m_Position = prev_.m_Position;
        m_Trails.push_back(tail_);

        if (alive_)
            continue;
        const bool dissipate_ = prev_.m_RemainingRange <= Length(prev_.m_Velocity) * kDt + 0.5f;
        if (soul_) {
            if (dissipate_) {
                SpawnBurst(prev_.m_Position, {}, ScaledCount(m_Def.m_SoulBolt.m_DissipateSparks),
                           m_Def.m_SoulBolt.m_DissipateLife, 36.0f, m_Def.m_SoulBolt.m_ParticleSize,
                           m_Def.m_SoulBolt.m_Color, ParticleKind::Wisp);
            } else {
                SpawnBurst(prev_.m_Position, Normalize(-prev_.m_Velocity),
                           ScaledCount(m_Def.m_SoulBolt.m_ImpactSparks), m_Def.m_SoulBolt.m_ImpactLife,
                           110.0f, m_Def.m_SoulBolt.m_ParticleSize, m_Def.m_SoulBolt.m_ImpactColor,
                           ParticleKind::Spark);
            }
        } else if (!dissipate_) {
            const FxColor color_ = prev_.m_Faction == Faction::Enemy ? m_Def.m_Arrows.m_EnemyColor
                                                                    : m_Def.m_Arrows.m_AllyColor;
            SpawnBurst(prev_.m_Position, Normalize(-prev_.m_Velocity),
                       ScaledCount(m_Def.m_Arrows.m_ImpactSparks), m_Def.m_Arrows.m_ImpactLife, 80.0f,
                       m_Def.m_Arrows.m_SparkSize, color_, ParticleKind::Spark);
        }
    }
}

void Effects::DetectHits(const SimState& state)
{
    for (const Unit& unit_ : state.m_Units) {
        const UnitSnap* prev_ = FindPrevUnit(unit_.m_Id);
        if (prev_ == nullptr || !unit_.m_Alive || unit_.m_Health >= prev_->m_Health)
            continue;
        TimedMark flash_;
        flash_.m_Position = unit_.m_Position;
        flash_.m_Life = m_Def.m_Hit.m_FlashDuration;
        flash_.m_MaxLife = m_Def.m_Hit.m_FlashDuration;
        flash_.m_UnitId = unit_.m_Id;
        flash_.m_Radius = unit_.m_Radius;
        flash_.m_Color = m_Def.m_Hit.m_FlashColor;
        m_Flashes.push_back(flash_);

        Vec2 bias_{};
        for (const ProjSnap& bolt_ : m_PrevProjectiles) {
            if (Distance(bolt_.m_Position, unit_.m_Position) <= unit_.m_Radius + 16.0f) {
                bias_ = Normalize(-bolt_.m_Velocity);
                break;
            }
        }
        SpawnBurst(unit_.m_Position, bias_, ScaledCount(m_Def.m_Hit.m_SparkCount),
                   m_Def.m_Hit.m_SparkLife, m_Def.m_Hit.m_SparkSpeed, m_Def.m_Hit.m_SparkSize,
                   m_Def.m_Hit.m_SparkColor, ParticleKind::Spark);

        if (unit_.m_Faction == Faction::Player) {
            m_Hud.m_HealthFlash = 1.0f;
            m_Hud.m_HealthShake = 1.0f;
            if (m_ShakeEnabled && !m_Reduce) {
                m_Hud.m_Trauma = std::min(0.35f, m_Hud.m_Trauma + m_Def.m_Hit.m_PlayerTrauma);
                m_Hud.m_CameraKickX = (RandSigned()) * m_Def.m_Hit.m_PlayerKick;
                m_Hud.m_CameraKickY = (RandSigned()) * m_Def.m_Hit.m_PlayerKick;
            }
        }
    }
}

void Effects::DetectDeaths(const SimState& state)
{
    for (const UnitSnap& prev_ : m_PrevUnits) {
        if (!prev_.m_Alive)
            continue;
        const Unit* now_ = FindUnit(state, prev_.m_Id);
        if (now_ != nullptr && now_->m_Alive)
            continue;
        if (prev_.m_Faction == Faction::Enemy) {
            SpawnBurst(prev_.m_Position, {}, ScaledCount(m_Def.m_Death.m_EnemyBurst),
                       m_Def.m_Death.m_EnemyLife, m_Def.m_Death.m_EnemySpeed,
                       m_Def.m_Death.m_ParticleSize, m_Def.m_Death.m_EnemyColor, ParticleKind::Spark);
            TimedMark ring_;
            ring_.m_Position = prev_.m_Position;
            ring_.m_Life = m_Def.m_Death.m_EnemyLife;
            ring_.m_MaxLife = m_Def.m_Death.m_EnemyLife;
            ring_.m_Radius = prev_.m_Radius + 8.0f;
            ring_.m_Color = m_Def.m_Death.m_EnemyColor;
            m_Rings.push_back(ring_);
        } else if (prev_.m_Faction == Faction::Ally && state.m_Phase != BattlePhase::Victory) {
            SpawnBurst(prev_.m_Position, {0.0f, -0.4f}, ScaledCount(m_Def.m_Death.m_AllyWisps),
                       m_Def.m_Death.m_AllyLife, m_Def.m_Death.m_AllySpeed, m_Def.m_Death.m_ParticleSize,
                       m_Def.m_Death.m_AllyColor, ParticleKind::Wisp);
        }
    }
}

void Effects::DetectRelease(const SimState& state)
{
    if (m_LastPhase != BattlePhase::Victory && state.m_Phase != BattlePhase::Victory)
        return;
    bool released_ = false;
    for (const UnitSnap& prev_ : m_PrevUnits) {
        if (!prev_.m_Alive || prev_.m_Faction != Faction::Ally)
            continue;
        const Unit* now_ = FindUnit(state, prev_.m_Id);
        if (now_ != nullptr && now_->m_Alive)
            continue;
        released_ = true;
        SpawnBurst(prev_.m_Position, {0.0f, -1.0f}, ScaledCount(m_Def.m_Release.m_WispCount),
                   m_Def.m_Release.m_WispLife, m_Def.m_Release.m_WispSpeed, m_Def.m_Release.m_WispSize,
                   m_Def.m_Release.m_Color, ParticleKind::Wisp);
        TimedMark ring_;
        ring_.m_Position = prev_.m_Position;
        ring_.m_Life = m_Def.m_Release.m_WispLife * 0.6f;
        ring_.m_MaxLife = ring_.m_Life;
        ring_.m_Radius = prev_.m_Radius + 6.0f;
        ring_.m_Color = m_Def.m_Release.m_Color;
        m_Rings.push_back(ring_);
    }
    if (released_)
        m_Hud.m_SlotPulse = 1.0f;
}

void Effects::DetectOrders(const SimState& state)
{
    if (state.m_HasAssaultPoint &&
        (!m_LastHasAssault || Distance(state.m_AssaultPoint, m_LastAssault) > 0.5f ||
         state.m_Order != m_LastOrder)) {
        TimedMark pulse_;
        pulse_.m_Position = state.m_AssaultPoint;
        pulse_.m_Life = m_Def.m_Orders.m_AssaultPulse;
        pulse_.m_MaxLife = m_Def.m_Orders.m_AssaultPulse;
        pulse_.m_Radius = m_Def.m_Orders.m_AssaultRadius;
        pulse_.m_Color = m_Def.m_Orders.m_AssaultColor;
        m_Rings.push_back(pulse_);
    }
    if (state.m_Order == OrderKind::Recall && m_LastOrder != OrderKind::Recall) {
        const Unit* player_ = FindUnit(state, state.m_PlayerId);
        if (player_ != nullptr) {
            TimedMark ripple_;
            ripple_.m_Position = player_->m_Position;
            ripple_.m_Life = m_Def.m_Orders.m_RecallRipple;
            ripple_.m_MaxLife = m_Def.m_Orders.m_RecallRipple;
            ripple_.m_Radius = m_Def.m_Orders.m_RecallRadius;
            ripple_.m_Color = m_Def.m_Orders.m_RecallColor;
            m_Rings.push_back(ripple_);
        }
    }
}

void Effects::DetectWindup(const SimState& state)
{
    for (const Unit& unit_ : state.m_Units) {
        if (!unit_.m_Alive || unit_.m_State != UnitState::Windup)
            continue;
        const UnitSnap* prev_ = FindPrevUnit(unit_.m_Id);
        if (prev_ != nullptr && prev_->m_State == UnitState::Windup)
            continue;
        TimedMark glint_;
        glint_.m_Position = unit_.m_Position;
        glint_.m_Life = m_Def.m_Arrows.m_WindupLife;
        glint_.m_MaxLife = m_Def.m_Arrows.m_WindupLife;
        glint_.m_Radius = unit_.m_Radius + 6.0f;
        glint_.m_UnitId = unit_.m_Id;
        glint_.m_Color = m_Def.m_Arrows.m_WindupColor;
        m_Glints.push_back(glint_);
    }
}

void Effects::DetectHud(const SimState& state)
{
    if (state.m_BindingUsed != m_LastBinding)
        m_Hud.m_SlotPulse = 1.0f;
    if (state.m_Phase != m_LastPhase &&
        (state.m_Phase == BattlePhase::Victory || state.m_Phase == BattlePhase::Defeat))
        m_Hud.m_BannerFade = 0.0f;
    if (state.m_Phase == BattlePhase::Victory || state.m_Phase == BattlePhase::Defeat) {
        const f32 step_ = m_Def.m_Hud.m_BannerFade > 0.0f ? kDt / m_Def.m_Hud.m_BannerFade : 1.0f;
        m_Hud.m_BannerFade = std::min(1.0f, m_Hud.m_BannerFade + step_);
    } else {
        m_Hud.m_BannerFade = 0.0f;
    }
}

void Effects::SpawnAmbient()
{
    i32 liveMotes_ = 0;
    for (const Particle& particle_ : m_Particles) {
        if (particle_.m_Alive && particle_.m_Kind == ParticleKind::Mote)
            ++liveMotes_;
    }
    const i32 want_ = ScaledCount(m_Def.m_Ambient.m_MoteCount);
    for (i32 i_ = liveMotes_; i_ < want_; ++i_) {
        Particle mote_;
        mote_.m_Position = {Rand01() * m_ArenaWidth, Rand01() * m_ArenaHeight};
        mote_.m_Velocity = {RandSigned() * m_Def.m_Ambient.m_MoteSpeed,
                            RandSigned() * m_Def.m_Ambient.m_MoteSpeed * 0.45f};
        mote_.m_Life = 4.0f + Rand01() * 4.0f;
        mote_.m_MaxLife = mote_.m_Life;
        mote_.m_Size = m_Def.m_Ambient.m_MoteSize;
        mote_.m_Drag = 0.05f;
        mote_.m_Color = m_Def.m_Ambient.m_MoteColor;
        mote_.m_Kind = ParticleKind::Mote;
        mote_.m_Alive = true;
        if (!SpawnParticle(mote_))
            break;
    }
}

void Effects::SpawnBurst(const Vec2& position, const Vec2& bias, i32 count, f32 life, f32 speed,
                         f32 size, const FxColor& color, ParticleKind kind)
{
    for (i32 i_ = 0; i_ < count; ++i_) {
        const f32 angle_ = Rand01() * 6.2831853f;
        Vec2 dir_{std::cos(angle_), std::sin(angle_)};
        if (LengthSquared(bias) > 0.0001f)
            dir_ = Normalize(dir_ * 0.55f + bias);
        Particle particle_;
        particle_.m_Position = position;
        particle_.m_Velocity = dir_ * (speed * (0.45f + Rand01() * 0.7f));
        if (kind == ParticleKind::Rise || kind == ParticleKind::Wisp)
            particle_.m_Velocity.y -= speed * 0.55f;
        particle_.m_Life = life * (0.7f + Rand01() * 0.4f);
        particle_.m_MaxLife = particle_.m_Life;
        particle_.m_Size = size * (0.75f + Rand01() * 0.5f);
        particle_.m_Drag = kind == ParticleKind::Wisp ? 0.8f : 2.2f;
        particle_.m_Color = color;
        particle_.m_Kind = kind;
        particle_.m_Alive = true;
        if (!SpawnParticle(particle_))
            break;
    }
}

bool Effects::SpawnParticle(const Particle& particle)
{
    for (Particle& slot_ : m_Particles) {
        if (!slot_.m_Alive) {
            slot_ = particle;
            slot_.m_Alive = true;
            return true;
        }
    }
    return false;
}

i32 Effects::ScaledCount(i32 count) const
{
    if (!m_Reduce)
        return count;
    const i32 scaled_ = static_cast<i32>(static_cast<f32>(count) * m_Def.m_Reduce.m_ParticleScale + 0.5f);
    return std::max(count > 0 ? 1 : 0, scaled_);
}

f32 Effects::Rand01()
{
    m_Rng ^= m_Rng << 13;
    m_Rng ^= m_Rng >> 17;
    m_Rng ^= m_Rng << 5;
    return static_cast<f32>(m_Rng & 0x00ffffffu) / static_cast<f32>(0x01000000u);
}

f32 Effects::RandSigned()
{
    return Rand01() * 2.0f - 1.0f;
}

void Effects::FadeMarks(std::vector<TimedMark>& marks)
{
    for (TimedMark& mark_ : marks)
        mark_.m_Life -= kDt;
    marks.erase(std::remove_if(marks.begin(), marks.end(),
                               [](const TimedMark& mark) { return mark.m_Life <= 0.0f; }),
                marks.end());
}

const Effects::UnitSnap* Effects::FindPrevUnit(u32 id) const
{
    for (const UnitSnap& unit_ : m_PrevUnits) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

const Effects::ProjSnap* Effects::FindPrevProj(u32 id) const
{
    for (const ProjSnap& bolt_ : m_PrevProjectiles) {
        if (bolt_.m_Id == id)
            return &bolt_;
    }
    return nullptr;
}

const Unit* Effects::FindUnit(const SimState& state, u32 id) const
{
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Id == id)
            return &unit_;
    }
    return nullptr;
}

} // namespace Rn
