#include "Test.h"

#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <filesystem>
#include <fstream>
#include <string>

#ifndef RN_DATA_DIR
#define RN_DATA_DIR "data"
#endif

using Rn::i32;
using Rn::u32;
using Rn::u64;
using Rn::usize;

namespace {

Rn::Catalog LoadOrDie()
{
    Rn::Catalog catalog_;
    std::string error_;
    const bool ok_ = Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    load error: %s\n", error_.c_str());
    return catalog_;
}

Rn::Sim Started()
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadOrDie(), error_));
    return sim_;
}

void StepN(Rn::Sim& sim, int count, const Rn::InputFrame& input = {})
{
    for (int i_ = 0; i_ < count; ++i_)
        sim.Step(input);
}

u32 FirstEnemy(const Rn::Sim& sim)
{
    for (const Rn::Unit& unit_ : sim.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
            return unit_.m_Id;
    }
    return 0;
}

void WaitForEnemy(Rn::Sim& sim)
{
    for (int i_ = 0; i_ < 180 && FirstEnemy(sim) == 0; ++i_)
        sim.Step({});
    CHECK(FirstEnemy(sim) != 0);
}

} // namespace

TEST(SoulBoltDamageAndCooldown)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    const u32 enemyId_ = FirstEnemy(sim_);
    Rn::Unit* enemy_ = nullptr;
    for (Rn::Unit& unit_ : const_cast<Rn::SimState&>(sim_.GetState()).m_Units) {
        if (unit_.m_Id == enemyId_)
            enemy_ = &unit_;
    }
    CHECK(enemy_ != nullptr);
    sim_.DebugSetPlayerPosition({enemy_->m_Position.x - 80.0f, enemy_->m_Position.y});
    sim_.DebugSetUnitPosition(enemyId_, enemy_->m_Position);

    const i32 healthBefore_ = sim_.FindUnit(enemyId_)->m_Health;
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = sim_.FindUnit(enemyId_)->m_Position;
    sim_.Step(fire_);
    CHECK(sim_.GetState().m_Projectiles.size() == 1);
    CHECK(sim_.GetState().m_SoulBoltCooldown == sim_.GetCatalog().m_Combat.m_SoulBolt.m_IntervalTicks);

    // A second shot on the next tick must be refused by the cooldown.
    sim_.Step(fire_);
    CHECK(sim_.GetState().m_Projectiles.size() <= 1);

    for (int i_ = 0; i_ < 40 && sim_.FindUnit(enemyId_) &&
                     sim_.FindUnit(enemyId_)->m_Health == healthBefore_;
         ++i_) {
        Rn::InputFrame hold_;
        hold_.m_Aim = sim_.FindUnit(enemyId_)->m_Position;
        sim_.Step(hold_);
    }
    CHECK(sim_.FindUnit(enemyId_) != nullptr);
    CHECK_EQ(sim_.FindUnit(enemyId_)->m_Health, healthBefore_ - 12);

    const i32 cooldownAfterShot_ = sim_.GetState().m_SoulBoltCooldown;
    CHECK(cooldownAfterShot_ > 0);
    const usize boltsBefore_ = sim_.GetState().m_Projectiles.size();
    sim_.Step(fire_);
    CHECK(sim_.GetState().m_Projectiles.size() <= boltsBefore_ + 0);
    CHECK(sim_.GetState().m_SoulBoltCooldown == cooldownAfterShot_ - 1);
}

TEST(CorpseCreatedOnEnemyDeath)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    const u32 enemyId_ = FirstEnemy(sim_);
    CHECK_EQ(sim_.CountEligibleCorpses(), 0);
    sim_.DebugDamage(enemyId_, 100);
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);
    CHECK(!sim_.GetState().m_Corpses.front().m_Consumed);
    CHECK(sim_.FindUnit(enemyId_) != nullptr);
    CHECK(!sim_.FindUnit(enemyId_)->m_Alive);
}

TEST(RaiseConsumesCorpseAndSlot)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    const u32 enemyId_ = FirstEnemy(sim_);
    const Rn::Vec2 corpsePos_ = sim_.FindUnit(enemyId_)->m_Position;
    sim_.DebugDamage(enemyId_, 100);
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 0);

    sim_.DebugSetPlayerPosition({corpsePos_.x - 40.0f, corpsePos_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpsePos_;
    sim_.Step(raise_);

    CHECK_EQ(sim_.CountEligibleCorpses(), 0);
    CHECK(sim_.GetState().m_Corpses.front().m_Consumed);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 1);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 1);
}

TEST(SlotCapEnforced)
{
    Rn::Sim sim_ = Started();
    const Rn::Vec2 origin_{400.0f, 360.0f};
    sim_.DebugSetPlayerPosition(origin_);
    for (int i_ = 0; i_ < 4; ++i_) {
        const u32 id_ = sim_.DebugSpawn("crown_infantry", {origin_.x + 20.0f + i_ * 8.0f, origin_.y});
        sim_.DebugDamage(id_, 100);
    }
    CHECK_EQ(sim_.CountEligibleCorpses(), 4);

    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = {origin_.x + 28.0f, origin_.y};
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 3);
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);

    StepN(sim_, sim_.GetCatalog().m_Combat.m_Raise.m_CooldownTicks + 1);
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 3);
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);
    CHECK(sim_.GetState().m_Feedback.find("FULL") != std::string::npos);
}

TEST(RecallAndAssaultChangeAllyTargets)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 corpseEnemy_ = sim_.DebugSpawn("crown_infantry", {340.0f, 360.0f});
    sim_.DebugDamage(corpseEnemy_, 100);
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = {340.0f, 360.0f};
    sim_.Step(raise_);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 1);

    u32 allyId_ = 0;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
            allyId_ = unit_.m_Id;
    }
    CHECK(allyId_ != 0);
    StepN(sim_, sim_.GetCatalog().m_Combat.m_Raise.m_RiseTicks + 1);

    const u32 farEnemy_ = sim_.DebugSpawn("crown_infantry", {900.0f, 360.0f});
    sim_.DebugSetUnitPosition(allyId_, {320.0f, 360.0f});

    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {900.0f, 360.0f};
    sim_.Step(assault_);
    CHECK(sim_.GetState().m_Order == Rn::OrderKind::Assault);
    CHECK(sim_.FindUnit(allyId_)->m_TargetId == farEnemy_);

    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    recall_.m_Aim = {300.0f, 360.0f};
    sim_.Step(recall_);
    CHECK(sim_.GetState().m_Order == Rn::OrderKind::Recall);
    // The far enemy is outside Recall engage range of both the ally and the player.
    CHECK(sim_.FindUnit(allyId_)->m_TargetId != farEnemy_);
}

TEST(ReleaseFreesSlots)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    sim_.DebugDamage(FirstEnemy(sim_), 100);
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpse_.x - 30.0f, corpse_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse_;
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 1);

    // Clear remaining waves so the battle can end.
    for (int i_ = 0; i_ < 1200 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                sim_.DebugDamage(unit_.m_Id, 100);
        }
        sim_.Step({});
    }
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Victory);

    Rn::InputFrame release_;
    release_.m_Release = true;
    release_.m_Aim = corpse_;
    sim_.Step(release_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 0);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 0);
}

TEST(VictoryAndDefeatTriggers)
{
    Rn::Sim defeat_ = Started();
    defeat_.DebugDamage(defeat_.Player()->m_Id, 1000);
    CHECK(defeat_.GetState().m_Phase == Rn::BattlePhase::Defeat);

    Rn::Sim victory_ = Started();
    for (int i_ = 0; i_ < 1600 && victory_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        for (const Rn::Unit& unit_ : victory_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                victory_.DebugDamage(unit_.m_Id, 100);
        }
        victory_.Step({});
    }
    CHECK(victory_.GetState().m_Phase == Rn::BattlePhase::Victory);
}

TEST(DeterminismSameInputsSameHash)
{
    auto run_ = []() {
        Rn::Sim sim_ = Started();
        Rn::InputFrame input_;
        input_.m_MoveX = 1.0f;
        input_.m_Aim = {700.0f, 360.0f};
        for (int i_ = 0; i_ < 240; ++i_) {
            input_.m_Fire = (i_ % 10) == 0;
            input_.m_Raise = i_ == 200;
            input_.m_Assault = i_ == 80;
            input_.m_Aim = {700.0f + static_cast<float>(i_ % 7), 360.0f};
            sim_.Step(input_);
        }
        return sim_.Hash();
    };
    const Rn::u64 a_ = run_();
    const Rn::u64 b_ = run_();
    CHECK(a_ != 0);
    CHECK_EQ(a_, b_);
}

TEST(UnknownJsonFieldFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unknown-field";
    std::filesystem::create_directories(dir_);
    {
        std::ofstream units_(dir_ / "units.json");
        units_ << R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 100, "speed": 150, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0, "surprise": 1
          }]
        })";
    }
    {
        std::ofstream combat_(dir_ / "combat.json");
        combat_ << R"({
          "soulBolt": {"damage": 12, "interval": 0.65, "speed": 420, "radius": 5, "range": 300},
          "raise": {"castRange": 240, "radius": 72, "maxPerCast": 3, "cooldown": 1.5, "riseTime": 0.4},
          "player": {"hitInvuln": 0.4},
          "binding": {"startingSlots": 3}
        })";
    }
    {
        std::ofstream encounter_(dir_ / "encounter.json");
        encounter_ << R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })";
    }
    Rn::Catalog catalog_;
    std::string error_;
    const bool ok_ = Rn::LoadCatalogFromFiles(dir_ / "units.json", dir_ / "combat.json",
                                              dir_ / "encounter.json", catalog_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);
}

TEST(UnresolvedReferenceFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unresolved";
    std::filesystem::create_directories(dir_);
    {
        std::ofstream units_(dir_ / "units.json");
        units_ << R"({
          "units": [
            {"id": "necromancer", "role": "player", "faction": "player",
             "health": 100, "speed": 150, "radius": 12, "attackDamage": 0,
             "attackRange": 0, "attackInterval": 0, "aggroRange": 0},
            {"id": "crown_infantry", "role": "infantry", "faction": "enemy",
             "health": 36, "speed": 92, "radius": 12, "attackDamage": 8,
             "attackRange": 20, "attackInterval": 0.9, "aggroRange": 420,
             "raisesTo": "missing_undead"}
          ]
        })";
    }
    {
        std::ofstream combat_(dir_ / "combat.json");
        combat_ << R"({
          "soulBolt": {"damage": 12, "interval": 0.65, "speed": 420, "radius": 5, "range": 300},
          "raise": {"castRange": 240, "radius": 72, "maxPerCast": 3, "cooldown": 1.5, "riseTime": 0.4},
          "player": {"hitInvuln": 0.4},
          "binding": {"startingSlots": 3}
        })";
    }
    {
        std::ofstream encounter_(dir_ / "encounter.json");
        encounter_ << R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "crown_infantry", "x": 20, "y": 20}]}]
        })";
    }
    Rn::Catalog catalog_;
    std::string error_;
    const bool ok_ = Rn::LoadCatalogFromFiles(dir_ / "units.json", dir_ / "combat.json",
                                              dir_ / "encounter.json", catalog_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unresolved unit reference") != std::string::npos);
}
