#include "Test.h"

#include "Sim/Campaign.h"
#include "Sim/Data.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>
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

struct Rng {
    u32 m_State = 1;
    u32 Next()
    {
        m_State = m_State * 1664525u + 1013904223u;
        return m_State;
    }
    i32 Range(i32 lo, i32 hi)
    {
        if (hi <= lo)
            return lo;
        return lo + static_cast<i32>(Next() % static_cast<u32>(hi - lo + 1));
    }
};

Rn::Catalog LoadCatalogOrDie()
{
    Rn::Catalog catalog_;
    std::string error_;
    const bool ok_ = Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    load error: %s\n", error_.c_str());
    return catalog_;
}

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

Rn::InputFrame BotInput(const Rn::Sim& sim, Rng& rng, i32 tick, bool raise)
{
    (void)tick;
    Rn::InputFrame input_;
    const Rn::Unit* player_ = sim.Player();
    const u32 enemyId_ = NearestEnemy(sim);
    if (player_ != nullptr && enemyId_ != 0) {
        const Rn::Vec2 enemy_ = sim.FindUnit(enemyId_)->m_Position;
        input_.m_Aim = enemy_;
        input_.m_Fire = true;
        const f32 dist_ = Rn::Distance(player_->m_Position, enemy_);
        if (dist_ < 110.0f + static_cast<f32>(rng.Range(0, 20))) {
            input_.m_MoveX = player_->m_Position.x - enemy_.x;
            input_.m_MoveY = player_->m_Position.y - enemy_.y;
        } else if (dist_ > 240.0f) {
            input_.m_MoveX = enemy_.x - player_->m_Position.x;
            input_.m_MoveY = enemy_.y - player_->m_Position.y;
        }
        SteerOffWalls(sim, input_);
    }
    if (raise && player_ != nullptr && sim.CountEligibleCorpses() > 0) {
        const Rn::Corpse* corpse_ = nullptr;
        for (const Rn::Corpse& candidate_ : sim.GetState().m_Corpses) {
            if (!candidate_.m_Consumed) {
                corpse_ = &candidate_;
                break;
            }
        }
        if (corpse_ != nullptr) {
            const f32 corpseDist_ = Rn::Distance(player_->m_Position, corpse_->m_Position);
            const bool safe_ =
                enemyId_ == 0 ||
                Rn::Distance(player_->m_Position, sim.FindUnit(enemyId_)->m_Position) > 150.0f;
            if (safe_ && corpseDist_ > 36.0f) {
                input_.m_MoveX = corpse_->m_Position.x - player_->m_Position.x;
                input_.m_MoveY = corpse_->m_Position.y - player_->m_Position.y;
            }
            if (safe_ && corpseDist_ <= sim.GetCatalog().m_Combat.m_Raise.m_CastRange) {
                input_.m_Raise = true;
                input_.m_Aim = corpse_->m_Position;
                input_.m_Fire = false;
            }
        }
    }
    if (sim.CountLiving(Rn::Faction::Ally) > 0 && enemyId_ != 0 && (tick % 50) == rng.Range(0, 4)) {
        input_.m_Assault = true;
        input_.m_Aim = sim.FindUnit(enemyId_)->m_Position;
    }
    if (sim.CountLiving(Rn::Faction::Ally) > 0 && (tick % 80) == 11)
        input_.m_Recall = true;
    return input_;
}

void CheckInvariants(const Rn::Campaign& campaign)
{
    const Rn::Sim& sim_ = campaign.GetSim();
    const Rn::SimState& state_ = sim_.GetState();
    CHECK(state_.m_BindingUsed <= state_.m_BindingMax);
    CHECK(state_.m_BindingUsed >= 0);
    i32 used_ = 0;
    std::unordered_set<u32> identities_;
    for (const Rn::Unit& unit_ : state_.m_Units) {
        CHECK(std::isfinite(unit_.m_Position.x));
        CHECK(std::isfinite(unit_.m_Position.y));
        if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Ally)
            continue;
        used_ += unit_.m_SlotCost;
        CHECK(identities_.insert(unit_.m_Identity).second);
        CHECK(unit_.m_Health > 0);
        CHECK(unit_.m_Health <= unit_.m_MaxHealth);
    }
    CHECK_EQ(used_, state_.m_BindingUsed);
    CHECK_EQ(sim_.CountLiving(Rn::Faction::Ally), static_cast<i32>(identities_.size()));
}

void CheckNoStuck(const Rn::Sim& sim, std::vector<Rn::Vec2>& lastPos, std::vector<i32>& stuckTicks)
{
    const Rn::SimState& state_ = sim.GetState();
    if (lastPos.size() < state_.m_Units.size()) {
        lastPos.resize(state_.m_Units.size());
        stuckTicks.resize(state_.m_Units.size(), 0);
    }
    for (usize i_ = 0; i_ < state_.m_Units.size(); ++i_) {
        const Rn::Unit& unit_ = state_.m_Units[i_];
        if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Ally) {
            stuckTicks[i_] = 0;
            lastPos[i_] = unit_.m_Position;
            continue;
        }
        const bool moving_ = unit_.m_State == Rn::UnitState::Seek ||
                             unit_.m_State == Rn::UnitState::Regroup ||
                             unit_.m_State == Rn::UnitState::Reposition;
        const f32 moved_ = Rn::Distance(unit_.m_Position, lastPos[i_]);
        if (moving_ && moved_ < 0.15f)
            ++stuckTicks[i_];
        else
            stuckTicks[i_] = 0;
        lastPos[i_] = unit_.m_Position;
        CHECK(stuckTicks[i_] < 180);
    }
}

std::vector<u32> LivingIdentities(const Rn::Sim& sim)
{
    std::vector<u32> ids_;
    for (const Rn::Unit& unit_ : sim.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
            ids_.push_back(unit_.m_Identity);
    }
    return ids_;
}

bool PlayEncounter(Rn::Campaign& campaign, Rng& rng, bool raise, bool forceRetry, i32 tickLimit)
{
    std::vector<Rn::Vec2> lastPos_;
    std::vector<i32> stuck_;
    const u64 entryHash_ = campaign.EntryHash();
    const std::vector<Rn::RosterMember> entryRoster_ = campaign.EntryRoster();
    bool retried_ = false;
    for (i32 tick_ = 0; tick_ < tickLimit; ++tick_) {
        CheckInvariants(campaign);
        CheckNoStuck(campaign.GetSim(), lastPos_, stuck_);
        if (campaign.GetSim().GetState().m_Phase == Rn::BattlePhase::Victory)
            return true;
        if (campaign.GetSim().GetState().m_Phase == Rn::BattlePhase::Defeat) {
            Rn::InputFrame retry_;
            retry_.m_Retry = true;
            campaign.Step(retry_);
            CHECK_EQ(campaign.GetSim().Hash(), campaign.EntryHash());
            CHECK_EQ(campaign.GetSim().Hash(), entryHash_);
            CHECK_EQ(campaign.GetSim().LivingBoundRoster().size(), entryRoster_.size());
            retried_ = true;
            lastPos_.clear();
            stuck_.clear();
            continue;
        }
        if (forceRetry && !retried_ && tick_ == 90) {
            campaign.GetSim().DebugDamage(campaign.GetSim().Player()->m_Id, 1000);
            continue;
        }
        campaign.Step(BotInput(campaign.GetSim(), rng, tick_, raise));
    }
    return campaign.GetSim().GetState().m_Phase == Rn::BattlePhase::Victory;
}

u64 RunCampaign(u32 seed, bool forceRetry, std::vector<u64>& hashes)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rng rng_{seed == 0 ? 1u : seed};
    hashes.clear();
    hashes.push_back(campaign_.GetSim().Hash());
    for (i32 encounter_ = 0; encounter_ < campaign_.EncounterCount(); ++encounter_) {
        CHECK(PlayEncounter(campaign_, rng_, true, forceRetry && encounter_ == 1, 8000));
        CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Victory);
        CHECK(campaign_.GetSim().CountEligibleCorpses() >= 0);
        const std::vector<u32> before_ = LivingIdentities(campaign_.GetSim());
        hashes.push_back(campaign_.GetSim().Hash());
        if (encounter_ + 1 < campaign_.EncounterCount()) {
            const i32 oldMax_ = campaign_.GetSim().GetState().m_BindingMax;
            Rn::InputFrame cont_;
            cont_.m_Continue = true;
            campaign_.Step(cont_);
            CHECK_EQ(campaign_.EncounterIndex(), encounter_ + 1);
            CHECK(campaign_.GetSim().GetState().m_BindingMax >= oldMax_);
            CHECK(campaign_.CapacityIncreased() ||
                  campaign_.GetSim().GetState().m_BindingMax == oldMax_);
            CHECK_EQ(campaign_.GetSim().CountEligibleCorpses(), 0);
            CHECK_EQ(campaign_.GetSim().Player()->m_Health, campaign_.GetSim().Player()->m_MaxHealth);
            const std::vector<u32> after_ = LivingIdentities(campaign_.GetSim());
            CHECK_EQ(after_.size(), before_.size());
            std::unordered_set<u32> beforeSet_(before_.begin(), before_.end());
            std::unordered_set<u32> afterSet_(after_.begin(), after_.end());
            CHECK_EQ(afterSet_.size(), after_.size());
            for (u32 id_ : before_)
                CHECK(afterSet_.count(id_) == 1);
            for (const Rn::Unit& unit_ : campaign_.GetSim().GetState().m_Units) {
                if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
                    CHECK_EQ(unit_.m_Health, unit_.m_MaxHealth);
            }
            hashes.push_back(campaign_.GetSim().Hash());
        }
    }
    return hashes.empty() ? 0 : hashes.back();
}

} // namespace

TEST(CampaignSoakAct1WithRetries)
{
    for (u32 seed_ = 1; seed_ <= 8; ++seed_) {
        std::vector<u64> hashes_;
        RunCampaign(seed_, seed_ % 2 == 0, hashes_);
        CHECK(!hashes_.empty());
    }
}

TEST(CampaignSoakDeterministicHashes)
{
    std::vector<u64> a_;
    std::vector<u64> b_;
    RunCampaign(7, true, a_);
    RunCampaign(7, true, b_);
    CHECK_EQ(a_.size(), b_.size());
    for (usize i_ = 0; i_ < a_.size() && i_ < b_.size(); ++i_)
        CHECK_EQ(a_[i_], b_[i_]);
}

TEST(RetrySnapshotEqualsEntryAfterFailedAttempt)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    const u64 entry_ = campaign_.EntryHash();
    campaign_.GetSim().DebugSpawn("crown_infantry", {400.0f, 360.0f});
    campaign_.GetSim().DebugDamage(campaign_.GetSim().Player()->m_Id, 1000);
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Defeat);
    Rn::InputFrame retry_;
    retry_.m_Retry = true;
    campaign_.Step(retry_);
    CHECK_EQ(campaign_.GetSim().Hash(), entry_);
    CHECK_EQ(campaign_.GetSim().CountLiving(Rn::Faction::Enemy), 0);
}

TEST(StuckAllyRecoversBySidestep)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({80.0f, 80.0f});
    const u32 ally_ = sim_.DebugSpawn("undead_infantry", {80.0f, 80.0f});
    CHECK(ally_ != 0);
    sim_.DebugSetUnitPosition(ally_, {80.0f, 80.0f});
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {1200.0f, 640.0f};
    sim_.Step(assault_);
    const Rn::Vec2 start_ = sim_.FindUnit(ally_)->m_Position;
    for (int i_ = 0; i_ < catalog_.m_Combat.m_Stuck.m_Ticks + 8; ++i_)
        sim_.Step({});
    const Rn::Unit* unit_ = sim_.FindUnit(ally_);
    CHECK(unit_ != nullptr);
    CHECK(unit_->m_Alive);
    CHECK(Rn::Distance(unit_->m_Position, start_) > 1.0f);
}

TEST(CapacityRaiseReasonAndCarryRestore)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rn::Sim& sim_ = campaign_.GetSim();
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    for (int i_ = 0; i_ < 3; ++i_) {
        const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {430.0f + static_cast<f32>(i_) * 8.0f, 360.0f});
        sim_.DebugDamage(enemy_, 1000);
        sim_.DebugSetPlayerPosition({400.0f, 360.0f});
        Rn::InputFrame raise_;
        raise_.m_Raise = true;
        raise_.m_Aim = sim_.GetState().m_Corpses.back().m_Position;
        sim_.Step(raise_);
        for (int t_ = 0; t_ < catalog_.m_Combat.m_Raise.m_CooldownTicks + 1; ++t_)
            sim_.Step({});
    }
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
    const u32 extra_ = sim_.DebugSpawn("crown_infantry", {448.0f, 360.0f});
    sim_.DebugDamage(extra_, 1000);
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = sim_.GetState().m_Corpses.back().m_Position;
    sim_.Step(raise_);
    CHECK(sim_.GetState().m_Feedback.find("CAPACITY") != std::string::npos);
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
}

TEST(UnknownEncounterObjectiveAndSideFail)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-act1-validate";
    std::filesystem::create_directories(dir_ / "encounters");
    auto write_ = [](const std::filesystem::path& path, const std::string& text) {
        std::ofstream out_(path);
        out_ << text;
    };
    write_(dir_ / "catalog.json",
           R"({"units":"units.json","combat":"combat.json","campaign":"campaign.json","tutorial":"tutorial.json"})");
    write_(dir_ / "units.json", R"({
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
         "attackRange": 20, "attackInterval": 0.95, "aggroRange": 220, "slotCost": 1}
      ]
    })");
    write_(dir_ / "combat.json", R"({
      "soulBolt": {"damage": 10, "interval": 0.65, "speed": 420, "radius": 5, "range": 300},
      "raise": {"castRange": 240, "radius": 72, "maxPerCast": 3, "cooldown": 1.5, "riseTime": 0.4},
      "player": {"hitInvuln": 0.2},
      "orders": {"recallFollow": 36, "recallLeash": 140, "assaultHold": 48, "assaultEngage": 180},
      "crowd": {"playerPassPush": 1.35, "allySoftPush": 18},
      "arrows": {"rangePadding": 40},
      "carry": {"offsetX": 40, "offsetY": -48, "spacing": 28, "columns": 6},
      "stuck": {"ticks": 36, "minProgress": 1.5, "sidestep": 32}
    })");
    write_(dir_ / "campaign.json", R"({"encounters":["encounters/a.json"]})");
    write_(dir_ / "tutorial.json", R"({
      "dismissHint": "PLACEHOLDER: X dismiss",
      "pauseTitle": "PLACEHOLDER: TUTORIALS",
      "pauseReplayHint": "PLACEHOLDER: 1-7 replay a prompt",
      "pauseToggleHint": "PLACEHOLDER: T tutorials on/off",
      "capacityIncrease": "PLACEHOLDER: BINDING CAPACITY {max}",
      "prompts": [{
        "id": "move_attack",
        "text": "PLACEHOLDER: Move and attack.",
        "trigger": "playing",
        "complete": "moved_and_fired"
      }]
    })");
    write_(dir_ / "encounters" / "a.json", R"({
      "id": "bad", "objective": "defend",
      "arena": {"width": 200, "height": 200},
      "player": {"unit": "necromancer", "x": 20, "y": 20},
      "bindingSlots": 3,
      "waves": [{"delay": 0.1, "spawns": [{"unit": "crown_infantry", "x": 40, "y": 40}]}]
    })");
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(!Rn::LoadCatalog(dir_, catalog_, error_));
    CHECK(error_.find("objective") != std::string::npos);

    write_(dir_ / "encounters" / "a.json", R"({
      "id": "bad", "objective": "eliminate",
      "arena": {"width": 200, "height": 200},
      "player": {"unit": "necromancer", "x": 20, "y": 20},
      "bindingSlots": 3,
      "waves": [{"delay": 0.1, "side": "up", "spawns": [{"unit": "crown_infantry", "x": 40, "y": 40}]}]
    })");
    CHECK(!Rn::LoadCatalog(dir_, catalog_, error_));
    CHECK(error_.find("side") != std::string::npos);
}
