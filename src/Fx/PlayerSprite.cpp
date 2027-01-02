#include "PlayerSprite.h"

namespace Rn {

SpriteCell PlayerSpriteDef::Cell() const
{
    SpriteCell cell_;
    cell_.m_Width = m_CellWidth;
    cell_.m_Height = m_CellHeight;
    cell_.m_AnchorX = m_AnchorX;
    cell_.m_AnchorY = m_AnchorY;
    cell_.m_Scale = m_Scale;
    return cell_;
}

namespace {

i32 CountRising(const SimState& state)
{
    i32 count_ = 0;
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Faction::Ally && unit_.m_State == UnitState::Rising)
            ++count_;
    }
    return count_;
}

u32 NewestSoulBolt(const SimState& state)
{
    u32 newest_ = 0;
    for (const Projectile& bolt_ : state.m_Projectiles) {
        if (bolt_.m_Kind == ProjectileKind::SoulBolt && bolt_.m_Id > newest_)
            newest_ = bolt_.m_Id;
    }
    return newest_;
}

i32 AnimationTicks(i64 ms)
{
    return static_cast<i32>((ms * kSimHz + 500) / 1000);
}

const Unit* FindPlayer(const SimState& state)
{
    for (const Unit& unit_ : state.m_Units) {
        if (unit_.m_Id == state.m_PlayerId)
            return &unit_;
    }
    return nullptr;
}

} // namespace

void PlayerSprite::Start(const PlayerSpriteDef& def)
{
    m_Def = def;
    Reset();
}

void PlayerSprite::Reset()
{
    m_Facing = SpriteFacing::South;
    m_MoveFacing = SpriteFacing::South;
    m_CastFacing = SpriteFacing::South;
    m_HasPose = false;
    m_Moving = false;
    m_Casting = false;
    m_CastHold = false;
    m_WalkFrame = 0;
    m_CastColumn = 1;
    m_WalkDistance = 0.0f;
    m_CastTime = 0.0f;
    m_PrevPosition = {};
    m_Foot = {};
    m_PrevBoltCooldown = 0;
    m_PrevRaiseCooldown = 0;
    m_PrevNewestBolt = 0;
    m_PrevRising = 0;
    m_PrevHealth = 0;
    m_PrevInvuln = 0;
    m_HurtActive = false;
    m_HurtStart = false;
    m_HurtTicks = 0;
    m_Dead = false;
    m_DeathStart = false;
    m_DeathFlip = false;
    m_DeathTicks = 0;
    m_DeadId = 0;
    m_DeathPosition = {};
}

SpritePoint PlayerSprite::PalmLocal(SpriteFacing facing) const
{
    if (facing == SpriteFacing::East)
        return m_Def.m_PalmEast;
    if (facing == SpriteFacing::North)
        return m_Def.m_PalmNorth;
    if (facing == SpriteFacing::West)
        return m_Def.m_PalmWest;
    return m_Def.m_PalmSouth;
}

Vec2 PlayerSprite::PalmWorld(const Vec2& foot, SpriteFacing facing) const
{
    const SpritePoint local_ = PalmLocal(facing);
    return LocalToWorld(foot, local_.m_X, local_.m_Y, m_Def.Cell());
}

Vec2 PlayerSprite::Palm() const
{
    return PalmWorld(m_Foot, m_Facing);
}

SpritePose PlayerSprite::Pose() const
{
    SpritePose pose_;
    if (m_Dead) {
        const PlayerDeathDef& death_ = m_Def.m_Death;
        pose_.m_Sheet = SpriteSheet::Death;
        pose_.m_FlipX = m_DeathFlip;
        if (m_DeathTicks < AnimationTicks(death_.m_FalterMs))
            pose_.m_Column = 0;
        else if (m_DeathTicks < AnimationTicks(static_cast<i64>(death_.m_FalterMs) + death_.m_KneesMs))
            pose_.m_Column = 1;
        else
            pose_.m_Column = 2;
        return pose_;
    }
    if (m_HurtActive) {
        pose_.m_Sheet = SpriteSheet::Hit;
        pose_.m_Column = m_HurtTicks < AnimationTicks(m_Def.m_Hit.m_RecoilMs) ? 0 : 1;
        pose_.m_Row = FacingAtlasRow(m_Facing);
        pose_.m_FlipX = SpriteFlipX(m_Facing);
        return pose_;
    }
    pose_.m_FlipX = SpriteFlipX(m_Facing);
    if (m_Casting) {
        pose_.m_Sheet = SpriteSheet::Cast;
        pose_.m_Column = m_CastColumn;
        pose_.m_Row = FacingAtlasRow(m_Facing);
        return pose_;
    }
    if (m_Moving)
        return WalkSpritePose(m_Facing, m_WalkFrame);
    return IdleSpritePose(m_Facing);
}

SpriteCell PlayerSprite::PoseCell() const
{
    SpriteCell cell_ = m_Def.Cell();
    if (m_Dead) {
        cell_.m_AnchorX = m_Def.m_Death.m_AnchorX;
        cell_.m_AnchorY = m_Def.m_Death.m_AnchorY;
    } else if (m_HurtActive) {
        cell_.m_AnchorX = m_Def.m_Hit.m_AnchorX;
        cell_.m_AnchorY = m_Def.m_Hit.m_AnchorY;
    }
    return cell_;
}

bool PlayerSprite::ShowsUnit(const Unit& unit) const
{
    return unit.m_Alive || (m_Dead && unit.m_Id == m_DeadId);
}

bool PlayerSprite::DefeatScreenReady() const
{
    const PlayerDeathDef& death_ = m_Def.m_Death;
    return m_Dead && m_DeathTicks >= AnimationTicks(static_cast<i64>(death_.m_FalterMs) +
                                                    death_.m_KneesMs + death_.m_HoldMs);
}

void PlayerSprite::BeginDeath(const Unit& player)
{
    m_HurtActive = false;
    m_HurtStart = false;
    m_HurtTicks = 0;
    m_Casting = false;
    m_CastHold = false;
    m_Moving = false;
    m_Dead = true;
    m_DeathStart = true;
    m_DeathTicks = 0;
    m_DeathFlip = m_Def.m_Death.m_MirrorEast && m_Facing == SpriteFacing::East;
    m_DeadId = player.m_Id;
    m_DeathPosition = player.m_Position;
    m_Foot = m_DeathPosition;
    m_PrevHealth = player.m_Health;
}

void PlayerSprite::ApplyDisplacement(const Vec2& delta)
{
    const f32 dist_ = Length(delta);
    AdvanceWalk(m_WalkDistance, m_WalkFrame, m_Moving, dist_, m_Def.m_WalkPixelsPerFrame,
                m_Def.m_WalkFrames, kSpriteMoveEpsilon);
    if (!m_Moving)
        return;
    m_MoveFacing = FacingFromDelta(delta, m_MoveFacing);
    if (!m_Casting)
        m_Facing = m_MoveFacing;
}

void PlayerSprite::BeginCast(const Vec2& direction)
{
    m_Casting = true;
    m_CastHold = true;
    m_CastTime = 0.0f;
    m_CastColumn = 1;
    m_CastFacing = FacingFromDelta(direction, m_MoveFacing);
    m_Facing = m_CastFacing;
}

void PlayerSprite::Observe(const SimState& state, const Vec2& aim)
{
    const Unit* player_ = FindPlayer(state);
    if (player_ == nullptr) {
        Reset();
        return;
    }

    const bool dead_ = !player_->m_Alive || player_->m_Health <= 0;
    if (m_Dead) {
        if (dead_) {
            m_Foot = m_DeathPosition;
            return;
        }
        Reset();
    }
    m_Foot = player_->m_Position;
    if (!m_HasPose) {
        m_PrevPosition = player_->m_Position;
        m_PrevBoltCooldown = state.m_SoulBoltCooldown;
        m_PrevRaiseCooldown = state.m_RaiseCooldown;
        m_PrevNewestBolt = NewestSoulBolt(state);
        m_PrevRising = CountRising(state);
        m_PrevHealth = player_->m_Health;
        m_PrevInvuln = state.m_PlayerInvuln;
        m_HasPose = true;
        if (dead_)
            BeginDeath(*player_);
        return;
    }

    const Vec2 fireFrom_ = m_PrevPosition;
    ApplyDisplacement(player_->m_Position - m_PrevPosition);

    const u32 newest_ = NewestSoulBolt(state);
    const bool fired_ = state.m_SoulBoltCooldown > m_PrevBoltCooldown;
    const i32 rising_ = CountRising(state);
    const bool raised_ =
        rising_ > m_PrevRising || state.m_RaiseCooldown > m_PrevRaiseCooldown;
    Vec2 castDir_ = aim - fireFrom_;
    if (fired_) {
        for (const Projectile& bolt_ : state.m_Projectiles) {
            if (bolt_.m_Kind == ProjectileKind::SoulBolt && bolt_.m_Id == newest_) {
                castDir_ = bolt_.m_Velocity;
                break;
            }
        }
        BeginCast(castDir_);
    } else if (raised_) {
        BeginCast(aim - fireFrom_);
    }

    m_PrevPosition = player_->m_Position;
    m_PrevBoltCooldown = state.m_SoulBoltCooldown;
    m_PrevRaiseCooldown = state.m_RaiseCooldown;
    m_PrevNewestBolt = newest_;
    m_PrevRising = rising_;
    // The simulation decrements invulnerability at the start of each tick, before damage.
    // A previous value above 1 therefore means this tick was still invulnerable.
    if (dead_) {
        BeginDeath(*player_);
    } else if (player_->m_Health < m_PrevHealth && m_PrevInvuln <= 1) {
        m_HurtActive = true;
        m_HurtStart = true;
        m_HurtTicks = 0;
    }
    m_PrevHealth = player_->m_Health;
    m_PrevInvuln = state.m_PlayerInvuln;
}

void PlayerSprite::Tick()
{
    if (m_Dead) {
        if (m_DeathStart)
            m_DeathStart = false;
        else if (!DefeatScreenReady())
            ++m_DeathTicks;
        return;
    }
    if (m_HurtActive) {
        if (m_HurtStart) {
            m_HurtStart = false;
        } else {
            ++m_HurtTicks;
            if (m_HurtTicks >= AnimationTicks(static_cast<i64>(m_Def.m_Hit.m_RecoilMs) +
                                              m_Def.m_Hit.m_RecoverMs))
                m_HurtActive = false;
        }
    }
    if (!m_Casting)
        return;
    if (m_CastHold) {
        m_CastHold = false;
        return;
    }
    m_CastTime += kSimDt;
    const f32 frame_ = m_Def.m_CastFps > 0.0f ? 1.0f / m_Def.m_CastFps : kSimDt;
    if (m_CastTime >= frame_ * 2.0f) {
        m_Casting = false;
        m_CastColumn = 1;
        m_Facing = m_MoveFacing;
        return;
    }
    m_CastColumn = m_CastTime >= frame_ ? 2 : 1;
}

void PlayerSprite::DebugMove(const Vec2& from, const Vec2& to)
{
    m_Foot = to;
    if (!m_HasPose) {
        m_PrevPosition = from;
        m_HasPose = true;
    }
    ApplyDisplacement(to - from);
    m_PrevPosition = to;
}

void PlayerSprite::DebugCast(const Vec2& aimFrom, const Vec2& aim)
{
    m_Foot = aimFrom;
    BeginCast(aim - aimFrom);
}

void PlayerSprite::DebugRaise(const Vec2& aimFrom, const Vec2& aim)
{
    DebugCast(aimFrom, aim);
}

} // namespace Rn
