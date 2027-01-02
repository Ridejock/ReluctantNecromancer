#include "Test.h"

#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#ifndef RN_DATA_DIR
#define RN_DATA_DIR "data"
#endif

using Rn::f32;
using Rn::i32;
using Rn::u32;
using Rn::usize;

namespace {

enum class BotKind { Kite, Raise, RaiseAssault, RaiseRecall };

struct ExpectedRow {
    const char* m_Encounter;
    const char* m_Allies;
    const char* m_Bot;
    int m_Phase;
    int m_Hp;
    int m_Ticks;
    int m_AllyCount;
    int m_Inf;
    int m_Arc;
    int m_Shd;
};

// Real M2 encounter files, captured from main 583d5e0.
// Accepted independent-harness change: m2_shieldbearer_test, full roster,
// raise+assault, 33.88 s on main and 33.75 s here. Ally 105 recovered off the
// top wall at tick 2024 and kept its target.
constexpr ExpectedRow kBaseline[] = {
    {"m1_first_playable", "0", "kite", 1, 40, 2191, 0, 0, 0, 0},
    {"m1_first_playable", "0", "raise", 1, 100, 1005, 2, 2, 0, 0},
    {"m1_first_playable", "0", "raise+assault", 1, 100, 1005, 2, 2, 0, 0},
    {"m1_first_playable", "0", "raise+recall", 1, 100, 1005, 2, 2, 0, 0},
    {"m2_archer_test", "0", "kite", 1, 34, 2787, 0, 0, 0, 0},
    {"m2_archer_test", "0", "raise", 1, 100, 1719, 5, 4, 1, 0},
    {"m2_archer_test", "0", "raise+assault", 2, 0, 3150, 0, 0, 0, 0},
    {"m2_archer_test", "0", "raise+recall", 1, 100, 1719, 5, 4, 1, 0},
    {"m2_archer_test", "1", "kite", 1, 76, 2800, 0, 0, 0, 0},
    {"m2_archer_test", "1", "raise", 1, 100, 1760, 5, 3, 2, 0},
    {"m2_archer_test", "1", "raise+assault", 2, 0, 4166, 0, 0, 0, 0},
    {"m2_archer_test", "1", "raise+recall", 1, 100, 1760, 5, 3, 2, 0},
    {"m2_archer_test", "full", "kite", 1, 100, 2809, 3, 1, 1, 1},
    {"m2_archer_test", "full", "raise", 1, 100, 2714, 5, 2, 2, 1},
    {"m2_archer_test", "full", "raise+assault", 1, 100, 3941, 4, 1, 2, 1},
    {"m2_archer_test", "full", "raise+recall", 1, 100, 2714, 5, 2, 2, 1},
    {"m2_shieldbearer_test", "0", "kite", 2, 0, 2161, 0, 0, 0, 0},
    {"m2_shieldbearer_test", "0", "raise", 1, 92, 1889, 4, 1, 1, 2},
    {"m2_shieldbearer_test", "0", "raise+assault", 1, 44, 3081, 2, 0, 1, 1},
    {"m2_shieldbearer_test", "0", "raise+recall", 1, 92, 1889, 4, 1, 1, 2},
    {"m2_shieldbearer_test", "1", "kite", 1, 36, 3276, 0, 0, 0, 0},
    {"m2_shieldbearer_test", "1", "raise", 1, 92, 1886, 6, 3, 1, 2},
    {"m2_shieldbearer_test", "1", "raise+assault", 1, 92, 3948, 2, 0, 1, 1},
    {"m2_shieldbearer_test", "1", "raise+recall", 1, 92, 1886, 6, 3, 1, 2},
    {"m2_shieldbearer_test", "full", "kite", 1, 100, 3089, 6, 3, 2, 1},
    {"m2_shieldbearer_test", "full", "raise", 1, 100, 3286, 5, 2, 1, 2},
    {"m2_shieldbearer_test", "full", "raise+assault", 1, 84, 5009, 4, 2, 1, 1},
    {"m2_shieldbearer_test", "full", "raise+recall", 1, 100, 3286, 5, 2, 1, 2},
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

BotKind ParseBot(const char* name)
{
    if (std::string(name) == "kite")
        return BotKind::Kite;
    if (std::string(name) == "raise+assault")
        return BotKind::RaiseAssault;
    if (std::string(name) == "raise+recall")
        return BotKind::RaiseRecall;
    return BotKind::Raise;
}

std::vector<Rn::RosterMember> MakeRoster(int count, bool mixed)
{
    std::vector<Rn::RosterMember> roster_;
    for (int i_ = 0; i_ < count; ++i_) {
        Rn::RosterMember member_;
        member_.m_Identity = static_cast<u32>(10 + i_);
        if (mixed && (i_ % 3) == 1) {
            member_.m_DefId = "undead_archer";
            member_.m_Role = Rn::UnitRole::Archer;
        } else if (mixed && (i_ % 3) == 2) {
            member_.m_DefId = "undead_shieldbearer";
            member_.m_Role = Rn::UnitRole::Shieldbearer;
        } else {
            member_.m_DefId = "undead_infantry";
            member_.m_Role = Rn::UnitRole::Infantry;
        }
        roster_.push_back(member_);
    }
    return roster_;
}

} // namespace

TEST(M2BotTableMatchesBaseline)
{
    CHECK_EQ(static_cast<int>(sizeof(kBaseline) / sizeof(kBaseline[0])), 28);
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    int diffs_ = 0;
    for (const ExpectedRow& expected_ : kBaseline) {
        Rn::Catalog fight_ = catalog_;
        const std::string path_ =
            std::string(RN_DATA_DIR) + "/encounters/" + expected_.m_Encounter + ".json";
        CHECK(path_.find("/encounters/m1_first_playable.json") != std::string::npos ||
              path_.find("/encounters/m2_archer_test.json") != std::string::npos ||
              path_.find("/encounters/m2_shieldbearer_test.json") != std::string::npos);
        CHECK(Rn::LoadEncounterFile(path_, fight_, error_));
        CHECK(fight_.m_Encounter.m_Id == expected_.m_Encounter);
        const int count_ = std::string(expected_.m_Allies) == "full"
                               ? fight_.m_Encounter.m_BindingSlots
                               : std::atoi(expected_.m_Allies);
        const bool mixed_ = std::string(expected_.m_Allies) == "full";
        Rn::Sim sim_;
        CHECK(sim_.StartWithRoster(fight_, MakeRoster(count_, mixed_), error_));
        const BotKind kind_ = ParseBot(expected_.m_Bot);
        int ticks_ = 0;
        for (int i_ = 0; i_ < 8000 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
            Rn::InputFrame input_;
            const Rn::Unit* player_ = sim_.Player();
            const u32 enemyId_ = NearestEnemy(sim_);
            if (player_ != nullptr && enemyId_ != 0) {
                const Rn::Vec2 enemy_ = sim_.FindUnit(enemyId_)->m_Position;
                input_.m_Aim = enemy_;
                input_.m_Fire = true;
                const f32 dist_ = Rn::Distance(player_->m_Position, enemy_);
                if (kind_ == BotKind::Kite || dist_ < 110.0f) {
                    input_.m_MoveX = player_->m_Position.x - enemy_.x;
                    input_.m_MoveY = player_->m_Position.y - enemy_.y;
                }
                SteerOffWalls(sim_, input_);
            }
            if (kind_ != BotKind::Kite && sim_.CountEligibleCorpses() > 0) {
                input_.m_Raise = true;
                for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
                    if (!corpse_.m_Consumed) {
                        input_.m_Aim = corpse_.m_Position;
                        break;
                    }
                }
            }
            if (kind_ == BotKind::RaiseAssault && sim_.GetState().m_HasRaised && enemyId_ != 0 &&
                (i_ % 45) == 0) {
                input_.m_Assault = true;
                input_.m_Aim = sim_.FindUnit(enemyId_)->m_Position;
            }
            if ((kind_ == BotKind::RaiseRecall || kind_ == BotKind::Raise) &&
                sim_.GetState().m_HasRaised && (i_ % 90) == 15) {
                input_.m_Recall = true;
            }
            sim_.Step(input_);
            ticks_ = i_ + 1;
        }
        int allies_ = 0;
        int inf_ = 0;
        int arc_ = 0;
        int shd_ = 0;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (!unit_.m_Alive || unit_.m_Faction != Rn::Faction::Ally)
                continue;
            ++allies_;
            if (unit_.m_Role == Rn::UnitRole::Archer)
                ++arc_;
            else if (unit_.m_Role == Rn::UnitRole::Shieldbearer)
                ++shd_;
            else
                ++inf_;
        }
        const int phase_ = static_cast<int>(sim_.GetState().m_Phase);
        const int hp_ = sim_.Player() != nullptr ? sim_.Player()->m_Health : 0;
        const bool match_ = phase_ == expected_.m_Phase && hp_ == expected_.m_Hp &&
                            ticks_ == expected_.m_Ticks && allies_ == expected_.m_AllyCount &&
                            inf_ == expected_.m_Inf && arc_ == expected_.m_Arc && shd_ == expected_.m_Shd;
        if (!match_) {
            ++diffs_;
            std::printf("    M2 diff %s allies=%s %s got phase=%d hp=%d ticks=%d allies=%d mix=%d/%d/%d\n",
                        expected_.m_Encounter, expected_.m_Allies, expected_.m_Bot, phase_, hp_, ticks_,
                        allies_, inf_, arc_, shd_);
        }
        CHECK(match_);
    }
    std::printf("    M2 bot table diffs=%d\n", diffs_);
}

TEST(M2AcceptedWallRecoveryRow)
{
    // Independent harness: encounter 3, raising+assault, 33.88 s on main 583d5e0
    // and 33.75 s after the wall-stuck recovery. Recorded here as 2025 ticks.
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    const std::string path_ = std::string(RN_DATA_DIR) + "/encounters/m2_shieldbearer_test.json";
    CHECK(Rn::LoadEncounterFile(path_, catalog_, error_));
    CHECK(catalog_.m_Encounter.m_Id == "m2_shieldbearer_test");

    std::vector<Rn::RosterMember> roster_;
    for (int i_ = 0; i_ < 5; ++i_) {
        Rn::RosterMember member_;
        member_.m_Identity = static_cast<u32>(10 + i_);
        member_.m_DefId = "undead_infantry";
        member_.m_Role = Rn::UnitRole::Infantry;
        roster_.push_back(member_);
    }
    Rn::Sim sim_;
    CHECK(sim_.StartWithRoster(catalog_, roster_, error_));

    int ticks_ = 0;
    bool recovered_ = false;
    u32 keptTarget_ = 0;
    for (int i_ = 0; i_ < 8000 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        Rn::InputFrame input_;
        const Rn::Unit* player_ = sim_.Player();
        const u32 enemyId_ = NearestEnemy(sim_);
        if (player_ != nullptr && enemyId_ != 0) {
            const Rn::Vec2 enemy_ = sim_.FindUnit(enemyId_)->m_Position;
            input_.m_Aim = enemy_;
            input_.m_Fire = true;
            if (Rn::Distance(player_->m_Position, enemy_) > 120.0f) {
                input_.m_MoveX = enemy_.x - player_->m_Position.x;
                input_.m_MoveY = enemy_.y - player_->m_Position.y;
            }
        }
        if (sim_.CountEligibleCorpses() > 0) {
            input_.m_Raise = true;
            for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
                if (!corpse_.m_Consumed) {
                    input_.m_Aim = corpse_.m_Position;
                    break;
                }
            }
        }
        if (enemyId_ != 0 && (i_ % 45) == 0) {
            input_.m_Assault = true;
            input_.m_Aim = sim_.FindUnit(enemyId_)->m_Position;
        }
        if ((i_ % 90) == 15)
            input_.m_Recall = true;

        std::vector<u32> targets_;
        std::vector<i32> recover_;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            targets_.push_back(unit_.m_TargetId);
            recover_.push_back(unit_.m_RecoverTicks);
        }
        sim_.Step(input_);
        ticks_ = i_ + 1;
        usize index_ = 0;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (index_ < recover_.size() && recover_[index_] == 0 && unit_.m_RecoverTicks > 0) {
                recovered_ = true;
                keptTarget_ = unit_.m_TargetId;
                CHECK_EQ(unit_.m_TargetId, targets_[index_]);
            }
            ++index_;
        }
    }

    CHECK(recovered_);
    CHECK(keptTarget_ != 0);
    CHECK_EQ(static_cast<int>(sim_.GetState().m_Phase), 1);
    CHECK_EQ(sim_.Player() != nullptr ? sim_.Player()->m_Health : 0, 92);
    CHECK_EQ(ticks_, 2025);
    std::printf("    accepted M2 row enc3 raising+assault ticks=%d time=%.2fs\n", ticks_,
                static_cast<double>(ticks_) / 60.0);
}
