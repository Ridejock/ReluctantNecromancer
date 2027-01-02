#include "Test.h"
#include "Fx/UnitSpriteData.h"
#include <array>

#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using Rn::f32;
using Rn::u32;
using Rn::u64;
using Rn::usize;

namespace {

constexpr Rn::Vec2 kCenter{640.0f, 360.0f};
constexpr const char* kStandIn = "ground_stand_in";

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

// Test-only fixture: a stand-in copy of Crown infantry with the dormant sanctified_ground cast,
// plus slow copies of the victims so positions only change when a test moves them.
bool LoadFixture(Rn::Catalog& catalog, std::string& error, const std::string& type = "sanctified_ground",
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
    // The stand-in deals no ordinary melee damage, so health changes come only from the zone.
    const usize dmg_ = standIn_.find("\"attackDamage\": ") + 16;
    standIn_.replace(dmg_, standIn_.find_first_of(",\n}", dmg_) - dmg_, "0");
    units_.insert(units_.rfind(']'), "," + standIn_);
    for (const char* id_ : {"undead_shieldbearer", "undead_infantry", "crown_shieldbearer"}) {
        std::string copy_ = ObjectWithId(units_, id_);
        copy_.replace(copy_.find(id_), std::string(id_).size(), std::string("still_") + id_);
        const usize sp_ = copy_.find("\"speed\": ") + 9;
        copy_.replace(sp_, copy_.find_first_of(",\n}", sp_) - sp_, "0.01");
        units_.insert(units_.rfind(']'), "," + copy_);
    }
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-ground";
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
    u32 m_Caster = 0;
    int m_Tick = 0;

    explicit Scene(const Rn::Catalog& catalog = Fixture())
    {
        std::string error_;
        CHECK(m_Sim.Start(catalog, error_));
        m_Sim.DebugSetPlayerPosition({60.0f, 60.0f});
        m_Caster = m_Sim.DebugSpawn(kStandIn, kCenter);
        CHECK(m_Caster != 0);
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
        ++m_Tick;
    }

    const Rn::Unit& Caster() const { return *m_Sim.FindUnit(m_Caster); }

    int Health(u32 id) const
    {
        const Rn::Unit* unit_ = m_Sim.FindUnit(id);
        return unit_ != nullptr && unit_->m_Alive ? unit_->m_Health : 0;
    }

    // Steps until the zone activates and returns the activation tick.
    int RunToActivation()
    {
        for (int i_ = 0; i_ < 300; ++i_) {
            Step();
            if (Caster().m_ZoneActive && Caster().m_ZoneAge == 0)
                return m_Tick;
        }
        return -1;
    }
};

} // namespace

TEST(GroundDataLoadsDormantAndValidates)
{
    Rn::Catalog shipping_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    for (const Rn::UnitDef& unit_ : shipping_.m_Units)
        CHECK(!unit_.m_Ground.has_value());

    const Rn::Catalog fixture_ = Fixture();
    const Rn::UnitDef* standIn_ = fixture_.FindUnit(kStandIn);
    CHECK(standIn_ != nullptr && standIn_->m_Ground.has_value());
    if (standIn_ != nullptr && standIn_->m_Ground) {
        const Rn::GroundDef& ground_ = *standIn_->m_Ground;
        CHECK(ground_.m_Radius == 48.0f);
        CHECK_EQ(ground_.m_Damage, 3);
        CHECK_EQ(ground_.m_TickIntervalTicks, 24);
        CHECK_EQ(ground_.m_LifetimeTicks, 144);
        CHECK_EQ(ground_.m_GatherTicks, 10);
        CHECK_EQ(ground_.m_InvocationTicks, 32);
        CHECK_EQ(ground_.m_ReleaseTicks, 6);
        CHECK_EQ(ground_.m_RecoveryTicks, 18);
        CHECK(!standIn_->m_Sweep.has_value());
    }

    Rn::Catalog bad_;
    CHECK(!LoadFixture(bad_, error_, "no_such_type"));
    CHECK(error_.find("unknown attack type") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "sanctified_ground", "\"radius\": 48=\"radius\": 0"));
    CHECK(error_.find("radius") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "sanctified_ground", "\"lifetimeMs\": 2400=\"lifetimeMs\": 400"));
    CHECK(error_.find("lifetimeMs") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "sanctified_ground", "\"kind\": \"ground\"=\"kind\": \"rain\""));
    CHECK(error_.find("unknown attack kind") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "sanctified_ground", "\"damage\": 3=\"damage\": 3, \"bogus\": 1"));
    CHECK(error_.find("unknown field 'bogus'") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "sanctified_ground", "\"damage\": 3=\"damage\": 3, \"knockback\": 2"));
    CHECK(error_.find("unknown field 'knockback'") != std::string::npos);
}

TEST(GroundPhasesFollowConfirmedTiming)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    std::vector<int> entered_(5, -1);
    int activated_ = -1;
    int ended_ = -1;
    for (int i_ = 0; i_ < 120; ++i_) {
        scene_.Step();
        const int phase_ = static_cast<int>(scene_.Caster().m_CastPhase);
        if (entered_[phase_] < 0)
            entered_[phase_] = scene_.m_Tick;
        if (activated_ < 0 && scene_.Caster().m_ZoneActive)
            activated_ = scene_.m_Tick;
        if (phase_ == 0 && entered_[4] > 0) {
            ended_ = scene_.m_Tick;
            break;
        }
    }
    CHECK_EQ(entered_[1], 1);
    CHECK_EQ(entered_[2], 1 + 10);
    CHECK_EQ(entered_[3], 1 + 10 + 32);
    CHECK_EQ(activated_, 1 + 10 + 32);
    CHECK_EQ(entered_[4], 1 + 10 + 32 + 6);
    CHECK_EQ(ended_, 1 + 10 + 32 + 6 + 18);
}

TEST(GroundTicksExactlyFiveTimesAndNeverAtExpiry)
{
    Scene scene_;
    const u32 victim_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, victim_);
    const int activated_ = scene_.RunToActivation();
    CHECK(activated_ > 0);
    std::vector<int> hits_;
    int last_ = scene_.Health(victim_);
    bool activeAtExpiry_ = true;
    for (int age_ = 1; age_ <= 200; ++age_) {
        scene_.Step();
        const int health_ = scene_.Health(victim_);
        if (health_ < last_) {
            CHECK_EQ(last_ - health_, 3);
            hits_.push_back(age_);
        }
        last_ = health_;
        if (age_ == 144)
            activeAtExpiry_ = scene_.Caster().m_ZoneActive;
        if (age_ == 143)
            CHECK(scene_.Caster().m_ZoneActive);
    }
    CHECK_EQ(hits_.size(), usize{5});
    const std::vector<int> expected_ = {24, 48, 72, 96, 120};
    CHECK(hits_ == expected_);
    CHECK_EQ(36 - scene_.Health(victim_), 15);
    CHECK(!activeAtExpiry_);
    CHECK_EQ(scene_.Caster().m_ZonePulses, 5u);
}

TEST(GroundEntryAndExitMidZone)
{
    Scene scene_;
    const u32 anchor_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    const u32 mover_ = scene_.Add("still_undead_shieldbearer", 200.0f, 0.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, anchor_);
    CHECK(scene_.RunToActivation() > 0);
    const Rn::Vec2 point_ = scene_.Caster().m_CastPoint;
    // Leaves before the first tick: no damage.
    scene_.m_Sim.DebugSetUnitPosition(anchor_, {point_.x + 120.0f, point_.y});
    // Enters after activation: hit only by later ticks.
    scene_.m_Sim.DebugSetUnitPosition(mover_, {point_.x + 20.0f, point_.y});
    for (int age_ = 1; age_ <= 48; ++age_)
        scene_.Step();
    CHECK_EQ(scene_.Health(anchor_), 36);
    CHECK_EQ(scene_.Health(mover_), 36 - 6);
    // Leaves between ticks: later ticks miss it.
    scene_.m_Sim.DebugSetUnitPosition(mover_, {point_.x + 120.0f, point_.y});
    for (int age_ = 49; age_ <= 143; ++age_)
        scene_.Step();
    CHECK_EQ(scene_.Health(mover_), 36 - 6);
}

TEST(GroundPointLocksAtCastStart)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    scene_.Step();
    CHECK(scene_.Caster().m_CastPhase == Rn::GroundPhase::Gather);
    const Rn::Vec2 locked_ = scene_.Caster().m_CastPoint;
    CHECK(locked_.y == 390.0f);
    scene_.m_Sim.DebugSetUnitPosition(target_, {kCenter.x + 150.0f, kCenter.y + 30.0f});
    const u32 stays_ = scene_.Add("still_undead_shieldbearer", 10.0f, 30.0f);
    CHECK(scene_.RunToActivation() > 0);
    CHECK(scene_.Caster().m_CastPoint.x == locked_.x && scene_.Caster().m_CastPoint.y == locked_.y);
    for (int age_ = 1; age_ <= 24; ++age_)
        scene_.Step();
    CHECK_EQ(scene_.Health(stays_), 36 - 3);
    CHECK_EQ(scene_.Health(target_), 36);
}

TEST(GroundOneZoneAtATimePerCaster)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    CHECK(scene_.RunToActivation() > 0);
    const u32 serial_ = scene_.Caster().m_CastSerial;
    bool restarted_ = false;
    for (int age_ = 1; age_ <= 143; ++age_) {
        scene_.Step();
        if (scene_.Caster().m_CastSerial != serial_)
            restarted_ = true;
    }
    CHECK(!restarted_);
    CHECK(scene_.Caster().m_ZoneActive);
    // After the zone expires the caster may cast again.
    bool again_ = false;
    for (int i_ = 0; i_ < 200 && !again_; ++i_) {
        scene_.Step();
        again_ = scene_.Caster().m_CastSerial != serial_;
    }
    CHECK(again_);
}

TEST(GroundCancelsWhenCasterDiesBeforeRelease)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    for (int i_ = 0; i_ < 20; ++i_)
        scene_.Step();
    CHECK(scene_.Caster().m_CastPhase == Rn::GroundPhase::Invocation);
    scene_.m_Sim.DebugDamage(scene_.m_Caster, 1000);
    for (int i_ = 0; i_ < 120; ++i_)
        scene_.Step();
    CHECK(!scene_.Caster().m_ZoneActive);
    CHECK_EQ(scene_.Health(target_), 36);

    // Death after release leaves the active zone for its lifetime.
    Scene after_;
    const u32 victim_ = after_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    after_.m_Sim.DebugForceTarget(after_.m_Caster, victim_);
    CHECK(after_.RunToActivation() > 0);
    // Another Crown unit keeps the battle running after the caster dies.
    after_.Add("still_crown_shieldbearer", 300.0f, 0.0f);
    after_.m_Sim.DebugDamage(after_.m_Caster, 1000);
    for (int age_ = 1; age_ <= 24; ++age_)
        after_.Step();
    CHECK(after_.Caster().m_ZoneActive);
    CHECK_EQ(after_.Health(victim_), 36 - 3);
}

TEST(GroundNeverDamagesCrownOrPlayer)
{
    Scene scene_;
    const u32 undead_ = scene_.Add("still_undead_shieldbearer", -15.0f, 25.0f);
    // Crown inside the zone but out of melee reach of the undead.
    const u32 crown_ = scene_.Add("still_crown_shieldbearer", -15.0f, -20.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, undead_);
    CHECK(scene_.RunToActivation() > 0);
    for (int age_ = 1; age_ <= 144; ++age_) {
        scene_.Step();
    }
    CHECK_EQ(scene_.Health(undead_), 36 - 15);
    CHECK_EQ(scene_.Health(crown_), 64);
    CHECK_EQ(scene_.Health(1), 100);
}

TEST(GroundDoesNotDamagePlayerInsideZone)
{
    Scene scene_;
    const u32 undead_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, undead_);
    CHECK(scene_.RunToActivation() > 0);
    scene_.m_Sim.DebugSetPlayerPosition({kCenter.x + 5.0f, kCenter.y + 30.0f});
    for (int age_ = 1; age_ <= 24; ++age_) {
        scene_.m_Sim.DebugSetPlayerPosition({kCenter.x + 5.0f, kCenter.y + 30.0f});
        scene_.Step();
    }
    CHECK_EQ(scene_.Health(undead_), 36 - 3);
    CHECK_EQ(scene_.Health(1), 100);
}

TEST(GroundIsDeterministic)
{
    auto run_ = [](bool reverse) {
        Scene scene_;
        const std::vector<Rn::Vec2> offsets_ = {{-20.0f, 20.0f}, {20.0f, 20.0f}, {0.0f, 36.0f}};
        std::vector<u32> ids_(offsets_.size());
        if (!reverse) {
            for (usize i_ = 0; i_ < offsets_.size(); ++i_)
                ids_[i_] = scene_.Add("still_undead_infantry", offsets_[i_].x, offsets_[i_].y);
        } else {
            for (usize i_ = offsets_.size(); i_-- > 0;)
                ids_[i_] = scene_.Add("still_undead_infantry", offsets_[i_].x, offsets_[i_].y);
        }
        scene_.m_Sim.DebugForceTarget(scene_.m_Caster, ids_[2]);
        for (int i_ = 0; i_ < 260; ++i_)
            scene_.Step();
        std::vector<int> health_;
        for (u32 id_ : ids_)
            health_.push_back(scene_.Health(id_));
        return std::pair<u64, std::vector<int>>{scene_.m_Sim.Hash(), health_};
    };
    const auto a_ = run_(false);
    const auto b_ = run_(false);
    const auto reversed_ = run_(true);
    CHECK(a_.first == b_.first);
    CHECK(a_.second == reversed_.second);
}

TEST(GroundInvocationSwitchesOnceFromSimulationTicks)
{
    const Rn::Catalog catalog_ = Fixture();
    const Rn::GroundDef& ground_ = *catalog_.FindUnit(kStandIn)->m_Ground;
    Rn::Catalog shipping_;
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    const bool loaded_ = Rn::LoadUnitSprites(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json",
                                             RN_ROOT_DIR, shipping_, def_, error_);
    CHECK(loaded_);
    const Rn::UnitSpriteDef* priestess_ = def_.Find("royal_priestess");
    CHECK(priestess_ != nullptr);
    if (!loaded_ || priestess_ == nullptr)
        return;
    CHECK_EQ(priestess_->m_CastInvocationFrameMs, 270);
    Rn::UnitSpriteDef standIn_ = *priestess_;
    standIn_.m_Id = kStandIn;
    def_.m_Units.push_back(standIn_);

    // At 60 Hz, 270 ms rounds to nearest tick 16: A for 0-15, B from 16 onward.
    Rn::Unit sample_;
    sample_.m_CastPhase = Rn::GroundPhase::Invocation;
    for (int elapsed_ = 0; elapsed_ <= 40; ++elapsed_) {
        sample_.m_CastTicks = ground_.m_InvocationTicks - elapsed_;
        CHECK_EQ(Rn::GroundCastSpriteColumn(sample_, ground_, priestess_->m_CastInvocationFrameMs),
                 elapsed_ < 16 ? 1 : 2);
        CHECK_EQ(Rn::GroundCastSpriteColumn(sample_, ground_, 100), elapsed_ < 6 ? 1 : 2);
    }

    constexpr std::array<Rn::Vec2, 4> directions_{
        {{0.0f, 40.0f}, {40.0f, 0.0f}, {0.0f, -40.0f}, {-40.0f, 0.0f}}};
    for (usize d_ = 0; d_ < directions_.size(); ++d_) {
        Scene scene_(catalog_);
        const u32 target_ = scene_.Add("still_undead_shieldbearer", directions_[d_].x, directions_[d_].y);
        scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
        Rn::UnitSprites sprites_;
        sprites_.Start(def_);
        std::array<int, 5> seen_{};
        int invocation_ = 0;
        int previous_ = 0;
        int switches_ = 0;
        std::vector<int> invocations_;
        for (int t_ = 0; t_ < 120; ++t_) {
            scene_.Step();
            const u64 before_ = scene_.m_Sim.Hash();
            sprites_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
            const Rn::SpritePose pose_ = sprites_.Pose(scene_.m_Caster);
            // Observing the same state again must not advance the animation.
            sprites_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
            CHECK_EQ(sprites_.Pose(scene_.m_Caster).m_Column, pose_.m_Column);
            CHECK_EQ(scene_.m_Sim.Hash(), before_);
            const Rn::Unit& caster_ = scene_.Caster();
            if (caster_.m_CastPhase == Rn::GroundPhase::None)
                break;
            CHECK(pose_.m_Sheet == Rn::SpriteSheet::GroundCast);
            CHECK_EQ(pose_.m_FlipX, d_ == 3);
            CHECK_EQ(pose_.m_Row, d_ == 3 ? 1 : static_cast<int>(d_));
            int expected_ = 0;
            switch (caster_.m_CastPhase) {
            case Rn::GroundPhase::Gather:
                expected_ = 0;
                break;
            case Rn::GroundPhase::Invocation:
                expected_ = invocation_ < 16 ? 1 : 2;
                ++invocation_;
                if (!invocations_.empty() && invocations_.back() != pose_.m_Column)
                    ++switches_;
                invocations_.push_back(pose_.m_Column);
                break;
            case Rn::GroundPhase::Release:
                expected_ = 3;
                break;
            case Rn::GroundPhase::Recovery:
                expected_ = 4;
                break;
            case Rn::GroundPhase::None:
                break;
            }
            CHECK_EQ(pose_.m_Column, expected_);
            CHECK(pose_.m_Column == previous_ || pose_.m_Column == previous_ + 1);
            previous_ = pose_.m_Column;
            if (pose_.m_Column >= 0 && pose_.m_Column < 5)
                ++seen_[static_cast<usize>(pose_.m_Column)];
        }
        CHECK_EQ(invocation_, 32);
        CHECK_EQ(switches_, 1);
        CHECK((seen_ == std::array<int, 5>{10, 16, 16, 6, 18}));
        CHECK(sprites_.Pose(scene_.m_Caster).m_Sheet != Rn::SpriteSheet::GroundCast);
    }
}

TEST(GroundCastRingAnchorsFollowDisplayedFrame)
{
    constexpr std::array<Rn::SpriteFacing, 4> facings_{
        {Rn::SpriteFacing::South, Rn::SpriteFacing::East, Rn::SpriteFacing::North, Rn::SpriteFacing::West}};
    // S, E, N, W; each facing lists gather, invocation A, invocation B, release, recovery.
    constexpr int expected_[4][5][2] = {
        {{21, 18}, {17, 12}, {17, 11}, {16, 21}, {22, 19}},
        {{48, 17}, {49, 12}, {49, 11}, {53, 20}, {47, 19}},
        {{43, 18}, {47, 12}, {47, 11}, {48, 20}, {42, 19}},
        {{15, 17}, {14, 12}, {14, 11}, {10, 20}, {16, 19}},
    };

    const Rn::Catalog catalog_ = Fixture();
    Rn::Catalog shipping_;
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    const bool loaded_ = Rn::LoadUnitSprites(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json",
                                             RN_ROOT_DIR, shipping_, def_, error_);
    CHECK(loaded_);
    const Rn::UnitSpriteDef* priestess_ = def_.Find("royal_priestess");
    CHECK(priestess_ != nullptr);
    if (!loaded_ || priestess_ == nullptr)
        return;
    Rn::UnitSpriteDef standIn_ = *priestess_;
    standIn_.m_Id = kStandIn;
    def_.m_Units.push_back(standIn_);
    constexpr std::array<Rn::Vec2, 4> directions_{
        {{0.0f, 40.0f}, {40.0f, 0.0f}, {0.0f, -40.0f}, {-40.0f, 0.0f}}};

    for (usize f_ = 0; f_ < facings_.size(); ++f_) {
        for (usize c_ = 0; c_ < 5; ++c_) {
            Rn::SpritePose pose_ = Rn::AttackSpritePose(facings_[f_], static_cast<Rn::i32>(c_));
            pose_.m_Sheet = Rn::SpriteSheet::GroundCast;
            const Rn::SpritePoint anchor_ = Rn::GroundCastRingAnchor(pose_);
            CHECK_EQ(anchor_.m_X, expected_[f_][c_][0]);
            CHECK_EQ(anchor_.m_Y, expected_[f_][c_][1]);
        }

        Scene scene_(catalog_);
        const u32 target_ = scene_.Add("still_undead_shieldbearer", directions_[f_].x, directions_[f_].y);
        scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
        Rn::UnitSprites sprites_;
        sprites_.Start(def_);
        int invocation_ = 0;
        for (int t_ = 0; t_ < 120; ++t_) {
            scene_.Step();
            if (scene_.Caster().m_CastPhase == Rn::GroundPhase::Release)
                break;
            if (scene_.Caster().m_CastPhase != Rn::GroundPhase::Invocation)
                continue;
            sprites_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
            const Rn::SpritePoint anchor_ = Rn::GroundCastRingAnchor(sprites_.Pose(scene_.m_Caster));
            const usize column_ = invocation_ < 16 ? 1 : 2;
            CHECK_EQ(anchor_.m_X, expected_[f_][column_][0]);
            CHECK_EQ(anchor_.m_Y, expected_[f_][column_][1]);
            ++invocation_;
        }
        CHECK_EQ(invocation_, 32);
    }
}

TEST(GroundCastInvocationFrameDataValidates)
{
    Rn::Catalog catalog_;
    std::string loadError_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, loadError_));
    const std::string text_ = ReadText(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const std::string field_ = "\"castInvocationFrameMs\": 270";
    const usize at_ = text_.find(field_);
    CHECK(at_ != std::string::npos);
    if (at_ == std::string::npos)
        return;
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-ground-invocation-frame";
    std::filesystem::create_directories(dir_);
    struct Case {
        std::string m_Replacement;
        bool m_Valid;
        const char* m_Error;
    };
    const std::vector<Case> cases_{{
        {"\"castInvocationFrameMs\": 0", false, "castInvocationFrameMs"},
        {"\"castInvocationFrameMs\": -1", false, "castInvocationFrameMs"},
        {"\"castInvocationFrameMs\": 1.5", false, "castInvocationFrameMs"},
        {"\"castInvocationFrameMs\": \"fast\"", false, "castInvocationFrameMs"},
        {"\"castInvocationFrameMs\": null", false, "castInvocationFrameMs"},
        {"\"castInvocationFrameMs\": 100", true, ""},
        {"\"castInvocationFrameMs\": 270, \"castInvocationFrameM\": 270", false, "castInvocationFrameM"},
        {"\"castInvocationFramesMs\": 270", false, "castInvocationFramesMs"},
    }};
    for (const Case& case_ : cases_) {
        std::string changed_ = text_;
        changed_.replace(at_, field_.size(), case_.m_Replacement);
        {
            std::ofstream out_(dir_ / "unit_sprites.json");
            out_ << changed_;
        }
        Rn::UnitSpriteAtlasDef def_;
        std::string error_;
        const bool ok_ = Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, catalog_, def_, error_);
        CHECK_EQ(ok_, case_.m_Valid);
        if (ok_ && def_.Find("royal_priestess") != nullptr)
            CHECK_EQ(def_.Find("royal_priestess")->m_CastInvocationFrameMs, 100);
        else
            CHECK(error_.find(case_.m_Error) != std::string::npos);
    }
    std::filesystem::remove_all(dir_);
}
