#include "Test.h"

#include "Sim/Campaign.h"
#include "Sim/Data.h"
#include "Ui/Tutorial.h"
#include "Ui/TutorialData.h"

#include <filesystem>
#include <fstream>
#include <string>

#ifndef RN_DATA_DIR
#define RN_DATA_DIR "data"
#endif

using Rn::i32;
using Rn::u32;

namespace {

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

Rn::TutorialDef LoadTutorialOrDie()
{
    Rn::TutorialDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadTutorial(std::filesystem::path(RN_DATA_DIR) / "tutorial.json", def_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    tutorial load error: %s\n", error_.c_str());
    return def_;
}

void WriteFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream out_(path);
    out_ << text;
}

} // namespace

TEST(TutorialJsonLoadsPlaceholders)
{
    const Rn::TutorialDef def_ = LoadTutorialOrDie();
    CHECK(def_.m_Placeholder);
    CHECK(def_.m_Prompts.size() >= 7);
    for (const Rn::TutorialPromptDef& prompt_ : def_.m_Prompts) {
        CHECK(prompt_.m_Text.find("PLACEHOLDER") != std::string::npos);
        CHECK(!prompt_.m_Pause);
    }
    CHECK(def_.m_CapacityIncrease.find("PLACEHOLDER") != std::string::npos);
}

TEST(TutorialUnknownFieldAndTriggerFail)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-tutorial-validate";
    std::filesystem::create_directories(dir_);
    WriteFile(dir_ / "bad.json", R"({
      "dismissHint": "x",
      "pauseTitle": "x",
      "pauseReplayHint": "x",
      "pauseToggleHint": "x",
      "capacityIncrease": "x",
      "panel": {"width": 100, "height": 40, "marginX": 10, "bottom": 80, "textScale": 2, "hintScale": 1, "pauseScale": 2},
      "surprise": 1,
      "prompts": [{"id": "a", "text": "t", "trigger": "playing", "complete": "moved_and_fired"}]
    })");
    Rn::TutorialDef def_;
    std::string error_;
    CHECK(!Rn::LoadTutorial(dir_ / "bad.json", def_, error_));
    CHECK(error_.find("unknown field") != std::string::npos);

    WriteFile(dir_ / "bad.json", R"({
      "dismissHint": "x",
      "pauseTitle": "x",
      "pauseReplayHint": "x",
      "pauseToggleHint": "x",
      "capacityIncrease": "x",
      "panel": {"width": 100, "height": 40, "marginX": 10, "bottom": 80, "textScale": 2, "hintScale": 1, "pauseScale": 2},
      "prompts": [{"id": "a", "text": "t", "trigger": "timer", "complete": "moved_and_fired"}]
    })");
    CHECK(!Rn::LoadTutorial(dir_ / "bad.json", def_, error_));
    CHECK(error_.find("unknown trigger") != std::string::npos);
}

TEST(TutorialMoveAttackCompletesAndShowsOnce)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rn::TutorialDirector director_;
    director_.Start(LoadTutorialOrDie());

    Rn::InputFrame idle_;
    campaign_.Step(idle_);
    director_.Observe(campaign_, idle_, false);
    CHECK(director_.View().m_Visible);
    CHECK(director_.View().m_Id == "move_attack");
    CHECK(!director_.View().m_PauseSim);

    Rn::InputFrame act_;
    act_.m_MoveX = 1.0f;
    act_.m_Fire = true;
    campaign_.Step(act_);
    director_.Observe(campaign_, act_, false);
    CHECK(director_.Completed("move_attack"));
    CHECK(!director_.View().m_Visible || director_.View().m_Id != "move_attack");

    director_.Observe(campaign_, idle_, false);
    CHECK(director_.Completed("move_attack"));
    CHECK(director_.View().m_Id != "move_attack");
}

TEST(TutorialDismissReplayAndToggle)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rn::TutorialDirector director_;
    director_.Start(LoadTutorialOrDie());
    Rn::InputFrame idle_;
    campaign_.Step(idle_);
    director_.Observe(campaign_, idle_, false);
    CHECK(director_.View().m_Id == "move_attack");
    director_.Observe(campaign_, idle_, true);
    CHECK(!director_.View().m_Visible);
    CHECK(director_.Completed("move_attack"));

    CHECK(director_.Replay("move_attack"));
    CHECK(director_.View().m_Visible);
    CHECK(director_.View().m_Id == "move_attack");

    director_.SetEnabled(false);
    director_.Observe(campaign_, idle_, false);
    CHECK(!director_.View().m_Visible);
    CHECK(!director_.Enabled());
}

TEST(TutorialDoesNotAlterSimHash)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign a_;
    Rn::Campaign b_;
    std::string error_;
    CHECK(a_.Start(catalog_, error_));
    CHECK(b_.Start(catalog_, error_));
    Rn::TutorialDirector director_;
    director_.Start(LoadTutorialOrDie());
    Rn::InputFrame input_;
    input_.m_MoveY = 1.0f;
    input_.m_Fire = true;
    for (int i_ = 0; i_ < 30; ++i_) {
        a_.Step(input_);
        b_.Step(input_);
        director_.Observe(a_, input_, false);
    }
    CHECK_EQ(a_.GetSim().Hash(), b_.GetSim().Hash());
}

TEST(TutorialAssaultDoesNotCompleteBeforePrompt)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rn::TutorialDirector director_;
    director_.Start(LoadTutorialOrDie());
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {400.0f, 360.0f};
    campaign_.Step(assault_);
    director_.Observe(campaign_, assault_, false);
    CHECK(!director_.Completed("assault"));
    CHECK(director_.View().m_Id != "assault");
}

TEST(TutorialCapacityWaitsForBlockedRaise)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    Rn::Campaign campaign_;
    std::string error_;
    CHECK(campaign_.Start(catalog_, error_));
    Rn::TutorialDirector director_;
    director_.Start(LoadTutorialOrDie());
    Rn::Sim& sim_ = campaign_.GetSim();
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    for (int i_ = 0; i_ < 3; ++i_) {
        const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
        sim_.DebugDamage(enemy_, 1000);
        Rn::InputFrame raise_;
        raise_.m_Raise = true;
        raise_.m_Aim = sim_.GetState().m_Corpses.back().m_Position;
        campaign_.Step(raise_);
        director_.Observe(campaign_, raise_, false);
        for (int t_ = 0; t_ < catalog_.m_Combat.m_Raise.m_CooldownTicks + 1; ++t_) {
            campaign_.Step({});
            director_.Observe(campaign_, {}, false);
        }
    }
    CHECK_EQ(sim_.GetState().m_BindingUsed, 3);
    CHECK(!director_.Completed("at_capacity"));
    for (int i_ = 0; i_ < 8 && director_.View().m_Id != "at_capacity"; ++i_) {
        if (director_.View().m_Visible)
            director_.Observe(campaign_, {}, true);
        campaign_.Step({});
        director_.Observe(campaign_, {}, false);
    }
    const u32 extra_ = sim_.DebugSpawn("crown_infantry", {448.0f, 360.0f});
    sim_.DebugDamage(extra_, 1000);
    Rn::InputFrame blocked_;
    blocked_.m_Raise = true;
    blocked_.m_Aim = sim_.GetState().m_Corpses.back().m_Position;
    campaign_.Step(blocked_);
    director_.Observe(campaign_, blocked_, false);
    CHECK(!director_.Completed("at_capacity"));
    for (int i_ = 0; i_ < 8 && director_.View().m_Id != "at_capacity"; ++i_) {
        if (director_.View().m_Visible)
            director_.Observe(campaign_, {}, true);
        campaign_.Step({});
        director_.Observe(campaign_, {}, false);
    }
    CHECK(director_.View().m_Id == "at_capacity");
    campaign_.Step(blocked_);
    director_.Observe(campaign_, blocked_, false);
    CHECK(director_.Completed("at_capacity"));
}

TEST(Act1CampaignFilesArePlaceholders)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    CHECK_EQ(static_cast<i32>(catalog_.m_Encounters.size()), 3);
    CHECK_EQ(catalog_.m_Encounters[0].m_BindingSlots, 3);
    CHECK_EQ(catalog_.m_Encounters[1].m_BindingSlots, 5);
    CHECK_EQ(catalog_.m_Encounters[2].m_BindingSlots, 7);
    for (const Rn::EncounterDef& encounter_ : catalog_.m_Encounters) {
        CHECK(encounter_.m_Placeholder);
        CHECK(encounter_.m_Title.find("PLACEHOLDER") != std::string::npos);
        CHECK(encounter_.m_Objective == "eliminate");
        CHECK(!encounter_.m_Waves.empty());
        CHECK(!encounter_.m_Waves.front().m_Side.empty());
    }
}
