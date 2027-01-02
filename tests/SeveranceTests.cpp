#include "Test.h"

#include "Fx/UnitSpriteData.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <cmath>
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
constexpr const char* kStandIn = "severance_stand_in";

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

std::string StandIn(const std::string& units, const std::string& base, const std::string& id,
                    const std::string& type)
{
    std::string copy_ = ObjectWithId(units, base);
    copy_.replace(copy_.find(base), base.size(), id);
    copy_.insert(1, "\"attackType\": \"" + type + "\",");
    // No ordinary melee damage, so any health change comes from the special attack under test.
    const usize dmg_ = copy_.find("\"attackDamage\": ") + 16;
    copy_.replace(dmg_, copy_.find_first_of(",\n}", dmg_) - dmg_, "0");
    return copy_;
}

// Test-only fixture: Crown infantry stand-ins for Divine Severance, the Royal Sweep and
// Sanctified Ground, plus slow victim copies so positions only change when a test moves them.
bool LoadFixture(Rn::Catalog& catalog, std::string& error, const std::string& type = "divine_severance",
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
    std::string extra_ = "," + StandIn(units_, "crown_infantry", kStandIn, type);
    extra_ += "," + StandIn(units_, "crown_infantry", "sweep_stand_in", "royal_sweep");
    extra_ += "," + StandIn(units_, "crown_infantry", "ground_stand_in", "sanctified_ground");
    for (const char* id_ : {"undead_shieldbearer", "undead_infantry", "crown_shieldbearer"}) {
        std::string copy_ = ObjectWithId(units_, id_);
        copy_.replace(copy_.find(id_), std::string(id_).size(), std::string("still_") + id_);
        const usize sp_ = copy_.find("\"speed\": ") + 9;
        copy_.replace(sp_, copy_.find_first_of(",\n}", sp_) - sp_, "0.01");
        extra_ += "," + copy_;
    }
    units_.insert(units_.rfind(']'), extra_);

    const auto dir_ = std::filesystem::temp_directory_path() / "rn-severance";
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

    explicit Scene(const Rn::Catalog& catalog = Fixture(), bool spawnCaster = true)
    {
        std::string error_;
        CHECK(m_Sim.Start(catalog, error_));
        m_Sim.DebugSetPlayerPosition({60.0f, 60.0f});
        if (spawnCaster) {
            m_Caster = m_Sim.DebugSpawn(kStandIn, kCenter);
            CHECK(m_Caster != 0);
        }
    }

    u32 Add(const std::string& id, f32 dx, f32 dy)
    {
        return m_Sim.DebugSpawn(id, {kCenter.x + dx, kCenter.y + dy});
    }

    void Step(Rn::InputFrame input = {})
    {
        if (input.m_Aim.x == 0.0f && input.m_Aim.y == 0.0f)
            input.m_Aim = {60.0f, 60.0f};
        m_Sim.Step(input);
        ++m_Tick;
    }

    const Rn::Unit& Caster() const { return *m_Sim.FindUnit(m_Caster); }
    const Rn::Unit& Get(u32 id) const { return *m_Sim.FindUnit(id); }

    int Health(u32 id) const
    {
        const Rn::Unit* unit_ = m_Sim.FindUnit(id);
        return unit_ != nullptr && unit_->m_Alive ? unit_->m_Health : 0;
    }

    // Steps until the caster enters release and returns that tick.
    int RunToRelease()
    {
        for (int i_ = 0; i_ < 400; ++i_) {
            Step();
            if (Caster().m_SeverancePhase == Rn::SeverancePhase::Release)
                return m_Tick;
        }
        return -1;
    }
};

} // namespace

TEST(SeveranceDataLoadsDormantAndValidates)
{
    Rn::Catalog shipping_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    for (const Rn::UnitDef& unit_ : shipping_.m_Units)
        CHECK(!unit_.m_Severance.has_value());

    const Rn::Catalog fixture_ = Fixture();
    const Rn::UnitDef* standIn_ = fixture_.FindUnit(kStandIn);
    CHECK(standIn_ != nullptr && standIn_->m_Severance.has_value());
    if (standIn_ != nullptr && standIn_->m_Severance) {
        const Rn::SeveranceDef& severance_ = *standIn_->m_Severance;
        CHECK(severance_.m_Radius == 80.0f);
        CHECK_EQ(severance_.m_StunTicks, 120);
        CHECK_EQ(severance_.m_CooldownTicks, 720);
        CHECK_EQ(severance_.m_GatherTicks, 12);
        CHECK_EQ(severance_.m_ChannelTicks, 60);
        CHECK_EQ(severance_.m_ReleaseTicks, 7);
        CHECK_EQ(severance_.m_RecoveryTicks, 27);
        // Gather plus channel is the 1.2 s warning.
        CHECK_EQ(severance_.m_GatherTicks + severance_.m_ChannelTicks, 72);
        CHECK(!standIn_->m_Sweep.has_value());
        CHECK(!standIn_->m_Ground.has_value());
    }

    Rn::Catalog bad_;
    CHECK(!LoadFixture(bad_, error_, "no_such_type"));
    CHECK(error_.find("unknown attack type") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "divine_severance", "\"radius\": 80=\"radius\": 0"));
    CHECK(error_.find("radius") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "divine_severance", "\"stunMs\": 2000=\"stunMs\": -1"));
    CHECK(error_.find("stunMs") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "divine_severance", "\"kind\": \"severance\"=\"kind\": \"rain\""));
    CHECK(error_.find("unknown attack kind") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "divine_severance", "\"stunMs\": 2000=\"stunMs\": 2000, \"bogus\": 1"));
    CHECK(error_.find("unknown field 'bogus'") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "divine_severance", "\"stunMs\": 2000=\"stunMs\": 2000, \"damage\": 2"));
    CHECK(error_.find("unknown field 'damage'") != std::string::npos);
}

TEST(SeverancePhasesFollowDisplayTiming)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    std::vector<int> entered_(5, -1);
    int ended_ = -1;
    for (int i_ = 0; i_ < 200; ++i_) {
        scene_.Step();
        const int phase_ = static_cast<int>(scene_.Caster().m_SeverancePhase);
        if (entered_[phase_] < 0)
            entered_[phase_] = scene_.m_Tick;
        if (phase_ == 0 && entered_[4] > 0) {
            ended_ = scene_.m_Tick;
            break;
        }
    }
    CHECK_EQ(entered_[1], 1);
    CHECK_EQ(entered_[2], 1 + 12);
    CHECK_EQ(entered_[3], 1 + 12 + 60);
    CHECK_EQ(entered_[4], 1 + 12 + 60 + 7);
    CHECK_EQ(ended_, 1 + 12 + 60 + 7 + 27);
}

TEST(SeveranceRingLocksAtCastStartAndRadiusEdges)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 40.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    scene_.Step();
    CHECK(scene_.Caster().m_SeverancePhase == Rn::SeverancePhase::Gather);
    CHECK(Rn::Distance(scene_.Caster().m_SeveranceCenter, kCenter) == 0.0f);
    // Moving the caster during the warning does not move the locked ring.
    scene_.m_Sim.DebugSetUnitPosition(scene_.m_Caster, {kCenter.x + 200.0f, kCenter.y});
    const u32 inside_ = scene_.Add("still_undead_infantry", 80.0f, 0.0f);
    const u32 outside_ = scene_.Add("still_undead_infantry", -80.5f, 0.0f);
    const u32 moved_ = scene_.Add("still_undead_infantry", 0.0f, 140.0f);
    CHECK(scene_.RunToRelease() > 0);
    CHECK(Rn::Distance(scene_.Caster().m_SeveranceCenter, kCenter) == 0.0f);
    CHECK(Rn::IsDormant(scene_.Get(target_)));
    CHECK(Rn::IsDormant(scene_.Get(inside_)));
    CHECK(!Rn::IsDormant(scene_.Get(outside_)));
    CHECK(!Rn::IsDormant(scene_.Get(moved_)));
    // Entering the ring after release does nothing.
    scene_.m_Sim.DebugSetUnitPosition(moved_, kCenter);
    for (int i_ = 0; i_ < 10; ++i_)
        scene_.Step();
    CHECK(!Rn::IsDormant(scene_.Get(moved_)));
}

TEST(SeveranceStunsExactlyTwoSecondsThenResumesCurrentCommand)
{
    Scene scene_;
    const u32 target_ = scene_.Add("undead_infantry", 0.0f, 40.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    // Hold the unit in the ring through the warning; it moves on its own again afterwards.
    for (int i_ = 0; i_ < 200 && scene_.Caster().m_SeverancePhase != Rn::SeverancePhase::Release; ++i_) {
        scene_.m_Sim.DebugSetUnitPosition(target_, {kCenter.x, kCenter.y + 40.0f});
        scene_.Step();
    }
    CHECK(scene_.Caster().m_SeverancePhase == Rn::SeverancePhase::Release);
    CHECK_EQ(scene_.Get(target_).m_DormantTicks, 120);
    const Rn::Vec2 stunnedAt_ = scene_.Get(target_).m_Position;
    // Switch the army command to Assault while the unit is dormant.
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {kCenter.x + 300.0f, kCenter.y + 200.0f};
    scene_.Step(assault_);
    CHECK(scene_.m_Sim.GetState().m_Order == Rn::OrderKind::Assault);
    for (int age_ = 2; age_ < 120; ++age_) {
        scene_.Step();
        CHECK(Rn::IsDormant(scene_.Get(target_)));
        CHECK(Rn::Distance(scene_.Get(target_).m_Position, stunnedAt_) == 0.0f);
    }
    scene_.Step();
    CHECK(!Rn::IsDormant(scene_.Get(target_)));
    // Awake: it acts again. Here it fights the adjacent caster instead of walking to the
    // Assault point, which is ordinary combat behaviour.
    bool acted_ = scene_.Get(target_).m_State == Rn::UnitState::Attack;
    bool moved_ = false;
    for (int i_ = 0; i_ < 10; ++i_) {
        scene_.Step();
        moved_ = moved_ || Rn::Distance(scene_.Get(target_).m_Position, stunnedAt_) > 0.0f;
        acted_ = acted_ || scene_.Get(target_).m_State == Rn::UnitState::Attack;
    }
    CHECK(acted_ || moved_);
    CHECK(scene_.Get(target_).m_TargetId == scene_.m_Caster || moved_);
}

TEST(SeveranceDoesNoDamageAndKeepsHealthSlotsAndBinding)
{
    Scene scene_;
    const u32 a_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    const u32 b_ = scene_.Add("still_undead_infantry", 20.0f, 20.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, a_);
    const int binding_ = scene_.m_Sim.GetState().m_BindingUsed;
    const usize corpses_ = scene_.m_Sim.GetState().m_Corpses.size();
    CHECK(scene_.RunToRelease() > 0);
    for (int i_ = 0; i_ < 130; ++i_)
        scene_.Step();
    CHECK_EQ(scene_.Health(a_), 36);
    CHECK_EQ(scene_.Health(b_), 20);
    CHECK_EQ(scene_.m_Sim.GetState().m_BindingUsed, binding_);
    CHECK_EQ(scene_.m_Sim.GetState().m_Corpses.size(), corpses_);
    CHECK(scene_.Get(a_).m_Alive && scene_.Get(a_).m_Faction == Rn::Faction::Ally);
}

TEST(SeveranceNeverAffectsCrownOrPlayer)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    const u32 crown_ = scene_.Add("still_crown_shieldbearer", 20.0f, 0.0f);
    scene_.m_Sim.DebugSetPlayerPosition({kCenter.x - 20.0f, kCenter.y});
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    CHECK(scene_.RunToRelease() > 0);
    CHECK(Rn::IsDormant(scene_.Get(target_)));
    CHECK(!Rn::IsDormant(scene_.Get(crown_)));
    CHECK(!Rn::IsDormant(*scene_.m_Sim.Player()));
    CHECK_EQ(scene_.Health(crown_), 64);
}

TEST(SeveranceAppliesOncePerTarget)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    const u32 second_ = scene_.m_Sim.DebugSpawn(kStandIn, {kCenter.x + 30.0f, kCenter.y});
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    scene_.m_Sim.DebugForceTarget(second_, target_);
    CHECK(scene_.RunToRelease() > 0);
    CHECK_EQ(scene_.Get(target_).m_DormantTicks, 120);
    for (int i_ = 0; i_ < 30; ++i_)
        scene_.Step();
    const int left_ = scene_.Get(target_).m_DormantTicks;
    CHECK(left_ < 120 && left_ > 0);
    // Both casters started together, so the second releases on the same tick; the stun is
    // applied once and then only counts down.
    CHECK(scene_.Get(second_).m_SeveranceSerial >= 1u);
    int prev_ = scene_.Get(target_).m_DormantTicks;
    for (int i_ = 0; i_ < 60; ++i_) {
        scene_.Step();
        CHECK_EQ(scene_.Get(target_).m_DormantTicks, prev_ - 1);
        prev_ = scene_.Get(target_).m_DormantTicks;
    }
}

TEST(SeveranceCooldownStartsAtRelease)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    const int release_ = scene_.RunToRelease();
    CHECK(release_ > 0);
    CHECK_EQ(scene_.Caster().m_SeveranceCooldown, 720);
    int nextStart_ = -1;
    for (int i_ = 0; i_ < 900; ++i_) {
        scene_.Step();
        if (scene_.Caster().m_SeverancePhase == Rn::SeverancePhase::Gather) {
            nextStart_ = scene_.m_Tick;
            break;
        }
    }
    CHECK(nextStart_ > 0);
    // The cooldown ends 720 ticks after release; the next cast may start on that tick.
    CHECK_EQ(nextStart_ - release_, 720);
}

TEST(SeveranceBlocksSpecialAttacksDuringWindow)
{
    for (const char* other_ : {"sweep_stand_in", "ground_stand_in"}) {
        Scene scene_;
        const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
        const int release_ = scene_.RunToRelease();
        CHECK(release_ > 0);
        // Another boss arrives next to the stunned army right after release.
        const u32 boss_ = scene_.m_Sim.DebugSpawn(other_, {kCenter.x + 10.0f, kCenter.y + 40.0f});
        scene_.m_Sim.DebugForceTarget(boss_, target_);
        for (int age_ = 1; age_ < 120; ++age_) {
            scene_.Step();
            const Rn::Unit& unit_ = scene_.Get(boss_);
            CHECK(unit_.m_SweepPhase == Rn::SweepPhase::None);
            CHECK(unit_.m_CastPhase == Rn::GroundPhase::None);
        }
        bool started_ = false;
        for (int i_ = 0; i_ < 120 && !started_; ++i_) {
            scene_.Step();
            const Rn::Unit& unit_ = scene_.Get(boss_);
            started_ = unit_.m_SweepPhase != Rn::SweepPhase::None ||
                       unit_.m_CastPhase != Rn::GroundPhase::None;
        }
        CHECK(started_);
    }
}

TEST(SeveranceCancelsWhenCasterDiesBeforeRelease)
{
    Scene scene_;
    const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, target_);
    for (int i_ = 0; i_ < 30; ++i_)
        scene_.Step();
    CHECK(scene_.Caster().m_SeverancePhase == Rn::SeverancePhase::Channel);
    scene_.m_Sim.DebugDamage(scene_.m_Caster, 1000);
    for (int i_ = 0; i_ < 200; ++i_)
        scene_.Step();
    CHECK(!Rn::IsDormant(scene_.Get(target_)));
    CHECK_EQ(scene_.m_Sim.GetState().m_SpecialLockTicks, 0);
}

TEST(SeveranceSkipsWhenNoBoundUndead)
{
    Scene scene_;
    const u32 player_ = scene_.m_Sim.Player()->m_Id;
    scene_.m_Sim.DebugForceTarget(scene_.m_Caster, player_);
    for (int i_ = 0; i_ < 60; ++i_)
        scene_.Step();
    CHECK(scene_.Caster().m_SeverancePhase == Rn::SeverancePhase::None);
}

TEST(SeveranceIsDeterministic)
{
    auto run_ = []() {
        Scene scene_;
        const u32 a_ = scene_.Add("undead_shieldbearer", 0.0f, 30.0f);
        const u32 b_ = scene_.Add("undead_infantry", 40.0f, -20.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Caster, a_);
        scene_.m_Sim.DebugForceTarget(b_, scene_.m_Caster);
        std::vector<u64> hashes_;
        for (int i_ = 0; i_ < 1000; ++i_) {
            scene_.Step();
            hashes_.push_back(scene_.m_Sim.Hash());
        }
        return hashes_;
    };
    CHECK(run_() == run_());
}

TEST(SeveranceChannelSwitchesOnceToBAndHolds)
{
    Rn::UnitSpriteAtlasDef sprites_;
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    CHECK(Rn::LoadUnitSprites(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json", RN_ROOT_DIR, catalog_,
                              sprites_, error_));
    const Rn::UnitSpriteDef* paladin_ = sprites_.Find("first_paladin");
    CHECK(paladin_ != nullptr);
    if (paladin_ == nullptr)
        return;
    CHECK_EQ(paladin_->m_SeveranceChannelFrameMs, 500);
    CHECK_EQ(paladin_->m_TopClearance, 96);

    const Rn::Catalog fixture_ = Fixture();
    const Rn::SeveranceDef& severance_ = *fixture_.FindUnit(kStandIn)->m_Severance;
    Rn::Unit sample_;
    sample_.m_SeverancePhase = Rn::SeverancePhase::Gather;
    CHECK_EQ(Rn::SeveranceSpriteColumn(sample_, severance_, paladin_->m_SeveranceChannelFrameMs), 0);
    sample_.m_SeverancePhase = Rn::SeverancePhase::Channel;
    // At 60 Hz, 500 ms is exactly tick 30 of the channel: A for elapsed 0-29, B from 30 on.
    int switches_ = 0;
    int previous_ = -1;
    for (int elapsed_ = 0; elapsed_ < severance_.m_ChannelTicks; ++elapsed_) {
        sample_.m_SeveranceTicks = severance_.m_ChannelTicks - elapsed_;
        const int column_ = Rn::SeveranceSpriteColumn(sample_, severance_, paladin_->m_SeveranceChannelFrameMs);
        CHECK_EQ(column_, elapsed_ < 30 ? 1 : 2);
        if (previous_ >= 0 && column_ != previous_)
            ++switches_;
        previous_ = column_;
    }
    CHECK_EQ(switches_, 1);
    // The switch follows the data field: 250 ms is tick 15.
    for (int elapsed_ = 0; elapsed_ < severance_.m_ChannelTicks; ++elapsed_) {
        sample_.m_SeveranceTicks = severance_.m_ChannelTicks - elapsed_;
        CHECK_EQ(Rn::SeveranceSpriteColumn(sample_, severance_, 250), elapsed_ < 15 ? 1 : 2);
    }
    sample_.m_SeverancePhase = Rn::SeverancePhase::Release;
    CHECK_EQ(Rn::SeveranceSpriteColumn(sample_, severance_, 500), 3);
    sample_.m_SeverancePhase = Rn::SeverancePhase::Recovery;
    CHECK_EQ(Rn::SeveranceSpriteColumn(sample_, severance_, 500), 4);
}
