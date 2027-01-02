#include "Test.h"

#include "Fx/UnitSpriteData.h"
#include "Sim/Campaign.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <array>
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

std::filesystem::path TempDir(const std::string& name)
{
    const auto dir_ = std::filesystem::temp_directory_path() / name;
    std::filesystem::create_directories(dir_);
    return dir_;
}

// Test-only stand-ins: Crown infantry stats with the boss defeat flag, optionally with the
// dormant sweep or Sanctified Ground attack. No boss HP is invented.
bool LoadFixture(Rn::Catalog& catalog, std::string& error, const std::string& unitsEdit = "")
{
    const std::filesystem::path data_(RN_DATA_DIR);
    std::string units_ = ReadText(data_ / "units.json");
    if (!unitsEdit.empty()) {
        const std::string from_ = unitsEdit.substr(0, unitsEdit.find('='));
        const usize at_ = units_.find(from_);
        if (at_ == std::string::npos)
            return false;
        units_.replace(at_, from_.size(), unitsEdit.substr(unitsEdit.find('=') + 1));
    }
    struct StandIn {
        const char* m_Id;
        const char* m_Type;
    };
    for (const StandIn& standIn_ : {StandIn{"royal_commander", ""}, StandIn{"royal_priestess", "royal_sweep"},
                                   StandIn{"first_paladin", "sanctified_ground"}, StandIn{"boss_severance", "divine_severance"}}) {
        std::string copy_ = ObjectWithId(units_, "crown_infantry");
        copy_.replace(copy_.find("crown_infantry"), std::string("crown_infantry").size(), standIn_.m_Id);
        std::string extra_ = "\"bossDefeat\": true,";
        if (std::string(standIn_.m_Type).size() > 0)
            extra_ += "\"attackType\": \"" + std::string(standIn_.m_Type) + "\",";
        copy_.insert(1, extra_);
        const usize raise_ = copy_.find("\"raisesTo\"");
        if (raise_ != std::string::npos) {
            const usize end_ = copy_.find(',', raise_);
            copy_.erase(raise_, end_ == std::string::npos ? std::string::npos : end_ - raise_ + 1);
        }
        units_.insert(units_.rfind(']'), "," + copy_);
    }
    for (const char* id_ : {"undead_shieldbearer", "undead_infantry"}) {
        std::string copy_ = ObjectWithId(units_, id_);
        copy_.replace(copy_.find(id_), std::string(id_).size(), std::string("still_") + id_);
        const usize sp_ = copy_.find("\"speed\": ") + 9;
        copy_.replace(sp_, copy_.find_first_of(",\n}", sp_) - sp_, "0.01");
        units_.insert(units_.rfind(']'), "," + copy_);
    }
    const auto dir_ = TempDir("rn-boss-defeat");
    {
        std::ofstream out_(dir_ / "units.json");
        out_ << units_;
    }
    return Rn::LoadCatalogFromFiles(dir_ / "units.json", data_ / "combat.json",
                                    data_ / "encounters" / "m1_first_playable.json", catalog, error);
}

Rn::Catalog Fixture(const std::string& unitsEdit = "")
{
    Rn::Catalog catalog_;
    std::string error_;
    const bool ok_ = LoadFixture(catalog_, error_, unitsEdit);
    CHECK(ok_);
    if (!ok_)
        std::printf("    load error: %s\n", error_.c_str());
    catalog_.m_Encounter.m_Waves.clear();
    catalog_.m_Encounter.m_PlayerPosition = {60.0f, 60.0f};
    return catalog_;
}

Rn::UnitSpriteAtlasDef Sprites()
{
    Rn::Catalog shipping_;
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    const bool loaded_ = Rn::LoadUnitSprites(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json",
                                             RN_ROOT_DIR, shipping_, def_, error_);
    if (!loaded_)
        std::printf("    sprite load error: %s\n", error_.c_str());
    CHECK(loaded_);
    return def_;
}

struct Scene {
    Rn::Sim m_Sim;
    u32 m_Boss = 0;
    int m_Tick = 0;

    explicit Scene(const std::string& boss = "royal_commander", const Rn::Catalog& catalog = Fixture())
    {
        std::string error_;
        CHECK(m_Sim.Start(catalog, error_));
        m_Sim.DebugSetPlayerPosition({60.0f, 60.0f});
        m_Boss = m_Sim.DebugSpawn(boss, kCenter);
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
        ++m_Tick;
    }

    const Rn::Unit& Boss() const { return *m_Sim.FindUnit(m_Boss); }

    int Health(u32 id) const
    {
        const Rn::Unit* unit_ = m_Sim.FindUnit(id);
        return unit_ != nullptr && unit_->m_Alive ? unit_->m_Health : 0;
    }
};

Rn::UnitSpriteAtlasDef BossSprites(const std::string& standIn, const std::string& boss)
{
    Rn::UnitSpriteAtlasDef def_ = Sprites();
    // The Paladin has no standing sprite on this branch; borrow the Commander's so its facing is tracked.
    const Rn::UnitSpriteDef* sprite_ = def_.Find(boss);
    if (sprite_ == nullptr)
        sprite_ = def_.Find("royal_commander");
    CHECK(sprite_ != nullptr);
    if (sprite_ != nullptr) {
        Rn::UnitSpriteDef copy_ = *sprite_;
        copy_.m_Id = standIn;
        def_.m_Units.push_back(copy_);
    }
    return def_;
}

} // namespace

TEST(BossDefeatDataLoadsAndValidates)
{
    const Rn::UnitSpriteAtlasDef def_ = Sprites();
    CHECK_EQ(def_.m_BossDefeats.m_FadeMs, 600);
    CHECK_EQ(def_.m_BossDefeats.m_Units.size(), usize{3});
    struct Expected {
        const char* m_Id;
        int m_BuckleMs;
        int m_Width;
        int m_AnchorY;
        bool m_Mirror;
    };
    for (const Expected& e_ : {Expected{"royal_commander", 180, 64, 55, true},
                              Expected{"royal_priestess", 140, 64, 55, true},
                              Expected{"first_paladin", 300, 96, 87, false}}) {
        const Rn::BossDefeatDef* defeat_ = def_.m_BossDefeats.Find(e_.m_Id);
        CHECK(defeat_ != nullptr);
        if (defeat_ == nullptr)
            continue;
        CHECK_EQ(defeat_->m_BuckleMs, e_.m_BuckleMs);
        CHECK_EQ(defeat_->m_Cell.m_Width, e_.m_Width);
        CHECK_EQ(defeat_->m_Cell.m_Height, e_.m_Width);
        CHECK_EQ(defeat_->m_Cell.m_AnchorX, e_.m_Width / 2);
        CHECK_EQ(defeat_->m_Cell.m_AnchorY, e_.m_AnchorY);
        CHECK_EQ(defeat_->m_MirrorEast, e_.m_Mirror);
    }

    Rn::Catalog shipping_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, shipping_, error_));
    for (const Rn::UnitDef& unit_ : shipping_.m_Units)
        CHECK(!unit_.m_BossDefeat);
    const Rn::Catalog fixture_ = Fixture();
    CHECK(fixture_.FindUnit("royal_commander") != nullptr && fixture_.FindUnit("royal_commander")->m_BossDefeat);

    const std::string sprites_ = ReadText(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const auto dir_ = TempDir("rn-boss-defeat-sprites");
    struct Case {
        std::string m_From;
        std::string m_To;
        const char* m_Error;
    };
    for (const Case& c_ : {
             Case{"\"buckleMs\": 180", "\"buckleMs\": 0", "buckleMs"},
             Case{"\"buckleMs\": 180", "\"buckleMs\": 1.5", "buckleMs"},
             Case{"\"buckleMs\": 180", "\"buckleMs\": \"slow\"", "buckleMs"},
             Case{"\"fadeMs\": 600", "\"fadeMs\": 0", "fadeMs"},
             Case{"\"fadeMs\": 600", "\"fadeMs\": 600, \"holdMs\": 5", "holdMs"},
             Case{"\"anchorY\": 55", "\"anchorY\": 64", "anchor"},
             Case{"\"mirrorEast\": true", "\"mirrorEast\": 1", "mirrorEast"},
             Case{"\"mirrorEast\": true", "\"mirrorEast\": true, \"flip\": true", "flip"},
             Case{"royal_commander_defeat.png", "royal_commander_idle.png", "sprite size"},
             Case{"royal_commander_defeat.png", "missing_defeat.png", "unresolved sprite"},
         }) {
        const usize at_ = sprites_.find(c_.m_From);
        CHECK(at_ != std::string::npos);
        if (at_ == std::string::npos)
            continue;
        std::string changed_ = sprites_;
        changed_.replace(at_, c_.m_From.size(), c_.m_To);
        {
            std::ofstream out_(dir_ / "unit_sprites.json");
            out_ << changed_;
        }
        Rn::UnitSpriteAtlasDef bad_;
        std::string badError_;
        CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, shipping_, bad_, badError_));
        CHECK(badError_.find(c_.m_Error) != std::string::npos);
        if (badError_.find(c_.m_Error) == std::string::npos)
            std::printf("    %s -> %s: %s\n", c_.m_From.c_str(), c_.m_To.c_str(), badError_.c_str());
    }
    std::filesystem::remove_all(dir_);

    Rn::Catalog bad_;
    CHECK(!LoadFixture(bad_, error_, "\"id\": \"crown_archer\",=\"id\": \"crown_archer\", \"bossDefeat\": 1,"));
    CHECK(error_.find("bossDefeat") != std::string::npos);
    CHECK(!LoadFixture(bad_, error_, "\"id\": \"crown_archer\",=\"id\": \"crown_archer\", \"bossDefeat\": true,"));
    CHECK(error_.find("cannot be raised") != std::string::npos);
}

TEST(BossDefeatAnchorKeepsWorldPosition)
{
    const Rn::UnitSpriteAtlasDef def_ = Sprites();
    for (const char* id_ : {"royal_commander", "royal_priestess", "first_paladin"}) {
        const Rn::BossDefeatDef* defeat_ = def_.m_BossDefeats.Find(id_);
        const Rn::UnitSpriteDef* standing_ = def_.Find(id_);
        CHECK(defeat_ != nullptr);
        if (defeat_ == nullptr)
            continue;
        const Rn::Vec2 position_{620.0f, 380.0f};
        for (const bool flip_ : {false, true}) {
            const Rn::Vec2 topLeft_ = Rn::BossDefeatTopLeft(position_, defeat_->m_Cell, flip_);
            // The defeat anchor lands exactly on the world position.
            CHECK(topLeft_.x + static_cast<f32>(defeat_->m_Cell.m_AnchorX) == position_.x);
            CHECK(topLeft_.y + static_cast<f32>(defeat_->m_Cell.m_AnchorY) == position_.y);
        }
        if (standing_ != nullptr) {
            const Rn::SpriteCell cell_ = def_.CellFor(*standing_, Rn::SpriteSheet::Idle);
            const Rn::Vec2 standingTopLeft_ = Rn::SpriteCellTopLeft(position_, cell_);
            // Same ground line: the 8 px anchor difference is absorbed by the placement.
            CHECK(standingTopLeft_.y + static_cast<f32>(cell_.m_AnchorY) ==
                  Rn::BossDefeatTopLeft(position_, defeat_->m_Cell, false).y +
                      static_cast<f32>(defeat_->m_Cell.m_AnchorY));
            CHECK_EQ(cell_.m_AnchorY - defeat_->m_Cell.m_AnchorY, 8);
        } else {
            // The Paladin preview entry arrives with its own branch; its standing anchor is (48,95).
            CHECK_EQ(95 - defeat_->m_Cell.m_AnchorY, 8);
        }
    }
}

TEST(BossDefeatPlaybackTimingThenHold)
{
    const Rn::UnitSpriteAtlasDef def_ = Sprites();
    struct Expected {
        const char* m_Id;
        int m_BuckleTicks;
    };
    // 180 ms -> 11 ticks, 140 ms -> 8 ticks, 300 ms -> 18 ticks at 60 Hz.
    for (const Expected& e_ : {Expected{"royal_commander", 11}, Expected{"royal_priestess", 8},
                              Expected{"first_paladin", 18}}) {
        const Rn::BossDefeatDef* defeat_ = def_.m_BossDefeats.Find(e_.m_Id);
        CHECK(defeat_ != nullptr);
        if (defeat_ == nullptr)
            continue;
        Rn::BossDefeatBody body_;
        body_.m_DefId = e_.m_Id;
        body_.m_StartTick = 100;
        for (int t_ = 100; t_ < 400; ++t_) {
            Rn::BossDefeatPose pose_;
            CHECK(Rn::GetBossDefeatPose(body_, *defeat_, t_, -1, def_.m_BossDefeats.m_FadeMs, pose_));
            CHECK_EQ(pose_.m_Column, t_ - 100 < e_.m_BuckleTicks ? 0 : 1);
            CHECK(pose_.m_Alpha == 1.0f);
        }
    }

    // Through the sprite observer, driven by simulation ticks.
    Rn::UnitSpriteAtlasDef sprites_ = BossSprites("royal_commander", "royal_commander");
    Scene scene_;
    Rn::UnitSprites observer_;
    observer_.Start(sprites_);
    observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
    scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
    int start_ = -1;
    for (int i_ = 0; i_ < 80; ++i_) {
        scene_.Step();
        observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
        // Observing the same tick again does not advance playback.
        observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
        CHECK_EQ(observer_.BossBodies().size(), usize{1});
        if (observer_.BossBodies().empty())
            break;
        const Rn::BossDefeatBody& body_ = observer_.BossBodies().front();
        if (start_ < 0)
            start_ = body_.m_StartTick;
        Rn::BossDefeatPose pose_;
        CHECK(observer_.BossBodyPose(body_, scene_.m_Sim.GetState().m_Tick, pose_));
        const int elapsed_ = scene_.m_Sim.GetState().m_Tick - start_;
        CHECK_EQ(pose_.m_Column, elapsed_ < 11 ? 0 : 1);
        CHECK(body_.m_Position.x == kCenter.x && body_.m_Position.y == kCenter.y);
    }
}

TEST(BossDefeatMirrorsOnceAndHolds)
{
    constexpr std::array<Rn::Vec2, 4> directions_{
        {{0.0f, 40.0f}, {40.0f, 0.0f}, {0.0f, -40.0f}, {-40.0f, 0.0f}}};
    struct Boss {
        const char* m_StandIn;
        const char* m_Boss;
    };
    for (const Boss& boss_ : {Boss{"royal_commander", "royal_commander"}, Boss{"royal_priestess", "royal_priestess"},
                              Boss{"first_paladin", "first_paladin"}}) {
        for (usize d_ = 0; d_ < directions_.size(); ++d_) {
            Rn::UnitSpriteAtlasDef sprites_ = BossSprites(boss_.m_StandIn, boss_.m_Boss);
            Scene scene_(boss_.m_StandIn);
            Rn::UnitSprites observer_;
            observer_.Start(sprites_);
            const Rn::Vec2 from_ = kCenter;
            observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
            observer_.DebugAttack(scene_.m_Boss, from_, from_ + directions_[d_]);
            observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
            const bool east_ = observer_.Facing(scene_.m_Boss) == Rn::SpriteFacing::East;
            CHECK_EQ(east_, d_ == 1);
            scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
            const bool paladin_ = std::string(boss_.m_Boss) == "first_paladin";
            const bool expected_ = east_ && !paladin_;
            for (int i_ = 0; i_ < 60; ++i_) {
                scene_.Step();
                // Try to turn the body after defeat; the mirror chosen at defeat must hold.
                observer_.DebugAttack(scene_.m_Boss, from_, from_ + directions_[(d_ + 1) % 4]);
                observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
                CHECK_EQ(observer_.BossBodies().size(), usize{1});
                if (observer_.BossBodies().empty())
                    break;
                CHECK_EQ(observer_.BossBodies().front().m_FlipX, expected_);
                Rn::BossDefeatPose pose_;
                CHECK(observer_.BossBodyPose(observer_.BossBodies().front(),
                                             scene_.m_Sim.GetState().m_Tick, pose_));
                CHECK_EQ(pose_.m_FlipX, expected_);
            }
        }
    }
}

TEST(BossDefeatLeavesNoCorpseAndIsNotRaisable)
{
    Scene scene_;
    const u32 victim_ = scene_.Add("crown_infantry", 200.0f, 0.0f);
    (void)victim_;
    scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
    scene_.Step();
    scene_.m_Sim.DebugSetPlayerPosition({kCenter.x - 30.0f, kCenter.y});
    CHECK(!scene_.Boss().m_Alive);
    CHECK(scene_.m_Sim.GetState().m_Corpses.empty());
    CHECK_EQ(scene_.m_Sim.CountEligibleCorpses(), 0);
    CHECK_EQ(scene_.m_Sim.CountRaiseableNear(kCenter), 0);
    CHECK(scene_.m_Sim.QueryRaise(kCenter) == Rn::RaiseBlock::NoCorpse);

    // A raise attempt at the body does nothing.
    const usize unitsBefore_ = scene_.m_Sim.GetState().m_Units.size();
    Rn::InputFrame raise_;
    raise_.m_Aim = kCenter;
    raise_.m_Raise = true;
    scene_.m_Sim.Step(raise_);
    CHECK(scene_.m_Sim.GetState().m_Corpses.empty());
    CHECK_EQ(scene_.m_Sim.GetState().m_Units.size(), unitsBefore_);
    CHECK(!scene_.m_Sim.GetState().m_HasRaised);

    // Presentation: the body is not tracked as a corpse fall or an undead death.
    Rn::UnitSpriteAtlasDef sprites_ = BossSprites("royal_commander", "royal_commander");
    Scene other_;
    Rn::UnitSprites observer_;
    observer_.Start(sprites_);
    observer_.Observe(other_.m_Sim.GetState(), &other_.m_Sim.GetCatalog());
    other_.m_Sim.DebugDamage(other_.m_Boss, 1000);
    other_.Step();
    observer_.Observe(other_.m_Sim.GetState(), &other_.m_Sim.GetCatalog());
    CHECK_EQ(observer_.BossBodies().size(), usize{1});
    CHECK(!observer_.HasUndeadDeath(other_.m_Boss));
    std::vector<u32> deaths_;
    observer_.CollectUndeadDeaths(deaths_);
    CHECK(deaths_.empty());

    // An ordinary Crown death still leaves its corpse.
    Scene ordinary_;
    const u32 crown_ = ordinary_.Add("crown_infantry", 100.0f, 0.0f);
    ordinary_.m_Sim.DebugDamage(crown_, 1000);
    CHECK_EQ(ordinary_.m_Sim.GetState().m_Corpses.size(), usize{1});
}

TEST(BossDefeatCancelsSweepAndGroundIncludingActiveZone)
{
    // Sweep mid-wind-up.
    {
        Scene scene_("royal_priestess");
        const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        for (int i_ = 0; i_ < 16 && scene_.Boss().m_SweepPhase != Rn::SweepPhase::Windup; ++i_)
            scene_.Step();
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Windup);
        for (int i_ = 0; i_ < 5; ++i_)
            scene_.Step();
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Windup);
        scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::None);
        for (int i_ = 0; i_ < 80; ++i_)
            scene_.Step();
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::None);
        CHECK_EQ(scene_.Health(target_), 36);
    }
    // Sweep during the strike phase.
    {
        Scene scene_("royal_priestess");
        const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        for (int i_ = 0; i_ < 80 && scene_.Boss().m_SweepPhase != Rn::SweepPhase::Sweep; ++i_)
            scene_.Step();
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::Sweep);
        scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
        CHECK(scene_.Boss().m_SweepPhase == Rn::SweepPhase::None);
    }
    // Ground cast mid-invocation.
    {
        Scene scene_("first_paladin");
        const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        for (int i_ = 0; i_ < 20; ++i_)
            scene_.Step();
        CHECK(scene_.Boss().m_CastPhase == Rn::GroundPhase::Invocation);
        scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
        CHECK(scene_.Boss().m_CastPhase == Rn::GroundPhase::None);
        for (int i_ = 0; i_ < 200; ++i_)
            scene_.Step();
        CHECK(!scene_.Boss().m_ZoneActive);
        CHECK_EQ(scene_.Health(target_), 36);
    }
    // Active zone after release.
    {
        Scene scene_("first_paladin");
        const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        for (int i_ = 0; i_ < 60 && !scene_.Boss().m_ZoneActive; ++i_)
            scene_.Step();
        CHECK(scene_.Boss().m_ZoneActive);
        for (int i_ = 0; i_ < 30; ++i_)
            scene_.Step();
        const int hurt_ = scene_.Health(target_);
        CHECK(hurt_ < 36);
        scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
        CHECK(!scene_.Boss().m_ZoneActive);
        CHECK(scene_.Boss().m_CastPhase == Rn::GroundPhase::None);
        for (int i_ = 0; i_ < 150; ++i_)
            scene_.Step();
        CHECK_EQ(scene_.Health(target_), hurt_);
    }
}

TEST(BossDefeatDoesNotDelayVictoryOrWaves)
{
    // Killing the last enemy as a boss defeat ends the battle on the same tick as an ordinary death.
    auto finish_ = [](const std::string& last) {
        Scene scene_(last);
        const int wave_ = scene_.m_Sim.GetState().m_WaveIndex;
        scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
        int victory_ = -1;
        for (int i_ = 0; i_ < 30 && victory_ < 0; ++i_) {
            scene_.Step();
            if (scene_.m_Sim.GetState().m_Phase == Rn::BattlePhase::Victory)
                victory_ = scene_.m_Tick;
        }
        return std::pair<int, int>{victory_, scene_.m_Sim.GetState().m_WaveIndex - wave_};
    };
    const auto boss_ = finish_("royal_commander");
    const auto ordinary_ = finish_("crown_infantry");
    CHECK(boss_.first > 0);
    CHECK_EQ(boss_.first, ordinary_.first);
    CHECK_EQ(boss_.second, ordinary_.second);

    // Player input still works right after the defeat while the body animation plays.
    Scene scene_;
    scene_.Add("crown_infantry", 300.0f, 0.0f);
    scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
    const Rn::Vec2 before_ = scene_.m_Sim.Player()->m_Position;
    for (int i_ = 0; i_ < 10; ++i_) {
        Rn::InputFrame input_;
        input_.m_MoveX = 1.0f;
        input_.m_Aim = {900.0f, 360.0f};
        scene_.m_Sim.Step(input_);
    }
    CHECK(scene_.m_Sim.Player()->m_Position.x > before_.x);
    CHECK(scene_.m_Sim.GetState().m_Phase == Rn::BattlePhase::Playing);
}

TEST(BossDefeatFadesAtActTransition)
{
    const Rn::UnitSpriteAtlasDef def_ = Sprites();
    Rn::UnitSpriteAtlasDef sprites_ = BossSprites("royal_commander", "royal_priestess");
    Scene scene_;
    Rn::UnitSprites observer_;
    observer_.Start(sprites_);
    observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
    scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
    for (int i_ = 0; i_ < 60; ++i_) {
        scene_.Step();
        observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
    }
    CHECK_EQ(observer_.BossBodies().size(), usize{1});
    if (observer_.BossBodies().empty())
        return;
    Rn::BossDefeatPose pose_;
    CHECK(observer_.BossBodyPose(observer_.BossBodies().front(), scene_.m_Sim.GetState().m_Tick, pose_));
    CHECK(pose_.m_Alpha == 1.0f);
    CHECK_EQ(pose_.m_Column, 1);

    const u64 before_ = scene_.m_Sim.Hash();
    observer_.BeginActTransition(scene_.m_Sim.GetState().m_Tick);
    CHECK_EQ(scene_.m_Sim.Hash(), before_);
    const int start_ = scene_.m_Sim.GetState().m_Tick;
    const int fadeTicks_ = Rn::SecondsToTicks(static_cast<f32>(def_.m_BossDefeats.m_FadeMs) / 1000.0f);
    CHECK_EQ(fadeTicks_, 36);
    f32 last_ = 1.0f;
    for (int i_ = 1; i_ < fadeTicks_; ++i_) {
        scene_.Step();
        observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
        CHECK(observer_.BossBodyPose(observer_.BossBodies().front(), scene_.m_Sim.GetState().m_Tick, pose_));
        CHECK(pose_.m_Alpha < last_);
        last_ = pose_.m_Alpha;
    }
    scene_.Step();
    observer_.Observe(scene_.m_Sim.GetState(), &scene_.m_Sim.GetCatalog());
    CHECK_EQ(scene_.m_Sim.GetState().m_Tick - start_, fadeTicks_);
    CHECK(!observer_.BossBodyPose(observer_.BossBodies().front(), scene_.m_Sim.GetState().m_Tick, pose_));
}

TEST(BossDefeatIsDeterministic)
{
    auto run_ = []() {
        Scene scene_("first_paladin");
        const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        std::vector<u64> hashes_;
        for (int i_ = 0; i_ < 120; ++i_) {
            if (i_ == 50)
                scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
            scene_.Step();
            hashes_.push_back(scene_.m_Sim.Hash());
        }
        return hashes_;
    };
    CHECK(run_() == run_());
}

TEST(BossDefeatClearsSeveranceAndActiveStuns)
{
    for (const Rn::SeverancePhase phase_ :
         {Rn::SeverancePhase::Gather, Rn::SeverancePhase::Channel, Rn::SeverancePhase::Release}) {
        const bool released_ = phase_ == Rn::SeverancePhase::Release;
        Scene scene_("boss_severance");
        const u32 target_ = scene_.Add("still_undead_shieldbearer", 0.0f, 30.0f);
        scene_.Add("crown_infantry", 300.0f, 200.0f);
        scene_.m_Sim.DebugForceTarget(scene_.m_Boss, target_);
        for (int i_ = 0; i_ < 150 && scene_.Boss().m_SeverancePhase != phase_; ++i_)
            scene_.Step();
        CHECK(scene_.Boss().m_SeverancePhase == phase_);
        if (phase_ == Rn::SeverancePhase::Channel) {
            for (int i_ = 0; i_ < 35; ++i_)
                scene_.Step();
            CHECK(scene_.Boss().m_SeverancePhase == Rn::SeverancePhase::Channel);
        }
        const Rn::Unit* beforeTarget_ = scene_.m_Sim.FindUnit(target_);
        CHECK(beforeTarget_ != nullptr);
        const int stun_ = beforeTarget_->m_DormantTicks;
        const int lockBefore_ = scene_.m_Sim.GetState().m_SpecialLockTicks;
        CHECK_EQ(stun_ > 0, released_);
        // Defeating other bosses leaves Divine Severance stuns and the lock alone.
        for (const char* other_ : {"royal_commander", "royal_priestess"}) {
            const u32 id_ = scene_.Add(other_, -300.0f, 200.0f);
            scene_.m_Sim.DebugDamage(id_, 1000);
            CHECK(!scene_.m_Sim.FindUnit(id_)->m_Alive);
            CHECK_EQ(scene_.m_Sim.FindUnit(target_)->m_DormantTicks, stun_);
            CHECK_EQ(scene_.m_Sim.GetState().m_SpecialLockTicks, lockBefore_);
        }
        scene_.m_Sim.DebugDamage(scene_.m_Boss, 1000);
        const auto cleared_ = [&]() {
            const Rn::Unit& boss_ = scene_.Boss();
            CHECK(!boss_.m_Alive);
            CHECK(boss_.m_SeverancePhase == Rn::SeverancePhase::None);
            CHECK_EQ(boss_.m_SeveranceTicks, 0);
            CHECK(boss_.m_SeveranceCenter.x == 0.0f && boss_.m_SeveranceCenter.y == 0.0f);
            CHECK(boss_.m_SeveranceDirection.x == 0.0f && boss_.m_SeveranceDirection.y == 1.0f);
            CHECK_EQ(boss_.m_SeveranceCooldown, 0);
            CHECK_EQ(boss_.m_SeveranceSerial, u32{0});
        };
        cleared_();
        CHECK_EQ(scene_.m_Sim.FindUnit(target_)->m_DormantTicks, 0);
        CHECK_EQ(scene_.m_Sim.GetState().m_SpecialLockTicks, 0);

        for (int i_ = 1; i_ <= 150; ++i_) {
            scene_.Step();
            cleared_();
            CHECK_EQ(scene_.m_Sim.FindUnit(target_)->m_DormantTicks, 0);
        }
        CHECK(scene_.m_Sim.GetState().m_Corpses.empty());
        CHECK_EQ(scene_.m_Sim.GetState().m_SpecialLockTicks, 0);
    }
}
