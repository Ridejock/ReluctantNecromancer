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
    const u64 entryHash_ = campaign.GetSim().Hash();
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
        if (campaign.GetSim().GetState().m_Phase == Rn::BattlePhase::Playing &&
            campaign.GetSim().GetState().m_BindingUsed >= campaign.GetSim().GetState().m_BindingMax &&
            campaign.GetSim().CountEligibleCorpses() > 0 && campaign.GetSim().Player() != nullptr) {
            Rn::InputFrame blocked_;
            blocked_.m_Raise = true;
            blocked_.m_Aim = campaign.GetSim().Player()->m_Position;
            for (const Rn::Corpse& corpse_ : campaign.GetSim().GetState().m_Corpses) {
                if (!corpse_.m_Consumed) {
                    blocked_.m_Aim = corpse_.m_Position;
                    break;
                }
            }
            const i32 usedBefore_ = campaign.GetSim().GetState().m_BindingUsed;
            campaign.Step(blocked_);
            CHECK(campaign.GetSim().GetState().m_BindingUsed <=
                  campaign.GetSim().GetState().m_BindingMax);
            CHECK(campaign.GetSim().GetState().m_BindingUsed <= usedBefore_);
        }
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

TEST(SoakRetryAndCapacityGuards)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    campaign_.GetSim().DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemy_ = campaign_.GetSim().DebugSpawn("crown_infantry", {430.0f, 360.0f});
    campaign_.GetSim().DebugDamage(enemy_, 1000);
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = campaign_.GetSim().GetState().m_Corpses.back().m_Position;
    campaign_.Step(raise_);
    CHECK(campaign_.GetSim().CountLiving(Rn::Faction::Ally) >= 1);
    for (int i_ = 0; i_ < 2400 && campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        std::vector<u32> enemies_;
        for (const Rn::Unit& unit_ : campaign_.GetSim().GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                enemies_.push_back(unit_.m_Id);
        }
        for (u32 id_ : enemies_)
            campaign_.GetSim().DebugDamage(id_, 1000);
        campaign_.Step({});
    }
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Victory);
    Rn::InputFrame cont_;
    cont_.m_Continue = true;
    campaign_.Step(cont_);
    CHECK_EQ(campaign_.EncounterIndex(), 1);
    const u64 entry_ = campaign_.GetSim().Hash();
    const usize roster_ = campaign_.GetSim().LivingBoundRoster().size();
    CHECK(roster_ >= 1);
    campaign_.GetSim().DebugDamage(campaign_.GetSim().Player()->m_Id, 1000);
    Rn::InputFrame retry_;
    retry_.m_Retry = true;
    campaign_.Step(retry_);
    CHECK_EQ(campaign_.GetSim().Hash(), entry_);
    CHECK_EQ(campaign_.GetSim().LivingBoundRoster().size(), roster_);

    campaign_.GetSim().DebugSetPlayerPosition({400.0f, 360.0f});
    while (campaign_.GetSim().GetState().m_BindingUsed < campaign_.GetSim().GetState().m_BindingMax) {
        const u32 id_ = campaign_.GetSim().DebugSpawn("crown_infantry", {430.0f, 360.0f});
        campaign_.GetSim().DebugDamage(id_, 1000);
        Rn::InputFrame fill_;
        fill_.m_Raise = true;
        fill_.m_Aim = campaign_.GetSim().GetState().m_Corpses.back().m_Position;
        campaign_.Step(fill_);
        for (int t_ = 0; t_ < catalog_.m_Combat.m_Raise.m_CooldownTicks + 1; ++t_)
            campaign_.Step({});
    }
    const i32 full_ = campaign_.GetSim().GetState().m_BindingUsed;
    const u32 extra_ = campaign_.GetSim().DebugSpawn("crown_infantry", {448.0f, 360.0f});
    campaign_.GetSim().DebugDamage(extra_, 1000);
    Rn::InputFrame blocked_;
    blocked_.m_Raise = true;
    blocked_.m_Aim = campaign_.GetSim().GetState().m_Corpses.back().m_Position;
    campaign_.Step(blocked_);
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingUsed, full_);
    CHECK(campaign_.GetSim().GetState().m_BindingUsed <= campaign_.GetSim().GetState().m_BindingMax);
}

TEST(SoakRejectsTwoSlotRaiseNearCapacity)
{
    // Shipped undead stay at slotCost 1. This soak case uses in-memory test data
    // with a 2-slot shieldbearer so a raise with one free slot must be refused.
    // The per-cast limit min(maxPerCast, freeSlots) does not catch that overflow.
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    bool found_ = false;
    for (Rn::UnitDef& unit_ : catalog_.m_Units) {
        if (unit_.m_Id == "undead_shieldbearer") {
            unit_.m_SlotCost = 2;
            found_ = true;
        }
    }
    CHECK(found_);

    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingMax, 3);
    campaign_.GetSim().DebugSetPlayerPosition({400.0f, 360.0f});

    auto raiseOne_ = [&](const char* unitId) {
        const u32 id_ = campaign_.GetSim().DebugSpawn(unitId, {430.0f, 360.0f});
        campaign_.GetSim().DebugDamage(id_, 1000);
        Rn::InputFrame raise_;
        raise_.m_Raise = true;
        raise_.m_Aim = campaign_.GetSim().GetState().m_Corpses.back().m_Position;
        campaign_.Step(raise_);
        for (int t_ = 0; t_ < catalog_.m_Combat.m_Raise.m_CooldownTicks + 2; ++t_)
            campaign_.Step({});
    };
    raiseOne_("crown_infantry");
    raiseOne_("crown_infantry");
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingUsed, 2);
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingMax - campaign_.GetSim().GetState().m_BindingUsed, 1);

    const u32 shield_ = campaign_.GetSim().DebugSpawn("crown_shieldbearer", {430.0f, 360.0f});
    campaign_.GetSim().DebugDamage(shield_, 1000);
    const Rn::Vec2 corpse_ = campaign_.GetSim().GetState().m_Corpses.back().m_Position;
    const i32 usedBefore_ = campaign_.GetSim().GetState().m_BindingUsed;
    Rn::InputFrame blocked_;
    blocked_.m_Raise = true;
    blocked_.m_Aim = corpse_;
    campaign_.Step(blocked_);
    CHECK_EQ(campaign_.GetSim().GetState().m_BindingUsed, usedBefore_);
    CHECK(campaign_.GetSim().GetState().m_BindingUsed <= campaign_.GetSim().GetState().m_BindingMax);
    CHECK(campaign_.GetSim().GetState().m_Feedback.find("ARMY AT CAPACITY") != std::string::npos);
    bool corpseOpen_ = false;
    for (const Rn::Corpse& corpseState_ : campaign_.GetSim().GetState().m_Corpses) {
        if (!corpseState_.m_Consumed && corpseState_.m_RaisesTo == "undead_shieldbearer")
            corpseOpen_ = true;
    }
    CHECK(corpseOpen_);
}

TEST(RetrySnapshotEqualsEntryAfterFailedAttempt)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    const u64 entry_ = campaign_.GetSim().Hash();
    campaign_.GetSim().DebugSpawn("crown_infantry", {400.0f, 360.0f});
    campaign_.GetSim().DebugDamage(campaign_.GetSim().Player()->m_Id, 1000);
    CHECK(campaign_.GetSim().GetState().m_Phase == Rn::BattlePhase::Defeat);
    Rn::InputFrame retry_;
    retry_.m_Retry = true;
    campaign_.Step(retry_);
    CHECK_EQ(campaign_.GetSim().Hash(), entry_);
    CHECK_EQ(campaign_.GetSim().CountLiving(Rn::Faction::Enemy), 0);
}

f32 RunCornerPin(bool recovery, Rn::Vec2& endPos)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    catalog_.m_Encounter.m_BindingSlots = 18;
    sim_.DebugSetStuckRecovery(recovery);
    sim_.DebugSetPlayerPosition({220.0f, 220.0f});
    for (int i_ = 0; i_ < 10; ++i_) {
        sim_.DebugSpawn("undead_infantry",
                        {14.0f + static_cast<f32>(i_ % 2) * 8.0f, 14.0f + static_cast<f32>(i_ / 2) * 8.0f});
    }
    const u32 ally_ = sim_.DebugSpawn("undead_infantry", {12.0f, 90.0f});
    CHECK(ally_ != 0);
    sim_.DebugSetUnitPosition(ally_, {12.0f, 90.0f});
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {8.0f, 8.0f};
    sim_.Step(assault_);
    const Rn::Vec2 start_ = sim_.FindUnit(ally_)->m_Position;
    f32 maxStep_ = 0.0f;
    Rn::Vec2 prev_ = start_;
    for (int i_ = 0; i_ < catalog_.m_Combat.m_Stuck.m_Ticks * 4; ++i_) {
        sim_.Step({});
        const Rn::Vec2 now_ = sim_.FindUnit(ally_)->m_Position;
        const f32 step_ = Rn::Distance(now_, prev_);
        if (step_ > maxStep_)
            maxStep_ = step_;
        prev_ = now_;
    }
    CHECK(maxStep_ < 8.0f);
    const Rn::Unit* unit_ = sim_.FindUnit(ally_);
    CHECK(unit_ != nullptr);
    endPos = unit_->m_Position;
    return Rn::Distance(unit_->m_Position, start_);
}

TEST(StuckAllyRecoversBySidestep)
{
    Rn::Vec2 recovered_;
    Rn::Vec2 stuck_;
    const f32 moved_ = RunCornerPin(true, recovered_);
    const f32 pinned_ = RunCornerPin(false, stuck_);
    CHECK(moved_ > pinned_ + 1.0f);
    CHECK(moved_ > 2.0f);
}

TEST(CornerCrowdNoJumpOrOscillation)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    catalog_.m_Encounter.m_BindingSlots = 18;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    sim_.DebugSetPlayerPosition({28.0f, 28.0f});
    std::vector<u32> allies_;
    for (int i_ = 0; i_ < 18; ++i_) {
        allies_.push_back(sim_.DebugSpawn(
            "undead_infantry", {16.0f + static_cast<f32>(i_ % 6) * 8.0f,
                                16.0f + static_cast<f32>(i_ / 6) * 8.0f}));
    }
    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    sim_.Step(recall_);
    for (int i_ = 0; i_ < 30; ++i_)
        sim_.Step({});
    std::vector<Rn::Vec2> prev_(allies_.size());
    std::vector<Rn::Vec2> prevVel_(allies_.size());
    for (usize i_ = 0; i_ < allies_.size(); ++i_)
        prev_[i_] = sim_.FindUnit(allies_[i_])->m_Position;
    int jumps_ = 0;
    int reversals_ = 0;
    for (int tick_ = 0; tick_ < 240; ++tick_) {
        sim_.Step({});
        for (usize i_ = 0; i_ < allies_.size(); ++i_) {
            const Rn::Unit* unit_ = sim_.FindUnit(allies_[i_]);
            CHECK(unit_ != nullptr);
            const f32 moved_ = Rn::Distance(unit_->m_Position, prev_[i_]);
            if (moved_ >= 16.0f)
                ++jumps_;
            const Rn::Vec2 vel_ = unit_->m_Position - prev_[i_];
            if (tick_ > 0 && Rn::Dot(vel_, prevVel_[i_]) < -0.2f && Rn::Length(vel_) > 0.4f &&
                Rn::Length(prevVel_[i_]) > 0.4f)
                ++reversals_;
            prevVel_[i_] = vel_;
            prev_[i_] = unit_->m_Position;
            CHECK(unit_->m_Position.x >= unit_->m_Radius - 0.01f);
            CHECK(unit_->m_Position.y >= unit_->m_Radius - 0.01f);
            (void)sim_;
        }
    }
    std::printf("    corner jumps=%d reversals=%d\n", jumps_, reversals_);
    CHECK_EQ(jumps_, 0);
    CHECK(reversals_ < 120);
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
    write_(dir_ / "stub.tmj", "{\n  \"width\": 200,\n  \"height\": 200,\n  \"tilewidth\": 1,\n  \"tileheight\": 1\n}\n");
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
      "terrain": "stub.tmj",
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
      "terrain": "stub.tmj",
      "waves": [{"delay": 0.1, "side": "up", "spawns": [{"unit": "crown_infantry", "x": 40, "y": 40}]}]
    })");
    CHECK(!Rn::LoadCatalog(dir_, catalog_, error_));
    CHECK(error_.find("side") != std::string::npos);
}
