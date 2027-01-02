#include "Test.h"

#include "Fx/UnitSpriteData.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using Rn::f32;
using Rn::u32;
using Rn::u64;
using Rn::usize;

namespace {

constexpr Rn::Vec2 kCenter{640.0f, 360.0f};
constexpr const char* kStandIn = "sweep_stand_in";

std::string ReadText(const std::filesystem::path& path)
{
    std::ifstream in_(path);
    return {std::istreambuf_iterator<char>(in_), std::istreambuf_iterator<char>()};
}

std::string ObjectWithId(const std::string& text, const std::string& id)
{
    const usize at_ = text.find("\"id\": \"" + id + "\"");
    const usize begin_ = text.rfind('{', at_);
    return text.substr(begin_, text.find('}', at_) - begin_ + 1);
}

// Test-only fixture: a stand-in copy of Crown infantry that uses the dormant royal_sweep attack
// type, plus speed-0 copies of the victims so geometry is not disturbed by pursuit movement.
bool LoadFixture(Rn::Catalog& catalog, std::string& error, const std::string& type = "royal_sweep",
                 const std::string& replace = "")
{
    const std::filesystem::path data_(RN_DATA_DIR);
    std::string units_ = ReadText(data_ / "units.json");
    if (!replace.empty()) {
        const std::string from_ = replace.substr(0, replace.find('='));
        const usize at_ = units_.find(from_);
        if (at_ == std::string::npos)
            return false;
        units_.replace(at_, from_.size(), replace.substr(replace.find('=') + 1));
    }
    std::string standIn_ = ObjectWithId(units_, "crown_infantry");
    standIn_.replace(standIn_.find("crown_infantry"), std::string("crown_infantry").size(), kStandIn);
    standIn_.insert(1, "\"attackType\": \"" + type + "\",");
    units_.insert(units_.rfind(']'), "," + standIn_);
    for (const char* id_ : {"undead_shieldbearer", "undead_infantry", "crown_shieldbearer"}) {
        std::string copy_ = ObjectWithId(units_, id_);
        copy_.replace(copy_.find(id_), std::string(id_).size(), std::string("still_") + id_);
        const usize sp_ = copy_.find("\"speed\": ") + 9;
        copy_.replace(sp_, copy_.find_first_of(",\n}", sp_) - sp_, "0.01");
        units_.insert(units_.rfind(']'), "," + copy_);
    }

    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sweep";
    std::filesystem::create_directories(dir_);
    {
        std::ofstream out_(dir_ / "units.json");
        out_ << units_;
    }
    return Rn::LoadCatalogFromFiles(dir_ / "units.json", data_ / "combat.json",
                                    data_ / "encounters" / "m1_first_playable.json", catalog, error);
}

Rn::Catalog Fixture()
{
    Rn::Catalog catalog_;
    std::string error_;
    const bool ok_ = LoadFixture(catalog_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    load error: %s\n", error_.c_str());
    catalog_.m_Encounter.m_Waves.clear();
    catalog_.m_Encounter.m_PlayerPosition = {60.0f, 60.0f};
    return catalog_;
}

struct Scene {
    Rn::Sim m_Sim;
    u32 m_Boss = 0;

    explicit Scene(const Rn::Catalog& catalog = Fixture())
    {
        std::string error_;
        CHECK(m_Sim.Start(catalog, error_));
        m_Sim.DebugSetPlayerPosition({60.0f, 60.0f});
        m_Boss = m_Sim.DebugSpawn(kStandIn, kCenter);
        CHECK(m_Boss != 0);
    }

    u32 Add(const std::string& id, f32 dx, f32 dy)
    {
        return m_Sim.DebugSpawn(id, {kCenter.x + dx, kCenter.y + dy});
    }

    void Step()
    {
        Rn::InputFrame input_;
        input_.m_Aim = {60.0f, 60.0f};
        m_Sim.Step(input_);
    }

    const Rn::Unit& Boss() const { return *m_Sim.FindUnit(m_Boss); }
    const Rn::Unit& Get(u32 id) const { return *m_Sim.FindUnit(id); }

    int Health(u32 id) const
    {
        const Rn::Unit* unit_ = m_Sim.FindUnit(id);
        return unit_ != nullptr && unit_->m_Alive ? unit_->m_Health : 0;
    }

    // Steps until the boss enters the sweep phase (the strike tick).
    bool RunToStrike()
    {
        for (int t_ = 0; t_ < 200; ++t_) {
            Step();
            if (Boss().m_SweepPhase == Rn::SweepPhase::Sweep)
                return true;
        }
        return false;
    }
};

Rn::Vec2 Offset(const Scene& scene, u32 id)
{
    return scene.Get(id).m_Position - kCenter;
}

} // namespace

TEST(SweepDataLoadsDormantAndValidates)
{
    Rn::Catalog shipping_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    CHECK_EQ(shipping_.m_AttackTypes.size(), usize{1});
    for (const Rn::UnitDef& unit_ : shipping_.m_Units)
        CHECK(!unit_.m_Sweep.has_value());

    const Rn::Catalog fixture_ = Fixture();
    const Rn::UnitDef* standIn_ = fixture_.FindUnit(kStandIn);
    CHECK(standIn_ != nullptr && standIn_->m_Sweep.has_value());
    if (standIn_ != nullptr && standIn_->m_Sweep) {
        const Rn::SweepDef& sweep_ = *standIn_->m_Sweep;
        CHECK(sweep_.m_Radius == 54.0f);
        CHECK(sweep_.m_ArcDegrees == 180.0f);
        CHECK_EQ(sweep_.m_Damage, 18);
        CHECK_EQ(sweep_.m_BraceTicks, 11);
        CHECK_EQ(sweep_.m_WindupTicks, 28);
        CHECK_EQ(sweep_.m_SweepTicks, 7);
        CHECK_EQ(sweep_.m_RecoveryTicks, 42);
        CHECK(sweep_.m_Knockback == 7.0f);
    }

    Rn::Catalog bad_;
    CHECK(!LoadFixture(bad_, error_, "no_such_type"));
    CHECK(error_.find("unknown attack type") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "royal_sweep", "\"radius\": 54=\"radius\": -1"));
    CHECK(error_.find("radius") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "royal_sweep", "\"knockback\": 7=\"knockback\": 12"));
    CHECK(error_.find("knockback") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "royal_sweep", "\"kind\": \"sweep\"=\"kind\": \"poke\""));
    CHECK(error_.find("unknown attack kind") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "royal_sweep", "\"damage\": 18=\"damage\": 18, \"bogus\": 1"));
    CHECK(error_.find("unknown field 'bogus'") != std::string::npos);
}

TEST(SweepPhasesFollowConfirmedTiming)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_infantry", 0.0f, 40.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
    std::vector<int> entered_(5, -1);
    int ended_ = -1;
    for (int t_ = 1; t_ <= 140; ++t_) {
        scene_.Step();
        const int phase_ = static_cast<int>(scene_.Boss().m_SweepPhase);
        if (entered_[phase_] < 0)
            entered_[phase_] = t_;
        if (phase_ == 0 && entered_[4] > 0) {
            ended_ = t_;
            break;
        }
    }
    CHECK_EQ(entered_[1], 1);
    CHECK_EQ(entered_[2], 1 + 11);
    CHECK_EQ(entered_[3], 1 + 11 + 28);
    CHECK_EQ(entered_[4], 1 + 11 + 28 + 7);
    CHECK_EQ(ended_, 1 + 11 + 28 + 7 + 42);
}

TEST(SweepSectorLocksAtStartAndIgnoresLaterMovement)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_infantry", 0.0f, 40.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
    scene_.Step();
    CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Brace);
    CHECK(scene_.Boss().m_SweepDirection.y > 0.99f);

    // The target dodges behind the boss during the warning; the sector stays locked south.
    scene_.m_Sim.DebugSetUnitPosition(target_, {kCenter.x, kCenter.y - 40.0f});
    const u32 front_ = scene_.Add("still_undead_shieldbearer", 0.0f, 40.0f);
    CHECK(scene_.RunToStrike());
    CHECK(scene_.Boss().m_SweepDirection.y > 0.99f);
    CHECK_EQ(scene_.Health(target_), 20);
    CHECK_EQ(scene_.Health(front_), 36 - 18);
}

TEST(SweepRadiusAndHalfSectorEdges)
{
    struct Case {
        f32 m_Dx;
        f32 m_Dy;
        bool m_Hit;
    };
    // A lone target is always dead ahead, which checks the radius on its own.
    const std::vector<Case> lone_ = {{0.0f, 53.0f, true}, {0.0f, 55.0f, false}, {53.0f, 0.0f, true},
                                     {-55.0f, 0.0f, false}};
    for (const Case& c_ : lone_) {
        Scene scene_;
        const u32 victim_ = scene_.Add("still_undead_infantry", c_.m_Dx, c_.m_Dy);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, victim_);
        const int before_ = scene_.Health(victim_);
        CHECK(scene_.RunToStrike());
        CHECK((scene_.Health(victim_) < before_) == c_.m_Hit);
    }

    // With the anchor due south the locked sector is the southern half-disc. Victims sit well
    // away from the anchor so separation does not move them.
    const std::vector<Case> cases_ = {
        {53.0f, 0.0f, true},   {-53.0f, 0.0f, true},  {55.0f, 0.0f, false},
        {-55.0f, 0.0f, false}, {0.0f, -30.0f, false}, {30.0f, -1.0f, false},
        {30.0f, 1.0f, true},   {-40.0f, -1.0f, false}, {-40.0f, 1.0f, true},
    };
    for (const Case& c_ : cases_) {
        Scene scene_;
        const u32 anchor_ = scene_.Add("still_undead_infantry", 0.0f, 44.0f);
        const u32 victim_ = scene_.Add("still_undead_infantry", c_.m_Dx, c_.m_Dy);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, anchor_);
        const int before_ = scene_.Health(victim_);
        Rn::Vec2 at_{};
        for (int t_ = 0; t_ < 200; ++t_) {
            at_ = Offset(scene_, victim_);
            scene_.Step();
            if (scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep)
                break;
        }
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep);
        CHECK(scene_.Boss().m_SweepDirection.y > 0.999f);
        CHECK(std::fabs(at_.x - c_.m_Dx) < 0.05f && std::fabs(at_.y - c_.m_Dy) < 0.05f);
        const bool hit_ = scene_.Health(victim_) < before_;
        if (hit_ != c_.m_Hit)
            std::printf("    case %.1f %.1f at %.2f %.2f expected %d got %d\n", c_.m_Dx, c_.m_Dy,
                        at_.x, at_.y, c_.m_Hit, hit_);
        CHECK(hit_ == c_.m_Hit);
    }
}

TEST(SweepHitsEachVictimOnceAndNeverCrown)
{
    Scene scene_;
    const u32 a_ = scene_.Add("still_undead_infantry", -30.0f, 25.0f);
    const u32 b_ = scene_.Add("still_undead_infantry", 30.0f, 25.0f);
    const u32 crown_ = scene_.Add("still_crown_shieldbearer", 0.0f, 40.0f);
    const u32 behind_ = scene_.Add("still_undead_infantry", 0.0f, -40.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Boss, crown_);
    CHECK(scene_.RunToStrike());
    CHECK(scene_.Boss().m_SweepDirection.y > 0.999f);
    // Infantry have 20 health, so one 18 damage sweep leaves 2.
    CHECK_EQ(scene_.Health(a_), 2);
    CHECK_EQ(scene_.Health(b_), 2);
    CHECK_EQ(scene_.Health(crown_), 64);
    CHECK_EQ(scene_.Health(behind_), 20);
    const u32 serial_ = scene_.Boss().m_SweepSerial;
    while (scene_.Boss().m_SweepSerial == serial_ && scene_.Boss().m_SweepPhase != Rn::SweepPhase::None) {
        scene_.Step();
        CHECK_EQ(scene_.Health(a_), 2);
        CHECK_EQ(scene_.Health(b_), 2);
        CHECK_EQ(scene_.Health(crown_), 64);
    }
}

TEST(SweepKnockbackIsBoundedSafeAndDeterministic)
{
    struct Result {
        std::vector<Rn::Vec2> m_Positions;
        std::vector<f32> m_Moved;
        u64 m_Hash = 0;
        bool m_NoOverlap = true;
    };
    auto run_ = [](bool reverse) {
        Result result_;
        Scene scene_;
        // Spaced so no pair overlaps before the strike; separation is index ordered and
        // would otherwise move units differently when the spawn order is reversed.
        const std::vector<Rn::Vec2> offsets_ = {{-26.0f, 32.0f}, {26.0f, 32.0f}, {0.0f, 48.0f},
                                               {-48.0f, 8.0f}, {48.0f, 8.0f}};
        std::vector<u32> ids_(offsets_.size());
        if (!reverse) {
            for (usize i_ = 0; i_ < offsets_.size(); ++i_)
                ids_[i_] = scene_.Add("still_undead_infantry", offsets_[i_].x, offsets_[i_].y);
        } else {
            for (usize i_ = offsets_.size(); i_-- > 0;)
                ids_[i_] = scene_.Add("still_undead_infantry", offsets_[i_].x, offsets_[i_].y);
        }
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, ids_[2]);
        std::vector<Rn::Vec2> before_;
        for (int t_ = 0; t_ < 200; ++t_) {
            before_.clear();
            for (u32 id_ : ids_)
                before_.push_back(scene_.Get(id_).m_Position);
            scene_.Step();
            if (scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep)
                break;
        }
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep);
        for (usize i_ = 0; i_ < ids_.size(); ++i_) {
            const Rn::Unit& u_ = scene_.Get(ids_[i_]);
            result_.m_Positions.push_back(u_.m_Position);
            result_.m_Moved.push_back(Rn::Distance(before_[i_], u_.m_Position));
            for (usize j_ = i_ + 1; j_ < ids_.size(); ++j_) {
                const Rn::Unit& v_ = scene_.Get(ids_[j_]);
                if (u_.m_Alive && v_.m_Alive &&
                    Rn::Distance(u_.m_Position, v_.m_Position) < u_.m_Radius + v_.m_Radius - 0.01f)
                    result_.m_NoOverlap = false;
            }
        }
        result_.m_Hash = scene_.m_Sim.Hash();
        return result_;
    };
    const Result a_ = run_(false);
    const Result b_ = run_(false);
    const Result reversed_ = run_(true);
    CHECK(a_.m_Hash == b_.m_Hash);
    bool anyMoved_ = false;
    for (usize i_ = 0; i_ < a_.m_Positions.size(); ++i_) {
        CHECK(a_.m_Moved[i_] <= 7.0f + 0.01f);
        anyMoved_ = anyMoved_ || a_.m_Moved[i_] > 0.5f;
        CHECK(Rn::Distance(a_.m_Positions[i_], reversed_.m_Positions[i_]) < 0.0001f);
        if (a_.m_Moved[i_] > 7.01f || Rn::Distance(a_.m_Positions[i_], reversed_.m_Positions[i_]) >= 0.001f)
            std::printf("    victim %zu moved %.2f, reversed delta %.3f\n", i_, a_.m_Moved[i_],
                        Rn::Distance(a_.m_Positions[i_], reversed_.m_Positions[i_]));
    }
    CHECK(anyMoved_);
    CHECK(a_.m_NoOverlap);
    CHECK(reversed_.m_NoOverlap);

    // An isolated survivor is pushed straight out by the full knockback.
    Scene scene_;
    const u32 victim_ = scene_.Add("still_undead_infantry", 0.0f, 40.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Boss, victim_);
    f32 before_ = 0.0f;
    for (int t_ = 0; t_ < 200; ++t_) {
        before_ = scene_.Get(victim_).m_Position.y;
        scene_.Step();
        if (scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep)
            break;
    }
    const f32 moved_ = scene_.Get(victim_).m_Position.y - before_;
    CHECK(moved_ > 6.5f);
    CHECK(moved_ <= 7.01f);
    CHECK(scene_.Get(victim_).m_Alive);
}

TEST(SweepTelegraphGeometryEqualsHitGeometry)
{
    const Rn::Catalog catalog_ = Fixture();
    const Rn::SweepDef& sweep_ = *catalog_.FindUnit(kStandIn)->m_Sweep;
    Scene scene_(catalog_);
    std::vector<u32> ids_;
    for (int i_ = 0; i_ < 24; ++i_) {
        const f32 angle_ = static_cast<f32>(i_) * 3.14159265f / 12.0f + 0.1f;
        const f32 dist_ = (i_ % 3 == 0) ? 62.0f : 70.0f;
        ids_.push_back(scene_.Add("still_undead_infantry", std::cos(angle_) * dist_ * 0.75f,
                                  std::sin(angle_) * dist_ * 0.75f));
    }
    // Lock on a target up and to the right so the sector is not axis aligned.
    const u32 target_ = scene_.Add("still_undead_infantry", 30.0f, -30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
    ids_.push_back(target_);
    std::vector<int> before_;
    std::vector<Rn::Vec2> positions_;
    for (int t_ = 0; t_ < 200; ++t_) {
        before_.clear();
        positions_.clear();
        for (u32 id_ : ids_) {
            before_.push_back(scene_.Health(id_));
            positions_.push_back(scene_.Get(id_).m_Position);
        }
        scene_.Step();
        if (scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep)
            break;
    }
    CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep);
    // The telegraph drawn during brace and wind-up is this sector: origin, locked direction,
    // radius and arc, all read from the same sim state and data.
    const Rn::SweepSector sector_{scene_.Boss().m_Position, scene_.Boss().m_SweepDirection,
                                  sweep_.m_Radius, sweep_.m_ArcDegrees};
    int hits_ = 0;
    int misses_ = 0;
    for (usize i_ = 0; i_ < ids_.size(); ++i_) {
        const bool inside_ = Rn::InSweepSector(sector_, positions_[i_]);
        const bool damaged_ = scene_.Health(ids_[i_]) < before_[i_];
        if (inside_ != damaged_) {
            const Rn::Vec2 o_ = positions_[i_] - scene_.Boss().m_Position;
            std::printf("    unit %zu at %.1f %.1f inside %d damaged %d\n", i_, o_.x, o_.y, inside_, damaged_);
        }
        CHECK(inside_ == damaged_);
        hits_ += damaged_ ? 1 : 0;
        misses_ += damaged_ ? 0 : 1;
    }
    CHECK(hits_ > 0);
    CHECK(misses_ > 0);
}

TEST(SweepWindupSpriteSwitchesOnceFromSimulationTicks)
{
    const Rn::Catalog catalog_ = Fixture();
    const Rn::SweepDef& sweep_ = *catalog_.FindUnit(kStandIn)->m_Sweep;
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    Rn::Catalog shipping_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    const bool loaded_ = Rn::LoadUnitSprites(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json",
                                             RN_ROOT_DIR, shipping_, def_, error_);
    if (!loaded_)
        std::printf("    sprite load error: %s\n", error_.c_str());
    CHECK(loaded_);
    const Rn::UnitSpriteDef* commander_ = def_.Find("royal_commander");
    CHECK(commander_ != nullptr);
    if (!loaded_ || commander_ == nullptr)
        return;
    CHECK_EQ(commander_->m_SweepWindupFrameMs, 235);
    Rn::UnitSpriteDef standIn_ = *commander_;
    standIn_.m_Id = kStandIn;
    def_.m_Units.push_back(standIn_);

    // At 60 Hz, 235 ms rounds to tick 14: A for ticks 0-13, B for ticks 14-27.
    Rn::Unit sample_;
    sample_.m_SweepPhase = Rn::SweepPhase::Windup;
    for (int elapsed_ = 0; elapsed_ <= 40; ++elapsed_) {
        sample_.m_SweepTicks = sweep_.m_WindupTicks - elapsed_;
        CHECK_EQ(Rn::SweepSpriteColumn(sample_, sweep_, commander_->m_SweepWindupFrameMs),
                 elapsed_ < 14 ? 1 : 2);
    }
    // A 100 ms switch point lands exactly on tick 6 and stays on B afterwards.
    for (int elapsed_ = 0; elapsed_ < 28; ++elapsed_) {
        sample_.m_SweepTicks = sweep_.m_WindupTicks - elapsed_;
        CHECK_EQ(Rn::SweepSpriteColumn(sample_, sweep_, 100), elapsed_ < 6 ? 1 : 2);
    }

    constexpr std::array<Rn::Vec2, 4> directions_{
        {{0.0f, 40.0f}, {40.0f, 0.0f}, {0.0f, -40.0f}, {-40.0f, 0.0f}}};
    for (usize d_ = 0; d_ < directions_.size(); ++d_) {
        Scene scene_(catalog_);
        const u32 target_ = scene_.Add("still_undead_shieldbearer", directions_[d_].x, directions_[d_].y);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        Rn::UnitSprites sprites_;
        sprites_.Start(def_);
        int windup_ = 0;
        std::array<int, 5> seen_{};
        for (int t_ = 0; t_ < 100; ++t_) {
            scene_.Step();
            const u64 before_ = scene_.m_Sim.Hash();
            sprites_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
            const Rn::SpritePose pose_ = sprites_.Pose(scene_.m_Boss);
            CHECK_EQ(scene_.m_Sim.Hash(), before_);
            const Rn::Unit& boss_ = scene_.Boss();
            if (boss_.m_SweepPhase == Rn::SweepPhase::None)
                break;
            CHECK(pose_.m_Sheet == Rn::SpriteSheet::Sweep);
            CHECK_EQ(pose_.m_FlipX, d_ == 3);
            CHECK_EQ(pose_.m_Row, d_ == 3 ? 1 : static_cast<int>(d_));
            int expected_ = 0;
            switch (boss_.m_SweepPhase) {
            case Rn::SweepPhase::Brace:
                expected_ = 0;
                break;
            case Rn::SweepPhase::Windup: {
                expected_ = windup_ < 14 ? 1 : 2;
                CHECK_EQ(scene_.Health(target_), 36);
                ++windup_;
                break;
            }
            case Rn::SweepPhase::Sweep:
                expected_ = 3;
                CHECK_EQ(scene_.Health(target_), 36 - 18);
                break;
            case Rn::SweepPhase::Recovery:
                expected_ = 4;
                break;
            case Rn::SweepPhase::None:
                break;
            }
            CHECK_EQ(pose_.m_Column, expected_);
            if (pose_.m_Column >= 0 && pose_.m_Column < 5)
                ++seen_[static_cast<usize>(pose_.m_Column)];
        }
        CHECK_EQ(windup_, 28);
        CHECK_EQ(seen_[0], 11);
        CHECK_EQ(seen_[1], 14);
        CHECK_EQ(seen_[2], 14);
        CHECK_EQ(seen_[3], 7);
        CHECK_EQ(seen_[4], 42);
        CHECK(sprites_.Pose(scene_.m_Boss).m_Sheet != Rn::SpriteSheet::Sweep);
    }
}

TEST(SweepWindupFramePeriodRejectsInvalidData)
{
    Rn::Catalog catalog_;
    std::string loadError_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, loadError_));
    const std::string text_ = ReadText(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const std::string field_ = "\"sweepWindupFrameMs\": 235";
    const usize at_ = text_.find(field_);
    CHECK(at_ != std::string::npos);
    if (at_ == std::string::npos)
        return;
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sweep-windup-period";
    std::filesystem::create_directories(dir_);
    for (const char* value_ : {"0", "-1", "1.5", "\"fast\"", "100"}) {
        std::string changed_ = text_;
        changed_.replace(at_, field_.size(), std::string("\"sweepWindupFrameMs\": ") + value_);
        {
            std::ofstream out_(dir_ / "unit_sprites.json");
            out_ << changed_;
        }
        Rn::UnitSpriteAtlasDef def_;
        std::string error_;
        const bool ok_ = Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, catalog_, def_, error_);
        const bool valid_ = std::string(value_) == "100";
        CHECK_EQ(ok_, valid_);
        if (ok_ && def_.Find("royal_commander") != nullptr)
            CHECK_EQ(def_.Find("royal_commander")->m_SweepWindupFrameMs, 100);
        else
            CHECK(error_.find("sweepWindupFrameMs") != std::string::npos);
    }
    std::filesystem::remove_all(dir_);
}

TEST(SweepTelegraphIntensifiesWithoutChangingFootprint)
{
    const Rn::Catalog catalog_ = Fixture();
    const Rn::SweepDef& sweep_ = *catalog_.FindUnit(kStandIn)->m_Sweep;
    constexpr std::array<Rn::Vec2, 4> directions_{
        {{0.0f, 40.0f}, {40.0f, 0.0f}, {0.0f, -40.0f}, {-40.0f, 0.0f}}};
    for (const Rn::Vec2& direction_ : directions_) {
        Scene scene_(catalog_);
        const u32 target_ = scene_.Add("still_undead_shieldbearer", direction_.x, direction_.y);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        scene_.Step();
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Brace);
        const Rn::SweepSector initial_ = Rn::GetSweepTelegraph(scene_.Boss(), sweep_, false).m_Sector;
        Rn::SweepTelegraph previous_;
        bool first_ = true;
        int windup_ = 0;
        int increases_ = 0;
        std::vector<Rn::SweepTelegraph> ramp_;
        for (int t_ = 0; t_ < 100; ++t_) {
            const Rn::Unit& boss_ = scene_.Boss();
            if (boss_.m_SweepPhase == Rn::SweepPhase::Sweep) {
                for (int y_ = -60; y_ <= 60; y_ += 6) {
                    for (int x_ = -60; x_ <= 60; x_ += 6) {
                        const Rn::Vec2 point_{kCenter.x + static_cast<f32>(x_),
                                              kCenter.y + static_cast<f32>(y_)};
                        const Rn::SweepSector hit_{boss_.m_Position, boss_.m_SweepDirection,
                                                   sweep_.m_Radius, sweep_.m_ArcDegrees};
                        CHECK_EQ(Rn::InSweepSector(initial_, point_), Rn::InSweepSector(hit_, point_));
                    }
                }
                break;
            }
            const u64 before_ = scene_.m_Sim.Hash();
            const Rn::SweepTelegraph normal_ = Rn::GetSweepTelegraph(boss_, sweep_, false);
            const Rn::SweepTelegraph reduced_ = Rn::GetSweepTelegraph(boss_, sweep_, true);
            CHECK_EQ(scene_.m_Sim.Hash(), before_);
            for (const Rn::SweepTelegraph* telegraph_ : {&normal_, &reduced_}) {
                const Rn::SweepSector& sector_ = telegraph_->m_Sector;
                CHECK(sector_.m_Origin.x == initial_.m_Origin.x);
                CHECK(sector_.m_Origin.y == initial_.m_Origin.y);
                CHECK(sector_.m_Direction.x == initial_.m_Direction.x);
                CHECK(sector_.m_Direction.y == initial_.m_Direction.y);
                CHECK(sector_.m_Radius == 54.0f);
                CHECK(sector_.m_ArcDegrees == 180.0f);
            }
            CHECK(std::abs(reduced_.m_EdgeAlpha - normal_.m_EdgeAlpha * 0.7f) < 0.0001f);
            CHECK(std::abs(reduced_.m_FillAlpha - normal_.m_FillAlpha * 0.7f) < 0.0001f);

            if (boss_.m_SweepPhase == Rn::SweepPhase::Brace) {
                CHECK(std::abs(normal_.m_EdgeAlpha - 0.7f) < 0.0001f);
                CHECK(std::abs(normal_.m_FillAlpha - 0.12f) < 0.0001f);
            } else if (boss_.m_SweepPhase == Rn::SweepPhase::Windup) {
                if (windup_ == 0) {
                    // The danger area is clearly visible from the first wind-up tick.
                    CHECK(normal_.m_EdgeAlpha >= 0.75f);
                    CHECK(normal_.m_FillAlpha >= 0.15f);
                    CHECK(std::abs(normal_.m_EdgeAlpha - 0.75f) < 0.0001f);
                    CHECK(std::abs(normal_.m_FillAlpha - 0.15f) < 0.0001f);
                    CHECK(reduced_.m_EdgeAlpha >= 0.75f * 0.7f - 0.0001f);
                    CHECK(reduced_.m_FillAlpha >= 0.15f * 0.7f - 0.0001f);
                }
                ++windup_;
                ramp_.push_back(normal_);
                if (windup_ > 1) {
                    CHECK(normal_.m_EdgeAlpha >= previous_.m_EdgeAlpha);
                    CHECK(normal_.m_FillAlpha >= previous_.m_FillAlpha);
                    if (normal_.m_EdgeAlpha > previous_.m_EdgeAlpha &&
                        normal_.m_FillAlpha > previous_.m_FillAlpha)
                        ++increases_;
                    // No single step jumps to full brightness.
                    CHECK(normal_.m_EdgeAlpha - previous_.m_EdgeAlpha < 0.03f);
                    CHECK(normal_.m_FillAlpha - previous_.m_FillAlpha < 0.03f);
                }
            }
            first_ = false;
            previous_ = normal_;
            scene_.Step();
        }
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep);
        CHECK_EQ(windup_, 28);
        CHECK_EQ(increases_, 27);
        // Ease-in: each step is larger than the one before (convex), so brightness
        // accelerates toward the strike.
        CHECK_EQ(ramp_.size(), usize{28});
        for (usize i_ = 2; i_ < ramp_.size(); ++i_) {
            const f32 edgeStep_ = ramp_[i_].m_EdgeAlpha - ramp_[i_ - 1].m_EdgeAlpha;
            const f32 prevEdgeStep_ = ramp_[i_ - 1].m_EdgeAlpha - ramp_[i_ - 2].m_EdgeAlpha;
            const f32 fillStep_ = ramp_[i_].m_FillAlpha - ramp_[i_ - 1].m_FillAlpha;
            const f32 prevFillStep_ = ramp_[i_ - 1].m_FillAlpha - ramp_[i_ - 2].m_FillAlpha;
            CHECK(edgeStep_ > 0.0f && edgeStep_ > prevEdgeStep_);
            CHECK(fillStep_ > 0.0f && fillStep_ > prevFillStep_);
        }
        if (ramp_.size() == 28) {
            CHECK(ramp_[13].m_EdgeAlpha < (0.75f + 1.0f) * 0.5f);
            CHECK(ramp_[13].m_FillAlpha < (0.15f + 0.30f) * 0.5f);
        }
        CHECK(std::abs(previous_.m_EdgeAlpha - 1.0f) < 0.0001f);
        CHECK(std::abs(previous_.m_FillAlpha - 0.30f) < 0.0001f);
    }
}
