#include "Test.h"

#include "Fx/Effects.h"
#include "Fx/EffectsData.h"
#include "Fx/PlayerSprite.h"
#include "Fx/PlayerSpriteData.h"
#include "Fx/SpriteAtlas.h"
#include "Fx/UnitSprite.h"
#include "Fx/UnitSpriteData.h"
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

Rn::UnitSpriteAtlasDef LoadUnitSpritesOrDie()
{
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadUnitSprites(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json",
                                         RN_ROOT_DIR, LoadCatalogOrDie(), def_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    unit sprite load error: %s\n", error_.c_str());
    return def_;
}

Rn::PlayerSpriteDef LoadPlayerSpriteOrDie()
{
    Rn::PlayerSpriteDef def_;
    std::string error_;
    const bool ok_ = Rn::LoadPlayerSprite(std::filesystem::path(RN_DATA_DIR) / "player_sprite.json",
                                          RN_ROOT_DIR, def_, error_);
    CHECK(ok_);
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

bool ReplaceOnce(std::string& text, const std::string& from, const std::string& to)
{
    const auto pos_ = text.find(from);
    if (pos_ == std::string::npos)
        return false;
    text.replace(pos_, from.size(), to);
    return true;
}

} // namespace

TEST(UnitSpriteJsonLoads)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    CHECK_EQ(def_.m_CellWidth, 48);
    CHECK_EQ(def_.m_CellHeight, 48);
    CHECK_EQ(def_.m_AnchorX, 24);
    CHECK_EQ(def_.m_AnchorY, 47);
    CHECK_EQ(def_.m_Scale, 1);
    CHECK(def_.Find("crown_infantry") != nullptr);
    CHECK(def_.Find("undead_infantry") != nullptr);
    CHECK_EQ(def_.Find("crown_infantry")->m_CharacterHeight, 38);
    CHECK_EQ(def_.Find("undead_infantry")->m_CharacterHeight, 36);
    CHECK(def_.Find("crown_archer") == nullptr);
    CHECK(def_.Find("undead_shieldbearer") == nullptr);
    CHECK(def_.m_HideFullHealthBar);
    CHECK(def_.m_HealthBarHeight < 5);
    CHECK(def_.m_FacingHold > 0.0f);
    CHECK(def_.m_FacingMinSpeed > 0.0f);
    CHECK(def_.m_FacingAxisRatio > 0.0f);
    CHECK(def_.m_RiseStartReveal > 0.0f);
    CHECK(def_.m_UndeadTint.m_Enabled);
    CHECK_EQ(def_.m_WalkFrames, 4);
    CHECK(def_.m_WalkPixelsPerFrame == 7.5f);
    CHECK(def_.Find("crown_infantry")->m_Walk == "assets/sprites/crown_infantry_walk.png");
    CHECK(def_.Find("undead_infantry")->m_Walk == "assets/sprites/undead_infantry_walk.png");
}

TEST(UnitSpriteJsonUnknownFieldFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const auto pos_ = text_.find("\"scale\": 1");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"scale\": 1").size(), "\"scale\": 1, \"extra\": 1");
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unknown field") != std::string::npos);
}

TEST(UnitSpriteJsonMissingFileFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const auto pos_ = text_.find("assets/sprites/crown_infantry_idle.png");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("assets/sprites/crown_infantry_idle.png").size(),
                  "assets/sprites/missing_crown_idle.png");
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unresolved sprite reference") != std::string::npos);
}

TEST(UnitSpriteJsonUnresolvedUnitFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const auto pos_ = text_.find("\"crown_infantry\"");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"crown_infantry\"").size(), "\"missing_infantry\"");
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unresolved unit reference") != std::string::npos);
}

TEST(UnitSpriteJsonMissingInfantryFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(text_,
                      "    \"undead_infantry\": {\n"
                      "      \"idle\": \"assets/sprites/undead_infantry_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/undead_infantry_walk.png\",\n"
                      "      \"characterHeight\": 36\n"
                      "    }\n",
                      ""));
    CHECK(ReplaceOnce(text_, "    },\n  }", "    }\n  }"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unresolved unit reference") != std::string::npos);
    CHECK(error_.find("undead_infantry") != std::string::npos);
}

TEST(UnitSpriteJsonAbsoluteAndParentPathsFail)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const auto pos_ = text_.find("assets/sprites/crown_infantry_idle.png");
    CHECK(pos_ != std::string::npos);
    std::string absText_ = text_;
    absText_.replace(pos_, std::string("assets/sprites/crown_infantry_idle.png").size(),
                     "/tmp/crown_infantry_idle.png");
    WriteFile(dir_ / "unit_sprites.json", absText_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("relative") != std::string::npos ||
          error_.find("asset root") != std::string::npos);

    std::string parentText_ = text_;
    parentText_.replace(pos_, std::string("assets/sprites/crown_infantry_idle.png").size(),
                        "assets/sprites/../sprites/crown_infantry_idle.png");
    WriteFile(dir_ / "unit_sprites.json", parentText_);
    error_.clear();
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("asset root") != std::string::npos);
}

TEST(UnitSpriteJsonArcherEntryFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(text_,
                      "      \"walk\": \"assets/sprites/undead_infantry_walk.png\",\n"
                      "      \"characterHeight\": 36\n"
                      "    }\n",
                      "      \"walk\": \"assets/sprites/undead_infantry_walk.png\",\n"
                      "      \"characterHeight\": 36\n"
                      "    },\n"
                      "    \"crown_archer\": {\n"
                      "      \"idle\": \"assets/sprites/crown_infantry_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/crown_infantry_walk.png\",\n"
                      "      \"characterHeight\": 38\n"
                      "    }\n"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("infantry") != std::string::npos);
}

TEST(UnitFacingSelectsCardinalAndDiagonal)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.DebugMove(7, {100.0f, 100.0f}, {100.0f, 100.0f});
    CHECK(sprites_.Facing(7) == Rn::SpriteFacing::South);

    sprites_.DebugMove(7, {100.0f, 100.0f}, {108.0f, 100.0f});
    CHECK(sprites_.Facing(7) == Rn::SpriteFacing::East);
    sprites_.DebugMove(7, {108.0f, 100.0f}, {108.0f, 92.0f});
    CHECK(sprites_.Facing(7) == Rn::SpriteFacing::North);
    sprites_.DebugMove(7, {108.0f, 92.0f}, {100.0f, 92.0f});
    CHECK(sprites_.Facing(7) == Rn::SpriteFacing::West);
    sprites_.DebugMove(7, {100.0f, 92.0f}, {100.0f, 100.0f});
    CHECK(sprites_.Facing(7) == Rn::SpriteFacing::South);

    sprites_.DebugMove(7, {100.0f, 100.0f}, {106.0f, 106.0f});
    CHECK(sprites_.Facing(7) == Rn::SpriteFacing::East);
    sprites_.DebugMove(7, {106.0f, 106.0f}, {100.0f, 112.0f});
    CHECK(sprites_.Facing(7) == Rn::SpriteFacing::West);
}

TEST(UnitFacingRetainedWhenStopped)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.DebugMove(3, {50.0f, 50.0f}, {58.0f, 50.0f});
    CHECK(sprites_.Facing(3) == Rn::SpriteFacing::East);
    sprites_.DebugMove(3, {58.0f, 50.0f}, {58.0f, 50.0f});
    CHECK(sprites_.Facing(3) == Rn::SpriteFacing::East);
    CHECK(sprites_.Pose(3).m_Sheet == Rn::SpriteSheet::Idle);
    CHECK(!sprites_.Pose(3).m_FlipX);
    sprites_.DebugMove(3, {58.0f, 50.0f}, {50.0f, 50.0f});
    CHECK(sprites_.Facing(3) == Rn::SpriteFacing::West);
    sprites_.DebugMove(3, {50.0f, 50.0f}, {50.0f, 50.0f});
    CHECK(sprites_.Facing(3) == Rn::SpriteFacing::West);
    CHECK(sprites_.Pose(3).m_FlipX);
    CHECK_EQ(sprites_.Pose(3).m_Column, 1);
}

TEST(UnitDiagonalFacingUsesHorizontalComponent)
{
    CHECK(Rn::FacingFromDelta({4.0f, -4.0f}, Rn::SpriteFacing::South) == Rn::SpriteFacing::East);
    CHECK(Rn::FacingFromDelta({-4.0f, -4.0f}, Rn::SpriteFacing::South) == Rn::SpriteFacing::West);
    CHECK(Rn::FacingFromDelta({0.0f, -4.0f}, Rn::SpriteFacing::South) == Rn::SpriteFacing::North);
    CHECK(Rn::FacingFromDelta({0.0f, 0.0f}, Rn::SpriteFacing::West) == Rn::SpriteFacing::West);
}

TEST(UnitAttackFacingUsesTargetDirection)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.Observe(sim_.GetState());
    sim_.DebugSetPlayerPosition({520.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {300.0f, 360.0f});
    sprites_.Observe(sim_.GetState());
    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
    for (int i_ = 0; i_ < 90; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        if (sprites_.Facing(crown_) == Rn::SpriteFacing::East)
            break;
    }
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::East);

    const Rn::Unit* unit_ = sim_.FindUnit(crown_);
    CHECK(unit_ != nullptr);
    sim_.DebugSetPlayerPosition({unit_->m_Position.x, unit_->m_Position.y - 28.0f});
    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
    for (int i_ = 0; i_ < 80; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        unit_ = sim_.FindUnit(crown_);
        if (unit_ != nullptr && unit_->m_Alive && unit_->m_State == Rn::UnitState::Attack &&
            sprites_.Facing(crown_) == Rn::SpriteFacing::North)
            break;
    }
    unit_ = sim_.FindUnit(crown_);
    CHECK(unit_ != nullptr);
    CHECK(unit_->m_Alive);
    CHECK(unit_->m_State == Rn::UnitState::Attack);
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::North);
}

TEST(AnchorAndWestMirrorMath)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    const Rn::SpriteCell cell_ = def_.Cell();
    CHECK_EQ(Rn::MirrorLocalX(0, cell_.m_Width), 47);
    CHECK_EQ(Rn::MirrorLocalX(24, cell_.m_Width), 23);
    CHECK_EQ(Rn::MirrorLocalX(35, cell_.m_Width), 12);
    const Rn::Vec2 foot_{100.0f, 200.0f};
    const Rn::Vec2 topLeft_ = Rn::SpriteCellTopLeft(foot_, cell_);
    CHECK(std::fabs(topLeft_.x - (foot_.x - 24.0f)) < 0.001f);
    CHECK(std::fabs(topLeft_.y - (foot_.y - 47.0f)) < 0.001f);
    const Rn::Vec2 anchorWorld_ = Rn::LocalToWorld(foot_, 24, 47, cell_);
    CHECK(std::fabs(anchorWorld_.x - foot_.x) < 0.001f);
    CHECK(std::fabs(anchorWorld_.y - foot_.y) < 0.001f);
    const Rn::Vec2 origin_ = Rn::SpriteOriginNorm(cell_);
    CHECK(std::fabs(origin_.x - 24.0f / 48.0f) < 0.001f);
    CHECK(std::fabs(origin_.y - 47.0f / 48.0f) < 0.001f);
    CHECK(Rn::IdleSpritePose(Rn::SpriteFacing::West).m_FlipX);
    CHECK_EQ(Rn::IdleSpritePose(Rn::SpriteFacing::West).m_Column, 1);
    CHECK_EQ(Rn::IdleSpritePose(Rn::SpriteFacing::North).m_Column, 2);
    CHECK(!Rn::IdleSpritePose(Rn::SpriteFacing::East).m_FlipX);
}

TEST(PlayerUsesSharedAnchorAndFacing)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadPlayerSpriteOrDie());
    sprite_.DebugMove({0.0f, 0.0f}, {4.0f, -4.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    CHECK(sprite_.Facing() == Rn::FacingFromDelta({4.0f, -4.0f}, Rn::SpriteFacing::South));
    const Rn::Vec2 foot_{50.0f, 80.0f};
    const Rn::Vec2 palm_ = sprite_.PalmWorld(foot_, Rn::SpriteFacing::East);
    const Rn::SpriteCell cell_ = sprite_.Def().Cell();
    const Rn::Vec2 expected_ =
        Rn::LocalToWorld(foot_, sprite_.Def().m_PalmEast.m_X, sprite_.Def().m_PalmEast.m_Y, cell_);
    CHECK(std::fabs(palm_.x - expected_.x) < 0.001f);
    CHECK(std::fabs(palm_.y - expected_.y) < 0.001f);
}

TEST(YSortKeepsPlayerOnTop)
{
    std::vector<Rn::SpriteDrawItem> items_ = {
        {1, 400.0f, false},
        {2, 200.0f, false},
        {9, 360.0f, true},
        {3, 300.0f, false},
    };
    Rn::SortUnitsByFeet(items_);
    CHECK_EQ(items_.size(), static_cast<Rn::usize>(4));
    CHECK_EQ(items_[0].m_Id, 2u);
    CHECK_EQ(items_[1].m_Id, 3u);
    CHECK_EQ(items_[2].m_Id, 1u);
    CHECK(items_[3].m_Player);
    CHECK_EQ(items_[3].m_Id, 9u);
}

TEST(RisePresentationDoesNotExceedSimRiseTime)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    const i32 riseTicks_ = sim_.GetCatalog().m_Combat.m_Raise.m_RiseTicks;
    CHECK(riseTicks_ > 0);
    CHECK(static_cast<f32>(riseTicks_) * Rn::kSimDt <= 0.4f + 0.001f);

    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
    sim_.DebugDamage(enemy_, 100);
    sim_.Step({});
    CHECK(!sim_.GetState().m_Corpses.empty());
    const Rn::Vec2 corpse_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpse_.x - 28.0f, corpse_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpse_;
    sim_.Step(raise_);
    sprites_.Observe(sim_.GetState());

    const Rn::Unit* rising_ = nullptr;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally &&
            unit_.m_State == Rn::UnitState::Rising)
            rising_ = &unit_;
    }
    CHECK(rising_ != nullptr);
    if (rising_ == nullptr)
        return;
    const Rn::RisePresentation start_ = sprites_.Rise(*rising_, riseTicks_);
    CHECK(start_.m_Active);
    CHECK(start_.m_Alpha < 1.0f);
    CHECK(start_.m_Reveal < 1.0f);
    CHECK(start_.m_FxScale < 1.0f);

    i32 seen_ = 0;
    while (rising_ != nullptr && rising_->m_State == Rn::UnitState::Rising && seen_ < riseTicks_ + 4) {
        const Rn::RisePresentation pose_ = sprites_.Rise(*rising_, riseTicks_);
        CHECK(pose_.m_Active);
        CHECK(pose_.m_Alpha <= 1.0f);
        CHECK(pose_.m_Reveal <= 1.0f);
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        rising_ = nullptr;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
                rising_ = &unit_;
        }
        ++seen_;
    }
    CHECK(rising_ != nullptr);
    CHECK(rising_->m_State != Rn::UnitState::Rising);
    CHECK(seen_ <= riseTicks_);
    const Rn::RisePresentation done_ = sprites_.Rise(*rising_, riseTicks_);
    CHECK(!done_.m_Active);
    CHECK(done_.m_Alpha == 1.0f);
    CHECK(done_.m_Reveal == 1.0f);
    CHECK(done_.m_FxScale == 1.0f);

    const Rn::RisePresentation late_ = Rn::RiseIn(0, riseTicks_, 0.45f, 0.18f, 0.28f, 0.5f);
    CHECK(!late_.m_Active);
    const Rn::RisePresentation over_ = Rn::RiseIn(riseTicks_ + 8, riseTicks_, 0.45f, 0.18f, 0.28f, 0.5f);
    CHECK(over_.m_Active);
    CHECK(over_.m_Reveal <= 1.0f);
    const i32 halfTicks_ = riseTicks_ / 2;
    const Rn::RisePresentation half_ =
        Rn::RiseIn(halfTicks_, riseTicks_, 0.45f, 0.18f, 0.28f, 0.5f);
    CHECK(half_.m_FxScale > 0.9f);
}

TEST(UnitSpritesNeverMutateSimHash)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    Rn::PlayerSprite player_;
    player_.Start(LoadPlayerSpriteOrDie());
    Rn::Effects fx_;
    fx_.Start(LoadEffectsOrDie(), 1280.0f, 720.0f);
    sprites_.Observe(sim_.GetState());
    player_.Observe(sim_.GetState(), {900.0f, 360.0f});
    fx_.Observe(sim_.GetState());
    sim_.DebugSpawn("crown_infantry", {500.0f, 360.0f});
    sim_.DebugSpawn("undead_infantry", {420.0f, 360.0f});
    for (int i_ = 0; i_ < 180; ++i_) {
        Rn::InputFrame input_;
        input_.m_MoveX = (i_ % 40) < 20 ? 1.0f : -1.0f;
        input_.m_Fire = (i_ % 12) == 0;
        input_.m_Aim = {900.0f, 300.0f};
        sim_.Step(input_);
        const Rn::u64 before_ = sim_.Hash();
        sprites_.Observe(sim_.GetState());
        player_.Observe(sim_.GetState(), input_.m_Aim);
        player_.Tick();
        fx_.Observe(sim_.GetState());
        fx_.Tick();
        CHECK_EQ(sim_.Hash(), before_);
    }
}

TEST(SimHashUnchangedWithUnitSpritesOnOrOff)
{
    auto run_ = [](bool spritesOn) {
        Rn::Sim sim_;
        std::string error_;
        CHECK(sim_.Start(LoadCatalogOrDie(), error_));
        Rn::UnitSprites sprites_;
        sprites_.Start(LoadUnitSpritesOrDie());
        sprites_.Observe(sim_.GetState());
        sim_.DebugSpawn("crown_infantry", {520.0f, 300.0f});
        sim_.DebugSpawn("crown_infantry", {520.0f, 420.0f});
        sim_.DebugSpawn("undead_infantry", {400.0f, 360.0f});
        std::vector<Rn::u64> hashes_;
        for (int i_ = 0; i_ < 240 && sim_.GetState().m_Phase == Rn::BattlePhase::Playing; ++i_) {
            Rn::InputFrame input_;
            input_.m_MoveY = (i_ % 30) < 15 ? 1.0f : -1.0f;
            input_.m_Fire = true;
            input_.m_Aim = {980.0f, 360.0f};
            sim_.Step(input_);
            if (spritesOn)
                sprites_.Observe(sim_.GetState());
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

TEST(HealthBarUsesSpriteHeight)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    const f32 crown_ = Rn::HealthBarY(200.0f, def_.Find("crown_infantry")->m_CharacterHeight,
                                      def_.m_HealthBarPad, def_.m_Scale);
    const f32 undead_ = Rn::HealthBarY(200.0f, def_.Find("undead_infantry")->m_CharacterHeight,
                                       def_.m_HealthBarPad, def_.m_Scale);
    CHECK(crown_ < undead_);
    CHECK(std::fabs(crown_ - (200.0f - 41.0f)) < 0.001f);
    CHECK(std::fabs(undead_ - (200.0f - 39.0f)) < 0.001f);
}

TEST(MovementFacingUsesSignedAxes)
{
    CHECK(Rn::FacingFromDelta({5.0f, 0.0f}, Rn::SpriteFacing::South) == Rn::SpriteFacing::East);
    CHECK(Rn::FacingFromDelta({-5.0f, 0.0f}, Rn::SpriteFacing::South) == Rn::SpriteFacing::West);
    CHECK(Rn::FacingFromDelta({0.0f, 5.0f}, Rn::SpriteFacing::East) == Rn::SpriteFacing::South);
    CHECK(Rn::FacingFromDelta({0.0f, -5.0f}, Rn::SpriteFacing::East) == Rn::SpriteFacing::North);

    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.DebugMove(1, {10.0f, 10.0f}, {18.0f, 10.0f});
    CHECK(sprites_.Facing(1) == Rn::SpriteFacing::East);
    sprites_.DebugMove(1, {18.0f, 10.0f}, {10.0f, 10.0f});
    CHECK(sprites_.Facing(1) == Rn::SpriteFacing::West);
    sprites_.DebugMove(1, {10.0f, 10.0f}, {10.0f, 18.0f});
    CHECK(sprites_.Facing(1) == Rn::SpriteFacing::South);
    sprites_.DebugMove(1, {10.0f, 18.0f}, {10.0f, 10.0f});
    CHECK(sprites_.Facing(1) == Rn::SpriteFacing::North);
}

TEST(FacingDeadZoneKeepsVerticalNearAxis)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    CHECK(Rn::FacingFromDeltaAxis({0.4f, -1.0f}, Rn::SpriteFacing::South, def_.m_FacingAxisRatio) ==
          Rn::SpriteFacing::North);
    CHECK(Rn::FacingFromDeltaAxis({-0.4f, 1.0f}, Rn::SpriteFacing::North, def_.m_FacingAxisRatio) ==
          Rn::SpriteFacing::South);
    CHECK(Rn::FacingFromDeltaAxis({0.8f, -1.0f}, Rn::SpriteFacing::South, def_.m_FacingAxisRatio) ==
          Rn::SpriteFacing::East);
    CHECK(Rn::FacingFromDeltaAxis({-0.8f, 1.0f}, Rn::SpriteFacing::North, def_.m_FacingAxisRatio) ==
          Rn::SpriteFacing::West);
    CHECK(Rn::FacingFromDelta({0.4f, -1.0f}, Rn::SpriteFacing::South) == Rn::SpriteFacing::East);
}

TEST(WindupFacingUsesPerpendicularTarget)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({520.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {300.0f, 360.0f});
    sprites_.Observe(sim_.GetState());
    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
    for (int i_ = 0; i_ < 90; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        if (sprites_.Facing(crown_) == Rn::SpriteFacing::East)
            break;
    }
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::East);

    Rn::SimState state_ = sim_.GetState();
    Rn::Unit* crownUnit_ = nullptr;
    Rn::Unit* player_ = nullptr;
    for (Rn::Unit& unit_ : state_.m_Units) {
        if (unit_.m_Id == crown_)
            crownUnit_ = &unit_;
        if (unit_.m_Id == state_.m_PlayerId)
            player_ = &unit_;
    }
    CHECK(crownUnit_ != nullptr);
    CHECK(player_ != nullptr);
    crownUnit_->m_State = Rn::UnitState::Windup;
    crownUnit_->m_TargetId = state_.m_PlayerId;
    player_->m_Position = {crownUnit_->m_Position.x, crownUnit_->m_Position.y - 40.0f};
    for (int i_ = 0; i_ < 80; ++i_)
        sprites_.Observe(state_);
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::North);
}

TEST(CrowdJostleFacingStaysStable)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({640.0f, 400.0f});
    std::vector<u32> ids_;
    for (int i_ = 0; i_ < 10; ++i_) {
        ids_.push_back(sim_.DebugSpawn("undead_infantry",
                                       {600.0f + static_cast<f32>(i_ % 5) * 14.0f,
                                        380.0f + static_cast<f32>(i_ / 5) * 14.0f}));
    }
    for (int i_ = 0; i_ < 8; ++i_) {
        ids_.push_back(sim_.DebugSpawn("crown_infantry",
                                       {610.0f + static_cast<f32>(i_ % 4) * 16.0f,
                                        300.0f + static_cast<f32>(i_ / 4) * 16.0f}));
    }
    sprites_.Observe(sim_.GetState());
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {640.0f, 340.0f};
    sim_.Step(assault_);
    sprites_.Observe(sim_.GetState());
    for (int t_ = 0; t_ < 60; ++t_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
    }

    std::vector<Rn::SpriteFacing> prev_ = {};
    prev_.reserve(ids_.size());
    for (u32 id_ : ids_)
        prev_.push_back(sprites_.Facing(id_));

    i32 changes_ = 0;
    i32 samples_ = 0;
    const i32 ticks_ = 300;
    for (int t_ = 0; t_ < ticks_; ++t_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        for (Rn::usize i_ = 0; i_ < ids_.size(); ++i_) {
            const Rn::Unit* unit_ = sim_.FindUnit(ids_[i_]);
            if (unit_ == nullptr || !unit_->m_Alive)
                continue;
            ++samples_;
            const Rn::SpriteFacing now_ = sprites_.Facing(ids_[i_]);
            if (now_ != prev_[i_])
                ++changes_;
            prev_[i_] = now_;
        }
    }
    CHECK(samples_ > 0);
    const f32 unitSeconds_ = static_cast<f32>(samples_) * Rn::kSimDt;
    const f32 rate_ = unitSeconds_ > 0.0f ? static_cast<f32>(changes_) / unitSeconds_ : 0.0f;
    std::printf("    crowd flicker: %d changes, %.2f per unit per second\n", changes_, rate_);
    CHECK(rate_ < 0.5f);
}

TEST(PlayerFacingStaysInstant)
{
    Rn::PlayerSprite sprite_;
    sprite_.Start(LoadPlayerSpriteOrDie());
    sprite_.DebugMove({0.0f, 0.0f}, {0.4f, -1.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::East);
    sprite_.DebugMove({0.4f, -1.0f}, {0.4f, -2.0f});
    CHECK(sprite_.Facing() == Rn::SpriteFacing::North);
}

TEST(HideFullHealthBarToggle)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    CHECK(!sprites_.ShowHealthBar(36, 36));
    CHECK(sprites_.ShowHealthBar(20, 36));
    Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    def_.m_HideFullHealthBar = false;
    sprites_.Start(def_);
    CHECK(sprites_.ShowHealthBar(36, 36));
}

TEST(UnitSpriteJsonValidationBounds)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    const std::string base_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;

    std::string text_ = base_;
    CHECK(ReplaceOnce(text_, "\"scale\": 1", "\"scale\": 2"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("scale") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"anchorX\": 24", "\"anchorX\": 48"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("anchorX") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"facingHold\": 0.7", "\"facingHold\": 2"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("facingHold") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"riseStartReveal\": 0.18", "\"riseStartReveal\": 0"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("riseStartReveal") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"healthBarHeight\": 3", "\"healthBarHeight\": 12"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("healthBarHeight") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"characterHeight\": 38", "\"characterHeight\": 0"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("characterHeight") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"facingHold\": 0.7,", ""));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("facingHold") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"radiusScale\": 1.15", "\"radiusScale\": 1.15, \"extra\": 1"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unknown field") != std::string::npos);
}

TEST(UnitWalkAdvancesByDistanceAndKeepsPhase)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.DebugMove(4, {0.0f, 0.0f}, {7.4f, 0.0f});
    CHECK(sprites_.Walking(4));
    CHECK_EQ(sprites_.WalkFrame(4), 0);
    CHECK(sprites_.Pose(4).m_Sheet == Rn::SpriteSheet::Walk);
    CHECK_EQ(sprites_.Pose(4).m_Row, 1);
    sprites_.DebugMove(4, {7.4f, 0.0f}, {9.0f, 0.0f});
    CHECK_EQ(sprites_.WalkFrame(4), 1);
    const f32 held_ = sprites_.WalkDistance(4);
    sprites_.DebugMove(4, {9.0f, 0.0f}, {9.0f, 0.0f});
    CHECK(!sprites_.Walking(4));
    CHECK(sprites_.Pose(4).m_Sheet == Rn::SpriteSheet::Idle);
    CHECK(sprites_.WalkDistance(4) == held_);
    sprites_.DebugMove(4, {9.0f, 0.0f}, {16.5f, 0.0f});
    CHECK(sprites_.Walking(4));
    CHECK_EQ(sprites_.WalkFrame(4), 2);
}

TEST(UnitWalkIgnoresTinyJostle)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.DebugMove(5, {20.0f, 20.0f}, {20.2f, 20.1f});
    CHECK(!sprites_.Walking(5));
    CHECK(sprites_.WalkDistance(5) == 0.0f);
    CHECK(sprites_.Pose(5).m_Sheet == Rn::SpriteSheet::Idle);
}

TEST(UnitWalkWestMirrorsEastRow)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.DebugMove(6, {40.0f, 40.0f}, {32.0f, 40.0f});
    CHECK(sprites_.Facing(6) == Rn::SpriteFacing::West);
    CHECK(sprites_.Pose(6).m_Sheet == Rn::SpriteSheet::Walk);
    CHECK(sprites_.Pose(6).m_FlipX);
    CHECK_EQ(sprites_.Pose(6).m_Row, 1);
    CHECK_EQ(Rn::WalkSpritePose(Rn::SpriteFacing::West, 2).m_Column, 2);
    CHECK(Rn::WalkSpritePose(Rn::SpriteFacing::West, 2).m_FlipX);
}

TEST(UnitWalkDoesNotAdvanceWhenBlocked)
{
    f32 distance_ = 0.0f;
    i32 frame_ = 0;
    bool moving_ = true;
    Rn::AdvanceWalk(distance_, frame_, moving_, 0.0f, 7.5f, 4, 0.75f);
    CHECK(!moving_);
    CHECK(distance_ == 0.0f);
    CHECK_EQ(frame_, 0);
    Rn::AdvanceWalk(distance_, frame_, moving_, 0.2f, 7.5f, 4, 0.75f);
    CHECK(!moving_);
    CHECK(distance_ == 0.0f);
}
