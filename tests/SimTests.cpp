#include "Test.h"

#include "Sim/Campaign.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifndef RN_DATA_DIR
#define RN_DATA_DIR "data"
#endif

using Rn::f32;
using Rn::i32;
using Rn::u32;
using Rn::u64;
using Rn::usize;

namespace {

constexpr const char* kCombatJson = R"({
  "soulBolt": {"damage": 10, "interval": 0.65, "speed": 420, "radius": 5, "range": 300},
  "raise": {"castRange": 240, "radius": 72, "maxPerCast": 3, "cooldown": 1.5, "riseTime": 0.4},
  "player": {"hitInvuln": 0.2},
  "orders": {"recallFollow": 36, "recallLeash": 140, "assaultHold": 48, "assaultEngage": 180},
  "crowd": {"playerPassPush": 1.35, "allySoftPush": 18},
  "arrows": {"rangePadding": 40},
  "carry": {"offsetX": 40, "offsetY": -48, "spacing": 28, "columns": 6},
  "stuck": {"ticks": 36, "minProgress": 1.5, "sidestep": 32}
})";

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

u32 FirstAlly(const Rn::Sim& sim)
{
    for (const Rn::Unit& unit_ : sim.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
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

u32 RaiseOne(Rn::Sim& sim, const Rn::Vec2& corpse)
{
    sim.DebugSetPlayerPosition({corpse.x - 30.0f, corpse.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse;
    sim.Step(raise_);
    StepN(sim, sim.GetCatalog().m_Combat.m_Raise.m_RiseTicks + 1);
    return FirstAlly(sim);
}

void WriteFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream out_(path);
    out_ << text;
}

int ReadArenaAxis(const std::string& encounter, const char* key, int fallback)
{
    const std::string needle_ = std::string("\"") + key + "\":";
    const auto pos_ = encounter.find(needle_);
    if (pos_ == std::string::npos)
        return fallback;
    return std::atoi(encounter.c_str() + pos_ + needle_.size());
}

bool LoadTemp(const std::string& units, const std::string& combat, const std::string& encounter,
              std::string& error)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-validate";
    std::filesystem::create_directories(dir_);
    WriteFile(dir_ / "units.json", units);
    WriteFile(dir_ / "combat.json", combat);
    std::string encounterText_ = encounter;
    if (encounterText_.find("\"terrain\"") == std::string::npos) {
        const auto brace_ = encounterText_.find('{');
        if (brace_ != std::string::npos)
            encounterText_.insert(brace_ + 1, "\n  \"terrain\": \"stub.tmj\",");
    }
    const int width_ = ReadArenaAxis(encounterText_, "width", 100);
    const int height_ = ReadArenaAxis(encounterText_, "height", 100);
    WriteFile(dir_ / "stub.tmj", "{\n  \"width\": " + std::to_string(width_) +
                                     ",\n  \"height\": " + std::to_string(height_) +
                                     ",\n  \"tilewidth\": 1,\n  \"tileheight\": 1\n}\n");
    WriteFile(dir_ / "encounter.json", encounterText_);
    Rn::Catalog catalog_;
    return Rn::LoadCatalogFromFiles(dir_ / "units.json", dir_ / "combat.json", dir_ / "encounter.json",
                                    catalog_, error);
}

} // namespace

TEST(RaisedUndeadStatsAreFodder)
{
    const Rn::Catalog catalog_ = LoadOrDie();
    const Rn::UnitDef* undead_ = catalog_.FindUnit("undead_infantry");
    const Rn::UnitDef* infantry_ = catalog_.FindUnit("crown_infantry");
    CHECK(undead_ != nullptr);
    CHECK(infantry_ != nullptr);
    CHECK_EQ(undead_->m_Health, 20);
    CHECK_EQ(undead_->m_AttackDamage, 6);
    CHECK_EQ(undead_->m_AttackIntervalTicks, Rn::SecondsToTicks(0.95f));
    CHECK_EQ(undead_->m_Speed, 105.0f);
    CHECK_EQ(infantry_->m_Health, 36);
    CHECK_EQ(infantry_->m_AttackDamage, 10);
    CHECK_EQ(infantry_->m_AttackIntervalTicks, Rn::SecondsToTicks(0.9f));
    CHECK_EQ(infantry_->m_Speed, 105.0f);
}

TEST(SoulBoltDamageAndCooldown)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    const u32 enemyId_ = FirstEnemy(sim_);
    const Rn::Vec2 enemyPos_ = sim_.FindUnit(enemyId_)->m_Position;
    sim_.DebugSetPlayerPosition({enemyPos_.x - 80.0f, enemyPos_.y});
    sim_.DebugSetUnitPosition(enemyId_, enemyPos_);

    const i32 healthBefore_ = sim_.FindUnit(enemyId_)->m_Health;
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = sim_.FindUnit(enemyId_)->m_Position;
    sim_.Step(fire_);
    CHECK(sim_.GetState().m_Projectiles.size() == 1);
    CHECK(sim_.GetState().m_SoulBoltCooldown == sim_.GetCatalog().m_Combat.m_SoulBolt.m_IntervalTicks);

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
    CHECK_EQ(sim_.FindUnit(enemyId_)->m_Health,
             healthBefore_ - sim_.GetCatalog().m_Combat.m_SoulBolt.m_Damage);

    const i32 cooldownAfterShot_ = sim_.GetState().m_SoulBoltCooldown;
    CHECK(cooldownAfterShot_ > 0);
    sim_.Step(fire_);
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
    CHECK(sim_.GetState().m_Feedback.find("CAPACITY") != std::string::npos);
}

TEST(RecallAndAssaultChangeAllyTargets)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 corpseEnemy_ = sim_.DebugSpawn("crown_infantry", {340.0f, 360.0f});
    sim_.DebugDamage(corpseEnemy_, 100);
    const u32 allyId_ = RaiseOne(sim_, {340.0f, 360.0f});
    CHECK(allyId_ != 0);

    const u32 farEnemy_ = sim_.DebugSpawn("crown_infantry", {900.0f, 360.0f});
    sim_.DebugSetUnitPosition(allyId_, {320.0f, 360.0f});
    sim_.DebugSetUnitPosition(farEnemy_, {900.0f, 360.0f});

    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {900.0f, 360.0f};
    sim_.Step(assault_);
    CHECK(sim_.GetState().m_Order == Rn::OrderKind::Assault);
    CHECK(sim_.FindUnit(allyId_)->m_TargetId == farEnemy_);
    const f32 assaultStartX_ = sim_.FindUnit(allyId_)->m_Position.x;
    StepN(sim_, 30);
    CHECK(sim_.FindUnit(allyId_)->m_Position.x > assaultStartX_ + 8.0f);

    sim_.DebugSetUnitPosition(allyId_, {860.0f, 360.0f});
    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    recall_.m_Aim = {300.0f, 360.0f};
    sim_.Step(recall_);
    CHECK(sim_.GetState().m_Order == Rn::OrderKind::Recall);
    CHECK(sim_.FindUnit(allyId_)->m_TargetId != farEnemy_);
    const f32 recallStartX_ = sim_.FindUnit(allyId_)->m_Position.x;
    StepN(sim_, 40);
    CHECK(sim_.FindUnit(allyId_)->m_Position.x < recallStartX_ - 8.0f);
}

TEST(RecallPullsFightingAllyBack)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 corpseEnemy_ = sim_.DebugSpawn("crown_infantry", {340.0f, 360.0f});
    sim_.DebugDamage(corpseEnemy_, 100);
    const u32 allyId_ = RaiseOne(sim_, {340.0f, 360.0f});
    CHECK(allyId_ != 0);

    const u32 enemyId_ = sim_.DebugSpawn("crown_infantry", {900.0f, 360.0f});
    sim_.DebugSetUnitPosition(allyId_, {900.0f, 380.0f});
    sim_.DebugSetUnitPosition(enemyId_, {900.0f, 360.0f});

    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {900.0f, 360.0f};
    sim_.Step(assault_);
    CHECK(sim_.FindUnit(allyId_)->m_TargetId == enemyId_);

    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    sim_.Step(recall_);
    CHECK(sim_.FindUnit(allyId_)->m_TargetId != enemyId_);
    const f32 startX_ = sim_.FindUnit(allyId_)->m_Position.x;
    StepN(sim_, 50);
    CHECK(sim_.FindUnit(allyId_)->m_Position.x < startX_ - 20.0f);
    CHECK(sim_.FindUnit(allyId_)->m_Position.x < 820.0f);
}

TEST(ReleaseFreesSlots)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    sim_.DebugDamage(FirstEnemy(sim_), 100);
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    CHECK(RaiseOne(sim_, corpse_) != 0);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 1);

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

TEST(RaiseAfterVictoryAndReuseReleasedSlot)
{
    Rn::Sim sim_ = Started();
    const Rn::Vec2 origin_{400.0f, 360.0f};
    sim_.DebugSetPlayerPosition(origin_);
    for (int i_ = 0; i_ < 4; ++i_) {
        const u32 id_ = sim_.DebugSpawn("crown_infantry", {origin_.x + 18.0f + i_ * 10.0f, origin_.y});
        sim_.DebugDamage(id_, 100);
    }
    CHECK_EQ(sim_.CountEligibleCorpses(), 4);

    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = {origin_.x + 28.0f, origin_.y};
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);

    for (int i_ = 0; i_ < 1600 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                sim_.DebugDamage(unit_.m_Id, 100);
        }
        sim_.Step({});
    }
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Victory);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);

    Rn::Vec2 leftover_{};
    bool found_ = false;
    for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
        if (!corpse_.m_Consumed) {
            leftover_ = corpse_.m_Position;
            found_ = true;
        }
    }
    CHECK(found_);

    Rn::InputFrame release_;
    release_.m_Release = true;
    release_.m_Aim = origin_;
    sim_.Step(release_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 2);

    sim_.DebugSetPlayerPosition({leftover_.x - 24.0f, leftover_.y});
    StepN(sim_, sim_.GetCatalog().m_Combat.m_Raise.m_CooldownTicks + 1);
    raise_.m_Aim = leftover_;
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
    bool consumed_ = false;
    for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
        if (corpse_.m_Position.x == leftover_.x && corpse_.m_Position.y == leftover_.y)
            consumed_ = corpse_.m_Consumed;
    }
    CHECK(consumed_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
}

TEST(DeterminismSameInputsSameHash)
{
    auto run_ = []() {
        Rn::Sim sim_ = Started();
        for (int i_ = 0; i_ < 2400 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
            Rn::InputFrame input_;
            const Rn::Unit* player_ = sim_.Player();
            const u32 enemyId_ = FirstEnemy(sim_);
            if (enemyId_ != 0 && player_ != nullptr) {
                const Rn::Vec2 enemy_ = sim_.FindUnit(enemyId_)->m_Position;
                input_.m_Aim = enemy_;
                input_.m_Fire = true;
                const f32 dist_ = Rn::Distance(player_->m_Position, enemy_);
                if (dist_ < 90.0f) {
                    input_.m_MoveX = player_->m_Position.x - enemy_.x;
                    input_.m_MoveY = player_->m_Position.y - enemy_.y;
                }
            }
            if (sim_.CountEligibleCorpses() > 0) {
                input_.m_Raise = true;
                input_.m_Aim = sim_.GetState().m_Corpses.front().m_Position;
            }
            if (sim_.GetState().m_HasRaised && i_ == 220)
                input_.m_Recall = true;
            if (i_ == 400) {
                input_.m_Assault = true;
                input_.m_Aim = {900.0f, 360.0f};
            }
            if (sim_.GetState().m_HasRaised && i_ > 500)
                input_.m_Recall = true;
            sim_.Step(input_);
        }
        return sim_;
    };
    Rn::Sim a_ = run_();
    Rn::Sim b_ = run_();
    CHECK(a_.Hash() != 0);
    CHECK_EQ(a_.Hash(), b_.Hash());
    CHECK(a_.GetState().m_Phase == b_.GetState().m_Phase);
    CHECK(a_.GetState().m_HasRaised);
    CHECK(a_.GetState().m_Phase == Rn::BattlePhase::Victory ||
          a_.GetState().m_Phase == Rn::BattlePhase::Defeat);
    CHECK(a_.GetState().m_Phase == b_.GetState().m_Phase);
    CHECK(a_.GetState().m_Order == Rn::OrderKind::Recall);
    CHECK(b_.GetState().m_Order == Rn::OrderKind::Recall);
    i32 raised_ = 0;
    for (const Rn::Corpse& corpse_ : a_.GetState().m_Corpses) {
        if (corpse_.m_Consumed)
            ++raised_;
    }
    CHECK(raised_ > 0);
    CHECK_EQ(raised_, [&]() {
        i32 count_ = 0;
        for (const Rn::Corpse& corpse_ : b_.GetState().m_Corpses) {
            if (corpse_.m_Consumed)
                ++count_;
        }
        return count_;
    }());
}

TEST(MeleeCooldownAdvances)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemyId_ = sim_.DebugSpawn("crown_infantry", {418.0f, 360.0f});
    sim_.Step({});
    CHECK(sim_.FindUnit(enemyId_)->m_AttackCooldown > 0);
    const i32 cooldown_ = sim_.FindUnit(enemyId_)->m_AttackCooldown;
    sim_.Step({});
    CHECK_EQ(sim_.FindUnit(enemyId_)->m_AttackCooldown, cooldown_ - 1);
}

TEST(UnitMovement)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({200.0f, 360.0f});
    const u32 enemyId_ = sim_.DebugSpawn("crown_infantry", {500.0f, 360.0f});
    const f32 startX_ = sim_.FindUnit(enemyId_)->m_Position.x;
    StepN(sim_, 20);
    CHECK(sim_.FindUnit(enemyId_)->m_Position.x < startX_ - 4.0f);
}

TEST(PlayerInputMovesPlayer)
{
    Rn::Sim sim_ = Started();
    const f32 startX_ = sim_.Player()->m_Position.x;
    Rn::InputFrame move_;
    move_.m_MoveX = 1.0f;
    StepN(sim_, 15, move_);
    CHECK(sim_.Player()->m_Position.x > startX_ + 8.0f);
}

TEST(MeleeAttacksDealDamage)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    sim_.DebugSpawn("crown_infantry", {418.0f, 360.0f});
    const i32 health_ = sim_.Player()->m_Health;
    StepN(sim_, 8);
    CHECK(sim_.Player()->m_Health < health_);
}

TEST(ReleaseRefusedDuringCombat)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    sim_.DebugDamage(FirstEnemy(sim_), 100);
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    CHECK(RaiseOne(sim_, corpse_) != 0);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 1);
    Rn::InputFrame release_;
    release_.m_Release = true;
    release_.m_Aim = corpse_;
    sim_.Step(release_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 1);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 1);
    CHECK(sim_.GetState().m_Feedback.find("AFTER BATTLE") != std::string::npos);
}

TEST(RetryRestoresStart)
{
    Rn::Sim sim_ = Started();
    const Rn::u64 startHash_ = sim_.Hash();
    Rn::InputFrame move_;
    move_.m_MoveX = 1.0f;
    StepN(sim_, 20, move_);
    CHECK(sim_.Hash() != startHash_);
    Rn::InputFrame retry_;
    retry_.m_Retry = true;
    sim_.Step(retry_);
    CHECK_EQ(sim_.Hash(), startHash_);
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Playing);
}

TEST(DeadUndeadNotRaisable)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    sim_.DebugDamage(FirstEnemy(sim_), 100);
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    const u32 allyId_ = RaiseOne(sim_, corpse_);
    CHECK(allyId_ != 0);
    sim_.DebugDamage(allyId_, 100);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 0);
    CHECK_EQ(sim_.CountEligibleCorpses(), 0);
    StepN(sim_, sim_.GetCatalog().m_Combat.m_Raise.m_CooldownTicks + 1);
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse_;
    sim_.DebugSetPlayerPosition({corpse_.x - 20.0f, corpse_.y});
    sim_.Step(raise_);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 0);
}

TEST(SoulBoltNoFriendlyFire)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 corpseEnemy_ = sim_.DebugSpawn("crown_infantry", {340.0f, 360.0f});
    sim_.DebugDamage(corpseEnemy_, 100);
    const u32 allyId_ = RaiseOne(sim_, {340.0f, 360.0f});
    CHECK(allyId_ != 0);
    sim_.DebugSetUnitPosition(allyId_, {380.0f, 360.0f});
    const i32 allyHealth_ = sim_.FindUnit(allyId_)->m_Health;
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = {500.0f, 360.0f};
    sim_.Step(fire_);
    StepN(sim_, 20);
    CHECK_EQ(sim_.FindUnit(allyId_)->m_Health, allyHealth_);
}

TEST(AllyMeleeNoFriendlyFire)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 corpseEnemy_ = sim_.DebugSpawn("crown_infantry", {420.0f, 360.0f});
    sim_.DebugDamage(corpseEnemy_, 100);
    const u32 allyId_ = RaiseOne(sim_, {420.0f, 360.0f});
    CHECK(allyId_ != 0);
    sim_.DebugSetUnitPosition(allyId_, {418.0f, 360.0f});
    sim_.DebugForceTarget(allyId_, sim_.Player()->m_Id);
    const i32 health_ = sim_.Player()->m_Health;
    StepN(sim_, 40);
    CHECK_EQ(sim_.FindUnit(allyId_)->m_TargetId, sim_.Player()->m_Id);
    CHECK_EQ(sim_.Player()->m_Health, health_);
}

TEST(SweptBoltHitsEarliestAndPartialRange)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({100.0f, 100.0f});
    const u32 farId_ = sim_.DebugSpawn("crown_infantry", {220.0f, 200.0f});
    const u32 nearId_ = sim_.DebugSpawn("crown_infantry", {160.0f, 200.0f});
    const i32 nearHp_ = sim_.FindUnit(nearId_)->m_Health;
    const i32 farHp_ = sim_.FindUnit(farId_)->m_Health;
    sim_.DebugSetUnitPosition(nearId_, {160.0f, 200.0f});
    sim_.DebugSetUnitPosition(farId_, {220.0f, 200.0f});
    sim_.DebugSetProjectile({145.0f, 200.0f}, {420.0f, 0.0f}, 300.0f);
    for (int i_ = 0; i_ < 8 && sim_.FindUnit(nearId_)->m_Health == nearHp_; ++i_) {
        sim_.DebugSetUnitPosition(nearId_, {160.0f, 200.0f});
        sim_.DebugSetUnitPosition(farId_, {220.0f, 200.0f});
        sim_.Step({});
    }
    CHECK(sim_.FindUnit(nearId_)->m_Health < nearHp_);
    CHECK_EQ(sim_.FindUnit(farId_)->m_Health, farHp_);

    Rn::Sim range_ = Started();
    range_.DebugSetPlayerPosition({100.0f, 100.0f});
    const u32 target_ = range_.DebugSpawn("crown_infantry", {170.0f, 200.0f});
    const i32 hp_ = range_.FindUnit(target_)->m_Health;
    range_.DebugSetProjectile({120.0f, 200.0f}, {420.0f, 0.0f}, 4.0f);
    range_.DebugSetUnitPosition(target_, {170.0f, 200.0f});
    range_.Step({});
    CHECK_EQ(range_.FindUnit(target_)->m_Health, hp_);
    CHECK(range_.GetState().m_Projectiles.empty());

    Rn::Sim tunnel_ = Started();
    tunnel_.DebugSetPlayerPosition({80.0f, 80.0f});
    const u32 tunnelId_ = tunnel_.DebugSpawn("crown_infantry", {160.0f, 220.0f});
    const i32 tunnelHp_ = tunnel_.FindUnit(tunnelId_)->m_Health;
    tunnel_.DebugSetUnitPosition(tunnelId_, {160.0f, 220.0f});
    // One step travels 200 units: start well before the enemy and end well beyond it.
    tunnel_.DebugSetProjectile({100.0f, 220.0f}, {12000.0f, 0.0f}, 300.0f);
    tunnel_.Step({});
    CHECK(tunnel_.FindUnit(tunnelId_)->m_Health < tunnelHp_);
    CHECK(tunnel_.GetState().m_Projectiles.empty() ||
          tunnel_.GetState().m_Projectiles.front().m_Position.x > 250.0f);

    Rn::Sim order_ = Started();
    order_.DebugSetPlayerPosition({80.0f, 80.0f});
    const u32 farther_ = order_.DebugSpawn("crown_infantry", {220.0f, 240.0f});
    const u32 nearer_ = order_.DebugSpawn("crown_infantry", {160.0f, 240.0f});
    const i32 nearerHp_ = order_.FindUnit(nearer_)->m_Health;
    const i32 fartherHp_ = order_.FindUnit(farther_)->m_Health;
    order_.DebugSetUnitPosition(farther_, {220.0f, 240.0f});
    order_.DebugSetUnitPosition(nearer_, {160.0f, 240.0f});
    // Both enemies lie on one 200-unit step; the farther one was spawned first.
    order_.DebugSetProjectile({100.0f, 240.0f}, {12000.0f, 0.0f}, 300.0f);
    order_.Step({});
    CHECK(order_.FindUnit(nearer_)->m_Health < nearerHp_);
    CHECK_EQ(order_.FindUnit(farther_)->m_Health, fartherHp_);

    Rn::Sim partial_ = Started();
    partial_.DebugSetPlayerPosition({80.0f, 80.0f});
    const u32 partialId_ = partial_.DebugSpawn("crown_infantry", {122.0f, 260.0f});
    const i32 partialHp_ = partial_.FindUnit(partialId_)->m_Health;
    partial_.DebugSetUnitPosition(partialId_, {122.0f, 260.0f});
    // Remaining range 4 stops the bolt at x=104. A full 7-unit step would reach the enemy.
    partial_.DebugSetProjectile({100.0f, 260.0f}, {420.0f, 0.0f}, 4.0f);
    partial_.Step({});
    CHECK_EQ(partial_.FindUnit(partialId_)->m_Health, partialHp_);
    CHECK(partial_.GetState().m_Projectiles.empty());
}

struct BotResult {
    Rn::BattlePhase m_Phase = Rn::BattlePhase::Playing;
    i32 m_Health = 0;
    i32 m_MaxHealth = 1;
    i32 m_Ticks = 0;
    bool m_SawWaveTwo = false;
    bool m_Raised = false;
    bool m_Recalled = false;
    bool m_Assaulted = false;
};

u32 NearestEnemy(const Rn::Sim& sim)
{
    const Rn::Unit* player_ = sim.Player();
    u32 best_ = 0;
    f32 bestDist_ = 0.0f;
    if (player_ == nullptr)
        return 0;
    for (const Rn::Unit& unit_ : sim.GetState().m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Enemy)
            continue;
        const f32 dist_ = Rn::Distance(player_->m_Position, unit_.m_Position);
        if (best_ == 0 || dist_ < bestDist_ || (dist_ == bestDist_ && unit_.m_Id < best_)) {
            best_ = unit_.m_Id;
            bestDist_ = dist_;
        }
    }
    return best_;
}

void SteerOffWalls(const Rn::Sim& sim, Rn::InputFrame& input)
{
    const Rn::Unit* player_ = sim.Player();
    if (player_ == nullptr)
        return;
    const f32 w_ = sim.GetCatalog().m_Encounter.m_ArenaWidth;
    const f32 h_ = sim.GetCatalog().m_Encounter.m_ArenaHeight;
    if (player_->m_Position.x < 70.0f)
        input.m_MoveX = 1.0f;
    if (player_->m_Position.x > w_ - 70.0f)
        input.m_MoveX = -1.0f;
    if (player_->m_Position.y < 70.0f)
        input.m_MoveY = 1.0f;
    if (player_->m_Position.y > h_ - 70.0f)
        input.m_MoveY = -1.0f;
}

BotResult RunKiteBot()
{
    Rn::Sim sim_ = Started();
    BotResult result_;
    for (int i_ = 0; i_ < 6000 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        Rn::InputFrame input_;
        const Rn::Unit* player_ = sim_.Player();
        const u32 enemyId_ = NearestEnemy(sim_);
        if (sim_.GetState().m_WaveIndex >= 1)
            result_.m_SawWaveTwo = true;
        if (player_ != nullptr && enemyId_ != 0) {
            const Rn::Vec2 enemy_ = sim_.FindUnit(enemyId_)->m_Position;
            input_.m_Aim = enemy_;
            input_.m_Fire = true;
            input_.m_MoveX = player_->m_Position.x - enemy_.x;
            input_.m_MoveY = player_->m_Position.y - enemy_.y;
            SteerOffWalls(sim_, input_);
        }
        sim_.Step(input_);
        result_.m_Ticks = i_ + 1;
    }
    result_.m_Phase = sim_.GetState().m_Phase;
    if (sim_.Player() != nullptr) {
        result_.m_Health = sim_.Player()->m_Health;
        result_.m_MaxHealth = sim_.Player()->m_MaxHealth;
    }
    return result_;
}

BotResult RunRaiseBot()
{
    Rn::Sim sim_ = Started();
    BotResult result_;
    for (int i_ = 0; i_ < 6000 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        Rn::InputFrame input_;
        const Rn::Unit* player_ = sim_.Player();
        const u32 enemyId_ = NearestEnemy(sim_);
        if (sim_.GetState().m_WaveIndex >= 1)
            result_.m_SawWaveTwo = true;
        if (player_ != nullptr && enemyId_ != 0) {
            const Rn::Vec2 enemy_ = sim_.FindUnit(enemyId_)->m_Position;
            input_.m_Aim = enemy_;
            input_.m_Fire = true;
            const f32 dist_ = Rn::Distance(player_->m_Position, enemy_);
            if (dist_ < 110.0f) {
                input_.m_MoveX = player_->m_Position.x - enemy_.x;
                input_.m_MoveY = player_->m_Position.y - enemy_.y;
            }
            SteerOffWalls(sim_, input_);
        }
        if (sim_.CountEligibleCorpses() > 0 && player_ != nullptr) {
            input_.m_Raise = true;
            input_.m_Aim = sim_.GetState().m_Corpses.front().m_Position;
            for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
                if (!corpse_.m_Consumed) {
                    input_.m_Aim = corpse_.m_Position;
                    break;
                }
            }
        }
        if (sim_.GetState().m_HasRaised && enemyId_ != 0 && (i_ % 45) == 0) {
            input_.m_Assault = true;
            input_.m_Aim = sim_.FindUnit(enemyId_)->m_Position;
            result_.m_Assaulted = true;
        }
        if (sim_.GetState().m_HasRaised && (i_ % 90) == 15) {
            input_.m_Recall = true;
            result_.m_Recalled = true;
        }
        sim_.Step(input_);
        result_.m_Ticks = i_ + 1;
    }
    result_.m_Phase = sim_.GetState().m_Phase;
    result_.m_Raised = sim_.GetState().m_HasRaised;
    if (sim_.Player() != nullptr) {
        result_.m_Health = sim_.Player()->m_Health;
        result_.m_MaxHealth = sim_.Player()->m_MaxHealth;
    }
    return result_;
}

TEST(KitingAndRaisingBots)
{
    const BotResult kite_ = RunKiteBot();
    const BotResult raise_ = RunRaiseBot();
    CHECK(kite_.m_SawWaveTwo);
    const bool kiteSafeWin_ = kite_.m_Phase == Rn::BattlePhase::Victory &&
                              kite_.m_Health * 10 > kite_.m_MaxHealth * 7;
    CHECK(!kiteSafeWin_);
    CHECK(raise_.m_Phase == Rn::BattlePhase::Victory);
    CHECK(raise_.m_Raised);
    CHECK(raise_.m_Recalled);
    CHECK(raise_.m_Assaulted);
    CHECK(raise_.m_Health > kite_.m_Health);
    CHECK(raise_.m_Ticks < kite_.m_Ticks || kite_.m_Phase != Rn::BattlePhase::Victory);
    std::printf("    kite phase=%d hp=%d/%d ticks=%d\n", static_cast<int>(kite_.m_Phase),
                kite_.m_Health, kite_.m_MaxHealth, kite_.m_Ticks);
    std::printf("    raise phase=%d hp=%d/%d ticks=%d recall=%d assault=%d\n",
                static_cast<int>(raise_.m_Phase), raise_.m_Health, raise_.m_MaxHealth, raise_.m_Ticks,
                raise_.m_Recalled ? 1 : 0, raise_.m_Assaulted ? 1 : 0);
}

TEST(UnknownJsonFieldFails)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0, "surprise": 1
          }]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);
}

TEST(UnresolvedReferenceFails)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [
            {"id": "necromancer", "role": "player", "faction": "player",
             "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
             "attackRange": 0, "attackInterval": 0, "aggroRange": 0},
            {"id": "crown_infantry", "role": "infantry", "faction": "enemy",
             "health": 36, "speed": 105, "radius": 12, "attackDamage": 10,
             "attackRange": 20, "attackInterval": 0.9, "aggroRange": 420,
             "raisesTo": "missing_undead"}
          ]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "crown_infantry", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("unresolved unit reference") != std::string::npos);
}

TEST(UnresolvedSpawnReferenceFails)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [
            {"id": "necromancer", "role": "player", "faction": "player",
             "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
             "attackRange": 0, "attackInterval": 0, "aggroRange": 0},
            {"id": "crown_infantry", "role": "infantry", "faction": "enemy",
             "health": 36, "speed": 105, "radius": 12, "attackDamage": 10,
             "attackRange": 20, "attackInterval": 0.9, "aggroRange": 420,
             "raisesTo": "undead_infantry"},
            {"id": "undead_infantry", "role": "infantry", "faction": "ally",
             "health": 20, "speed": 105, "radius": 12, "attackDamage": 6,
             "attackRange": 20, "attackInterval": 0.95, "aggroRange": 220}
          ]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "missing_soldier", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("unresolved unit reference") != std::string::npos);
}

TEST(DuplicateJsonKeyFails)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "id": "other", "role": "player", "faction": "player",
            "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0
          }]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("duplicate key") != std::string::npos);
}

TEST(InvalidNumericDataFails)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 100, "speed": 0, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0
          }]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("positive") != std::string::npos);
}

TEST(PostVictoryRaiseCooldownDecreases)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    sim_.DebugDamage(FirstEnemy(sim_), 100);
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    CHECK(RaiseOne(sim_, corpse_) != 0);
    for (int i_ = 0; i_ < 2000 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                sim_.DebugDamage(unit_.m_Id, 100);
        }
        sim_.Step({});
    }
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Victory);
    Rn::Vec2 leftover_{};
    for (const Rn::Corpse& corpseLeft_ : sim_.GetState().m_Corpses) {
        if (!corpseLeft_.m_Consumed)
            leftover_ = corpseLeft_.m_Position;
    }
    sim_.DebugSetPlayerPosition({leftover_.x - 20.0f, leftover_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = leftover_;
    sim_.Step(raise_);
    const i32 cooldown_ = sim_.GetState().m_RaiseCooldown;
    CHECK(cooldown_ > 0);
    sim_.Step({});
    CHECK_EQ(sim_.GetState().m_RaiseCooldown, cooldown_ - 1);
}

TEST(AssaultMovesAllyTowardEmptyPoint)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 corpseEnemy_ = sim_.DebugSpawn("crown_infantry", {340.0f, 360.0f});
    sim_.DebugDamage(corpseEnemy_, 100);
    const u32 allyId_ = RaiseOne(sim_, {340.0f, 360.0f});
    CHECK(allyId_ != 0);
    sim_.DebugSetUnitPosition(allyId_, {340.0f, 360.0f});
    const f32 startX_ = sim_.FindUnit(allyId_)->m_Position.x;
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {700.0f, 360.0f};
    sim_.Step(assault_);
    StepN(sim_, 25);
    CHECK(sim_.FindUnit(allyId_)->m_Position.x > startX_ + 10.0f);
}

u32 RaiseReadyAlly(Rn::Sim& sim, const Rn::Vec2& player, const Rn::Vec2& corpse)
{
    sim.DebugSetPlayerPosition(player);
    const u32 corpseEnemy_ = sim.DebugSpawn("crown_infantry", corpse);
    sim.DebugDamage(corpseEnemy_, 100);
    return RaiseOne(sim, corpse);
}

TEST(CustomOrderDistancesChangeBehavior)
{
    std::string error_;

    Rn::Catalog followCatalog_ = LoadOrDie();
    followCatalog_.m_Combat.m_Orders.m_RecallFollow = 80.0f;
    Rn::Sim follow_;
    CHECK(follow_.Start(followCatalog_, error_));
    const u32 followAlly_ = RaiseReadyAlly(follow_, {300.0f, 360.0f}, {340.0f, 360.0f});
    CHECK(followAlly_ != 0);
    follow_.DebugSetPlayerPosition({300.0f, 360.0f});
    follow_.DebugSetUnitPosition(followAlly_, {350.0f, 360.0f});
    const f32 followX_ = follow_.FindUnit(followAlly_)->m_Position.x;
    follow_.Step({});
    // 50 units is outside the default follow radius 36, but inside the custom 80.
    CHECK(follow_.FindUnit(followAlly_)->m_Position.x == followX_);

    Rn::Catalog leashCatalog_ = LoadOrDie();
    leashCatalog_.m_Combat.m_Orders.m_RecallLeash = 60.0f;
    Rn::Sim leash_;
    CHECK(leash_.Start(leashCatalog_, error_));
    const u32 leashAlly_ = RaiseReadyAlly(leash_, {300.0f, 360.0f}, {340.0f, 360.0f});
    CHECK(leashAlly_ != 0);
    const u32 leashEnemy_ = leash_.DebugSpawn("crown_infantry", {390.0f, 360.0f});
    leash_.DebugSetPlayerPosition({300.0f, 360.0f});
    leash_.DebugSetUnitPosition(leashAlly_, {320.0f, 360.0f});
    leash_.DebugSetUnitPosition(leashEnemy_, {390.0f, 360.0f});
    leash_.Step({});
    // Enemy is 90 from the player: inside default leash 140, outside custom 60.
    CHECK(leash_.FindUnit(leashAlly_)->m_TargetId != leashEnemy_);

    Rn::Catalog holdCatalog_ = LoadOrDie();
    holdCatalog_.m_Combat.m_Orders.m_AssaultHold = 100.0f;
    Rn::Sim hold_;
    CHECK(hold_.Start(holdCatalog_, error_));
    const u32 holdAlly_ = RaiseReadyAlly(hold_, {300.0f, 360.0f}, {340.0f, 360.0f});
    CHECK(holdAlly_ != 0);
    hold_.DebugSetUnitPosition(holdAlly_, {430.0f, 360.0f});
    Rn::InputFrame assaultHold_;
    assaultHold_.m_Assault = true;
    assaultHold_.m_Aim = {500.0f, 360.0f};
    hold_.Step(assaultHold_);
    const f32 holdX_ = hold_.FindUnit(holdAlly_)->m_Position.x;
    hold_.Step({});
    // 70 units from the point is outside default hold 48, but inside custom 100.
    CHECK(hold_.FindUnit(holdAlly_)->m_Position.x == holdX_);

    Rn::Catalog engageCatalog_ = LoadOrDie();
    engageCatalog_.m_Combat.m_Orders.m_AssaultEngage = 50.0f;
    Rn::Sim engage_;
    CHECK(engage_.Start(engageCatalog_, error_));
    const u32 engageAlly_ = RaiseReadyAlly(engage_, {300.0f, 360.0f}, {340.0f, 360.0f});
    CHECK(engageAlly_ != 0);
    const u32 engageEnemy_ = engage_.DebugSpawn("crown_infantry", {590.0f, 360.0f});
    engage_.DebugSetUnitPosition(engageAlly_, {400.0f, 360.0f});
    engage_.DebugSetUnitPosition(engageEnemy_, {590.0f, 360.0f});
    Rn::InputFrame assaultEngage_;
    assaultEngage_.m_Assault = true;
    assaultEngage_.m_Aim = {500.0f, 360.0f};
    engage_.Step(assaultEngage_);
    // Enemy is 90 from the assault point: inside default engage 180, outside custom 50.
    CHECK(engage_.FindUnit(engageAlly_)->m_TargetId != engageEnemy_);
}

TEST(WaveCountdownIsContinuous)
{
    Rn::Sim sim_ = Started();
    WaitForEnemy(sim_);
    sim_.DebugDamage(FirstEnemy(sim_), 100);
    sim_.Step({});
    CHECK(!sim_.CurrentWaveSpawned());
    CHECK_EQ(sim_.UpcomingWaveNumber(), 2);

    const i32 delay_ = sim_.GetCatalog().m_Encounter.m_Waves[1].m_DelayTicks;
    const i32 timeout_ = sim_.GetCatalog().m_Encounter.m_Waves[1].m_RaiseTimeoutTicks;
    i32 previous_ = sim_.NextWaveTicks();
    CHECK_EQ(previous_, delay_ + timeout_);

    bool crossedBoundary_ = false;
    for (int i_ = 0; i_ < delay_ + 3; ++i_) {
        sim_.Step({});
        const i32 now_ = sim_.NextWaveTicks();
        CHECK_EQ(now_, previous_ - 1);
        if (previous_ == timeout_ + 1)
            crossedBoundary_ = true;
        previous_ = now_;
    }
    CHECK(crossedBoundary_);
    CHECK(previous_ > timeout_ - 5);

    CHECK(sim_.CountEligibleCorpses() >= 1);
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpse_.x - 20.0f, corpse_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse_;
    const i32 beforeRaise_ = sim_.NextWaveTicks();
    sim_.Step(raise_);
    CHECK(sim_.GetState().m_HasRaised);
    CHECK(sim_.NextWaveTicks() < beforeRaise_);
    CHECK(sim_.NextWaveTicks() <= delay_);
}

TEST(RaiseQueryAndCastRespectSlotCost)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::UnitDef& unit_ : catalog_.m_Units) {
        if (unit_.m_Id == "undead_infantry")
            unit_.m_SlotCost = 2;
    }
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 first_ = sim_.DebugSpawn("crown_infantry", {420.0f, 360.0f});
    sim_.DebugDamage(first_, 100);
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = {420.0f, 360.0f};
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 2);

    StepN(sim_, sim_.GetCatalog().m_Combat.m_Raise.m_CooldownTicks + 1);
    const u32 second_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
    sim_.DebugDamage(second_, 100);
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    CHECK(sim_.QueryRaise({430.0f, 360.0f}) == Rn::RaiseBlock::SlotsFull);
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 2);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 1);
}

TEST(MixedSlotCostRaiseAgreesWithQuery)
{
    Rn::Catalog catalog_ = LoadOrDie();
    Rn::UnitDef heavy_ = *catalog_.FindUnit("undead_infantry");
    heavy_.m_Id = "heavy_undead";
    heavy_.m_SlotCost = 2;
    catalog_.m_Units.push_back(heavy_);
    for (Rn::UnitDef& unit_ : catalog_.m_Units) {
        if (unit_.m_Id == "crown_infantry")
            unit_.m_RaisesTo = "heavy_undead";
    }
    // A second living type that still raises into the cheap undead.
    Rn::UnitDef cheapEnemy_ = *catalog_.FindUnit("crown_infantry");
    cheapEnemy_.m_Id = "cheap_infantry";
    cheapEnemy_.m_RaisesTo = "undead_infantry";
    catalog_.m_Units.push_back(cheapEnemy_);

    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    // Occupy two slots with one heavy ally, leaving one free slot.
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 heavyEnemy_ = sim_.DebugSpawn("crown_infantry", {420.0f, 360.0f});
    sim_.DebugDamage(heavyEnemy_, 100);
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = {420.0f, 360.0f};
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 2);

    StepN(sim_, catalog_.m_Combat.m_Raise.m_CooldownTicks + 1);
    const u32 closeHeavy_ = sim_.DebugSpawn("crown_infantry", {410.0f, 360.0f});
    const u32 farCheap_ = sim_.DebugSpawn("cheap_infantry", {450.0f, 360.0f});
    sim_.DebugDamage(closeHeavy_, 100);
    sim_.DebugDamage(farCheap_, 100);
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    CHECK(sim_.QueryRaise({420.0f, 360.0f}) == Rn::RaiseBlock::None);

    raise_.m_Aim = {420.0f, 360.0f};
    sim_.Step(raise_);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), 2);
    bool cheapConsumed_ = false;
    bool heavyConsumed_ = false;
    for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
        if (corpse_.m_SourceUnit == "cheap_infantry")
            cheapConsumed_ = corpse_.m_Consumed;
        if (corpse_.m_SourceUnit == "crown_infantry" && corpse_.m_Position.x == 410.0f)
            heavyConsumed_ = corpse_.m_Consumed;
    }
    CHECK(cheapConsumed_);
    CHECK(!heavyConsumed_);
}

TEST(IntegerOverflowRejected)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 9999999999, "speed": 120, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0
          }]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("range") != std::string::npos);
}

TEST(OversizedFloatRejected)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 100, "speed": 1000000, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0
          }]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("too large") != std::string::npos);
}

TEST(NegativeIntervalRejected)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": -0.2, "aggroRange": 0
          }]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("negative") != std::string::npos);
}

TEST(OutOfArenaSpawnRejected)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [
            {"id": "necromancer", "role": "player", "faction": "player",
             "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
             "attackRange": 0, "attackInterval": 0, "aggroRange": 0},
            {"id": "crown_infantry", "role": "infantry", "faction": "enemy",
             "health": 36, "speed": 105, "radius": 12, "attackDamage": 10,
             "attackRange": 20, "attackInterval": 0.9, "aggroRange": 420,
             "raisesTo": "undead_infantry"},
            {"id": "undead_infantry", "role": "infantry", "faction": "ally",
             "health": 20, "speed": 105, "radius": 12, "attackDamage": 6,
             "attackRange": 20, "attackInterval": 0.95, "aggroRange": 220}
          ]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "crown_infantry", "x": 140, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("outside the arena") != std::string::npos);
}

TEST(OldBindingFieldRejected)
{
    std::string error_;
    const std::string combat_ = R"({
      "soulBolt": {"damage": 10, "interval": 0.65, "speed": 420, "radius": 5, "range": 300},
      "raise": {"castRange": 240, "radius": 72, "maxPerCast": 3, "cooldown": 1.5, "riseTime": 0.4},
      "player": {"hitInvuln": 0.2},
      "orders": {"recallFollow": 36, "recallLeash": 140, "assaultHold": 48, "assaultEngage": 180},
      "crowd": {"playerPassPush": 1.35, "allySoftPush": 18},
      "arrows": {"rangePadding": 40},
      "carry": {"offsetX": 40, "offsetY": -48, "spacing": 28, "columns": 6},
      "binding": {"startingSlots": 3}
    })";
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0
          }]
        })",
                              combat_, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);
}

void CheckRoleStats(const Rn::UnitDef* unit, i32 health, i32 damage, f32 interval, f32 speed,
                    f32 range)
{
    CHECK(unit != nullptr);
    if (unit == nullptr)
        return;
    CHECK_EQ(unit->m_Health, health);
    CHECK_EQ(unit->m_AttackDamage, damage);
    CHECK_EQ(unit->m_AttackIntervalTicks, Rn::SecondsToTicks(interval));
    CHECK_EQ(unit->m_Speed, speed);
    CHECK_EQ(unit->m_AttackRange, range);
    CHECK_EQ(unit->m_SlotCost, 1);
}

TEST(RoleStatsLoadFromData)
{
    const Rn::Catalog catalog_ = LoadOrDie();
    CheckRoleStats(catalog_.FindUnit("crown_infantry"), 36, 10, 0.90f, 105.0f, 20.0f);
    CheckRoleStats(catalog_.FindUnit("undead_infantry"), 20, 6, 0.95f, 105.0f, 20.0f);
    CheckRoleStats(catalog_.FindUnit("crown_archer"), 24, 8, 1.40f, 95.0f, 220.0f);
    CheckRoleStats(catalog_.FindUnit("undead_archer"), 14, 4, 1.40f, 95.0f, 200.0f);
    CheckRoleStats(catalog_.FindUnit("crown_shieldbearer"), 64, 8, 1.15f, 85.0f, 20.0f);
    CheckRoleStats(catalog_.FindUnit("undead_shieldbearer"), 36, 4, 1.15f, 85.0f, 20.0f);
    const Rn::UnitDef* crownArcher_ = catalog_.FindUnit("crown_archer");
    const Rn::UnitDef* undeadArcher_ = catalog_.FindUnit("undead_archer");
    CHECK(crownArcher_ != nullptr && undeadArcher_ != nullptr);
    CHECK_EQ(crownArcher_->m_ProjectileSpeed, 320.0f);
    CHECK_EQ(undeadArcher_->m_ProjectileSpeed, 320.0f);
    CHECK(crownArcher_->m_WindupTicks > 0);
    CHECK_EQ(catalog_.m_Encounters.size(), static_cast<Rn::usize>(3));
    CHECK_EQ(catalog_.m_Encounters[0].m_BindingSlots, 3);
    CHECK_EQ(catalog_.m_Encounters[1].m_BindingSlots, 5);
    CHECK_EQ(catalog_.m_Encounters[2].m_BindingSlots, 7);
}

u32 RaiseRole(Rn::Sim& sim, const char* livingId, const Rn::Vec2& corpse)
{
    sim.DebugSetPlayerPosition({corpse.x - 30.0f, corpse.y});
    const u32 enemy_ = sim.DebugSpawn(livingId, corpse);
    sim.DebugDamage(enemy_, 1000);
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse;
    sim.Step(raise_);
    StepN(sim, sim.GetCatalog().m_Combat.m_Raise.m_RiseTicks + 1);
    u32 newest_ = 0;
    for (const Rn::Unit& unit_ : sim.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
            newest_ = unit_.m_Id;
    }
    return newest_;
}

TEST(RaiseMappingPerRole)
{
    Rn::Sim infantry_ = Started();
    const u32 infAlly_ = RaiseRole(infantry_, "crown_infantry", {400.0f, 360.0f});
    CHECK(infAlly_ != 0);
    CHECK(infantry_.FindUnit(infAlly_)->m_Role == Rn::UnitRole::Infantry);
    CHECK(infantry_.FindUnit(infAlly_)->m_DefId == "undead_infantry");
    CHECK_EQ(infantry_.FindUnit(infAlly_)->m_SlotCost, 1);

    Rn::Sim archer_ = Started();
    const u32 arcAlly_ = RaiseRole(archer_, "crown_archer", {400.0f, 360.0f});
    CHECK(arcAlly_ != 0);
    CHECK(archer_.FindUnit(arcAlly_)->m_Role == Rn::UnitRole::Archer);
    CHECK(archer_.FindUnit(arcAlly_)->m_DefId == "undead_archer");
    CHECK_EQ(archer_.GetState().m_BindingUsed, 1);

    Rn::Sim shield_ = Started();
    const u32 shdAlly_ = RaiseRole(shield_, "crown_shieldbearer", {400.0f, 360.0f});
    CHECK(shdAlly_ != 0);
    CHECK(shield_.FindUnit(shdAlly_)->m_Role == Rn::UnitRole::Shieldbearer);
    CHECK(shield_.FindUnit(shdAlly_)->m_DefId == "undead_shieldbearer");
}

TEST(ArcherRangeWindupAndRepositionHysteresis)
{
    Rn::Sim range_ = Started();
    range_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 archerId_ = range_.DebugSpawn("crown_archer", {400.0f, 360.0f});
    range_.DebugSetUnitPosition(archerId_, {400.0f, 360.0f});
    range_.DebugSetPlayerPosition({700.0f, 360.0f});
    range_.Step({});
    CHECK(range_.GetState().m_Projectiles.empty());

    Rn::Sim windup_ = Started();
    windup_.DebugSetPlayerPosition({200.0f, 80.0f});
    const u32 shooter_ = windup_.DebugSpawn("crown_archer", {400.0f, 360.0f});
    windup_.DebugSetUnitPosition(shooter_, {400.0f, 360.0f});
    windup_.DebugSetPlayerPosition({540.0f, 360.0f});
    bool sawWindup_ = false;
    bool fired_ = false;
    for (int i_ = 0; i_ < 40; ++i_) {
        windup_.DebugSetUnitPosition(shooter_, {400.0f, 360.0f});
        windup_.DebugSetPlayerPosition({540.0f, 360.0f});
        windup_.Step({});
        if (windup_.FindUnit(shooter_)->m_State == Rn::UnitState::Windup)
            sawWindup_ = true;
        if (!windup_.GetState().m_Projectiles.empty()) {
            fired_ = true;
            break;
        }
    }
    CHECK(sawWindup_);
    CHECK(fired_);
    CHECK(windup_.GetState().m_Projectiles.front().m_Kind == Rn::ProjectileKind::Arrow);

    Rn::Sim kite_ = Started();
    kite_.DebugSetPlayerPosition({200.0f, 80.0f});
    const u32 kiter_ = kite_.DebugSpawn("crown_archer", {400.0f, 360.0f});
    i32 flips_ = 0;
    f32 lastDx_ = 0.0f;
    for (int i_ = 0; i_ < 90; ++i_) {
        kite_.DebugSetPlayerPosition({430.0f, 360.0f});
        const f32 beforeX_ = kite_.FindUnit(kiter_)->m_Position.x;
        kite_.Step({});
        const f32 dx_ = kite_.FindUnit(kiter_)->m_Position.x - beforeX_;
        if (i_ > 8 && lastDx_ * dx_ < 0.0f && std::fabs(dx_) > 0.2f && std::fabs(lastDx_) > 0.2f)
            ++flips_;
        if (std::fabs(dx_) > 0.2f)
            lastDx_ = dx_;
    }
    CHECK(flips_ <= 4);
}

TEST(ArrowInterceptionAndNoFriendlyFire)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({500.0f, 360.0f});
    const u32 allyId_ = RaiseRole(sim_, "crown_infantry", {420.0f, 360.0f});
    CHECK(allyId_ != 0);
    sim_.DebugSetUnitPosition(allyId_, {450.0f, 360.0f});
    sim_.DebugSetPlayerPosition({500.0f, 360.0f});
    const i32 allyHp_ = sim_.FindUnit(allyId_)->m_Health;
    const i32 playerHp_ = sim_.Player()->m_Health;
    sim_.DebugSetArrow({400.0f, 360.0f}, {320.0f, 0.0f}, 240.0f, Rn::Faction::Enemy, 8);
    for (int i_ = 0; i_ < 20 && sim_.FindUnit(allyId_)->m_Health == allyHp_; ++i_) {
        sim_.DebugSetUnitPosition(allyId_, {450.0f, 360.0f});
        sim_.DebugSetPlayerPosition({500.0f, 360.0f});
        sim_.Step({});
    }
    CHECK(sim_.FindUnit(allyId_)->m_Health < allyHp_);
    CHECK_EQ(sim_.Player()->m_Health, playerHp_);

    Rn::Sim friendly_ = Started();
    friendly_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 blocker_ = RaiseRole(friendly_, "crown_infantry", {340.0f, 360.0f});
    CHECK(blocker_ != 0);
    friendly_.DebugSetUnitPosition(blocker_, {380.0f, 360.0f});
    const u32 enemy_ = friendly_.DebugSpawn("crown_infantry", {460.0f, 360.0f});
    friendly_.DebugSetUnitPosition(enemy_, {460.0f, 360.0f});
    const i32 blockerHp_ = friendly_.FindUnit(blocker_)->m_Health;
    const i32 enemyHp_ = friendly_.FindUnit(enemy_)->m_Health;
    friendly_.DebugSetArrow({340.0f, 360.0f}, {320.0f, 0.0f}, 240.0f, Rn::Faction::Ally, 4);
    for (int i_ = 0; i_ < 20 && friendly_.FindUnit(enemy_)->m_Health == enemyHp_; ++i_) {
        friendly_.DebugSetUnitPosition(blocker_, {380.0f, 360.0f});
        friendly_.DebugSetUnitPosition(enemy_, {460.0f, 360.0f});
        friendly_.Step({});
    }
    CHECK_EQ(friendly_.FindUnit(blocker_)->m_Health, blockerHp_);
    CHECK(friendly_.FindUnit(enemy_)->m_Health < enemyHp_);
}

TEST(RecallLeashForArchers)
{
    Rn::Sim sim_ = Started();
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 allyId_ = RaiseRole(sim_, "crown_archer", {330.0f, 360.0f});
    CHECK(allyId_ != 0);
    const u32 enemyId_ = sim_.DebugSpawn("crown_infantry", {620.0f, 360.0f});
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    sim_.DebugSetUnitPosition(allyId_, {320.0f, 360.0f});
    sim_.DebugSetUnitPosition(enemyId_, {620.0f, 360.0f});
    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    sim_.Step(recall_);
    const f32 startX_ = sim_.FindUnit(allyId_)->m_Position.x;
    for (int i_ = 0; i_ < 40; ++i_) {
        sim_.DebugSetPlayerPosition({300.0f, 360.0f});
        sim_.DebugSetUnitPosition(enemyId_, {620.0f, 360.0f});
        sim_.Step({});
    }
    CHECK(sim_.FindUnit(allyId_)->m_Position.x < startX_ + 30.0f);
    CHECK(Rn::Distance(sim_.FindUnit(allyId_)->m_Position, sim_.Player()->m_Position) <=
          sim_.GetCatalog().m_Combat.m_Orders.m_RecallLeash + 8.0f);

    sim_.DebugSetUnitPosition(allyId_, {320.0f, 360.0f});
    sim_.DebugSetUnitPosition(enemyId_, {430.0f, 360.0f});
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    bool shot_ = false;
    for (int i_ = 0; i_ < 50; ++i_) {
        sim_.DebugSetPlayerPosition({300.0f, 360.0f});
        sim_.DebugSetUnitPosition(allyId_, {320.0f, 360.0f});
        sim_.DebugSetUnitPosition(enemyId_, {430.0f, 360.0f});
        sim_.Step({});
        if (!sim_.GetState().m_Projectiles.empty()) {
            shot_ = true;
            break;
        }
    }
    CHECK(shot_);
}

TEST(AssaultGathering)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({240.0f, 360.0f});
    const u32 a_ = RaiseRole(sim_, "crown_infantry", {260.0f, 340.0f});
    StepN(sim_, sim_.GetCatalog().m_Combat.m_Raise.m_CooldownTicks + 1);
    const u32 b_ = RaiseRole(sim_, "crown_shieldbearer", {260.0f, 380.0f});
    CHECK(a_ != 0);
    CHECK(b_ != 0);
    sim_.DebugSetUnitPosition(a_, {260.0f, 340.0f});
    sim_.DebugSetUnitPosition(b_, {260.0f, 380.0f});
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {700.0f, 360.0f};
    sim_.Step(assault_);
    StepN(sim_, 420);
    CHECK(Rn::Distance(sim_.FindUnit(a_)->m_Position, {700.0f, 360.0f}) < 90.0f);
    CHECK(Rn::Distance(sim_.FindUnit(b_)->m_Position, {700.0f, 360.0f}) < 90.0f);
}

TEST(PlayerNotTrappedByCrowdedArmy)
{
    Rn::Catalog catalog_ = LoadOrDie();
    catalog_.m_Encounter.m_BindingSlots = 18;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({640.0f, 360.0f});
    for (int i_ = 0; i_ < 18; ++i_) {
        const f32 angle_ = static_cast<f32>(i_) * 0.34906585f;
        sim_.DebugSpawn("undead_infantry",
                        {640.0f + std::cos(angle_) * 18.0f, 360.0f + std::sin(angle_) * 18.0f});
    }
    const f32 startX_ = sim_.Player()->m_Position.x;
    Rn::InputFrame move_;
    move_.m_MoveX = 1.0f;
    StepN(sim_, 60, move_);
    CHECK(sim_.Player()->m_Position.x > startX_ + 50.0f);
}

void WinCurrent(Rn::Sim& sim)
{
    for (int i_ = 0; i_ < 2400 && sim.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        std::vector<u32> enemies_;
        for (const Rn::Unit& unit_ : sim.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                enemies_.push_back(unit_.m_Id);
        }
        for (u32 id_ : enemies_)
            sim.DebugDamage(id_, 1000);
        sim.Step({});
    }
}

TEST(VictoryHudShowsCompletedWaves)
{
    Rn::Sim sim_ = Started();
    WinCurrent(sim_);
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Victory);
    CHECK(sim_.WavesComplete());
    CHECK_EQ(sim_.DisplayedWaveNumber(), sim_.WaveCount());
    CHECK_EQ(sim_.WaveCount(), 2);
}

TEST(CarryOverIdentityHealCapacityAndNoDuplicates)
{
    Rn::Catalog catalog_ = LoadOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rn::Sim& sim_ = campaign_.GetSim();
    const u32 kept_ = RaiseRole(sim_, "crown_infantry", {400.0f, 360.0f});
    CHECK(kept_ != 0);
    const u32 keptIdentity_ = sim_.FindUnit(kept_)->m_Identity;
    StepN(sim_, catalog_.m_Combat.m_Raise.m_CooldownTicks + 1);
    const u32 lost_ = RaiseRole(sim_, "crown_archer", {430.0f, 360.0f});
    CHECK(lost_ != 0);
    const u32 lostIdentity_ = sim_.FindUnit(lost_)->m_Identity;
    sim_.DebugDamage(lost_, 1000);
    sim_.DebugDamage(sim_.Player()->m_Id, 20);
    sim_.DebugDamage(kept_, 5);
    WinCurrent(sim_);
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Victory);

    std::vector<Rn::RosterMember> before_ = sim_.LivingBoundRoster();
    CHECK(!before_.empty());
    Rn::InputFrame cont_;
    cont_.m_Continue = true;
    campaign_.Step(cont_);
    CHECK_EQ(campaign_.EncounterIndex(), 1);
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingMax, 5);
    CHECK(campaign_.GetSim().GetState().m_Order == Rn::OrderKind::Recall);
    CHECK(!campaign_.GetSim().GetState().m_HasAssaultPoint);
    CHECK(campaign_.GetSim().GetState().m_Projectiles.empty());
    CHECK_EQ(campaign_.GetSim().CountEligibleCorpses(), 0);
    CHECK_EQ(campaign_.GetSim().Player()->m_Health, campaign_.GetSim().Player()->m_MaxHealth);
    CHECK_EQ(campaign_.GetSim().CountLiving(Rn::Faction::Ally), static_cast<i32>(before_.size()));
    bool sawKept_ = false;
    bool sawLost_ = false;
    for (const Rn::Unit& unit_ : campaign_.GetSim().GetState().m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Ally)
            continue;
        CHECK_EQ(unit_.m_Health, unit_.m_MaxHealth);
        if (unit_.m_Identity == keptIdentity_)
            sawKept_ = true;
        if (unit_.m_Identity == lostIdentity_)
            sawLost_ = true;
        CHECK(Rn::Distance(unit_.m_Position, campaign_.GetSim().Player()->m_Position) < 120.0f);
        CHECK(unit_.m_Position.x > 40.0f);
        CHECK(unit_.m_Position.y > 40.0f);
    }
    CHECK(sawKept_);
    CHECK(!sawLost_);
}

TEST(CarryOverPreservesArcherAndShieldbearerRoles)
{
    Rn::Catalog catalog_ = LoadOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rn::Sim& sim_ = campaign_.GetSim();
    const u32 archer_ = RaiseRole(sim_, "crown_archer", {400.0f, 340.0f});
    CHECK(archer_ != 0);
    const u32 archerIdentity_ = sim_.FindUnit(archer_)->m_Identity;
    StepN(sim_, catalog_.m_Combat.m_Raise.m_CooldownTicks + 1);
    const u32 shield_ = RaiseRole(sim_, "crown_shieldbearer", {400.0f, 380.0f});
    CHECK(shield_ != 0);
    const u32 shieldIdentity_ = sim_.FindUnit(shield_)->m_Identity;
    WinCurrent(sim_);
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Victory);

    Rn::InputFrame cont_;
    cont_.m_Continue = true;
    campaign_.Step(cont_);
    CHECK_EQ(campaign_.EncounterIndex(), 1);
    const Rn::Unit* player_ = campaign_.GetSim().Player();
    CHECK(player_ != nullptr);
    bool sawArcher_ = false;
    bool sawShield_ = false;
    for (const Rn::Unit& unit_ : campaign_.GetSim().GetState().m_Units) {
        if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Ally)
            continue;
        CHECK(Rn::Distance(unit_.m_Position, player_->m_Position) < 120.0f);
        CHECK(Rn::Distance(unit_.m_Position, {0.0f, 0.0f}) > 80.0f);
        if (unit_.m_Identity == archerIdentity_) {
            sawArcher_ = true;
            CHECK(unit_.m_Role == Rn::UnitRole::Archer);
            CHECK(unit_.m_DefId == "undead_archer");
        }
        if (unit_.m_Identity == shieldIdentity_) {
            sawShield_ = true;
            CHECK(unit_.m_Role == Rn::UnitRole::Shieldbearer);
            CHECK(unit_.m_DefId == "undead_shieldbearer");
        }
    }
    CHECK(sawArcher_);
    CHECK(sawShield_);
}

TEST(RetrySnapshotDropsFarming)
{
    Rn::Catalog catalog_ = LoadOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    WinCurrent(campaign_.GetSim());
    Rn::InputFrame cont_;
    cont_.m_Continue = true;
    campaign_.Step(cont_);
    CHECK_EQ(campaign_.EncounterIndex(), 1);
    const std::vector<Rn::RosterMember> entry_ = campaign_.EntryRoster();
    const Rn::u64 startHash_ = campaign_.GetSim().Hash();
    const i32 startSlots_ = campaign_.GetSim().GetState().m_BindingUsed;
    RaiseRole(campaign_.GetSim(), "crown_infantry", {400.0f, 360.0f});
    CHECK(campaign_.GetSim().GetState().m_BindingUsed >= startSlots_);
    campaign_.GetSim().DebugDamage(campaign_.GetSim().Player()->m_Id, 1000);
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Defeat);
    Rn::InputFrame retry_;
    retry_.m_Retry = true;
    campaign_.Step(retry_);
    CHECK_EQ(campaign_.EncounterIndex(), 1);
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Playing);
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingUsed, startSlots_);
    CHECK_EQ(campaign_.GetSim().LivingBoundRoster().size(), entry_.size());
    CHECK_EQ(campaign_.GetSim().Hash(), startHash_);
}

TEST(RetryRestoresNonEmptyCarriedRoster)
{
    Rn::Catalog catalog_ = LoadOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    const u32 first_ = RaiseRole(campaign_.GetSim(), "crown_infantry", {400.0f, 340.0f});
    CHECK(first_ != 0);
    StepN(campaign_.GetSim(), catalog_.m_Combat.m_Raise.m_CooldownTicks + 1);
    const u32 second_ = RaiseRole(campaign_.GetSim(), "crown_archer", {400.0f, 380.0f});
    CHECK(second_ != 0);
    WinCurrent(campaign_.GetSim());
    Rn::InputFrame cont_;
    cont_.m_Continue = true;
    campaign_.Step(cont_);
    CHECK_EQ(campaign_.EncounterIndex(), 1);
    CHECK(campaign_.GetSim().CountLiving(Rn::Faction::Ally) >= 2);

    struct EntryAlly {
        u32 m_Identity = 0;
        Rn::UnitRole m_Role = Rn::UnitRole::Infantry;
        i32 m_Health = 0;
        std::string m_DefId;
    };
    std::vector<EntryAlly> entry_;
    for (const Rn::Unit& unit_ : campaign_.GetSim().GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
            entry_.push_back({unit_.m_Identity, unit_.m_Role, unit_.m_Health, unit_.m_DefId});
    }
    const i32 startSlots_ = campaign_.GetSim().GetState().m_BindingUsed;
    CHECK(entry_.size() >= 2);

    RaiseRole(campaign_.GetSim(), "crown_infantry", {420.0f, 360.0f});
    u32 victim_ = 0;
    for (const Rn::Unit& unit_ : campaign_.GetSim().GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally) {
            victim_ = unit_.m_Id;
            break;
        }
    }
    CHECK(victim_ != 0);
    campaign_.GetSim().DebugDamage(victim_, 1000);
    campaign_.GetSim().DebugDamage(campaign_.GetSim().Player()->m_Id, 1000);
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Defeat);

    Rn::InputFrame retry_;
    retry_.m_Retry = true;
    campaign_.Step(retry_);
    CHECK_EQ(campaign_.EncounterIndex(), 1);
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Playing);
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingUsed, startSlots_);
    CHECK_EQ(campaign_.GetSim().CountLiving(Rn::Faction::Ally), static_cast<i32>(entry_.size()));
    for (const EntryAlly& expected_ : entry_) {
        bool found_ = false;
        for (const Rn::Unit& unit_ : campaign_.GetSim().GetState().m_Units) {
            if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Ally)
                continue;
            if (unit_.m_Identity != expected_.m_Identity)
                continue;
            found_ = true;
            CHECK(unit_.m_Role == expected_.m_Role);
            CHECK_EQ(unit_.m_Health, expected_.m_Health);
            CHECK(unit_.m_DefId == expected_.m_DefId);
        }
        CHECK(found_);
    }
}

TEST(CampaignSequenceDeterminism)
{
    auto run_ = []() {
        Rn::Catalog catalog_ = LoadOrDie();
        Rn::Campaign campaign_;
        std::string error_;
        CHECK(campaign_.Start(catalog_, error_));
        std::vector<Rn::u64> hashes_;
        for (int encounter_ = 0; encounter_ < 3; ++encounter_) {
            WinCurrent(campaign_.GetSim());
            hashes_.push_back(campaign_.GetSim().Hash());
            if (encounter_ < 2) {
                Rn::InputFrame cont_;
                cont_.m_Continue = true;
                campaign_.Step(cont_);
            }
        }
        return hashes_;
    };
    const std::vector<Rn::u64> a_ = run_();
    const std::vector<Rn::u64> b_ = run_();
    CHECK_EQ(a_.size(), static_cast<Rn::usize>(3));
    CHECK_EQ(a_[0], b_[0]);
    CHECK_EQ(a_[1], b_[1]);
    CHECK_EQ(a_[2], b_[2]);
}

TEST(EighteenAllyPerformanceSmoke)
{
    Rn::Catalog catalog_ = LoadOrDie();
    catalog_.m_Encounter.m_BindingSlots = 18;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    for (int i_ = 0; i_ < 18; ++i_) {
        sim_.DebugSpawn("undead_infantry", {430.0f + static_cast<f32>(i_ % 6) * 22.0f,
                                            300.0f + static_cast<f32>(i_ / 6) * 22.0f});
    }
    for (int i_ = 0; i_ < 4; ++i_)
        sim_.DebugSpawn("crown_infantry", {900.0f, 200.0f + static_cast<f32>(i_) * 30.0f});
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {900.0f, 320.0f};
    sim_.Step(assault_);
    i32 startEnemyHp_ = 0;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
            startEnemyHp_ += unit_.m_Health;
    }
    CHECK(startEnemyHp_ > 0);
    bool fought_ = false;
    for (int i_ = 0; i_ < 1800 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        sim_.Step({});
        i32 enemyHp_ = 0;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                enemyHp_ += unit_.m_Health;
        }
        if (enemyHp_ < startEnemyHp_ || sim_.CountLiving(Rn::Faction::Enemy) < 4)
            fought_ = true;
        if (sim_.CountLiving(Rn::Faction::Enemy) == 0 && sim_.CurrentWaveSpawned() == false &&
            sim_.GetState().m_WaveIndex > 0)
            break;
    }
    CHECK(fought_);
    CHECK(sim_.CountLiving(Rn::Faction::Ally) > 0);
    CHECK(sim_.GetState().m_Tick > 60);
}

TEST(RangedFieldsRejectedOnNonArchers)
{
    std::string error_;
    const bool ok_ = LoadTemp(R"({
          "units": [{
            "id": "necromancer", "role": "player", "faction": "player",
            "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
            "attackRange": 0, "attackInterval": 0, "aggroRange": 0, "windup": 0.2
          }]
        })",
                              kCombatJson, R"({
          "id": "t", "arena": {"width": 100, "height": 100},
          "player": {"unit": "necromancer", "x": 10, "y": 10},
          "bindingSlots": 3,
          "waves": [{"delay": 0.1, "spawns": [{"unit": "necromancer", "x": 20, "y": 20}]}]
        })",
                              error_);
    CHECK(!ok_);
    CHECK(error_.find("ranged fields") != std::string::npos);
}

TEST(ArcherDamageMaxRangeRepositionAndNoMelee)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Sim damage_;
    std::string error_;
    CHECK(damage_.Start(catalog_, error_));
    const u32 shooter_ = damage_.DebugSpawn("crown_archer", {400.0f, 360.0f});
    damage_.DebugSetUnitPosition(shooter_, {400.0f, 360.0f});
    damage_.DebugSetPlayerPosition({540.0f, 360.0f});
    const i32 hpBefore_ = damage_.Player()->m_Health;
    bool hit_ = false;
    for (int i_ = 0; i_ < 80; ++i_) {
        damage_.DebugSetUnitPosition(shooter_, {400.0f, 360.0f});
        damage_.DebugSetPlayerPosition({540.0f, 360.0f});
        damage_.Step({});
        if (damage_.Player()->m_Health < hpBefore_) {
            hit_ = true;
            break;
        }
    }
    CHECK(hit_);
    CHECK_EQ(damage_.Player()->m_Health, hpBefore_ - 8);

    Rn::Sim range_ = Started();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    CHECK(range_.Start(catalog_, error_));
    const u32 ranger_ = range_.DebugSpawn("crown_archer", {300.0f, 360.0f});
    const f32 maxDist_ = 220.0f + range_.Player()->m_Radius;
    range_.DebugSetUnitPosition(ranger_, {300.0f, 360.0f});
    range_.DebugSetPlayerPosition({300.0f + maxDist_ - 1.0f, 360.0f});
    const i32 rangeHp_ = range_.Player()->m_Health;
    bool rangeHit_ = false;
    f32 firedRange_ = 0.0f;
    for (int i_ = 0; i_ < 120; ++i_) {
        range_.DebugSetUnitPosition(ranger_, {300.0f, 360.0f});
        range_.DebugSetPlayerPosition({300.0f + maxDist_ - 1.0f, 360.0f});
        range_.Step({});
        if (firedRange_ == 0.0f && !range_.GetState().m_Projectiles.empty())
            firedRange_ = range_.GetState().m_Projectiles.front().m_RemainingRange;
        if (range_.Player()->m_Health < rangeHp_) {
            rangeHit_ = true;
            break;
        }
    }
    CHECK(rangeHit_);
    CHECK(firedRange_ > 220.0f);
    CHECK(firedRange_ <= 220.0f + catalog_.m_Combat.m_Arrows.m_RangePadding + 1.0f);

    Rn::Sim kite_;
    CHECK(kite_.Start(catalog_, error_));
    const u32 kiter_ = kite_.DebugSpawn("crown_archer", {400.0f, 360.0f});
    kite_.DebugSetUnitPosition(kiter_, {400.0f, 360.0f});
    kite_.DebugSetPlayerPosition({440.0f, 360.0f});
    kite_.Step({});
    CHECK(kite_.FindUnit(kiter_)->m_State == Rn::UnitState::Reposition);
    CHECK(kite_.FindUnit(kiter_)->m_Repositioning);
    const f32 afterKiteX_ = kite_.FindUnit(kiter_)->m_Position.x;
    CHECK(afterKiteX_ < 400.0f);

    kite_.DebugSetUnitPosition(kiter_, {400.0f, 360.0f});
    kite_.DebugSetPlayerPosition({480.0f, 360.0f});
    kite_.Step({});
    CHECK(kite_.FindUnit(kiter_)->m_Repositioning);
    CHECK(kite_.FindUnit(kiter_)->m_State == Rn::UnitState::Reposition);

    Rn::Sim melee_;
    CHECK(melee_.Start(catalog_, error_));
    const u32 close_ = melee_.DebugSpawn("crown_archer", {412.0f, 360.0f});
    melee_.DebugSetPlayerPosition({400.0f, 360.0f});
    melee_.DebugSetUnitPosition(close_, {412.0f, 360.0f});
    const i32 meleeHp_ = melee_.Player()->m_Health;
    for (int i_ = 0; i_ < 6; ++i_) {
        melee_.DebugSetPlayerPosition({400.0f, 360.0f});
        melee_.DebugSetUnitPosition(close_, {412.0f, 360.0f});
        melee_.Step({});
    }
    CHECK_EQ(melee_.Player()->m_Health, meleeHp_);
}

TEST(RecallArcherDoesNotChaseAndRespectsLeash)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 allyId_ = RaiseRole(sim_, "crown_archer", {330.0f, 360.0f});
    CHECK(allyId_ != 0);
    const u32 enemyId_ = sim_.DebugSpawn("crown_infantry", {560.0f, 360.0f});
    sim_.DebugSetPlayerPosition({300.0f, 360.0f});
    sim_.DebugSetUnitPosition(allyId_, {320.0f, 360.0f});
    sim_.DebugSetUnitPosition(enemyId_, {560.0f, 360.0f});
    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    sim_.Step(recall_);
    for (int i_ = 0; i_ < 50; ++i_) {
        sim_.DebugSetPlayerPosition({300.0f, 360.0f});
        sim_.DebugSetUnitPosition(enemyId_, {560.0f, 360.0f});
        sim_.Step({});
    }
    CHECK(sim_.FindUnit(allyId_)->m_Position.x < 360.0f);
    CHECK(Rn::Distance(sim_.FindUnit(allyId_)->m_Position, sim_.Player()->m_Position) <=
          catalog_.m_Combat.m_Orders.m_RecallLeash + 4.0f);

    sim_.DebugSetUnitPosition(allyId_, {520.0f, 360.0f});
    sim_.DebugSetUnitPosition(enemyId_, {560.0f, 360.0f});
    const f32 outsideX_ = sim_.FindUnit(allyId_)->m_Position.x;
    for (int i_ = 0; i_ < 30; ++i_) {
        sim_.DebugSetPlayerPosition({300.0f, 360.0f});
        sim_.DebugSetUnitPosition(enemyId_, {560.0f, 360.0f});
        sim_.Step({});
    }
    CHECK(sim_.FindUnit(allyId_)->m_Position.x < outsideX_ - 10.0f);
}

TEST(CrowdPassPushAndSoftPushMoveAllies)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Catalog passCatalog_ = catalog_;
    passCatalog_.m_Combat.m_Crowd.m_AllySoftPush = 0.0f;
    Rn::Sim pass_;
    std::string error_;
    CHECK(pass_.Start(passCatalog_, error_));
    pass_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 overlap_ = pass_.DebugSpawn("undead_infantry", {200.0f, 200.0f});
    pass_.DebugSetUnitPosition(overlap_, {204.0f, 200.0f});
    pass_.Step({});
    const f32 sep_ = Rn::Distance(pass_.Player()->m_Position, pass_.FindUnit(overlap_)->m_Position);
    CHECK(sep_ > pass_.Player()->m_Radius + pass_.FindUnit(overlap_)->m_Radius + 2.0f);

    Rn::Sim soft_;
    CHECK(soft_.Start(catalog_, error_));
    soft_.DebugSetPlayerPosition({300.0f, 300.0f});
    const u32 near_ = soft_.DebugSpawn("undead_infantry", {327.0f, 300.0f});
    soft_.DebugSetUnitPosition(near_, {327.0f, 300.0f});
    const f32 before_ = Rn::Distance(soft_.Player()->m_Position, soft_.FindUnit(near_)->m_Position);
    CHECK(before_ > soft_.Player()->m_Radius + soft_.FindUnit(near_)->m_Radius);
    CHECK(before_ < soft_.Player()->m_Radius + catalog_.m_Combat.m_Crowd.m_AllySoftPush);
    soft_.Step({});
    const f32 after_ = Rn::Distance(soft_.Player()->m_Position, soft_.FindUnit(near_)->m_Position);
    CHECK(after_ > before_ + 0.2f);

    Rn::Catalog noPass_ = catalog_;
    noPass_.m_Combat.m_Crowd.m_PlayerPassPush = 0.0f;
    noPass_.m_Combat.m_Crowd.m_AllySoftPush = 0.0f;
    Rn::Sim stuck_;
    CHECK(stuck_.Start(noPass_, error_));
    stuck_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 stuckAlly_ = stuck_.DebugSpawn("undead_infantry", {204.0f, 200.0f});
    stuck_.DebugSetUnitPosition(stuckAlly_, {204.0f, 200.0f});
    stuck_.Step({});
    const f32 stuckSep_ =
        Rn::Distance(stuck_.Player()->m_Position, stuck_.FindUnit(stuckAlly_)->m_Position);
    CHECK(stuckSep_ < stuck_.Player()->m_Radius + stuck_.FindUnit(stuckAlly_)->m_Radius + 2.0f);

    Rn::Catalog noSoft_ = catalog_;
    noSoft_.m_Combat.m_Crowd.m_AllySoftPush = 0.0f;
    Rn::Sim unpushed_;
    CHECK(unpushed_.Start(noSoft_, error_));
    unpushed_.DebugSetPlayerPosition({300.0f, 300.0f});
    const u32 loose_ = unpushed_.DebugSpawn("undead_infantry", {327.0f, 300.0f});
    unpushed_.DebugSetUnitPosition(loose_, {327.0f, 300.0f});
    const f32 looseBefore_ =
        Rn::Distance(unpushed_.Player()->m_Position, unpushed_.FindUnit(loose_)->m_Position);
    unpushed_.Step({});
    const f32 looseAfter_ =
        Rn::Distance(unpushed_.Player()->m_Position, unpushed_.FindUnit(loose_)->m_Position);
    CHECK(std::fabs(looseAfter_ - looseBefore_) < 0.2f);
}

TEST(HashIncludesIdentityAndProjectileFaction)
{
    Rn::Sim sim_ = Started();
    const u32 ally_ = RaiseRole(sim_, "crown_infantry", {400.0f, 360.0f});
    CHECK(ally_ != 0);
    const Rn::u64 before_ = sim_.Hash();
    sim_.DebugSetUnitIdentity(ally_, sim_.FindUnit(ally_)->m_Identity + 17);
    CHECK(sim_.Hash() != before_);

    Rn::Sim arrows_ = Started();
    arrows_.DebugSetArrow({100.0f, 100.0f}, {320.0f, 0.0f}, 200.0f, Rn::Faction::Enemy, 8);
    const Rn::u64 enemyHash_ = arrows_.Hash();
    arrows_.DebugSetLastProjectileFaction(Rn::Faction::Ally);
    CHECK(arrows_.Hash() != enemyHash_);
}

TEST(CampaignCompletesAfterFinalEncounter)
{
    Rn::Catalog catalog_ = LoadOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    for (int i_ = 0; i_ < 3; ++i_) {
        WinCurrent(campaign_.GetSim());
        CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Victory);
        Rn::InputFrame cont_;
        cont_.m_Continue = true;
        campaign_.Step(cont_);
    }
    CHECK(campaign_.CampaignComplete());
    CHECK_EQ(campaign_.EncounterIndex(), 2);
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Victory);
}

bool LoadTempCampaign(const std::string& units, const std::string& combat, const std::string& campaign,
                      const std::string& encounterA, const std::string& encounterB, std::string& error)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-campaign-validate";
    std::filesystem::create_directories(dir_ / "encounters");
    WriteFile(dir_ / "catalog.json",
              R"({"units":"units.json","combat":"combat.json","campaign":"campaign.json","tutorial":"tutorial.json"})");
    WriteFile(dir_ / "units.json", units);
    WriteFile(dir_ / "combat.json", combat);
    WriteFile(dir_ / "campaign.json", campaign);
    WriteFile(dir_ / "tutorial.json", R"({
      "dismissHint": "PLACEHOLDER: X dismiss",
      "pauseTitle": "PLACEHOLDER: TUTORIALS",
      "pauseReplayHint": "PLACEHOLDER: 1-7 replay a prompt",
      "pauseToggleHint": "PLACEHOLDER: T tutorials on/off",
      "capacityIncrease": "PLACEHOLDER: BINDING CAPACITY {max}",
      "prompts": [{
        "id": "move_attack",
        "text": "PLACEHOLDER: Move and attack.",
        "trigger": "playing",
        "complete": "moved_and_fired",
        "pause": false
      }]
    })");
    auto withTerrain_ = [](std::string text) {
        if (text.find("\"terrain\"") == std::string::npos) {
            const auto brace_ = text.find('{');
            if (brace_ != std::string::npos)
                text.insert(brace_ + 1, "\n  \"terrain\": \"stub.tmj\",");
        }
        return text;
    };
    const std::string encounterAText_ = withTerrain_(encounterA);
    const std::string encounterBText_ = withTerrain_(encounterB);
    const int width_ = ReadArenaAxis(encounterAText_, "width", 200);
    const int height_ = ReadArenaAxis(encounterAText_, "height", 200);
    WriteFile(dir_ / "stub.tmj", "{\n  \"width\": " + std::to_string(width_) +
                                     ",\n  \"height\": " + std::to_string(height_) +
                                     ",\n  \"tilewidth\": 1,\n  \"tileheight\": 1\n}\n");
    WriteFile(dir_ / "encounters" / "a.json", encounterAText_);
    WriteFile(dir_ / "encounters" / "b.json", encounterBText_);
    Rn::Catalog catalog_;
    return Rn::LoadCatalog(dir_, catalog_, error);
}

constexpr const char* kMiniUnits = R"({
  "units": [
    {"id": "necromancer", "role": "player", "faction": "player",
     "health": 100, "speed": 120, "radius": 12, "attackDamage": 0,
     "attackRange": 0, "attackInterval": 0, "aggroRange": 0},
    {"id": "crown_infantry", "role": "infantry", "faction": "enemy",
     "health": 36, "speed": 105, "radius": 12, "attackDamage": 10,
     "attackRange": 20, "attackInterval": 0.9, "aggroRange": 420,
     "raisesTo": "undead_infantry", "slotCost": 1},
    {"id": "undead_infantry", "role": "infantry", "faction": "ally",
     "health": 20, "speed": 105, "radius": 12, "attackDamage": 6,
     "attackRange": 20, "attackInterval": 0.95, "aggroRange": 220, "slotCost": 1},
    {"id": "crown_archer", "role": "archer", "faction": "enemy",
     "health": 24, "speed": 95, "radius": 11, "attackDamage": 8,
     "attackRange": 220, "attackInterval": 1.4, "aggroRange": 420,
     "raisesTo": "undead_archer", "slotCost": 1,
     "projectileSpeed": 320, "projectileRadius": 4, "windup": 0.28,
     "preferredRange": 160, "minRange": 72, "repositionDistance": 56, "hysteresis": 28},
    {"id": "undead_archer", "role": "archer", "faction": "ally",
     "health": 14, "speed": 95, "radius": 11, "attackDamage": 4,
     "attackRange": 200, "attackInterval": 1.4, "aggroRange": 280, "slotCost": 1,
     "projectileSpeed": 320, "projectileRadius": 4, "windup": 0.28,
     "preferredRange": 145, "minRange": 68, "repositionDistance": 52, "hysteresis": 28}
  ]
})";

constexpr const char* kMiniEncounter = R"({
  "id": "t", "arena": {"width": 200, "height": 200},
  "player": {"unit": "necromancer", "x": 20, "y": 20},
  "bindingSlots": 3,
  "waves": [{"delay": 0.1, "spawns": [{"unit": "crown_infantry", "x": 40, "y": 40}]}]
})";

TEST(RoleMatchAndOneSlotRulesFail)
{
    std::string error_;
    std::string mismatch_ = kMiniUnits;
    const auto pos_ = mismatch_.find("\"raisesTo\": \"undead_archer\"");
    CHECK(pos_ != std::string::npos);
    mismatch_.replace(pos_, std::string("\"raisesTo\": \"undead_archer\"").size(),
                      "\"raisesTo\": \"undead_infantry\"");
    bool ok_ = LoadTemp(mismatch_, kCombatJson, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("same role") != std::string::npos);

    std::string slots_ = kMiniUnits;
    const auto slotPos_ = slots_.rfind("\"slotCost\": 1");
    CHECK(slotPos_ != std::string::npos);
    slots_.replace(slotPos_, std::string("\"slotCost\": 1").size(), "\"slotCost\": 2");
    ok_ = LoadTemp(slots_, kCombatJson, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("one slot") != std::string::npos);
}

TEST(CrowdCampaignAndArcherJsonChecks)
{
    std::string error_;
    std::string combat_ = kCombatJson;
    auto replaceOnce_ = [](std::string text, const std::string& from, const std::string& to) {
        const auto pos_ = text.find(from);
        if (pos_ != std::string::npos)
            text.replace(pos_, from.size(), to);
        return text;
    };

    bool ok_ = LoadTemp(kMiniUnits, replaceOnce_(combat_, "\"allySoftPush\": 18", "\"allySoftPush\": 0"),
                        kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("crowd.allySoftPush") != std::string::npos);

    ok_ = LoadTemp(kMiniUnits,
                   replaceOnce_(combat_, "\"playerPassPush\": 1.35", "\"playerPassPush\": 0"),
                   kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("crowd.playerPassPush") != std::string::npos);

    ok_ = LoadTemp(kMiniUnits, replaceOnce_(combat_, "\"rangePadding\": 40", "\"rangePadding\": 0"),
                   kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("arrows.rangePadding") != std::string::npos);

    ok_ = LoadTemp(kMiniUnits, replaceOnce_(combat_, "\"columns\": 6", "\"columns\": 0"), kMiniEncounter,
                   error_);
    CHECK(!ok_);
    CHECK(error_.find("carry.columns") != std::string::npos);

    ok_ = LoadTemp(kMiniUnits, replaceOnce_(combat_, "\"spacing\": 28", "\"spacing\": 0"),
                   kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("carry.spacing") != std::string::npos);

    std::string missingArcher_ = kMiniUnits;
    missingArcher_ = replaceOnce_(missingArcher_, "\"hysteresis\": 28", "\"hysteresis\": 0");
    ok_ = LoadTemp(missingArcher_, kCombatJson, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("hysteresis") != std::string::npos);

    std::string badPreferred_ = kMiniUnits;
    badPreferred_ = replaceOnce_(badPreferred_, "\"preferredRange\": 160", "\"preferredRange\": 400");
    ok_ = LoadTemp(badPreferred_, kCombatJson, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("preferredRange") != std::string::npos);

    std::string badMin_ = kMiniUnits;
    badMin_ = replaceOnce_(badMin_, "\"minRange\": 72", "\"minRange\": 160");
    ok_ = LoadTemp(badMin_, kCombatJson, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("minRange") != std::string::npos);

    ok_ = LoadTempCampaign(kMiniUnits, kCombatJson, R"({"encounters":[]})", kMiniEncounter,
                           kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("campaign.encounters") != std::string::npos);

    ok_ = LoadTempCampaign(kMiniUnits, kCombatJson, R"({"encounters":["encounters/a.json"], "extra": 1})",
                           kMiniEncounter, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);

    const char* badSpawn_ = R"({
      "id": "bad", "arena": {"width": 200, "height": 200},
      "player": {"unit": "necromancer", "x": 20, "y": 20},
      "bindingSlots": 3,
      "waves": [{"delay": 0.1, "spawns": [{"unit": "crown_infantry", "x": 400, "y": 40}]}]
    })";
    ok_ = LoadTempCampaign(kMiniUnits, kCombatJson,
                           R"({"encounters":["encounters/a.json","encounters/b.json"]})",
                           kMiniEncounter, badSpawn_, error_);
    CHECK(!ok_);
    CHECK(error_.find("campaign.encounters[1]") != std::string::npos);
    CHECK(error_.find("outside the arena") != std::string::npos);

    const char* missingRef_ = R"({
      "id": "bad", "arena": {"width": 200, "height": 200},
      "player": {"unit": "necromancer", "x": 20, "y": 20},
      "bindingSlots": 3,
      "waves": [{"delay": 0.1, "spawns": [{"unit": "missing_soldier", "x": 40, "y": 40}]}]
    })";
    ok_ = LoadTempCampaign(kMiniUnits, kCombatJson,
                           R"({"encounters":["encounters/a.json","encounters/b.json"]})",
                           kMiniEncounter, missingRef_, error_);
    CHECK(!ok_);
    CHECK(error_.find("campaign.encounters[1]") != std::string::npos);
    CHECK(error_.find("unresolved unit reference") != std::string::npos);
}

TEST(CarriedIdentityBumpsNextUnitId)
{
    Rn::Catalog catalog_ = LoadOrDie();
    Rn::Sim sim_;
    std::string error_;
    const std::vector<Rn::RosterMember> roster_{{3, "undead_archer", Rn::UnitRole::Archer}};
    CHECK(sim_.StartWithRoster(catalog_, roster_, error_));
    const u32 spawned_ = sim_.DebugSpawn("crown_infantry", {500.0f, 360.0f});
    CHECK(spawned_ != 0);
    CHECK(sim_.FindUnit(spawned_)->m_Identity != 3);
    CHECK(sim_.FindUnit(spawned_)->m_Id != 3);
    i32 seen_ = 0;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Identity == 3)
            ++seen_;
    }
    CHECK_EQ(seen_, 1);
}

TEST(ArcherRepositionEndsAndDoesNotShootOutOfRange)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    const u32 archer_ = sim_.DebugSpawn("crown_archer", {400.0f, 360.0f});
    sim_.DebugSetUnitPosition(archer_, {400.0f, 360.0f});
    sim_.DebugSetPlayerPosition({440.0f, 360.0f});
    sim_.Step({});
    CHECK(sim_.FindUnit(archer_)->m_Repositioning);

    sim_.DebugSetUnitPosition(archer_, {400.0f, 360.0f});
    sim_.DebugSetPlayerPosition({520.0f, 360.0f});
    sim_.Step({});
    CHECK(!sim_.FindUnit(archer_)->m_Repositioning);
    CHECK(sim_.FindUnit(archer_)->m_State != Rn::UnitState::Reposition);

    Rn::Sim far_;
    CHECK(far_.Start(catalog_, error_));
    const u32 shooter_ = far_.DebugSpawn("crown_archer", {300.0f, 360.0f});
    far_.DebugSetUnitPosition(shooter_, {300.0f, 360.0f});
    far_.DebugSetPlayerPosition({560.0f, 360.0f});
    const i32 hp_ = far_.Player()->m_Health;
    for (int i_ = 0; i_ < 40; ++i_) {
        far_.DebugSetUnitPosition(shooter_, {300.0f, 360.0f});
        far_.DebugSetPlayerPosition({560.0f, 360.0f});
        far_.Step({});
    }
    CHECK(far_.GetState().m_Projectiles.empty());
    CHECK_EQ(far_.Player()->m_Health, hp_);
}

TEST(RecallArcherLeashAndNoChase)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Sim chase_;
    std::string error_;
    CHECK(chase_.Start(catalog_, error_));
    chase_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 ally_ = RaiseRole(chase_, "crown_archer", {400.0f, 400.0f});
    CHECK(ally_ != 0);
    const u32 enemy_ = chase_.DebugSpawn("crown_infantry", {400.0f, 240.0f});
    chase_.DebugSetPlayerPosition({400.0f, 360.0f});
    chase_.DebugSetUnitPosition(ally_, {400.0f, 480.0f});
    chase_.DebugSetUnitPosition(enemy_, {400.0f, 240.0f});
    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    chase_.Step(recall_);
    for (int i_ = 0; i_ < 45; ++i_) {
        chase_.DebugSetPlayerPosition({400.0f, 360.0f});
        chase_.DebugSetUnitPosition(enemy_, {400.0f, 240.0f});
        chase_.Step({});
    }
    CHECK(chase_.FindUnit(ally_)->m_Position.y > 360.0f);
    CHECK(chase_.FindUnit(ally_)->m_Position.y < 470.0f);
    CHECK(Rn::Distance(chase_.FindUnit(ally_)->m_Position, {400.0f, 240.0f}) >
          Rn::Distance(chase_.FindUnit(ally_)->m_Position, chase_.Player()->m_Position));

    Rn::Sim leash_;
    CHECK(leash_.Start(catalog_, error_));
    leash_.DebugSetPlayerPosition({300.0f, 360.0f});
    const u32 leashed_ = RaiseRole(leash_, "crown_archer", {330.0f, 360.0f});
    CHECK(leashed_ != 0);
    const u32 nearEnemy_ = leash_.DebugSpawn("crown_infantry", {530.0f, 360.0f});
    leash_.DebugSetPlayerPosition({300.0f, 360.0f});
    leash_.DebugSetUnitPosition(leashed_, {500.0f, 360.0f});
    leash_.DebugSetUnitPosition(nearEnemy_, {530.0f, 360.0f});
    leash_.Step(recall_);
    const f32 outsideX_ = leash_.FindUnit(leashed_)->m_Position.x;
    bool shotOutside_ = false;
    for (int i_ = 0; i_ < 40; ++i_) {
        leash_.DebugSetPlayerPosition({300.0f, 360.0f});
        leash_.DebugSetUnitPosition(nearEnemy_, {530.0f, 360.0f});
        leash_.Step({});
        if (!leash_.GetState().m_Projectiles.empty())
            shotOutside_ = true;
    }
    CHECK(leash_.FindUnit(leashed_)->m_Position.x < outsideX_ - 20.0f);
    CHECK(!shotOutside_);
    CHECK(Rn::Distance(leash_.FindUnit(leashed_)->m_Position, leash_.Player()->m_Position) <=
          catalog_.m_Combat.m_Orders.m_RecallLeash + 8.0f);
}

TEST(ArcherAttackStateDoesNotDealMelee)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    const u32 archer_ = sim_.DebugSpawn("crown_archer", {400.0f, 360.0f});
    sim_.DebugSetUnitPosition(archer_, {400.0f, 360.0f});
    sim_.DebugSetPlayerPosition({540.0f, 360.0f});
    bool hit_ = false;
    for (int i_ = 0; i_ < 80; ++i_) {
        sim_.DebugSetUnitPosition(archer_, {400.0f, 360.0f});
        sim_.DebugSetPlayerPosition({540.0f, 360.0f});
        sim_.Step({});
        if (sim_.Player()->m_Health < 100) {
            hit_ = true;
            break;
        }
    }
    CHECK(hit_);
    const i32 afterArrow_ = sim_.Player()->m_Health;
    CHECK_EQ(afterArrow_, 92);
    for (int i_ = 0; i_ < 8; ++i_) {
        sim_.DebugSetUnitPosition(archer_, {400.0f, 360.0f});
        sim_.DebugSetPlayerPosition({540.0f, 360.0f});
        sim_.Step({});
        CHECK_EQ(sim_.Player()->m_Health, afterArrow_);
    }
}

TEST(AssaultArcherMovesTowardDistantPoint)
{
    Rn::Catalog catalog_ = LoadOrDie();
    for (Rn::WaveDef& wave_ : catalog_.m_Encounter.m_Waves)
        wave_.m_DelayTicks = 100000;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({200.0f, 360.0f});
    const u32 ally_ = RaiseRole(sim_, "crown_archer", {240.0f, 360.0f});
    CHECK(ally_ != 0);
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {300.0f, 620.0f});
    sim_.DebugSetUnitPosition(ally_, {300.0f, 360.0f});
    sim_.DebugSetUnitPosition(enemy_, {300.0f, 620.0f});
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {470.0f, 620.0f};
    sim_.Step(assault_);
    const f32 startX_ = sim_.FindUnit(ally_)->m_Position.x;
    const f32 startY_ = sim_.FindUnit(ally_)->m_Position.y;
    for (int i_ = 0; i_ < 40; ++i_) {
        sim_.DebugSetUnitPosition(enemy_, {300.0f, 620.0f});
        sim_.Step({});
    }
    CHECK(sim_.FindUnit(ally_)->m_Position.x > startX_ + 20.0f);
    CHECK(sim_.FindUnit(ally_)->m_Position.y > startY_ + 8.0f);
}

TEST(UnknownCrowdFieldAndMissingWindupFail)
{
    std::string error_;
    std::string combat_ = kCombatJson;
    const auto crowdPos_ = combat_.find("\"allySoftPush\": 18");
    CHECK(crowdPos_ != std::string::npos);
    combat_.replace(crowdPos_, std::string("\"allySoftPush\": 18").size(),
                    "\"allySoftPush\": 18, \"extra\": 1");
    bool ok_ = LoadTemp(kMiniUnits, combat_, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);
    CHECK(error_.find("crowd") != std::string::npos);

    std::string units_ = kMiniUnits;
    const auto windupPos_ = units_.find("\"windup\": 0.28,");
    CHECK(windupPos_ != std::string::npos);
    units_.replace(windupPos_, std::string("\"windup\": 0.28,").size(), "");
    ok_ = LoadTemp(units_, kCombatJson, kMiniEncounter, error_);
    CHECK(!ok_);
    CHECK(error_.find("windup") != std::string::npos);
}
