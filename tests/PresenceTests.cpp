#include "Test.h"

#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numbers>
#include <string>
#include <vector>

using Rn::f32;
using Rn::u32;
using Rn::usize;

namespace {

constexpr Rn::Vec2 kCenter{640.0f, 360.0f};
constexpr const char* kStandIn = "presence_stand_in";
constexpr const char* kPresence = R"({"radius": 36, "strength": 0.25})";

std::string ReadText(const std::filesystem::path& path)
{
    std::ifstream in_(path);
    return {std::istreambuf_iterator<char>(in_), std::istreambuf_iterator<char>()};
}

bool LoadFixture(const std::string& presence, Rn::Catalog& catalog, std::string& error,
                 const std::string& faction = "enemy")
{
    const std::filesystem::path data_(RN_DATA_DIR);
    std::string units_ = ReadText(data_ / "units.json");
    const usize id_ = units_.find("\"id\": \"crown_infantry\"");
    const usize begin_ = units_.rfind('{', id_);
    const usize end_ = units_.find('}', id_);
    std::string standIn_ = units_.substr(begin_, end_ - begin_ + 1);
    standIn_.replace(standIn_.find("crown_infantry"), std::string("crown_infantry").size(), kStandIn);
    standIn_.insert(1, "\"presence\": " + presence + ",");
    if (faction != "enemy")
        standIn_.replace(standIn_.find("\"enemy\""), std::string("\"enemy\"").size(),
                         "\"" + faction + "\"");
    units_.insert(units_.rfind(']'), "," + standIn_);

    const auto dir_ = std::filesystem::temp_directory_path() / "rn-presence";
    std::filesystem::create_directories(dir_);
    {
        std::ofstream out_(dir_ / "units.json");
        out_ << units_;
    }
    return Rn::LoadCatalogFromFiles(dir_ / "units.json", data_ / "combat.json",
                                    data_ / "encounters" / "m1_first_playable.json", catalog, error);
}

Rn::Catalog Fixture(bool enabled = true)
{
    Rn::Catalog catalog_;
    std::string error_;
    const bool ok_ = LoadFixture(kPresence, catalog_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    load error: %s\n", error_.c_str());
    catalog_.m_Encounter.m_Waves.clear();
    catalog_.m_Encounter.m_PlayerPosition = {100.0f, 100.0f};
    if (!enabled) {
        for (Rn::UnitDef& def_ : catalog_.m_Units)
            def_.m_Presence.reset();
    }
    return catalog_;
}

Rn::Vec2 Polar(f32 angle, f32 distance)
{
    return kCenter + Rn::Vec2{std::cos(angle), std::sin(angle)} * distance;
}

struct Scene {
    Rn::Sim m_Sim;
    u32 m_Commander = 0;
    std::vector<u32> m_Soldiers;
};

void Start(Scene& scene, const Rn::Catalog& catalog)
{
    std::string error_;
    CHECK(scene.m_Sim.Start(catalog, error_));
}

u32 Spawn(Rn::Sim& sim, const std::string& def, Rn::Vec2 position)
{
    const u32 id_ = sim.DebugSpawn(def, position);
    CHECK(id_ != 0);
    if (sim.FindUnit(id_)->m_Faction == Rn::Faction::Enemy)
        sim.DebugForceTarget(id_, 0);
    return id_;
}

Scene CrownScene(bool enabled)
{
    Scene scene_;
    Start(scene_, Fixture(enabled));
    Rn::Sim& sim_ = scene_.m_Sim;
    scene_.m_Commander = Spawn(sim_, kStandIn, kCenter);
    const std::vector<std::string> types_{"crown_infantry", "crown_archer", "crown_infantry",
                                          "crown_shieldbearer", "crown_infantry", "crown_archer"};
    for (usize i_ = 0; i_ < types_.size(); ++i_) {
        const f32 angle_ = static_cast<f32>(i_) * 2.0f * std::numbers::pi_v<f32> /
                           static_cast<f32>(types_.size());
        const Rn::UnitDef* def_ = sim_.GetCatalog().FindUnit(types_[i_]);
        const u32 id_ = Spawn(sim_, types_[i_], Polar(angle_, 12.0f + def_->m_Radius));
        scene_.m_Soldiers.push_back(id_);
    }
    return scene_;
}

bool Same(Rn::Vec2 a, Rn::Vec2 b)
{
    return a.x == b.x && a.y == b.y;
}

} // namespace

TEST(PresenceCrownSoldiersMakeRoomAtNormalSpeed)
{
    Scene on_ = CrownScene(true);
    Scene off_ = CrownScene(false);
    const Rn::PresenceDef presence_ = *on_.m_Sim.GetCatalog().FindUnit(kStandIn)->m_Presence;
    bool exceeded_ = false;
    for (int tick_ = 0; tick_ < 3 * Rn::kSimHz; ++tick_) {
        const auto before_ = on_.m_Sim.GetState().m_Units;
        on_.m_Sim.Step({});
        off_.m_Sim.Step({});
        for (usize i_ = 0; i_ < before_.size(); ++i_) {
            const Rn::Unit& unit_ = on_.m_Sim.GetState().m_Units[i_];
            if (Rn::Distance(before_[i_].m_Position, unit_.m_Position) >
                unit_.m_Speed * Rn::kSimDt + 0.0001f)
                exceeded_ = true;
        }
    }
    CHECK(!exceeded_);
    const Rn::Vec2 center_ = on_.m_Sim.FindUnit(on_.m_Commander)->m_Position;
    CHECK(Same(center_, kCenter));
    for (u32 id_ : on_.m_Soldiers) {
        const f32 distance_ = Rn::Distance(center_, on_.m_Sim.FindUnit(id_)->m_Position);
        CHECK(distance_ >= presence_.m_Radius - 0.001f);
        CHECK(distance_ <= presence_.m_Radius + 0.5f);
        CHECK(Rn::Distance(kCenter, off_.m_Sim.FindUnit(id_)->m_Position) < presence_.m_Radius);
    }
}

TEST(PresenceSoldiersWalkAroundSuperior)
{
    for (const bool coincident_ : {false, true}) {
        Scene scene_;
        Start(scene_, Fixture());
        Rn::Sim& sim_ = scene_.m_Sim;
        const u32 commander_ = Spawn(sim_, kStandIn, kCenter);
        const Rn::Vec2 targetPos_ = kCenter + Rn::Vec2{120.0f, 0.0f};
        const u32 target_ = Spawn(sim_, "undead_infantry", targetPos_);
        const u32 soldier_ =
            Spawn(sim_, "crown_infantry", coincident_ ? kCenter : kCenter - Rn::Vec2{60.0f, 0.0f});
        sim_.DebugForceTarget(soldier_, target_);
        bool exceeded_ = false;
        for (int tick_ = 0; tick_ < 3 * Rn::kSimHz; ++tick_) {
            sim_.DebugSetUnitPosition(commander_, kCenter);
            sim_.DebugSetUnitPosition(target_, targetPos_);
            const Rn::Vec2 before_ = sim_.FindUnit(soldier_)->m_Position;
            sim_.Step({});
            const Rn::Unit* unit_ = sim_.FindUnit(soldier_);
            if (Rn::Distance(before_, unit_->m_Position) > unit_->m_Speed * Rn::kSimDt + 0.0001f)
                exceeded_ = true;
        }
        CHECK(!exceeded_);
        CHECK(Rn::Distance(sim_.FindUnit(soldier_)->m_Position,
                           sim_.FindUnit(commander_)->m_Position) >= 35.999f);
        CHECK(sim_.FindUnit(soldier_)->m_Position.x > kCenter.x);
    }
}

TEST(PresenceDoesNotAffectUndeadOrPlayer)
{
    for (const bool mixed_ : {false, true}) {
        Scene scenes_[2];
        std::vector<u32> ids_;
        for (int n_ = 0; n_ < 2; ++n_) {
            Rn::Catalog catalog_ = Fixture(n_ == 0);
            // Isolate steering from AI target selection and combat.
            for (Rn::UnitDef& def_ : catalog_.m_Units) {
                def_.m_AggroRange = 0.0f;
                def_.m_AttackDamage = 0;
            }
            catalog_.m_Encounter.m_PlayerPosition = kCenter + Rn::Vec2{25.0f, 0.0f};
            Scene& scene_ = scenes_[n_];
            Start(scene_, catalog_);
            Rn::Sim& sim_ = scene_.m_Sim;
            scene_.m_Commander = Spawn(sim_, kStandIn, kCenter);
            ids_.clear();
            ids_.push_back(sim_.GetState().m_PlayerId);
            ids_.push_back(Spawn(sim_, "undead_infantry", kCenter + Rn::Vec2{0.0f, 26.0f}));
            ids_.push_back(Spawn(sim_, "undead_archer", kCenter + Rn::Vec2{0.0f, -26.0f}));
            ids_.push_back(Spawn(sim_, "undead_shieldbearer", kCenter + Rn::Vec2{28.0f, -2.0f}));
            if (mixed_) {
                scene_.m_Soldiers.push_back(
                    Spawn(sim_, "crown_infantry", kCenter + Rn::Vec2{-25.0f, 0.0f}));
            }
        }
        Rn::Sim& on_ = scenes_[0].m_Sim;
        Rn::Sim& off_ = scenes_[1].m_Sim;
        bool same_ = true;
        for (int tick_ = 0; tick_ < 3 * Rn::kSimHz; ++tick_) {
            on_.Step({});
            off_.Step({});
            for (usize i_ = 0; i_ < ids_.size(); ++i_) {
                const Rn::Unit* a_ = on_.FindUnit(ids_[i_]);
                const Rn::Unit* b_ = off_.FindUnit(ids_[i_]);
                if (a_->m_Alive != b_->m_Alive || !Same(a_->m_Position, b_->m_Position)) {
                    if (same_)
                        std::printf("    presence mismatch mixed=%d tick=%d unit=%zu\n", mixed_,
                                    tick_, i_);
                    same_ = false;
                }
            }
        }
        CHECK(same_);
        if (mixed_) {
            const u32 id_ = scenes_[0].m_Soldiers.front();
            CHECK(!Same(on_.FindUnit(id_)->m_Position, off_.FindUnit(id_)->m_Position));
        }
    }
}

TEST(PresenceIsDeterministic)
{
    Scene a_ = CrownScene(true);
    Scene b_ = CrownScene(true);
    bool same_ = true;
    for (int tick_ = 0; tick_ < 3 * Rn::kSimHz; ++tick_) {
        a_.m_Sim.Step({});
        b_.m_Sim.Step({});
        same_ = same_ && a_.m_Sim.Hash() == b_.m_Sim.Hash();
    }
    CHECK(same_);
    for (usize i_ = 0; i_ < a_.m_Sim.GetState().m_Units.size(); ++i_) {
        CHECK(Same(a_.m_Sim.GetState().m_Units[i_].m_Position,
                   b_.m_Sim.GetState().m_Units[i_].m_Position));
    }
}

TEST(PresenceEndsWhenSuperiorDies)
{
    Rn::Catalog catalog_ = Fixture();
    Scene scene_;
    Start(scene_, catalog_);
    Rn::Sim& sim_ = scene_.m_Sim;
    const u32 commander_ = Spawn(sim_, kStandIn, kCenter);
    const Rn::Vec2 position_ = kCenter + Rn::Vec2{25.0f, 0.0f};
    const u32 soldier_ = Spawn(sim_, "crown_infantry", position_);
    sim_.DebugDamage(commander_, 1000);
    for (int tick_ = 0; tick_ < Rn::kSimHz; ++tick_)
        sim_.Step({});
    CHECK(Same(sim_.FindUnit(soldier_)->m_Position, position_));
}

TEST(PresenceIsDormantInShippingData)
{
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    for (const Rn::UnitDef& def_ : catalog_.m_Units)
        CHECK(!def_.m_Presence.has_value());
    CHECK(catalog_.FindUnit(kStandIn) == nullptr);

    const Rn::Catalog fixture_ = Fixture();
    const Rn::UnitDef* standIn_ = fixture_.FindUnit(kStandIn);
    CHECK(standIn_ != nullptr);
    if (standIn_ != nullptr && standIn_->m_Presence) {
        CHECK_EQ(standIn_->m_Presence->m_Radius, 36.0f);
        CHECK_EQ(standIn_->m_Presence->m_Strength, 0.25f);
    } else {
        CHECK(false);
    }
}

TEST(PresenceInvalidDataFails)
{
    struct Invalid {
        const char* m_Json;
        const char* m_Error;
    };
    const std::vector<Invalid> cases_{
        {"null", "presence"},
        {"[]", "presence"},
        {"{}", "presence.radius"},
        {R"({"radius": 36})", "presence.strength"},
        {R"({"radius": 36, "strength": 0.25, "extra": 1})", "unknown field"},
        {R"({"radius": "36", "strength": 0.25})", "presence.radius"},
        {R"({"radius": 0, "strength": 0.25})", "presence.radius"},
        {R"({"radius": 12, "strength": 0.25})", "presence.radius"},
        {R"({"radius": 36, "strength": 0})", "presence.strength"},
        {R"({"radius": 36, "strength": -1})", "presence.strength"},
        {R"({"radius": 36, "strength": 1.1})", "presence.strength"},
        {R"({"radius": 36, "strength": 1e999})", "presence"},
    };
    for (const Invalid& invalid_ : cases_) {
        Rn::Catalog catalog_;
        std::string error_;
        CHECK(!LoadFixture(invalid_.m_Json, catalog_, error_));
        if (error_.find(invalid_.m_Error) == std::string::npos)
            std::printf("    unexpected presence error for %s: %s\n", invalid_.m_Json,
                        error_.c_str());
        CHECK(error_.find(invalid_.m_Error) != std::string::npos);
    }
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(!LoadFixture(kPresence, catalog_, error_, "ally"));
    CHECK(error_.find("presence") != std::string::npos);
}
