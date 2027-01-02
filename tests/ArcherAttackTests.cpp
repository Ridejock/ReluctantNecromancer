#include "Test.h"

#include "Fx/Effects.h"
#include "Fx/EffectsData.h"
#include "Fx/UnitSprite.h"
#include "Fx/UnitSpriteData.h"
#include "Sim/Data.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numbers>
#include <string>

using Rn::f32;
using Rn::i32;
using Rn::u32;

namespace {

struct Direction {
    Rn::SpriteFacing m_Facing;
    Rn::Vec2 m_Delta;
    i32 m_Row;
};

constexpr std::array<Direction, 4> kDirections{{
    {Rn::SpriteFacing::South, {0.0f, 1.0f}, 0},
    {Rn::SpriteFacing::East, {1.0f, 0.0f}, 1},
    {Rn::SpriteFacing::North, {0.0f, -1.0f}, 2},
    {Rn::SpriteFacing::West, {-1.0f, 0.0f}, 1},
}};

std::filesystem::path SpritePath()
{
    return std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json";
}

struct Fight {
    Rn::Catalog m_Catalog;
    Rn::UnitSpriteAtlasDef m_Def;
    Rn::Sim m_Sim;
    Rn::UnitSprites m_Sprites;
    u32 m_Archer = 0;
    u32 m_Target = 0;
    Direction m_Direction = kDirections[1];
    std::string m_Id;
    Rn::Vec2 m_Start{640.0f, 360.0f};

    Fight(bool undead, Direction direction = kDirections[1]) : m_Direction(direction)
    {
        m_Id = undead ? "undead_archer" : "crown_archer";
        std::string error_;
        CHECK(Rn::LoadCatalog(RN_DATA_DIR, m_Catalog, error_));
        CHECK(Rn::LoadUnitSprites(SpritePath(), RN_ROOT_DIR, m_Catalog, m_Def, error_));
        m_Catalog.m_Encounter.m_Waves.clear();
        for (Rn::UnitDef& unit_ : m_Catalog.m_Units) {
            if (unit_.m_Id != m_Id && unit_.m_Role != Rn::UnitRole::Player) {
                unit_.m_Speed = 0.0f;
                unit_.m_AttackDamage = 0;
                unit_.m_Health = 500;
            }
        }
        CHECK(m_Sim.Start(m_Catalog, error_));
        m_Archer = m_Sim.DebugSpawn(m_Id, m_Start);
        m_Target = m_Sim.DebugSpawn(undead ? "crown_shieldbearer" : "undead_shieldbearer",
                                    m_Start + direction.m_Delta * 140.0f);
        m_Sim.DebugForceTarget(m_Archer, m_Target);
        m_Sim.DebugForceTarget(m_Target, 0);
        PlacePlayer();
        m_Sprites.Start(m_Def);
        m_Sprites.Observe(m_Sim.GetState());
    }

    void PlacePlayer()
    {
        const Rn::Unit* archer_ = m_Sim.FindUnit(m_Archer);
        const Rn::Vec2 at_ = archer_ != nullptr ? archer_->m_Position : m_Start;
        // Perpendicular to the shot, close enough not to recall or crowd the archer.
        m_Sim.DebugSetPlayerPosition(at_ + Rn::Vec2{-m_Direction.m_Delta.y, m_Direction.m_Delta.x} * 34.0f);
    }

    void Step()
    {
        PlacePlayer();
        m_Sim.Step({});
        m_Sprites.Observe(m_Sim.GetState());
    }

    const Rn::Unit& Archer() const { return *m_Sim.FindUnit(m_Archer); }
    Rn::SpritePose Pose() const { return m_Sprites.Pose(m_Archer); }

    i32 Column() const
    {
        const Rn::SpritePose pose_ = Pose();
        return pose_.m_Sheet == Rn::SpriteSheet::Attack ? pose_.m_Column : -1;
    }

    void UntilWindup()
    {
        for (i32 i_ = 0; i_ < 200 && Column() != 0; ++i_)
            Step();
    }

    void UntilShot(u32 previous = 0)
    {
        for (i32 i_ = 0; i_ < 200; ++i_) {
            Step();
            if (Archer().m_LastArrowId != previous)
                return;
        }
        CHECK(false);
    }
};

bool Near(Rn::Vec2 a, Rn::Vec2 b)
{
    return Rn::Distance(a, b) < 0.01f;
}

} // namespace

TEST(ArcherAttackTimelineFollowsWindupAndProjectile)
{
    for (const bool undead_ : {false, true}) {
        Fight fight_(undead_);
        const Rn::UnitRangedAttackDef& def_ = fight_.m_Def.Find(fight_.m_Id)->m_RangedAttack;
        CHECK_EQ(def_.m_NockMs, 100);
        CHECK_EQ(def_.m_FullDrawMs, 180);
        CHECK_EQ(def_.m_ReleaseMs, 80);
        CHECK_EQ(def_.m_RecoveryMs, 140);

        for (i32 shot_ = 0; shot_ < 2; ++shot_) {
            u32 previous_ = fight_.Archer().m_LastArrowId;
            while (fight_.Archer().m_State != Rn::UnitState::Windup) {
                fight_.Step();
                if (fight_.m_Sim.GetState().m_Tick > 300)
                    break;
            }
            // 60 Hz: nock 6 ticks, full draw 10 visible ticks; the 17th tick spawns the projectile.
            for (i32 tick_ = 0; tick_ < 16; ++tick_) {
                if (tick_ > 0)
                    fight_.Step();
                CHECK(fight_.Archer().m_State == Rn::UnitState::Windup);
                CHECK_EQ(fight_.Column(), tick_ < 6 ? 0 : 1);
                CHECK_EQ(fight_.Archer().m_LastArrowId, previous_);
            }
            fight_.Step();
            CHECK(fight_.Archer().m_LastArrowId != previous_);
            bool spawned_ = false;
            for (const Rn::Projectile& arrow_ : fight_.m_Sim.GetState().m_Projectiles)
                spawned_ = spawned_ || arrow_.m_Id == fight_.Archer().m_LastArrowId;
            CHECK(spawned_);
            // Release 80 ms = 5 ticks; recovery 140 ms = 8 ticks.
            for (i32 tick_ = 0; tick_ <= 13; ++tick_) {
                if (tick_ > 0)
                    fight_.Step();
                const i32 expected_ = tick_ < 5 ? 2 : (tick_ < 13 ? 3 : -1);
                CHECK_EQ(fight_.Column(), expected_);
            }
            CHECK(fight_.Pose().m_Sheet == Rn::SpriteSheet::Idle);
        }
    }
}

TEST(ArcherAttackDirectionsMirrorWestAndAlignArrows)
{
    // Relative to the archer's feet, keyed by faction and S/E/N/W.
    constexpr Rn::Vec2 expected_[2][4] = {
        {{-13.0f, -10.0f}, {17.0f, -17.0f}, {12.0f, -20.0f}, {-18.0f, -17.0f}},
        {{-12.0f, -8.0f}, {15.0f, -15.0f}, {11.0f, -18.0f}, {-16.0f, -15.0f}},
    };
    for (Rn::usize f_ = 0; f_ < 2; ++f_) {
        for (Rn::usize d_ = 0; d_ < kDirections.size(); ++d_) {
            const Direction direction_ = kDirections[d_];
            Fight fight_(f_ == 1, direction_);
            std::string error_;
            Rn::EffectsDef effectsDef_;
            CHECK(Rn::LoadEffects(std::filesystem::path(RN_DATA_DIR) / "effects.json", effectsDef_, error_));
            Rn::Effects effects_;
            effects_.Start(effectsDef_, 1280.0f, 720.0f);
            effects_.Observe(fight_.m_Sim.GetState());

            u32 arrowId_ = 0;
            for (i32 tick_ = 0; tick_ < 40 && arrowId_ == 0; ++tick_) {
                fight_.Step();
                arrowId_ = fight_.Archer().m_LastArrowId;
                if (arrowId_ != 0)
                    break;
                const Rn::SpritePose pose_ = fight_.Pose();
                if (pose_.m_Sheet == Rn::SpriteSheet::Attack) {
                    CHECK_EQ(pose_.m_Row, direction_.m_Row);
                    CHECK_EQ(pose_.m_FlipX, direction_.m_Facing == Rn::SpriteFacing::West);
                }
            }
            CHECK(arrowId_ != 0);
            const Rn::SpritePose pose_ = fight_.Pose();
            CHECK(pose_.m_Sheet == Rn::SpriteSheet::Attack);
            CHECK_EQ(pose_.m_Column, 2);
            CHECK_EQ(pose_.m_Row, direction_.m_Row);
            CHECK_EQ(pose_.m_FlipX, direction_.m_Facing == Rn::SpriteFacing::West);

            const auto find_ = [&]() -> const Rn::Projectile* {
                for (const Rn::Projectile& arrow_ : fight_.m_Sim.GetState().m_Projectiles) {
                    if (arrow_.m_Id == arrowId_)
                        return &arrow_;
                }
                return nullptr;
            };
            const Rn::Projectile* arrow_ = find_();
            CHECK(arrow_ != nullptr);
            if (arrow_ == nullptr)
                continue;
            const Rn::Unit& archer_ = fight_.Archer();
            const Rn::Vec2 origin_ = archer_.m_LastArrowShooter;
            const Rn::Vec2 sim_ = origin_ + direction_.m_Delta *
                                      (archer_.m_Radius + 2.0f + archer_.m_ProjectileSpeed * Rn::kSimDt);
            CHECK(Near(arrow_->m_Position, sim_));
            CHECK(Near(fight_.m_Sprites.ArrowDrawPosition(*arrow_), origin_ + expected_[f_][d_]));

            for (i32 tick_ = 1; tick_ <= 9; ++tick_) {
                effects_.SetArrowDrawOffsets(fight_.m_Sprites.ArrowDrawOffsets());
                effects_.Observe(fight_.m_Sim.GetState());
                if (tick_ == 2) {
                    bool startsAtBow_ = false;
                    for (const Rn::TrailPoint& trail_ : effects_.Trails())
                        startsAtBow_ = startsAtBow_ ||
                                       (trail_.m_ProjectileId == arrowId_ &&
                                        Near(trail_.m_Position, origin_ + expected_[f_][d_]));
                    CHECK(startsAtBow_);
                }
                fight_.Step();
                arrow_ = find_();
                CHECK(arrow_ != nullptr);
                if (arrow_ == nullptr)
                    break;
                if (tick_ >= 6)
                    CHECK(Near(fight_.m_Sprites.ArrowDrawPosition(*arrow_), arrow_->m_Position));
            }
        }
    }
}

TEST(ArcherAttackMovementCutsReleaseAndRecovery)
{
    for (const bool undead_ : {false, true}) {
        for (const i32 after_ : {1, 5, 9}) {
            Fight fight_(undead_);
            fight_.UntilShot();
            for (i32 i_ = 0; i_ < after_; ++i_)
                fight_.Step();
            CHECK_EQ(fight_.Column(), after_ < 5 ? 2 : 3);

            Rn::SimState state_ = fight_.m_Sim.GetState();
            ++state_.m_Tick;
            for (Rn::Unit& unit_ : state_.m_Units) {
                if (unit_.m_Id == fight_.m_Archer)
                    unit_.m_Position.x += 2.0f;
            }
            fight_.m_Sprites.Observe(state_);
            CHECK(fight_.Pose().m_Sheet == Rn::SpriteSheet::Walk);

            // Stopping again does not resume the interrupted recovery.
            ++state_.m_Tick;
            fight_.m_Sprites.Observe(state_);
            CHECK(fight_.Pose().m_Sheet == Rn::SpriteSheet::Idle);
        }
    }
}

TEST(ArcherAttackCancelledWindupDoesNotRelease)
{
    for (const bool undead_ : {false, true}) {
        Fight fight_(undead_);
        fight_.UntilWindup();
        CHECK_EQ(fight_.Column(), 0);
        for (i32 i_ = 0; i_ < 7; ++i_)
            fight_.Step();
        CHECK_EQ(fight_.Column(), 1);

        // Move the target out of range to cancel the pending shot.
        fight_.m_Sim.DebugSetUnitPosition(fight_.m_Target, fight_.m_Start + Rn::Vec2{500.0f, 0.0f});
        fight_.Step();
        CHECK_EQ(fight_.Column(), -1);
        CHECK_EQ(fight_.Archer().m_LastArrowId, 0u);

        Fight killed_(undead_);
        killed_.UntilWindup();
        killed_.m_Sim.DebugDamage(killed_.m_Archer, 10000);
        killed_.m_Sprites.Observe(killed_.m_Sim.GetState());
        CHECK(killed_.m_Sprites.Pose(killed_.m_Archer).m_Sheet != Rn::SpriteSheet::Attack);

        // Rising, death and a new wind-up supersede release or recovery in a copied snapshot.
        for (const Rn::UnitState next_ :
             {Rn::UnitState::Rising, Rn::UnitState::Windup, Rn::UnitState::Dead}) {
            Fight other_(undead_);
            other_.UntilShot();
            other_.Step();
            Rn::SimState state_ = other_.m_Sim.GetState();
            ++state_.m_Tick;
            for (Rn::Unit& unit_ : state_.m_Units) {
                if (unit_.m_Id != other_.m_Archer)
                    continue;
                unit_.m_State = next_;
                if (next_ == Rn::UnitState::Windup)
                    unit_.m_WindupTicks = unit_.m_WindupDuration - 1;
                if (next_ == Rn::UnitState::Dead)
                    unit_.m_Alive = false;
            }
            other_.m_Sprites.Observe(state_);
            CHECK_EQ(other_.Column(), next_ == Rn::UnitState::Windup ? 0 : -1);
        }
    }
}

TEST(ArcherAttackDataRejectsInvalidFields)
{
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    std::ifstream in_(SpritePath());
    const std::string original_((std::istreambuf_iterator<char>(in_)), std::istreambuf_iterator<char>());
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-archer-attack-validate";
    std::filesystem::create_directories(dir_);
    const std::array<std::array<const char*, 2>, 7> cases_{{
        {{"\"nockMs\": 100", "\"nockMs\": 100, \"extra\": 1"}},
        {{"\"nockMs\": 100", "\"nockMs\": 0"}},
        {{"\"fullDrawMs\": 180", "\"fullDrawMs\": 1.5"}},
        {{"\"releaseMs\": 80,", ""}},
        {{"\"south\": { \"x\": 11", "\"south\": { \"z\": 1, \"x\": 11"}},
        {{"\"south\": { \"x\": 11", "\"south\": { \"x\": 48"}},
        {{"assets/sprites/crown_archer_attack.png", "assets/sprites/crown_infantry_attack.png"}},
    }};
    for (const auto& [from_, to_] : cases_) {
        std::string text_ = original_;
        const auto pos_ = text_.find(from_);
        CHECK(pos_ != std::string::npos);
        if (pos_ == std::string::npos)
            continue;
        text_.replace(pos_, std::string(from_).size(), to_);
        {
            std::ofstream out_(dir_ / "unit_sprites.json");
            out_ << text_;
        }
        Rn::UnitSpriteAtlasDef def_;
        error_.clear();
        CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, catalog_, def_, error_));
        CHECK(!error_.empty());
    }
}

TEST(ArrowSpriteDirectionSelectsNearestSector)
{
    constexpr std::array<Rn::Vec2, 8> flight_{{Rn::Vec2{1.0f, 0.0f}, Rn::Vec2{1.0f, -1.0f},
        Rn::Vec2{0.0f, -1.0f}, Rn::Vec2{-1.0f, -1.0f}, Rn::Vec2{-1.0f, 0.0f},
        Rn::Vec2{-1.0f, 1.0f}, Rn::Vec2{0.0f, 1.0f}, Rn::Vec2{1.0f, 1.0f}}};
    auto at_ = [](double degrees) {
        const double radians_ = degrees * std::numbers::pi / 180.0;
        return Rn::Vec2{static_cast<f32>(std::cos(radians_)), static_cast<f32>(-std::sin(radians_))};
    };
    for (i32 i_ = 0; i_ < 8; ++i_) {
        const i32 next_ = (i_ + 1) % 8;
        CHECK_EQ(Rn::ArrowDirectionColumn(flight_[static_cast<Rn::usize>(i_)], -1), i_);
        CHECK_EQ(Rn::ArrowDirectionColumn(flight_[static_cast<Rn::usize>(i_)] * 320.0f, -1), i_);
        const double boundary_ = static_cast<double>(i_) * 45.0 + 22.5;
        CHECK_EQ(Rn::ArrowDirectionColumn(at_(boundary_ - 0.5), -1), i_);
        // Float components rarely represent 22.5 degrees exactly; classify the represented angle.
        const Rn::Vec2 edge_ = at_(boundary_);
        double actual_ = std::atan2(-static_cast<double>(edge_.y), static_cast<double>(edge_.x)) * 180.0 /
                         std::numbers::pi;
        if (actual_ < 0.0)
            actual_ += 360.0;
        CHECK(std::abs(actual_ - boundary_) < 0.001);
        CHECK_EQ(Rn::ArrowDirectionColumn(edge_, -1), actual_ >= boundary_ ? next_ : i_);
        CHECK_EQ(Rn::ArrowDirectionColumn(at_(boundary_ + 0.5), -1), next_);
    }
    CHECK_EQ(Rn::ArrowDirectionColumn({0.0f, 0.0f}, 5), 5);
}

TEST(ArrowSpriteSelectionFollowsShooterAndFaction)
{
    for (const bool undead_ : {false, true}) {
        Fight fight_(undead_, kDirections[2]);
        fight_.UntilShot();
        const u32 id_ = fight_.Archer().m_LastArrowId;
        const Rn::Projectile* arrow_ = nullptr;
        for (const Rn::Projectile& p_ : fight_.m_Sim.GetState().m_Projectiles) {
            if (p_.m_Id == id_)
                arrow_ = &p_;
        }
        CHECK(arrow_ != nullptr);
        if (arrow_ == nullptr)
            continue;
        const std::string expected_ =
            undead_ ? "assets/sprites/undead_arrow.png" : "assets/sprites/crown_arrow.png";
        const Rn::UnitSpriteDef* source_ = fight_.m_Sprites.ArrowSource(*arrow_);
        CHECK(source_ != nullptr);
        if (source_ != nullptr)
            CHECK(source_->m_RangedAttack.m_Arrow.m_Sprite == expected_);
        CHECK_EQ(fight_.m_Sprites.ArrowColumn(*arrow_), 2);

        // The fired arrow keeps its source art after the shooter dies.
        Rn::SimState state_ = fight_.m_Sim.GetState();
        for (Rn::Unit& unit_ : state_.m_Units) {
            if (unit_.m_Id == fight_.m_Archer)
                unit_.m_Alive = false;
        }
        for (Rn::Projectile& p_ : state_.m_Projectiles) {
            if (p_.m_Id == id_)
                p_.m_Velocity = {};
        }
        ++state_.m_Tick;
        fight_.m_Sprites.Observe(state_);
        Rn::Projectile stopped_ = *arrow_;
        stopped_.m_Velocity = {};
        source_ = fight_.m_Sprites.ArrowSource(stopped_);
        CHECK(source_ != nullptr && source_->m_Id == fight_.m_Id);
        CHECK_EQ(fight_.m_Sprites.ArrowColumn(stopped_), 2);

        state_.m_Projectiles.clear();
        ++state_.m_Tick;
        fight_.m_Sprites.Observe(state_);
    }

    Rn::UnitSprites sprites_;
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    Rn::UnitSpriteAtlasDef def_;
    CHECK(Rn::LoadUnitSprites(SpritePath(), RN_ROOT_DIR, catalog_, def_, error_));
    sprites_.Start(def_);
    Rn::Projectile debug_;
    debug_.m_Kind = Rn::ProjectileKind::Arrow;
    debug_.m_Id = 1000;
    debug_.m_Faction = Rn::Faction::Enemy;
    const Rn::UnitSpriteDef* crown_ = sprites_.ArrowSource(debug_);
    CHECK(crown_ != nullptr && crown_->m_RangedAttack.m_Arrow.m_Sprite == "assets/sprites/crown_arrow.png");
    debug_.m_Faction = Rn::Faction::Ally;
    const Rn::UnitSpriteDef* undeadArrow_ = sprites_.ArrowSource(debug_);
    CHECK(undeadArrow_ != nullptr &&
          undeadArrow_->m_RangedAttack.m_Arrow.m_Sprite == "assets/sprites/undead_arrow.png");
    debug_.m_Kind = Rn::ProjectileKind::SoulBolt;
    CHECK(sprites_.ArrowSource(debug_) == nullptr);
}

TEST(ArrowSpriteDataRejectsInvalidFields)
{
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    std::ifstream in_(SpritePath());
    const std::string original_((std::istreambuf_iterator<char>(in_)), std::istreambuf_iterator<char>());
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-arrow-sprite-validate";
    std::filesystem::create_directories(dir_);
    const std::array<std::array<const char*, 2>, 4> cases_{{
        {{"\"pivotX\": 8", "\"pivotX\": 8, \"extra\": 1"}},
        {{"\"pivotY\": 8", "\"pivotY\": 17"}},
        {{"\"cellWidth\": 16", "\"cellWidth\": 0"}},
        {{"assets/sprites/crown_arrow.png", "assets/sprites/missing_arrow.png"}},
    }};
    for (const auto& [from_, to_] : cases_) {
        std::string text_ = original_;
        const auto pos_ = text_.find(from_);
        CHECK(pos_ != std::string::npos);
        if (pos_ == std::string::npos)
            continue;
        text_.replace(pos_, std::string(from_).size(), to_);
        {
            std::ofstream out_(dir_ / "unit_sprites.json");
            out_ << text_;
        }
        Rn::UnitSpriteAtlasDef def_;
        error_.clear();
        CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, catalog_, def_, error_));
        CHECK(error_.find("attack.arrow") != std::string::npos);
    }
}
