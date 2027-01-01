#include "Test.h"

#include "Fx/Effects.h"
#include "Fx/EffectsData.h"
#include "Fx/PlayerSprite.h"
#include "Fx/PlayerSpriteData.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#ifndef RN_DATA_DIR
#define RN_DATA_DIR "data"
#endif
#ifndef RN_ROOT_DIR
#define RN_ROOT_DIR "."
#endif

using Rn::f32;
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

Rn::PlayerSpriteDef LoadSpriteOrDie()
{
    Rn::PlayerSpriteDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadPlayerSprite(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json",
                                          RN_ROOT_DIR, def_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    sprite load error: %s\n", error_.c_str());
    return def_;
}

Rn::EffectsDef LoadEffectsOrDie()
{
    Rn::EffectsDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadEffects(std::filesystem::path(RN_DATA_DIR) / "effects.json", def_, error_);
    CHECK(ok_);
    return def_;
}

void WriteFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream out_(path);
    out_ << text;
}

std::string ReadAll(const std::filesystem::path& path)
{
    std::ifstream in_(path);
    return std::string((std::istreambuf_iterator<char>(in_)), std::istreambuf_iterator<char>());
}

} // namespace

TEST(PlayerSpriteJsonLoads)
{
    const Rn::PlayerSpriteDef def_ = LoadSpriteOrDie();
    CHECK_EQ(def_.m_CellWidth, 48);
    CHECK_EQ(def_.m_CellHeight, 48);
    CHECK_EQ(def_.m_AnchorX, 24);
    CHECK_EQ(def_.m_AnchorY, 47);
    CHECK_EQ(def_.m_Scale, 1);
    CHECK_EQ(def_.m_WalkFrames, 4);
    CHECK_EQ(def_.m_CharacterHeight, 36);
    CHECK(def_.m_WalkPixelsPerFrame == 7.5f);
    CHECK(def_.m_CastFps == 12.0f);
    CHECK(def_.m_BoltDrawDecay > 0.0f && def_.m_BoltDrawDecay < 1.0f);
    CHECK(def_.m_MuzzleOffsetPx >= 0.0f && def_.m_MuzzleOffsetPx <= 24.0f);
    CHECK(def_.m_MuzzleRadius > 0.0f && def_.m_MuzzleRadius <= 16.0f);
    CHECK(def_.m_Marker.m_Enabled);
    CHECK(def_.m_Marker.m_Radius > 0.0f);
    CHECK_EQ(def_.m_PalmWest.m_X, 47 - def_.m_PalmEast.m_X);
}

TEST(PlayerSpriteJsonUnknownFieldFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json");
    const auto pos_ = text_.find("\"scale\": 1");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"scale\": 1").size(), "\"scale\": 1, \"extra\": 1");
    WriteFile(dir_ / "player_sprite.json", text_);
    Rn::PlayerSpriteDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadPlayerSprite(dir_ / "player_sprite.json", RN_ROOT_DIR, def_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);
}

TEST(PlayerSpriteJsonMissingFileFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json");
    const auto pos_ = text_.find("assets/sprites/necromancer_idle.png");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("assets/sprites/necromancer_idle.png").size(),
                  "assets/sprites/missing_idle.png");
    WriteFile(dir_ / "player_sprite.json", text_);
    Rn::PlayerSpriteDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadPlayerSprite(dir_ / "player_sprite.json", RN_ROOT_DIR, def_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unresolved sprite reference") != std::string::npos);
}

TEST(PlayerSpriteJsonBadWestPalmFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json");
    const auto pos_ = text_.find("\"west\": { \"x\": 12, \"y\": 35 }");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"west\": { \"x\": 12, \"y\": 35 }").size(),
                  "\"west\": { \"x\": 11, \"y\": 35 }");
    WriteFile(dir_ / "player_sprite.json", text_);
    Rn::PlayerSpriteDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadPlayerSprite(dir_ / "player_sprite.json", RN_ROOT_DIR, def_, error_);
    CHECK(!ok_);
    CHECK(error_.find("west.x") != std::string::npos);
}

TEST(FacingSelectsCardinalAndDiagonal)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugMove({100.0f, 100.0f}, {100.0f, 100.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::South);

    sprite_.DebugMove({100.0f, 100.0f}, {108.0f, 100.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    sprite_.DebugMove({108.0f, 100.0f}, {108.0f, 92.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::North);
    sprite_.DebugMove({108.0f, 92.0f}, {100.0f, 92.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::West);
    sprite_.DebugMove({100.0f, 92.0f}, {100.0f, 100.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::South);

    sprite_.DebugMove({100.0f, 100.0f}, {106.0f, 106.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    sprite_.DebugMove({106.0f, 106.0f}, {100.0f, 112.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::West);
    sprite_.DebugMove({100.0f, 112.0f}, {106.0f, 106.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    sprite_.DebugMove({106.0f, 106.0f}, {100.0f, 100.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::West);
}

TEST(FacingRetainedWhenStopped)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugMove({50.0f, 50.0f}, {58.0f, 50.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    sprite_.DebugMove({58.0f, 50.0f}, {58.0f, 50.0f});
    CHECK(!sprite_.Moving());
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    CHECK(sprite_.Pose().m_Sheet == Rn::SpriteSheet::Idle);
    CHECK(!sprite_.Pose().m_FlipX);
    sprite_.DebugMove({58.0f, 50.0f}, {50.0f, 50.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::West);
    sprite_.DebugMove({50.0f, 50.0f}, {50.0f, 50.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::West);
    CHECK(sprite_.Pose().m_FlipX);
}

TEST(WalkDoesNotAdvanceWhenBlocked)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.Observe(sim_.GetState(), {400.0f, 360.0f});

    const Rn::Unit* player_ = sim_.Player();
    CHECK(player_ != nullptr);
    const f32 edge_ = sim_.GetCatalog().m_Encounter.m_ArenaWidth - player_->m_Radius;
    sim_.DebugSetPlayerPosition({edge_, player_->m_Position.y});
    sprite_.Reset();
    sprite_.Start(LoadSpriteOrDie());
    sprite_.Observe(sim_.GetState(), {edge_ + 40.0f, player_->m_Position.y});

    Rn::InputFrame move_;
    move_.m_MoveX = 1.0f;
    move_.m_Aim = {edge_ + 40.0f, player_->m_Position.y};
    sim_.Step(move_);
    sprite_.Observe(sim_.GetState(), move_.m_Aim);
    CHECK(sim_.Player() != nullptr);
    CHECK(std::fabs(sim_.Player()->m_Position.x - edge_) < 0.001f);
    CHECK(!sprite_.Moving());
    CHECK(sprite_.WalkDistance() == 0.0f);
    CHECK_EQ(sprite_.WalkFrame(), 0);
}

TEST(WalkPhaseKeptAcrossTurns)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugMove({0.0f, 0.0f}, {10.0f, 0.0f});
    CHECK_EQ(sprite_.WalkFrame(), 1);
    const f32 held_ = sprite_.WalkDistance();
    sprite_.DebugMove({10.0f, 0.0f}, {10.0f, 8.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::South);
    CHECK(sprite_.WalkDistance() > held_);
    CHECK_EQ(sprite_.WalkFrame(), 2);
}

TEST(WalkUsesActualDistanceNotTime)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugMove({0.0f, 0.0f}, {7.4f, 0.0f});
    CHECK_EQ(sprite_.WalkFrame(), 0);
    sprite_.Tick();
    sprite_.Tick();
    CHECK_EQ(sprite_.WalkFrame(), 0);
    sprite_.DebugMove({7.4f, 0.0f}, {7.5f, 0.0f});
    CHECK_EQ(sprite_.WalkFrame(), 1);
}

TEST(CastShowsReleaseImmediatelyAndDoesNotDelayBolt)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.Observe(sim_.GetState(), {900.0f, 360.0f});

    const i32 cooldownBefore_ = sim_.GetState().m_SoulBoltCooldown;
    const Rn::Vec2 before_ = sim_.Player()->m_Position;
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_MoveX = 1.0f;
    fire_.m_Aim = sim_.Player()->m_Position + Rn::Vec2{80.0f, 0.0f};
    sim_.Step(fire_);
    sprite_.Observe(sim_.GetState(), fire_.m_Aim);

    CHECK(!sim_.GetState().m_Projectiles.empty());
    CHECK(sim_.GetState().m_SoulBoltCooldown > cooldownBefore_);
    CHECK(sim_.Player()->m_Position.x > before_.x);
    CHECK(sprite_.Casting());
    CHECK_EQ(sprite_.CastColumn(), 1);
    CHECK(sprite_.Pose().m_Sheet == Rn::SpriteSheet::Cast);
    CHECK_EQ(sprite_.Pose().m_Column, 1);
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);

    sprite_.Tick();
    CHECK(sprite_.Casting());
    CHECK_EQ(sprite_.CastColumn(), 1);

    const f32 frame_ = 1.0f / sprite_.Def().m_CastFps;
    i32 ticks_ = 1;
    bool sawRecovery_ = false;
    while (sprite_.Casting() && ticks_ < 24) {
        sprite_.Tick();
        ++ticks_;
        if (sprite_.Casting() && sprite_.CastColumn() == 2)
            sawRecovery_ = true;
    }
    CHECK(sawRecovery_);
    CHECK(!sprite_.Casting());
    CHECK(ticks_ >= 10);
    CHECK(static_cast<f32>(ticks_ - 1) * Rn::kSimDt + 0.02f >= frame_ * 2.0f);
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
}

TEST(CastFacesAimThenResumesMoveFacing)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugMove({200.0f, 200.0f}, {210.0f, 200.0f});
    CHECK(sprite_.MoveFacing() == Rn::SpriteFacing::East);
    sprite_.DebugCast({210.0f, 200.0f}, {210.0f, 120.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::North);
    CHECK_EQ(sprite_.CastColumn(), 1);
    sprite_.DebugMove({210.0f, 200.0f}, {218.0f, 200.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::North);
    CHECK(sprite_.MoveFacing() == Rn::SpriteFacing::East);
    for (int i_ = 0; i_ < 12; ++i_)
        sprite_.Tick();
    CHECK(!sprite_.Casting());
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
}

TEST(RaiseReusesCastWithoutAddingTime)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.Observe(sim_.GetState(), {400.0f, 360.0f});
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
    sim_.DebugDamage(enemy_, 100);
    sim_.Step({});
    sprite_.Observe(sim_.GetState(), {430.0f, 360.0f});
    CHECK(!sim_.GetState().m_Corpses.empty());
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpse_.x - 28.0f, corpse_.y});
    sprite_.Observe(sim_.GetState(), corpse_);
    const i32 raiseBefore_ = sim_.GetState().m_RaiseCooldown;
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse_;
    sim_.Step(raise_);
    sprite_.Observe(sim_.GetState(), corpse_);
    CHECK(sim_.GetState().m_RaiseCooldown > raiseBefore_ || sim_.CountLiving(Rn::Faction::Ally) > 0);
    CHECK(sprite_.Casting());
    CHECK_EQ(sprite_.CastColumn(), 1);
}

TEST(WestMirrorPalmX)
{
    const Rn::PlayerSpriteDef def_ = LoadSpriteOrDie();
    Rn::PlayerSprite sprite_;
    sprite_.Start(def_);
    CHECK_EQ(sprite_.PalmLocal(Rn::SpriteFacing::West).m_X, 47 - def_.m_PalmEast.m_X);
    CHECK_EQ(sprite_.PalmLocal(Rn::SpriteFacing::West).m_Y, def_.m_PalmEast.m_Y);
    const Rn::Vec2 foot_{100.0f, 200.0f};
    const Rn::Vec2 west_ = sprite_.PalmWorld(foot_, Rn::SpriteFacing::West);
    CHECK(std::fabs(west_.x - (foot_.x + static_cast<Rn::f32>(def_.m_PalmWest.m_X - def_.m_AnchorX))) <
          0.001f);
}

TEST(PlayerSpriteNeverMutatesSimHash)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    sprite_.Observe(sim_.GetState(), {900.0f, 360.0f});
    fx_.SetCasterPalm(sprite_.Palm());
    fx_.Observe(sim_.GetState());
    std::vector<Rn::u64> hashes_;
    for (int i_ = 0; i_ < 240; ++i_) {
        Rn::InputFrame input_;
        input_.m_MoveX = (i_ % 40) < 20 ? 1.0f : -1.0f;
        input_.m_Fire = (i_ % 12) == 0;
        input_.m_Aim = {900.0f, 300.0f};
        sim_.Step(input_);
        const Rn::u64 before_ = sim_.Hash();
        sprite_.Observe(sim_.GetState(), input_.m_Aim);
        sprite_.Tick();
        fx_.SetCasterPalm(sprite_.Palm());
        fx_.Observe(sim_.GetState());
        fx_.Tick();
        CHECK_EQ(sim_.Hash(), before_);
        hashes_.push_back(sim_.Hash());
    }
    CHECK(!hashes_.empty());
}

TEST(SimHashUnchangedWithPlayerSpriteOnOrOff)
{
    auto run_ = [](bool spriteOn) {
        Rn::Sim sim_;
        std::string error_;
        CHECK(sim_.Start(LoadCatalogOrDie(), error_));
        Rn::PlayerSprite sprite_;
        sprite_.Start(LoadSpriteOrDie());
        sprite_.Observe(sim_.GetState(), {900.0f, 360.0f});
        std::vector<Rn::u64> hashes_;
        for (int i_ = 0; i_ < 300 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
            Rn::InputFrame input_;
            input_.m_MoveY = (i_ % 30) < 15 ? 1.0f : -1.0f;
            input_.m_Fire = true;
            input_.m_Aim = {980.0f, 360.0f};
            sim_.Step(input_);
            if (spriteOn) {
                sprite_.Observe(sim_.GetState(), input_.m_Aim);
                sprite_.Tick();
            }
            hashes_.push_back(sim_.Hash());
        }
        return hashes_;
    };
    const std::vector<Rn::u64> on_ = run_(true);
    const std::vector<Rn::u64> off_ = run_(false);
    CHECK_EQ(on_.size(), off_.size());
    for (Rn::usize i_ = 0; i_ < on_.size() && i_ < off_.size(); ++i_)
        CHECK_EQ(on_[i_], off_[i_]);
}

TEST(PalmMuzzleUsesSpriteAnchor)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    sprite_.Observe(sim_.GetState(), {900.0f, 360.0f});
    fx_.Observe(sim_.GetState());
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = sim_.Player()->m_Position + Rn::Vec2{80.0f, 40.0f};
    sim_.Step(fire_);
    sprite_.Observe(sim_.GetState(), fire_.m_Aim);
    fx_.SetCasterPalm(sprite_.Palm());
    fx_.SetMuzzlePresentation(sprite_.Def().m_MuzzleOffsetPx, sprite_.Def().m_MuzzleRadius);
    fx_.Observe(sim_.GetState());
    CHECK(!fx_.Rings().empty());
    CHECK(!sim_.GetState().m_Projectiles.empty());
    const Rn::Projectile& bolt_ = sim_.GetState().m_Projectiles.front();
    const Rn::Vec2 palm_ = sprite_.Palm();
    const Rn::Vec2 muzzle_ = palm_ + Rn::Normalize(bolt_.m_Velocity) * sprite_.Def().m_MuzzleOffsetPx;
    CHECK(std::fabs(fx_.Rings().front().m_Position.x - muzzle_.x) < 0.01f);
    CHECK(std::fabs(fx_.Rings().front().m_Position.y - muzzle_.y) < 0.01f);
    CHECK(fx_.Rings().front().m_Radius == sprite_.Def().m_MuzzleRadius);
    const Rn::Vec2 drawn_ = fx_.SoulBoltDrawPosition(bolt_.m_Id, bolt_.m_Position);
    CHECK(std::fabs(drawn_.x - muzzle_.x) < 0.01f);
    CHECK(std::fabs(drawn_.y - muzzle_.y) < 0.01f);
    CHECK(Rn::Distance(drawn_, palm_) > 1.0f);
}

TEST(NorthAtlasRowAndIdleColumn)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugMove({40.0f, 40.0f}, {40.0f, 30.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::North);
    CHECK(sprite_.Pose().m_Sheet == Rn::SpriteSheet::Walk);
    CHECK_EQ(sprite_.Pose().m_Row, 2);
    sprite_.DebugMove({40.0f, 30.0f}, {40.0f, 30.0f});
    CHECK(sprite_.Pose().m_Sheet == Rn::SpriteSheet::Idle);
    CHECK_EQ(sprite_.Pose().m_Column, 2);
    CHECK_EQ(sprite_.Pose().m_Row, 0);
    sprite_.DebugCast({40.0f, 30.0f}, {40.0f, 10.0f});
    CHECK(sprite_.Pose().m_Sheet == Rn::SpriteSheet::Cast);
    CHECK_EQ(sprite_.Pose().m_Row, 2);
}

TEST(FootStaysOnSimPosition)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.Observe(sim_.GetState(), {400.0f, 360.0f});
    CHECK(sim_.Player() != nullptr);
    CHECK(std::fabs(sprite_.Foot().x - sim_.Player()->m_Position.x) < 0.001f);
    CHECK(std::fabs(sprite_.Foot().y - sim_.Player()->m_Position.y) < 0.001f);
}

TEST(PalmOffsetUsesSpriteScale)
{
    Rn::PlayerSpriteDef def_ = LoadSpriteOrDie();
    def_.m_Scale = 2;
    Rn::PlayerSprite sprite_;
    sprite_.Start(def_);
    const Rn::Vec2 foot_{50.0f, 80.0f};
    const Rn::Vec2 palm_ = sprite_.PalmWorld(foot_, Rn::SpriteFacing::East);
    CHECK(std::fabs(palm_.x - (foot_.x + 2.0f * static_cast<f32>(def_.m_PalmEast.m_X - def_.m_AnchorX))) <
          0.001f);
    CHECK(std::fabs(palm_.y - (foot_.y + 2.0f * static_cast<f32>(def_.m_PalmEast.m_Y - def_.m_AnchorY))) <
          0.001f);
}

TEST(DiagonalFacingUsesHorizontalComponent)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugMove({0.0f, 0.0f}, {4.0f, -4.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    sprite_.DebugMove({4.0f, -4.0f}, {0.0f, -8.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::West);
    sprite_.DebugMove({0.0f, -8.0f}, {4.0f, -4.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    sprite_.DebugMove({4.0f, -4.0f}, {0.0f, 0.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::West);
}

TEST(PlayerSpriteJsonMissingFieldFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json");
    const auto pos_ = text_.find("\"castFps\": 12,");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"castFps\": 12,").size(), "");
    WriteFile(dir_ / "player_sprite.json", text_);
    Rn::PlayerSpriteDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadPlayerSprite(dir_ / "player_sprite.json", RN_ROOT_DIR, def_, error_);
    CHECK(!ok_);
    CHECK(error_.find("castFps") != std::string::npos);
}

TEST(PlayerSpriteJsonAbsoluteAndParentPathsFail)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json");
    const auto pos_ = text_.find("assets/sprites/necromancer_idle.png");
    CHECK(pos_ != std::string::npos);
    std::string absText_ = text_;
    absText_.replace(pos_, std::string("assets/sprites/necromancer_idle.png").size(),
                     "/tmp/necromancer_idle.png");
    WriteFile(dir_ / "player_sprite.json", absText_);
    Rn::PlayerSpriteDef def_;
    std::string error_;
    CHECK(!Rn::LoadPlayerSprite(dir_ / "player_sprite.json", RN_ROOT_DIR, def_, error_));
    CHECK(error_.find("relative") != std::string::npos ||
          error_.find("asset root") != std::string::npos);

    std::string parentText_ = text_;
    parentText_.replace(pos_, std::string("assets/sprites/necromancer_idle.png").size(),
                        "assets/sprites/../sprites/necromancer_idle.png");
    WriteFile(dir_ / "player_sprite.json", parentText_);
    error_.clear();
    CHECK(!Rn::LoadPlayerSprite(dir_ / "player_sprite.json", RN_ROOT_DIR, def_, error_));
    CHECK(error_.find("asset root") != std::string::npos);
}

TEST(PointBlankShotStillStartsCast)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.Observe(sim_.GetState(), {400.0f, 360.0f});
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    sprite_.Observe(sim_.GetState(), {416.0f, 360.0f});
    sim_.DebugSpawn("crown_infantry", {416.0f, 360.0f});
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = {416.0f, 360.0f};
    sim_.Step(fire_);
    sprite_.Observe(sim_.GetState(), fire_.m_Aim);
    CHECK(sim_.GetState().m_SoulBoltCooldown > 0);
    CHECK(sprite_.Casting());
    CHECK_EQ(sprite_.CastColumn(), 1);
}

TEST(CastFacingUsesFireAimWhileMoving)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.Observe(sim_.GetState(), {401.0f, 280.0f});
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    sprite_.Observe(sim_.GetState(), {401.0f, 280.0f});
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_MoveX = 1.0f;
    fire_.m_Aim = {401.0f, 280.0f};
    sim_.Step(fire_);
    sprite_.Observe(sim_.GetState(), fire_.m_Aim);
    CHECK(sim_.Player() != nullptr);
    CHECK(sim_.Player()->m_Position.x > 400.0f);
    CHECK(sprite_.Casting());
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
}

TEST(CastHoldKeepsReleaseOnStartingTick)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    sprite_.DebugCast({10.0f, 10.0f}, {40.0f, 10.0f});
    CHECK_EQ(sprite_.CastColumn(), 1);
    sprite_.Tick();
    CHECK(sprite_.Casting());
    CHECK_EQ(sprite_.CastColumn(), 1);
    for (int i_ = 0; i_ < 5; ++i_)
        sprite_.Tick();
    CHECK(sprite_.Casting());
    CHECK_EQ(sprite_.CastColumn(), 2);
}

TEST(EffectsDisabledBoltStillStartsAtPalm)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.SetEnabled(false);
    fx_.SetBoltDrawDecay(sprite_.Def().m_BoltDrawDecay);
    fx_.SetMuzzlePresentation(sprite_.Def().m_MuzzleOffsetPx, sprite_.Def().m_MuzzleRadius);
    sprite_.Observe(sim_.GetState(), {900.0f, 360.0f});
    fx_.SetCasterPalm(sprite_.Palm());
    fx_.Observe(sim_.GetState());
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = sim_.Player()->m_Position + Rn::Vec2{80.0f, 0.0f};
    sim_.Step(fire_);
    sprite_.Observe(sim_.GetState(), fire_.m_Aim);
    fx_.SetCasterPalm(sprite_.Palm());
    fx_.Observe(sim_.GetState());
    CHECK(!sim_.GetState().m_Projectiles.empty());
    const Rn::Projectile& bolt_ = sim_.GetState().m_Projectiles.front();
    const Rn::Vec2 drawn_ = fx_.SoulBoltDrawPosition(bolt_.m_Id, bolt_.m_Position);
    const Rn::Vec2 palm_ = sprite_.Palm();
    const Rn::Vec2 muzzle_ = palm_ + Rn::Normalize(bolt_.m_Velocity) * sprite_.Def().m_MuzzleOffsetPx;
    CHECK(std::fabs(drawn_.x - muzzle_.x) < 0.01f);
    CHECK(std::fabs(drawn_.y - muzzle_.y) < 0.01f);
}

TEST(MuzzleOffsetMovesFlashAlongAim)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadSpriteOrDie());
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    fx_.SetMuzzlePresentation(sprite_.Def().m_MuzzleOffsetPx, sprite_.Def().m_MuzzleRadius);
    sprite_.Observe(sim_.GetState(), {900.0f, 360.0f});
    fx_.Observe(sim_.GetState());
    Rn::InputFrame fire_;
    fire_.m_Fire = true;
    fire_.m_Aim = sim_.Player()->m_Position + Rn::Vec2{0.0f, 80.0f};
    sim_.Step(fire_);
    sprite_.Observe(sim_.GetState(), fire_.m_Aim);
    fx_.SetCasterPalm(sprite_.Palm());
    fx_.Observe(sim_.GetState());
    CHECK(!sim_.GetState().m_Projectiles.empty());
    CHECK(!fx_.Rings().empty());
    const Rn::Projectile& bolt_ = sim_.GetState().m_Projectiles.front();
    const Rn::Vec2 palm_ = sprite_.Palm();
    const Rn::Vec2 expected_ = palm_ + Rn::Normalize(bolt_.m_Velocity) * sprite_.Def().m_MuzzleOffsetPx;
    CHECK(std::fabs(fx_.Rings().front().m_Position.x - expected_.x) < 0.01f);
    CHECK(std::fabs(fx_.Rings().front().m_Position.y - expected_.y) < 0.01f);
    CHECK(fx_.Rings().front().m_Position.y > palm_.y);
}

TEST(PlayerSpriteJsonMuzzleOffsetOutOfRangeFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json");
    const auto pos_ = text_.find("\"muzzleOffsetPx\": 8");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"muzzleOffsetPx\": 8").size(), "\"muzzleOffsetPx\": 40");
    WriteFile(dir_ / "player_sprite.json", text_);
    Rn::PlayerSpriteDef def_;
    std::string error_;
    CHECK(!Rn::LoadPlayerSprite(dir_ / "player_sprite.json", RN_ROOT_DIR, def_, error_));
    CHECK(error_.find("muzzleOffsetPx") != std::string::npos);
}

TEST(MarkerAndHealthBarComeFromData)
{
    const Rn::PlayerSpriteDef def_ = LoadSpriteOrDie();
    CHECK(def_.m_Marker.m_Enabled);
    CHECK(def_.m_Marker.m_Color.m_A > 0.0f);
    CHECK(def_.m_HealthBarPad >= 0);
    CHECK(def_.m_CharacterHeight + def_.m_HealthBarPad < def_.m_AnchorY + 10);
}
