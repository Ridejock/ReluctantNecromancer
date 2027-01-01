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

void StepObserve(Rn::Sim& sim, Rn::Effects& fx, const Rn::InputFrame& input = {})
{
    sim.Step(input);
    fx.Observe(sim.GetState());
    fx.Tick();
}

TEST(SoulBoltTrailKeyedByProjectile)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = {900.0f, 360.0f};
    StepObserve(sim_, fx_, fire_);
    CHECK(!sim_.GetState().m_Projectiles.empty());
    const u32 id_ = sim_.GetState().m_Projectiles.front().m_Id;
    StepObserve(sim_, fx_);
    CHECK(!fx_.Trails().empty());
    bool saw_ = false;
    for (const Rn::TrailPoint& trail_ : fx_.Trails()) {
        CHECK_EQ(trail_.m_ProjectileId, id_);
        CHECK(trail_.m_Width > 0.0f);
        saw_ = true;
    }
    CHECK(saw_);
}

TEST(SoulBoltImpactSpawnsSparks)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {470.0f, 360.0f});
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = sim_.FindUnit(enemy_)->m_Position;
    bool hit_ = false;
    for (int i_ = 0; i_ < 40; ++i_) {
        StepObserve(sim_, fx_, fire_);
        fire_.m_Fire = false;
        if (sim_.FindUnit(enemy_) != nullptr && sim_.FindUnit(enemy_)->m_Health < 36) {
            hit_ = true;
            break;
        }
    }
    CHECK(hit_);
    CHECK(fx_.LiveParticles() > 0);
}

TEST(HitFlashAppearsOnDamagedUnit)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {500.0f, 360.0f});
    fx_.Observe(sim_.GetState());
    sim_.DebugDamage(enemy_, 4);
    fx_.Observe(sim_.GetState());
    fx_.Tick();
    CHECK(fx_.HitFlash(enemy_) > 0.0f);
    CHECK(fx_.HitFlashColor(enemy_).m_R > 0.9f);
}

TEST(EnemyAndAllyDeathsDiffer)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {520.0f, 360.0f});
    fx_.Observe(sim_.GetState());
    sim_.DebugDamage(enemy_, 100);
    StepObserve(sim_, fx_);
    CHECK(!fx_.Rings().empty());
    const i32 afterEnemy_ = fx_.LiveParticles(Rn::ParticleKind::Spark);
    CHECK(afterEnemy_ > 0);

    const u32 ally_ = sim_.DebugSpawn("undead_infantry", {540.0f, 360.0f});
    fx_.Observe(sim_.GetState());
    sim_.DebugDamage(ally_, 100);
    StepObserve(sim_, fx_);
    CHECK(fx_.LiveParticles(Rn::ParticleKind::Wisp) > 0);
}

TEST(ReleaseSpawnsWisps)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {440.0f, 360.0f});
    sim_.DebugDamage(enemy_, 100);
    StepObserve(sim_, fx_);
    CHECK(!sim_.GetState().m_Corpses.empty());
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpse_.x - 24.0f, corpse_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse_;
    StepObserve(sim_, fx_, raise_);
    for (int i_ = 0; i_ < 900 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Enemy)
                sim_.DebugDamage(unit_.m_Id, 100);
        }
        StepObserve(sim_, fx_);
    }
    CHECK(sim_.GetState().m_Phase == Rn::BattlePhase::Victory);
    u32 ally_ = 0;
    Rn::Vec2 allyPos_{};
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally) {
            ally_ = unit_.m_Id;
            allyPos_ = unit_.m_Position;
            break;
        }
    }
    CHECK(ally_ != 0);
    const i32 wispsBefore_ = fx_.LiveParticles(Rn::ParticleKind::Wisp);
    Rn::InputFrame release_;
    release_.m_Release = true;
    release_.m_Aim = allyPos_;
    StepObserve(sim_, fx_, release_);
    CHECK(fx_.LiveParticles(Rn::ParticleKind::Wisp) > wispsBefore_);
}

TEST(OrderMarkersPulseAndRipple)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {700.0f, 360.0f};
    StepObserve(sim_, fx_, assault_);
    CHECK(!fx_.Rings().empty());
    Rn::InputFrame recall_;
    recall_.m_Recall = true;
    StepObserve(sim_, fx_, recall_);
    CHECK(fx_.Rings().size() >= 1);
}

TEST(WindupGlintDedupAndCooldown)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Observe(sim_.GetState());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 archer_ = sim_.DebugSpawn("crown_archer", {560.0f, 360.0f});
    i32 maxGlints_ = 0;
    bool sawGlint_ = false;
    Rn::Vec2 lastPos_{};
    for (int i_ = 0; i_ < 180; ++i_) {
        StepObserve(sim_, fx_);
        i32 live_ = 0;
        for (const Rn::TimedMark& glint_ : fx_.Glints()) {
            if (glint_.m_UnitId == archer_) {
                ++live_;
                lastPos_ = glint_.m_Position;
                sawGlint_ = true;
            }
        }
        maxGlints_ = std::max(maxGlints_, live_);
        const Rn::Unit* unit_ = sim_.FindUnit(archer_);
        if (sawGlint_ && unit_ != nullptr && unit_->m_Alive)
            CHECK(Rn::Distance(lastPos_, unit_->m_Position) < 0.01f);
    }
    CHECK(sawGlint_);
    CHECK(maxGlints_ <= 1);
}

TEST(ReduceEffectsScalesFlashAndParticles)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::Effects full_;
    Rn::Effects reduced_;
    full_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    reduced_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    reduced_.SetReduce(true);
    full_.Observe(sim_.GetState());
    reduced_.Observe(sim_.GetState());
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {500.0f, 360.0f});
    full_.Observe(sim_.GetState());
    reduced_.Observe(sim_.GetState());
    sim_.DebugDamage(enemy_, 4);
    full_.Observe(sim_.GetState());
    reduced_.Observe(sim_.GetState());
    CHECK(full_.HitFlash(enemy_) > reduced_.HitFlash(enemy_));
    CHECK(reduced_.HitFlash(enemy_) > 0.0f);
    CHECK(reduced_.LiveParticles() <= full_.LiveParticles());
    CHECK(reduced_.HudPulseScale() < 1.0f);
}

TEST(ParticleCapPriorityKeepsHigh)
{
    Rn::EffectsDef def_ = LoadEffectsOrDie();
    def_.m_Pool.m_Capacity = 8;
    Rn::Effects fx_;
    fx_.Start(def_, 1280.0f, 720.0f);
    CHECK_EQ(fx_.DebugBurst(8, Rn::FxPriority::Low), 8);
    CHECK_EQ(fx_.LiveParticles(), 8);
    CHECK_EQ(fx_.DebugBurst(3, Rn::FxPriority::High), 3);
    CHECK_EQ(fx_.LiveParticles(), 8);
    CHECK_EQ(fx_.LiveParticles(Rn::FxPriority::High), 3);
    CHECK_EQ(fx_.DebugBurst(2, Rn::FxPriority::Low), 0);
}

TEST(AmbientOffClearsMotes)
{
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.Tick();
    CHECK(fx_.LiveParticles(Rn::ParticleKind::Mote) > 0);
    fx_.SetAmbientEnabled(false);
    CHECK_EQ(fx_.LiveParticles(Rn::ParticleKind::Mote), 0);
    CHECK(fx_.Fog().empty());
}

TEST(EffectsJsonNewFieldBoundsAndRejects)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-effects-validate";
    std::filesystem::create_directories(dir_);
    std::ifstream in_(std::filesystem::path(RN_DATA_DIR) / "effects.json");
    std::string text_((std::istreambuf_iterator<char>(in_)), std::istreambuf_iterator<char>());

    auto writeAndLoad_ = [&](const std::string& body, std::string& error) {
        WriteFile(dir_ / "effects.json", body);
        Rn::EffectsDef def_;
        return Rn::LoadEffects(dir_ / "effects.json", def_, error);
    };

    std::string kick_ = text_;
    const auto kickPos_ = kick_.find("\"playerKick\": 2.4");
    CHECK(kickPos_ != std::string::npos);
    kick_.replace(kickPos_, std::string("\"playerKick\": 2.4").size(), "\"playerKick\": 9");
    std::string error_;
    CHECK(!writeAndLoad_(kick_, error_));
    CHECK(error_.find("playerKick") != std::string::npos);

    std::string shake_ = text_;
    const auto shakePos_ = shake_.find("\"healthShake\": 3.0");
    CHECK(shakePos_ != std::string::npos);
    shake_.replace(shakePos_, std::string("\"healthShake\": 3.0").size(), "\"healthShake\": 9");
    CHECK(!writeAndLoad_(shake_, error_));
    CHECK(error_.find("healthShake") != std::string::npos);

    std::string missing_ = text_;
    const auto coolPos_ = missing_.find("\"windupCooldown\": 0.5,");
    CHECK(coolPos_ != std::string::npos);
    missing_.replace(coolPos_, std::string("\"windupCooldown\": 0.5,").size(), "");
    CHECK(!writeAndLoad_(missing_, error_));
    CHECK(error_.find("windupCooldown") != std::string::npos);

    std::string unknown_ = text_;
    const auto flashPos_ = unknown_.find("\"flashScale\": 0.4");
    CHECK(flashPos_ != std::string::npos);
    unknown_.replace(flashPos_, std::string("\"flashScale\": 0.4").size(),
                     "\"flashScale\": 0.4, \"extra\": 1");
    CHECK(!writeAndLoad_(unknown_, error_));
    CHECK(error_.find("unknown field") != std::string::npos);
}
