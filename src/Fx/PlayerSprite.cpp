#include "PlayerSprite.h"

#include <cmath>

namespace Rn {
namespace {

constexpr f32 kMoveEpsilon = 0.0001f;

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
}

SpriteFacing PlayerSprite::FacingFrom(const Vec2& delta, SpriteFacing fallback) const
{
    if (std::fabs(delta.x) > kMoveEpsilon)
        return delta.x > 0.0f ? SpriteFacing::East : SpriteFacing::West;
    if (std::fabs(delta.y) > kMoveEpsilon)
        return delta.y > 0.0f ? SpriteFacing::South : SpriteFacing::North;
    return fallback;
}

i32 PlayerSprite::FacingRow(SpriteFacing facing) const
{
    if (facing == SpriteFacing::East || facing == SpriteFacing::West)
        return 1;
    if (facing == SpriteFacing::North)
        return 2;
    return 0;
}

i32 PlayerSprite::IdleColumn(SpriteFacing facing) const
{
    if (facing == SpriteFacing::East || facing == SpriteFacing::West)
        return 1;
    if (facing == SpriteFacing::North)
        return 2;
    return 0;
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
    const f32 scale_ = static_cast<f32>(m_Def.m_Scale);
    return {foot.x + (static_cast<f32>(local_.m_X) - static_cast<f32>(m_Def.m_AnchorX)) * scale_,
            foot.y + (static_cast<f32>(local_.m_Y) - static_cast<f32>(m_Def.m_AnchorY)) * scale_};
}

Vec2 PlayerSprite::Palm() const
{
    return PalmWorld(m_Foot, m_Facing);
}

SpritePose PlayerSprite::Pose() const
{
    SpritePose pose_;
    pose_.m_FlipX = m_Facing == SpriteFacing::West;
    if (m_Casting) {
        pose_.m_Sheet = SpriteSheet::Cast;
        pose_.m_Column = m_CastColumn;
        pose_.m_Row = FacingRow(m_Facing);
        return pose_;
    }
    if (m_Moving) {
        pose_.m_Sheet = SpriteSheet::Walk;
        pose_.m_Column = m_WalkFrame;
        pose_.m_Row = FacingRow(m_Facing);
        return pose_;
    }
    pose_.m_Sheet = SpriteSheet::Idle;
    pose_.m_Column = IdleColumn(m_Facing);
    pose_.m_Row = 0;
    return pose_;
}

void PlayerSprite::ApplyDisplacement(const Vec2& delta)
{
    const f32 dist_ = Length(delta);
    m_Moving = dist_ > kMoveEpsilon;
    if (!m_Moving)
        return;
    m_MoveFacing = FacingFrom(delta, m_MoveFacing);
    if (!m_Casting)
        m_Facing = m_MoveFacing;
    m_WalkDistance += dist_;
    const f32 stride_ = m_Def.m_WalkPixelsPerFrame;
    if (stride_ > 0.0f) {
        const i32 frames_ = m_Def.m_WalkFrames > 0 ? m_Def.m_WalkFrames : 1;
        const i32 steps_ = static_cast<i32>(m_WalkDistance / stride_);
        m_WalkFrame = steps_ % frames_;
    }
}

void PlayerSprite::BeginCast(const Vec2& direction)
{
    m_Casting = true;
    m_CastHold = true;
    m_CastTime = 0.0f;
    m_CastColumn = 1;
    m_CastFacing = FacingFrom(direction, m_MoveFacing);
    m_Facing = m_CastFacing;
}

void PlayerSprite::Observe(const SimState& state, const Vec2& aim)
{
    const Unit* player_ = FindPlayer(state);
    if (player_ == nullptr) {
        Reset();
        return;
    }

    m_Foot = player_->m_Position;
    if (!m_HasPose) {
        m_PrevPosition = player_->m_Position;
        m_PrevBoltCooldown = state.m_SoulBoltCooldown;
        m_PrevRaiseCooldown = state.m_RaiseCooldown;
        m_PrevNewestBolt = NewestSoulBolt(state);
        m_PrevRising = CountRising(state);
        m_HasPose = true;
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
}

void PlayerSprite::Tick()
{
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
