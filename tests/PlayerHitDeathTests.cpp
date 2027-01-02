#include "Test.h"

#include "Fx/Effects.h"
#include "Fx/EffectsData.h"
#include "Fx/PlayerSprite.h"
#include "Fx/PlayerSpriteData.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

#include <nlohmann/json.hpp>

#ifndef RN_DATA_DIR
#define RN_DATA_DIR "data"
#endif
#ifndef RN_ROOT_DIR
#define RN_ROOT_DIR "."
#endif

namespace {

using Rn::i32;
using Rn::SpriteSheet;

struct HeroFight {
    Rn::Catalog m_Catalog;
    Rn::Sim m_Sim;
    Rn::PlayerSprite m_Sprite;
    Rn::PlayerSpriteDef m_Def;

    HeroFight()
    {
        std::string error_;
        CHECK(Rn::LoadCatalog(RN_DATA_DIR, m_Catalog, error_));
        Rn::WaveDef wave_;
        wave_.m_DelayTicks = 100000;
        wave_.m_Spawns.push_back({"crown_infantry", {60.0f, 60.0f}});
        m_Catalog.m_Encounter.m_Waves = {wave_};
        CHECK(m_Sim.Start(m_Catalog, error_));
        m_Sim.DebugSetPlayerPosition({m_Catalog.m_Encounter.m_ArenaWidth * 0.5f,
                                      m_Catalog.m_Encounter.m_ArenaHeight * 0.5f});
        CHECK(Rn::LoadPlayerSprite(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json",
                                   RN_ROOT_DIR, m_Def, error_));
        m_Sprite.Start(m_Def);
        m_Sprite.Observe(m_Sim.GetState(), {});
    }

    const Rn::Unit& Player() const { return *m_Sim.Player(); }

    void Step(Rn::InputFrame input = {})
    {
        m_Sim.Step(input);
        const Rn::u64 before_ = m_Sim.Hash();
        m_Sprite.Observe(m_Sim.GetState(), input.m_Aim);
        m_Sprite.Tick();
        CHECK_EQ(m_Sim.Hash(), before_);
    }

    void Damage(i32 amount = 10)
    {
        m_Sim.DebugSetArrow(Player().m_Position, {}, 100.0f, Rn::Faction::Enemy, amount);
        Step();
    }

    void Face(const Rn::Vec2& direction)
    {
        Rn::InputFrame input_;
        input_.m_MoveX = direction.x;
        input_.m_MoveY = direction.y;
        Step(input_);
        Step();
    }

    void Expect(SpriteSheet sheet, i32 column) const
    {
        CHECK(m_Sprite.Pose().m_Sheet == sheet);
        if (m_Sprite.Pose().m_Sheet == sheet)
            CHECK_EQ(m_Sprite.Pose().m_Column, column);
    }
};

bool SamePose(const Rn::SpritePose& a, const Rn::SpritePose& b)
{
    return a.m_Sheet == b.m_Sheet && a.m_Column == b.m_Column && a.m_Row == b.m_Row &&
           a.m_FlipX == b.m_FlipX;
}

} // namespace

TEST(PlayerHitTimelineFollowsRecoilThenRecover)
{
    HeroFight fight_;
    CHECK_EQ(fight_.m_Def.m_Hit.m_RecoilMs, 80);
    CHECK_EQ(fight_.m_Def.m_Hit.m_RecoverMs, 100);
    const i32 health_ = fight_.Player().m_Health;
    fight_.Damage();
    CHECK_EQ(fight_.Player().m_Health, health_ - 10);
    CHECK_EQ(fight_.m_Sim.GetState().m_PlayerInvuln,
             fight_.m_Catalog.m_Combat.m_Player.m_HitInvulnTicks);

    // 60 Hz: recoil lasts 5 ticks (about 83 ms), recovery ends after 11 ticks (about 183 ms).
    for (i32 elapsed_ = 0; elapsed_ <= 12; ++elapsed_) {
        if (elapsed_ > 0)
            fight_.Step();
        if (elapsed_ < 5)
            fight_.Expect(SpriteSheet::Hit, 0);
        else if (elapsed_ < 11)
            fight_.Expect(SpriteSheet::Hit, 1);
        else
            CHECK(fight_.m_Sprite.Pose().m_Sheet == SpriteSheet::Idle);
        if (elapsed_ < 11) {
            CHECK_EQ(fight_.m_Sprite.PoseCell().m_AnchorX, 24);
            CHECK_EQ(fight_.m_Sprite.PoseCell().m_AnchorY, 47);
        }
    }
}

TEST(PlayerHitTimingsComeFromData)
{
    HeroFight fight_;
    Rn::PlayerSpriteDef def_ = fight_.m_Def;
    def_.m_Hit.m_RecoilMs = 50;
    def_.m_Hit.m_RecoverMs = 50;
    fight_.m_Sprite.Start(def_);
    fight_.m_Sprite.Observe(fight_.m_Sim.GetState(), {});
    fight_.Damage();
    for (i32 elapsed_ = 0; elapsed_ <= 6; ++elapsed_) {
        if (elapsed_ > 0)
            fight_.Step();
        if (elapsed_ < 3)
            fight_.Expect(SpriteSheet::Hit, 0);
        else if (elapsed_ < 6)
            fight_.Expect(SpriteSheet::Hit, 1);
        else
            CHECK(fight_.m_Sprite.Pose().m_Sheet == SpriteSheet::Idle);
    }
}

TEST(PlayerHitDoesNotRestartDuringInvulnerability)
{
    HeroFight fight_;
    Rn::Effects effects_;
    Rn::EffectsDef effectsDef_;
    std::string error_;
    CHECK(Rn::LoadEffects(std::filesystem::path(RN_DATA_DIR) / "effects.json", effectsDef_, error_));
    effects_.Start(effectsDef_, 1280.0f, 540.0f);
    effects_.Observe(fight_.m_Sim.GetState());

    fight_.Damage();
    effects_.Observe(fight_.m_Sim.GetState());
    CHECK(effects_.HitFlash(fight_.Player().m_Id) > 0.0f);
    const i32 health_ = fight_.Player().m_Health;

    for (i32 elapsed_ = 1; elapsed_ < 12; ++elapsed_) {
        fight_.Damage();
        CHECK_EQ(fight_.Player().m_Health, health_ - (elapsed_ > 6 ? 1 : 0));
        if (elapsed_ == 6) {
            // Even a direct debug health change cannot restart the pose while invulnerable.
            fight_.m_Sim.DebugDamage(fight_.Player().m_Id, 1);
            fight_.m_Sprite.Observe(fight_.m_Sim.GetState(), {});
        }
        if (elapsed_ < 5)
            fight_.Expect(SpriteSheet::Hit, 0);
        else if (elapsed_ < 11)
            fight_.Expect(SpriteSheet::Hit, 1);
        else
            CHECK(fight_.m_Sprite.Pose().m_Sheet == SpriteSheet::Idle);
    }
    CHECK_EQ(fight_.Player().m_Health, health_ - 1);

    fight_.Damage();
    CHECK_EQ(fight_.Player().m_Health, health_ - 11);
    fight_.Expect(SpriteSheet::Hit, 0);
}

TEST(PlayerHitUsesCurrentFacingAndMirrorsWest)
{
    struct Direction {
        Rn::Vec2 m_Delta;
        i32 m_Row;
        bool m_Flip;
    };
    const std::array<Direction, 4> directions_{{
        {{0.0f, 1.0f}, 0, false},
        {{1.0f, 0.0f}, 1, false},
        {{0.0f, -1.0f}, 2, false},
        {{-1.0f, 0.0f}, 1, true},
    }};
    for (const Direction& direction_ : directions_) {
        HeroFight fight_;
        fight_.Face(direction_.m_Delta);
        fight_.Damage();
        for (i32 elapsed_ = 0; elapsed_ < 11; ++elapsed_) {
            if (elapsed_ > 0)
                fight_.Step();
            fight_.Expect(SpriteSheet::Hit, elapsed_ < 5 ? 0 : 1);
            CHECK_EQ(fight_.m_Sprite.Pose().m_Row, direction_.m_Row);
            CHECK_EQ(fight_.m_Sprite.Pose().m_FlipX, direction_.m_Flip);
        }
    }
}

TEST(PlayerHitDoesNotLockMovementOrCasting)
{
    HeroFight fight_;
    fight_.Damage();
    const Rn::Vec2 before_ = fight_.Player().m_Position;
    Rn::InputFrame input_;
    input_.m_MoveX = 1.0f;
    input_.m_Fire = true;
    input_.m_Aim = before_ + Rn::Vec2{120.0f, 0.0f};
    fight_.Step(input_);
    CHECK(fight_.Player().m_Position.x > before_.x);
    CHECK(!Rn::IsDormant(fight_.Player()));
    CHECK(fight_.m_Sprite.Casting());
    CHECK(fight_.m_Sprite.Pose().m_Sheet == SpriteSheet::Hit);

    bool walked_ = false;
    for (i32 i_ = 0; i_ < 10; ++i_) {
        input_.m_Fire = false;
        const Rn::f32 distance_ = fight_.m_Sprite.WalkDistance();
        fight_.Step(input_);
        CHECK(fight_.m_Sprite.WalkDistance() > distance_);
        if (fight_.m_Sprite.Pose().m_Sheet == SpriteSheet::Walk) {
            walked_ = true;
            CHECK(SamePose(fight_.m_Sprite.Pose(),
                           Rn::WalkSpritePose(Rn::SpriteFacing::East, fight_.m_Sprite.WalkFrame())));
        }
    }
    CHECK(walked_);
}

TEST(PlayerDeathTimelineHoldsCollapseAndDelaysDefeat)
{
    HeroFight fight_;
    CHECK_EQ(fight_.m_Def.m_Death.m_FalterMs, 180);
    CHECK_EQ(fight_.m_Def.m_Death.m_KneesMs, 280);
    CHECK_EQ(fight_.m_Def.m_Death.m_HoldMs, 500);
    fight_.Face({-1.0f, 0.0f});
    fight_.Damage(fight_.Player().m_Health);
    CHECK(!fight_.Player().m_Alive);
    CHECK(fight_.m_Sim.GetState().m_Phase == Rn::BattlePhase::Defeat);

    for (i32 elapsed_ = 0; elapsed_ <= 180; ++elapsed_) {
        if (elapsed_ > 0)
            fight_.Step();
        fight_.Expect(SpriteSheet::Death, elapsed_ < 11 ? 0 : (elapsed_ < 28 ? 1 : 2));
        CHECK(!fight_.m_Sprite.Pose().m_FlipX);
        CHECK_EQ(fight_.m_Sprite.DefeatScreenReady(), elapsed_ >= 58);
    }
}

TEST(PlayerDeathMirrorsOnlyEastAndKeepsThatChoice)
{
    const std::array<Rn::Vec2, 4> directions_{{
        {0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {-1.0f, 0.0f}}};
    for (const Rn::Vec2& direction_ : directions_) {
        HeroFight fight_;
        fight_.Face(direction_);
        fight_.Damage(fight_.Player().m_Health);
        for (i32 elapsed_ = 0; elapsed_ < 60; ++elapsed_) {
            if (elapsed_ > 0) {
                Rn::InputFrame input_;
                input_.m_MoveX = -direction_.x;
                input_.m_MoveY = -direction_.y;
                fight_.Step(input_);
            }
            CHECK(fight_.m_Sprite.Pose().m_Sheet == SpriteSheet::Death);
            CHECK_EQ(fight_.m_Sprite.Pose().m_Row, 0);
            CHECK_EQ(fight_.m_Sprite.Pose().m_FlipX, direction_.x > 0.0f);
        }
    }
}

TEST(PlayerDeathImmediatelyOverridesHit)
{
    HeroFight fight_;
    fight_.Damage();
    fight_.Expect(SpriteSheet::Hit, 0);
    fight_.Step();
    CHECK(fight_.m_Sim.GetState().m_PlayerInvuln > 0);
    fight_.m_Sim.DebugDamage(fight_.Player().m_Id, fight_.Player().m_Health);
    fight_.m_Sprite.Observe(fight_.m_Sim.GetState(), {});
    fight_.m_Sprite.Tick();
    CHECK(fight_.m_Sprite.Dead());
    fight_.Expect(SpriteSheet::Death, 0);
    for (i32 elapsed_ = 1; elapsed_ < 40; ++elapsed_) {
        fight_.Step();
        fight_.Expect(SpriteSheet::Death, elapsed_ < 11 ? 0 : (elapsed_ < 28 ? 1 : 2));
    }
}

TEST(PlayerBodyRemainsDrawnAfterDeathUntilRestart)
{
    HeroFight fight_;
    const Rn::u32 enemy_ = fight_.m_Sim.DebugSpawn("crown_infantry", {60.0f, 500.0f});
    fight_.m_Sim.DebugDamage(enemy_, 1000);
    const Rn::usize corpses_ = fight_.m_Sim.GetState().m_Corpses.size();
    const Rn::Vec2 position_ = fight_.Player().m_Position;
    CHECK(fight_.m_Sprite.ShowsUnit(fight_.Player()));

    fight_.Damage(fight_.Player().m_Health);
    for (i32 i_ = 0; i_ < 120; ++i_) {
        if (i_ > 0) {
            Rn::InputFrame input_;
            input_.m_Raise = true;
            input_.m_Fire = true;
            input_.m_MoveX = 1.0f;
            input_.m_Aim = position_;
            fight_.Step(input_);
        }
        CHECK(fight_.m_Sprite.ShowsUnit(fight_.Player()));
        CHECK(!fight_.Player().m_Alive);
        CHECK(Rn::Distance(fight_.m_Sprite.Foot(), position_) < 0.001f);
        CHECK(Rn::Distance(fight_.Player().m_Position, position_) < 0.001f);
    }
    const Rn::SpriteCell cell_ = fight_.m_Sprite.PoseCell();
    CHECK_EQ(cell_.m_AnchorX, 24);
    CHECK_EQ(cell_.m_AnchorY, 39);
    const Rn::Vec2 topLeft_ = Rn::SpriteCellTopLeft(fight_.m_Sprite.Foot(), cell_);
    CHECK(topLeft_.x == position_.x - 24.0f);
    CHECK(topLeft_.y == position_.y - 39.0f);

    CHECK_EQ(fight_.m_Sim.GetState().m_Corpses.size(), corpses_);
    for (const Rn::Corpse& corpse_ : fight_.m_Sim.GetState().m_Corpses)
        CHECK(corpse_.m_SourceUnit != "necromancer");
    CHECK(fight_.m_Sim.QueryRaise(position_) == Rn::RaiseBlock::NoPlayer);

    Rn::Unit other_;
    other_.m_Id = fight_.Player().m_Id + 100;
    other_.m_Alive = false;
    CHECK(!fight_.m_Sprite.ShowsUnit(other_));

    Rn::InputFrame retry_;
    retry_.m_Retry = true;
    fight_.m_Sim.Step(retry_);
    fight_.m_Sprite.Start(fight_.m_Def);
    fight_.m_Sprite.Observe(fight_.m_Sim.GetState(), {});
    CHECK(!fight_.m_Sprite.Dead());
    CHECK(!fight_.m_Sprite.DefeatScreenReady());
    CHECK(fight_.Player().m_Alive);
    CHECK(fight_.m_Sprite.ShowsUnit(fight_.Player()));
    CHECK(fight_.m_Sprite.Pose().m_Sheet == SpriteSheet::Idle);
}

TEST(PlayerHitDeathJsonRejectsInvalidData)
{
    using Json = nlohmann::json;
    std::ifstream in_(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json");
    const Json original_ = Json::parse(in_);
    const auto path_ = std::filesystem::temp_directory_path() / "rn-player-hit-death-validate.json";

    struct Change {
        std::function<void(Json&)> m_Apply;
        const char* m_Error;
    };
    const std::array<Change, 10> changes_{{
        {[](Json& j) { j["hit"]["extra"] = 1; }, "unknown field"},
        {[](Json& j) { j["death"]["extra"] = 1; }, "unknown field"},
        {[](Json& j) { j.erase("hit"); }, "missing"},
        {[](Json& j) { j["death"].erase("holdMs"); }, "missing"},
        {[](Json& j) { j["hit"]["sprite"] = "assets/sprites/missing.png"; }, "unresolved sprite reference"},
        {[](Json& j) { j["death"]["sprite"] = "../death.png"; }, "asset root"},
        {[](Json& j) { j["death"]["sprite"] = "assets/sprites/necromancer_hit.png"; }, "sprite size"},
        {[](Json& j) { j["hit"]["recoilMs"] = 0; }, "allowed range"},
        {[](Json& j) { j["death"]["anchorY"] = 48; }, "allowed range"},
        {[](Json& j) { j["death"]["mirrorEast"] = 1; }, "must be a boolean"},
    }};
    for (const Change& change_ : changes_) {
        Json data_ = original_;
        change_.m_Apply(data_);
        {
            std::ofstream out_(path_);
            out_ << data_.dump();
        }
        Rn::PlayerSpriteDef def_;
        std::string error_;
        CHECK(!Rn::LoadPlayerSprite(path_, RN_ROOT_DIR, def_, error_));
        CHECK(error_.find(change_.m_Error) != std::string::npos);
        if (error_.find(change_.m_Error) == std::string::npos)
            std::printf("    unexpected error: %s\n", error_.c_str());
    }
    std::filesystem::remove(path_);
}
