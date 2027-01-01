#include "Test.h"

#include "Fx/Effects.h"
#include "Fx/EffectsData.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#ifndef RN_DATA_DIR
#define RN_DATA_DIR "data"
#endif

using Rn::i32;
using Rn::u32;
using Rn::u64;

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

Rn::EffectsDef LoadEffectsOrDie()
{
    Rn::EffectsDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadEffects(std::filesystem::path(RN_DATA_DIR) / "effects.json", def_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    effects load error: %s\n", error_.c_str());
    return def_;
}

void WriteFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream out_(path);
    out_ << text;
}

u32 FirstEnemy(const Rn::Sim& sim)
{
    for (const Rn::Unit& unit_ : sim.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
            return unit_.m_Id;
    }
    return 0;
}

} // namespace

TEST(EffectsJsonLoads)
{
    const Rn::EffectsDef def_ = LoadEffectsOrDie();
    CHECK(def_.m_Pool.m_Capacity >= 8);
    CHECK(def_.m_Raise.m_ParticleCount > 0);
    CHECK(def_.m_Camera.m_ShakeMaxOffset <= 8.0f);
}

TEST(EffectsJsonUnknownFieldFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-effects-validate";
    std::filesystem::create_directories(dir_);
    std::ifstream in_(std::filesystem::path(RN_DATA_DIR) / "effects.json");
    std::string text_((std::istreambuf_iterator<char>(in_)), std::istreambuf_iterator<char>());
    const auto pos_ = text_.find("\"capacity\": 512");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"capacity\": 512").size(), "\"capacity\": 512, \"extra\": 1");
    WriteFile(dir_ / "effects.json", text_);
    Rn::EffectsDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadEffects(dir_ / "effects.json", def_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);
    CHECK(error_.find("pool") != std::string::npos);
}

TEST(EffectsJsonBadValueFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-effects-validate";
    std::filesystem::create_directories(dir_);
    std::ifstream in_(std::filesystem::path(RN_DATA_DIR) / "effects.json");
    std::string text_((std::istreambuf_iterator<char>(in_)), std::istreambuf_iterator<char>());
    const auto pos_ = text_.find("\"capacity\": 512");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"capacity\": 512").size(), "\"capacity\": 0");
    WriteFile(dir_ / "effects.json", text_);
    Rn::EffectsDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadEffects(dir_ / "effects.json", def_, error_);
    CHECK(!ok_);
    CHECK(error_.find("capacity") != std::string::npos);
}

TEST(ParticlePoolCapRespected)
{
    const Rn::EffectsDef def_ = LoadEffectsOrDie();
    Rn::Effects fx_;
    fx_.Start(def_, 1280.0f, 720.0f);
    const i32 spawned_ = fx_.DebugBurst(def_.m_Pool.m_Capacity + 80);
    CHECK_EQ(spawned_, def_.m_Pool.m_Capacity);
    CHECK_EQ(fx_.LiveParticles(), def_.m_Pool.m_Capacity);
    CHECK(fx_.LiveParticles() <= fx_.ParticleCap());
    fx_.Tick();
    CHECK(fx_.LiveParticles() <= fx_.ParticleCap());
}

TEST(EffectsNeverMutateSim)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    for (int i_ = 0; i_ < 180; ++i_) {
        Rn::InputFrame input_;
        input_.m_Fire = true;
        input_.m_Aim = {900.0f, 360.0f};
        sim_.Step(input_);
        const u64 before_ = sim_.Hash();
        fx_.Observe(sim_.GetState());
        fx_.Tick();
        CHECK_EQ(sim_.Hash(), before_);
    }
}

TEST(SimHashUnchangedWithEffectsOnOrOff)
{
    auto run_ = [](bool effectsOn) {
        Rn::Sim sim_;
        std::string error_;
        CHECK(sim_.Start(LoadCatalogOrDie(), error_));
        Rn::Effects fx_;
        fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
        fx_.SetEnabled(effectsOn);
        fx_.Observe(sim_.GetState());
        std::vector<u64> hashes_;
        for (int i_ = 0; i_ < 900 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
            Rn::InputFrame input_;
            const Rn::Unit* player_ = sim_.Player();
            const u32 enemyId_ = FirstEnemy(sim_);
            if (enemyId_ != 0 && player_ != nullptr) {
                input_.m_Aim = sim_.FindUnit(enemyId_)->m_Position;
                input_.m_Fire = true;
            }
            if (sim_.CountEligibleCorpses() > 0) {
                input_.m_Raise = true;
                input_.m_Aim = sim_.GetState().m_Corpses.front().m_Position;
            }
            sim_.Step(input_);
            fx_.Observe(sim_.GetState());
            fx_.Tick();
            hashes_.push_back(sim_.Hash());
        }
        return hashes_;
    };
    const std::vector<u64> on_ = run_(true);
    const std::vector<u64> off_ = run_(false);
    CHECK(!on_.empty());
    CHECK_EQ(on_.size(), off_.size());
    for (Rn::usize i_ = 0; i_ < on_.size() && i_ < off_.size(); ++i_)
        CHECK_EQ(on_[i_], off_[i_]);
}

TEST(FailedRaiseSpawnsNoSuccessEffect)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = {100.0f, 100.0f};
    sim_.Step(raise_);
    fx_.Observe(sim_.GetState());
    CHECK(fx_.Runes().empty());
    CHECK(fx_.Casts().empty());
}

TEST(SuccessfulRaiseSpawnsRune)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
    sim_.DebugDamage(enemy_, 100);
    sim_.Step({});
    fx_.Observe(sim_.GetState());
    CHECK(!sim_.GetState().m_Corpses.empty());
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpse_.x - 30.0f, corpse_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse_;
    sim_.Step(raise_);
    fx_.Observe(sim_.GetState());
    CHECK(!fx_.Runes().empty());
    CHECK(!fx_.Casts().empty());
}

TEST(EffectsBattlePerfSmoke)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    catalog_.m_Encounter.m_BindingSlots = 18;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), catalog_.m_Encounter.m_ArenaWidth,
              catalog_.m_Encounter.m_ArenaHeight);
    fx_.Observe(sim_.GetState());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    for (int i_ = 0; i_ < 18; ++i_) {
        sim_.DebugSpawn("undead_infantry", {430.0f + static_cast<float>(i_ % 6) * 22.0f,
                                            300.0f + static_cast<float>(i_ / 6) * 22.0f});
    }
    for (int i_ = 0; i_ < 16; ++i_) {
        sim_.DebugSpawn(i_ % 3 == 0 ? "crown_archer" : "crown_infantry",
                        {860.0f + static_cast<float>(i_ % 4) * 24.0f,
                         220.0f + static_cast<float>(i_ / 4) * 28.0f});
    }
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {900.0f, 320.0f};
    sim_.Step(assault_);
    fx_.Observe(sim_.GetState());
    fx_.Tick();

    const auto start_ = std::chrono::steady_clock::now();
    i32 peak_ = 0;
    for (int i_ = 0; i_ < 600; ++i_) {
        Rn::InputFrame input_;
        input_.m_Fire = (i_ % 8) == 0;
        input_.m_Aim = {900.0f, 320.0f};
        sim_.Step(input_);
        fx_.Observe(sim_.GetState());
        fx_.Tick();
        peak_ = std::max(peak_, fx_.LiveParticles());
        CHECK(fx_.LiveParticles() <= fx_.ParticleCap());
    }
    const auto end_ = std::chrono::steady_clock::now();
    const double ms_ =
        std::chrono::duration<double, std::milli>(end_ - start_).count();
    std::printf("    effects smoke: 600 ticks, %.2f ms total, %.3f ms/tick, peak particles %d / %d\n",
                ms_, ms_ / 600.0, peak_, fx_.ParticleCap());
    CHECK(peak_ <= fx_.ParticleCap());
    CHECK(sim_.GetState().m_Tick > 60);
}
