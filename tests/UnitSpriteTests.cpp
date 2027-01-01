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

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unordered_map>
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
    CHECK(def_.Find("crown_archer") != nullptr);
    CHECK(def_.Find("undead_archer") != nullptr);
    CHECK_EQ(def_.Find("crown_archer")->m_CharacterHeight, 37);
    CHECK_EQ(def_.Find("undead_archer")->m_CharacterHeight, 35);
    CHECK(def_.Find("crown_archer")->m_Walk == "assets/sprites/crown_archer_walk.png");
    CHECK(def_.Find("undead_archer")->m_Walk == "assets/sprites/undead_archer_walk.png");
    CHECK(!def_.Find("crown_archer")->m_Attack.Enabled());
    CHECK(def_.Find("crown_shieldbearer") != nullptr);
    CHECK(def_.Find("undead_shieldbearer") != nullptr);
    CHECK_EQ(def_.Find("crown_shieldbearer")->m_CharacterHeight, 38);
    CHECK_EQ(def_.Find("undead_shieldbearer")->m_CharacterHeight, 36);
    CHECK(def_.Find("crown_shieldbearer")->m_Idle == "assets/sprites/crown_shieldbearer_idle.png");
    CHECK(def_.Find("undead_shieldbearer")->m_Idle == "assets/sprites/undead_shieldbearer_idle.png");
    CHECK(def_.Find("crown_shieldbearer")->m_Walk == "assets/sprites/crown_shieldbearer_walk.png");
    CHECK(def_.Find("undead_shieldbearer")->m_Walk == "assets/sprites/undead_shieldbearer_walk.png");
    CHECK(def_.Find("crown_shieldbearer")->m_Attack.Enabled());
    CHECK(def_.Find("undead_shieldbearer")->m_Attack.Enabled());
    CHECK(def_.Find("crown_shieldbearer")->m_Attack.m_Sprite ==
          "assets/sprites/crown_shieldbearer_attack.png");
    CHECK(def_.Find("undead_shieldbearer")->m_Attack.m_Sprite ==
          "assets/sprites/undead_shieldbearer_attack.png");
    CHECK_EQ(def_.Find("crown_shieldbearer")->m_Attack.m_WindupMs, 90);
    CHECK_EQ(def_.Find("crown_shieldbearer")->m_Attack.m_StrikeMs, 80);
    CHECK_EQ(def_.Find("crown_shieldbearer")->m_Attack.m_RecoveryMs, 120);
    CHECK_EQ(def_.Find("undead_shieldbearer")->m_Attack.m_WindupMs, 260);
    CHECK_EQ(def_.Find("undead_shieldbearer")->m_Attack.m_StrikeMs, 140);
    CHECK_EQ(def_.Find("undead_shieldbearer")->m_Attack.m_RecoveryMs, 220);
    CHECK(def_.Find("crown_shieldbearer")->m_Death == "assets/sprites/crown_shieldbearer_death.png");
    CHECK(def_.Find("undead_shieldbearer")->m_Death == "assets/sprites/undead_shieldbearer_death.png");
    CHECK(def_.Find("crown_shieldbearer")->m_Raise.empty());
    CHECK(def_.Find("undead_shieldbearer")->m_Raise == "assets/sprites/undead_shieldbearer_raise.png");
    CHECK(def_.m_HideFullHealthBar);
    CHECK(def_.m_HealthBarHeight < 5);
    CHECK(def_.m_FacingHold > 0.0f);
    CHECK(def_.m_FacingMinSpeed > 0.0f);
    CHECK(def_.m_FacingAxisRatio > 0.0f);
    CHECK(def_.m_RiseStartReveal > 0.0f);
    CHECK_EQ(def_.m_LifecycleAnchorX, 24);
    CHECK_EQ(def_.m_LifecycleAnchorY, 39);
    CHECK_EQ(def_.m_RaiseLowMs, 180);
    CHECK(def_.Find("crown_infantry")->m_Death == "assets/sprites/crown_infantry_death.png");
    CHECK(def_.Find("undead_infantry")->m_Raise == "assets/sprites/undead_infantry_raise.png");
    CHECK(def_.m_UndeadTint.m_Enabled);
    CHECK_EQ(def_.m_WalkFrames, 4);
    CHECK(def_.m_WalkPixelsPerFrame == 7.5f);
    CHECK_EQ(def_.m_CombatFacingConfirmTicks, 4);
    CHECK(def_.Find("crown_infantry")->m_Walk == "assets/sprites/crown_infantry_walk.png");
    CHECK(def_.Find("undead_infantry")->m_Walk == "assets/sprites/undead_infantry_walk.png");
    CHECK(def_.Find("crown_infantry")->m_Attack.Enabled());
    CHECK(def_.Find("undead_infantry")->m_Attack.Enabled());
    CHECK_EQ(def_.Find("crown_infantry")->m_Attack.m_WindupMs, 90);
    CHECK_EQ(def_.Find("crown_infantry")->m_Attack.m_StrikeMs, 80);
    CHECK_EQ(def_.Find("crown_infantry")->m_Attack.m_RecoveryMs, 120);
    CHECK_EQ(def_.Find("undead_infantry")->m_Attack.m_WindupMs, 260);
    CHECK_EQ(def_.Find("undead_infantry")->m_Attack.m_StrikeMs, 140);
    CHECK_EQ(def_.Find("undead_infantry")->m_Attack.m_RecoveryMs, 220);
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
                      "      \"characterHeight\": 36,\n"
                      "      \"death\": \"assets/sprites/undead_infantry_death.png\",\n"
                      "      \"raise\": \"assets/sprites/undead_infantry_raise.png\",\n"
                      "      \"attack\": {\n"
                      "        \"sprite\": \"assets/sprites/undead_infantry_attack.png\",\n"
                      "        \"windupMs\": 260,\n"
                      "        \"strikeMs\": 140,\n"
                      "        \"recoveryMs\": 220\n"
                      "      }\n"
                      "    },\n",
                      ""));
    CHECK(ReplaceOnce(text_,
                      "    \"crown_archer\": {\n"
                      "      \"idle\": \"assets/sprites/crown_archer_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/crown_archer_walk.png\",\n"
                      "      \"characterHeight\": 37,\n"
                      "      \"death\": \"assets/sprites/crown_archer_death.png\"\n"
                      "    },\n",
                      ""));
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

TEST(UnitSpriteJsonOptionalShieldbearerOmittedLoads)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(text_,
                      "    \"undead_archer\": {\n"
                      "      \"idle\": \"assets/sprites/undead_archer_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/undead_archer_walk.png\",\n"
                      "      \"characterHeight\": 35,\n"
                      "      \"death\": \"assets/sprites/undead_archer_death.png\",\n"
                      "      \"raise\": \"assets/sprites/undead_archer_raise.png\"\n"
                      "    },\n"
                      "    \"crown_shieldbearer\": {\n"
                      "      \"idle\": \"assets/sprites/crown_shieldbearer_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/crown_shieldbearer_walk.png\",\n"
                      "      \"characterHeight\": 38,\n"
                      "      \"death\": \"assets/sprites/crown_shieldbearer_death.png\",\n"
                      "      \"attack\": {\n"
                      "        \"sprite\": \"assets/sprites/crown_shieldbearer_attack.png\",\n"
                      "        \"windupMs\": 90,\n"
                      "        \"strikeMs\": 80,\n"
                      "        \"recoveryMs\": 120\n"
                      "      }\n"
                      "    },\n"
                      "    \"undead_shieldbearer\": {\n"
                      "      \"idle\": \"assets/sprites/undead_shieldbearer_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/undead_shieldbearer_walk.png\",\n"
                      "      \"characterHeight\": 36,\n"
                      "      \"death\": \"assets/sprites/undead_shieldbearer_death.png\",\n"
                      "      \"raise\": \"assets/sprites/undead_shieldbearer_raise.png\",\n"
                      "      \"attack\": {\n"
                      "        \"sprite\": \"assets/sprites/undead_shieldbearer_attack.png\",\n"
                      "        \"windupMs\": 260,\n"
                      "        \"strikeMs\": 140,\n"
                      "        \"recoveryMs\": 220\n"
                      "      }\n"
                      "    }\n",
                      "    \"undead_archer\": {\n"
                      "      \"idle\": \"assets/sprites/undead_archer_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/undead_archer_walk.png\",\n"
                      "      \"characterHeight\": 35,\n"
                      "      \"death\": \"assets/sprites/undead_archer_death.png\",\n"
                      "      \"raise\": \"assets/sprites/undead_archer_raise.png\"\n"
                      "    }\n"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                              error_));
    CHECK(def_.Find("crown_shieldbearer") == nullptr);
    CHECK(def_.Find("undead_shieldbearer") == nullptr);
    CHECK(def_.Find("crown_infantry") != nullptr);
    CHECK(def_.Find("crown_archer") != nullptr);
}

TEST(UnitSpriteJsonShieldbearerUnknownFieldFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(text_,
                      "      \"idle\": \"assets/sprites/crown_shieldbearer_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/crown_shieldbearer_walk.png\",\n"
                      "      \"characterHeight\": 38,\n",
                      "      \"idle\": \"assets/sprites/crown_shieldbearer_idle.png\",\n"
                      "      \"walk\": \"assets/sprites/crown_shieldbearer_walk.png\",\n"
                      "      \"characterHeight\": 38,\n"
                      "      \"extra\": 1,\n"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unknown field") != std::string::npos);
    CHECK(error_.find("crown_shieldbearer") != std::string::npos);
}

TEST(UnitSpriteJsonShieldbearerMissingFileFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(text_, "assets/sprites/crown_shieldbearer_idle.png",
                      "assets/sprites/missing_crown_shieldbearer_idle.png"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unresolved sprite reference") != std::string::npos);

    text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    error_.clear();
    CHECK(ReplaceOnce(text_, "assets/sprites/undead_shieldbearer_walk.png",
                      "assets/sprites/missing_undead_shieldbearer_walk.png"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unresolved sprite reference") != std::string::npos);
    CHECK(error_.find("walk") != std::string::npos);

    text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    error_.clear();
    CHECK(ReplaceOnce(text_, "assets/sprites/crown_shieldbearer_attack.png",
                      "assets/sprites/missing_crown_shieldbearer_attack.png"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("unresolved sprite reference") != std::string::npos);
    CHECK(error_.find("attack") != std::string::npos);
}

TEST(UnitSpriteJsonPlayerSpriteEntryFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(text_,
                      "        \"recoveryMs\": 220\n"
                      "      }\n"
                      "    }\n",
                      "        \"recoveryMs\": 220\n"
                      "      }\n"
                      "    },\n"
                      "    \"necromancer\": {\n"
                      "      \"idle\": \"assets/sprites/crown_infantry_idle.png\",\n"
                      "      \"characterHeight\": 36\n"
                      "    }\n"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("infantry, archers and shieldbearers") != std::string::npos);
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
    CHECK(half_.m_FxScale < 0.3f);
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
            if (unit_->m_State == Rn::UnitState::Attack || unit_->m_State == Rn::UnitState::Windup ||
                sprites_.AttackColumn(ids_[i_]) >= 0) {
                prev_[i_] = sprites_.Facing(ids_[i_]);
                continue;
            }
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
    CHECK(ReplaceOnce(text_, "\"riseStartReveal\": 0.55", "\"riseStartReveal\": 0"));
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

namespace {

struct MeleeFight {
    Rn::Sim m_Sim;
    Rn::UnitSprites m_Sprites;
    u32 m_Attacker = 0;
    u32 m_Target = 0;
};

MeleeFight StartMelee(const char* attackerId, const Rn::Vec2& attackerPos, const Rn::Vec2& targetPos)
{
    MeleeFight fight_;
    std::string error_;
    CHECK(fight_.m_Sim.Start(LoadCatalogOrDie(), error_));
    fight_.m_Sprites.Start(LoadUnitSpritesOrDie());
    fight_.m_Sim.DebugSetPlayerPosition({200.0f, 200.0f});
    fight_.m_Target = fight_.m_Sim.DebugSpawn("crown_shieldbearer", targetPos);
    fight_.m_Attacker = fight_.m_Sim.DebugSpawn(attackerId, attackerPos);
    fight_.m_Sim.DebugForceTarget(fight_.m_Attacker, fight_.m_Target);
    fight_.m_Sprites.Observe(fight_.m_Sim.GetState());
    return fight_;
}

void StepMelee(MeleeFight& fight)
{
    fight.m_Sim.Step({});
    fight.m_Sprites.Observe(fight.m_Sim.GetState());
}

} // namespace

TEST(MeleeFirstHitGoesStraightToStrike)
{
    MeleeFight fight_ = StartMelee("undead_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    bool sawStrike_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        const Rn::Unit* unit_ = fight_.m_Sim.FindUnit(fight_.m_Attacker);
        CHECK(unit_ != nullptr);
        if (unit_->m_LastHitTick >= 0) {
            CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet == Rn::SpriteSheet::Attack);
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 1);
            sawStrike_ = true;
            break;
        }
        CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) != 0);
    }
    CHECK(sawStrike_);

    fight_ = StartMelee("crown_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    fight_.m_Sim.DebugForceTarget(fight_.m_Attacker, fight_.m_Sim.GetState().m_PlayerId);
    fight_.m_Sim.DebugSetPlayerPosition({660.0f, 360.0f});
    fight_.m_Sim.DebugSetUnitPosition(fight_.m_Target, {900.0f, 360.0f});
    sawStrike_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        const Rn::Unit* unit_ = fight_.m_Sim.FindUnit(fight_.m_Attacker);
        if (unit_ != nullptr && unit_->m_LastHitTick >= 0) {
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 1);
            sawStrike_ = true;
            break;
        }
    }
    CHECK(sawStrike_);
}

TEST(MeleeRepeatHitWindupTiming)
{
    MeleeFight fight_ = StartMelee("undead_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    const i32 windupTicks_ = Rn::SecondsToTicks(0.260f);
    bool hit_ = false;
    bool sawWindup_ = false;
    for (int i_ = 0; i_ < 90; ++i_) {
        StepMelee(fight_);
        const Rn::Unit* unit_ = fight_.m_Sim.FindUnit(fight_.m_Attacker);
        CHECK(unit_ != nullptr);
        if (!hit_ && unit_->m_LastHitTick >= 0)
            hit_ = true;
        if (!hit_)
            continue;
        if (unit_->m_AttackCooldown > windupTicks_ &&
            fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 1)
            CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) != 0);
        if (unit_->m_AttackCooldown > 0 && unit_->m_AttackCooldown <= windupTicks_) {
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 0);
            sawWindup_ = true;
        }
        if (sawWindup_ && unit_->m_LastHitTick == fight_.m_Sim.GetState().m_Tick - 1 &&
            unit_->m_AttackCooldown > windupTicks_) {
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 1);
            break;
        }
    }
    CHECK(hit_);
    CHECK(sawWindup_);
}

TEST(MeleeInvulnerableTargetHoldsWindup)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({640.0f, 360.0f});
    const u32 first_ = sim_.DebugSpawn("crown_infantry", {620.0f, 360.0f});
    const u32 held_ = sim_.DebugSpawn("crown_infantry", {660.0f, 360.0f});
    sim_.DebugForceTarget(first_, sim_.GetState().m_PlayerId);
    sim_.DebugForceTarget(held_, sim_.GetState().m_PlayerId);
    sprites_.Observe(sim_.GetState());
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    const Rn::Unit* waiter_ = sim_.FindUnit(held_);
    CHECK(waiter_ != nullptr);
    CHECK_EQ(waiter_->m_AttackCooldown, 0);
    CHECK(waiter_->m_LastHitTick < 0);
    CHECK(sim_.GetState().m_PlayerInvuln > 0);
    CHECK_EQ(sprites_.AttackColumn(held_), 0);
    bool landed_ = false;
    for (int i_ = 0; i_ < 20; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        waiter_ = sim_.FindUnit(held_);
        if (waiter_ != nullptr && waiter_->m_LastHitTick >= 0) {
            CHECK_EQ(sprites_.AttackColumn(held_), 1);
            landed_ = true;
            break;
        }
        CHECK_EQ(sprites_.AttackColumn(held_), 0);
    }
    CHECK(landed_);
}

TEST(MeleeMovementInterruptCutsAnimation)
{
    MeleeFight fight_ = StartMelee("undead_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    bool struck_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        if (fight_.m_Sprites.AttackColumn(fight_.m_Attacker) == 1) {
            struck_ = true;
            break;
        }
    }
    CHECK(struck_);
    fight_.m_Sim.DebugSetUnitPosition(fight_.m_Target, {900.0f, 360.0f});
    StepMelee(fight_);
    CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 0);
    CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet != Rn::SpriteSheet::Attack);
}

TEST(MeleeWestMirrorsEastRow)
{
    MeleeFight fight_ = StartMelee("undead_infantry", {680.0f, 360.0f}, {650.0f, 360.0f});
    bool mirrored_ = false;
    for (int i_ = 0; i_ < 50; ++i_) {
        StepMelee(fight_);
        if (fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet == Rn::SpriteSheet::Attack &&
            fight_.m_Sprites.Facing(fight_.m_Attacker) == Rn::SpriteFacing::West) {
            CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_FlipX);
            CHECK_EQ(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Row, 1);
            CHECK_EQ(Rn::AttackSpritePose(Rn::SpriteFacing::West, 1).m_Column, 1);
            mirrored_ = true;
            break;
        }
    }
    CHECK(mirrored_);
}

TEST(UnitWithoutAttackEntryKeepsIdleOrWalk)
{
    Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    for (Rn::UnitSpriteDef& unit_ : def_.m_Units) {
        if (unit_.m_Id == "crown_infantry")
            unit_.m_Attack = {};
    }
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(def_);
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    sim_.DebugSetPlayerPosition({660.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {640.0f, 360.0f});
    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
    sprites_.Observe(sim_.GetState());
    bool hit_ = false;
    for (int i_ = 0; i_ < 12; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        CHECK(sprites_.Pose(crown_).m_Sheet != Rn::SpriteSheet::Attack);
        CHECK(sprites_.AttackColumn(crown_) < 0);
        const Rn::Unit* unit_ = sim_.FindUnit(crown_);
        if (unit_ != nullptr && unit_->m_LastHitTick >= 0)
            hit_ = true;
    }
    CHECK(hit_);
}

TEST(AttackPosesFaceTargetImmediately)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({640.0f, 400.0f});
    std::vector<u32> ids_;
    for (int i_ = 0; i_ < 6; ++i_) {
        ids_.push_back(sim_.DebugSpawn("undead_infantry",
                                       {600.0f + static_cast<f32>(i_) * 16.0f, 380.0f}));
    }
    for (int i_ = 0; i_ < 6; ++i_) {
        ids_.push_back(sim_.DebugSpawn("crown_infantry",
                                       {608.0f + static_cast<f32>(i_) * 16.0f, 330.0f}));
    }
    sprites_.Observe(sim_.GetState());
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {640.0f, 340.0f};
    sim_.Step(assault_);
    sprites_.Observe(sim_.GetState());

    i32 samples_ = 0;
    i32 mismatches_ = 0;
    i32 away_ = 0;
    for (int t_ = 0; t_ < 240; ++t_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        for (u32 id_ : ids_) {
            const Rn::Unit* unit_ = sim_.FindUnit(id_);
            if (unit_ == nullptr || !unit_->m_Alive)
                continue;
            if (sprites_.AttackColumn(id_) != 1 || unit_->m_TargetId == 0)
                continue;
            const Rn::Unit* target_ = sim_.FindUnit(unit_->m_TargetId);
            if (target_ == nullptr || !target_->m_Alive)
                continue;
            ++samples_;
            const Rn::Vec2 delta_ = target_->m_Position - unit_->m_Position;
            // Band-aware: the strike may keep its held axis while the target is diagonal.
            if (!Rn::CombatFacingValid(delta_, sprites_.Facing(id_), sprites_.Def().m_FacingAxisRatio,
                                       sprites_.Def().m_CombatAxisBandLow,
                                       sprites_.Def().m_CombatAxisBandHigh))
                ++mismatches_;
            const Rn::SpriteFacing face_ = sprites_.Facing(id_);
            const bool awayNow_ =
                (face_ == Rn::SpriteFacing::East && delta_.x < -1.0f) ||
                (face_ == Rn::SpriteFacing::West && delta_.x > 1.0f) ||
                (face_ == Rn::SpriteFacing::South && delta_.y < -1.0f) ||
                (face_ == Rn::SpriteFacing::North && delta_.y > 1.0f);
            if (awayNow_)
                ++away_;
        }
    }
    std::printf("    attack facing: %d samples, %d mismatches, %d facing away\n", samples_,
                mismatches_, away_);
    CHECK(samples_ > 0);
    CHECK_EQ(mismatches_, 0);
    CHECK_EQ(away_, 0);
}

TEST(FacingHoldAndMinSpeedAreHonored)
{
    Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    def_.m_FacingHold = 0.5f;
    def_.m_FacingMinSpeed = 80.0f;
    def_.m_FacingMinDistance = 0.0f;
    def_.m_FacingConfirmTicks = 1;
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(def_);
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {400.0f, 360.0f});
    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
    sprites_.Observe(sim_.GetState());
    // Walk east until facing settles, then a slow reverse must not turn.
    for (int i_ = 0; i_ < 20; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
    }
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::West);
    for (int i_ = 0; i_ < 40; ++i_)
        sprites_.Observe(sim_.GetState());
    const Rn::Unit* unit_ = sim_.FindUnit(crown_);
    CHECK(unit_ != nullptr);
    const Rn::Vec2 held_ = unit_->m_Position;
    sim_.DebugSetUnitPosition(crown_, {held_.x + 0.4f, held_.y});
    sprites_.Observe(sim_.GetState());
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::West);

    sim_.DebugSetUnitPosition(crown_, {held_.x + 8.0f, held_.y});
    sprites_.Observe(sim_.GetState());
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::East);
    sim_.DebugSetUnitPosition(crown_, {held_.x + 4.0f, held_.y - 8.0f});
    sprites_.Observe(sim_.GetState());
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::East);
}

TEST(NewAttackTargetOverridesFacingHold)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 east_ = sim_.DebugSpawn("crown_shieldbearer", {662.0f, 360.0f});
    const u32 north_ = sim_.DebugSpawn("crown_shieldbearer", {640.0f, 338.0f});
    const u32 undead_ = sim_.DebugSpawn("undead_infantry", {640.0f, 360.0f});
    sim_.DebugForceTarget(undead_, east_);
    sprites_.Observe(sim_.GetState());
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    CHECK(sprites_.Facing(undead_) == Rn::SpriteFacing::East);
    sim_.DebugForceTarget(undead_, north_);
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    CHECK(sprites_.Facing(undead_) == Rn::SpriteFacing::North);
}

TEST(WalkFrameCountComesFromData)
{
    f32 distance_ = 0.0f;
    i32 frame_ = 0;
    bool moving_ = false;
    Rn::AdvanceWalk(distance_, frame_, moving_, 7.5f, 7.5f, 3, 0.75f);
    CHECK_EQ(frame_, 1);
    Rn::AdvanceWalk(distance_, frame_, moving_, 15.0f, 7.5f, 3, 0.75f);
    CHECK_EQ(frame_, 0);
}

TEST(WalkAdvancesFromSimMovement)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {500.0f, 360.0f});
    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
    sprites_.Observe(sim_.GetState());
    const Rn::Vec2 start_ = sim_.FindUnit(crown_)->m_Position;
    for (int i_ = 0; i_ < 12; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
    }
    const Rn::Unit* unit_ = sim_.FindUnit(crown_);
    CHECK(unit_ != nullptr);
    const f32 moved_ = Rn::Distance(unit_->m_Position, start_);
    CHECK(moved_ > 7.5f);
    CHECK(sprites_.WalkDistance(crown_) > 7.5f);
    CHECK(sprites_.WalkDistance(crown_) <= moved_ + 0.05f);
    CHECK(sprites_.WalkFrame(crown_) ==
          static_cast<i32>(sprites_.WalkDistance(crown_) / 7.5f) % 4);
}

TEST(NonRisingUnitHasNoRisePresentation)
{
    Rn::Unit unit_;
    unit_.m_State = Rn::UnitState::Idle;
    unit_.m_RiseTicks = 12;
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    const Rn::RisePresentation rise_ = sprites_.Rise(unit_, 24);
    CHECK(!rise_.m_Active);
    CHECK(rise_.m_Alpha == 1.0f);
    CHECK(rise_.m_Reveal == 1.0f);
}

TEST(UnitSpriteResetClearsPoses)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sprites_.DebugMove(3, {0.0f, 0.0f}, {16.0f, 0.0f});
    CHECK(sprites_.Facing(3) == Rn::SpriteFacing::East);
    CHECK(sprites_.WalkDistance(3) > 0.0f);
    sprites_.Reset();
    CHECK(sprites_.Facing(3) == Rn::SpriteFacing::South);
    CHECK(sprites_.WalkDistance(3) == 0.0f);
    CHECK(sprites_.Pose(3).m_Sheet == Rn::SpriteSheet::Idle);
}

TEST(UnitSpriteJsonDuplicateAndWalkBoundsFail)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-validate";
    std::filesystem::create_directories(dir_);
    const std::string base_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;

    std::string text_ = base_;
    CHECK(ReplaceOnce(text_, "\"scale\": 1,", "\"scale\": 1,\n  \"scale\": 1,"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("duplicate") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "assets/sprites/crown_infantry_walk.png",
                      "assets/sprites/missing_walk.png"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("walk") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"facingConfirmTicks\": 36", "\"facingConfirmTicks\": 0"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("facingConfirmTicks") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"combatFacingConfirmTicks\": 4", "\"combatFacingConfirmTicks\": 0"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("combatFacingConfirmTicks") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"walkMinDistance\": 0.75", "\"walkMinDistance\": 9"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("walkMinDistance") != std::string::npos);
}

TEST(MeleeHitSignalDoesNotChangeHashOrM2Table)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    sim_.DebugSetPlayerPosition({640.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {660.0f, 360.0f});
    sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
    bool hit_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        sim_.Step({});
        const Rn::u64 hash_ = sim_.Hash();
        const Rn::Unit* unit_ = sim_.FindUnit(crown_);
        if (unit_ != nullptr && unit_->m_LastHitTick >= 0)
            hit_ = true;
        CHECK_EQ(sim_.Hash(), hash_);
    }
    CHECK(hit_);
}

TEST(ArcherIdleAtlasLoadsAndAnchors)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    CHECK(def_.Find("crown_archer")->m_Idle == "assets/sprites/crown_archer_idle.png");
    CHECK(def_.Find("undead_archer")->m_Idle == "assets/sprites/undead_archer_idle.png");
    const Rn::SpriteCell cell_ = def_.Cell();
    CHECK_EQ(cell_.m_AnchorX, 24);
    CHECK_EQ(cell_.m_AnchorY, 47);
    const Rn::Vec2 top_ = Rn::SpriteCellTopLeft({100.0f, 200.0f}, cell_);
    CHECK(top_.x == 76.0f);
    CHECK(top_.y == 153.0f);
    CHECK_EQ(Rn::MirrorLocalX(0, 48), 47);
    CHECK_EQ(Rn::IdleAtlasColumn(Rn::SpriteFacing::West), Rn::IdleAtlasColumn(Rn::SpriteFacing::East));
    CHECK(Rn::IdleSpritePose(Rn::SpriteFacing::West).m_FlipX);
}

TEST(ArcherShowsIdleAndFacesTargetWhileFiring)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 west_ = sim_.DebugSpawn("crown_shieldbearer", {500.0f, 360.0f});
    const u32 north_ = sim_.DebugSpawn("crown_shieldbearer", {620.0f, 250.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_archer", {620.0f, 360.0f});
    const u32 undead_ = sim_.DebugSpawn("undead_archer", {620.0f, 400.0f});
    sim_.DebugForceTarget(crown_, west_);
    sim_.DebugForceTarget(undead_, west_);
    sprites_.Observe(sim_.GetState());
    bool sawWindup_ = false;
    for (int i_ = 0; i_ < 40; ++i_) {
        sim_.DebugSetUnitPosition(west_, {500.0f, 360.0f});
        sim_.DebugSetUnitPosition(crown_, {620.0f, 360.0f});
        sim_.DebugSetUnitPosition(undead_, {620.0f, 400.0f});
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        const Rn::Unit* unit_ = sim_.FindUnit(crown_);
        CHECK(unit_ != nullptr);
        if (unit_->m_State == Rn::UnitState::Windup || unit_->m_State == Rn::UnitState::Attack) {
            CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Idle);
            const Rn::Unit* ally_ = sim_.FindUnit(undead_);
            if (ally_ != nullptr &&
                (ally_->m_State == Rn::UnitState::Windup || ally_->m_State == Rn::UnitState::Attack))
                CHECK(sprites_.Pose(undead_).m_Sheet == Rn::SpriteSheet::Idle);
            CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::West);
            CHECK(sprites_.Pose(crown_).m_FlipX);
            sawWindup_ = true;
        }
    }
    CHECK(sawWindup_);
    sim_.DebugForceTarget(crown_, north_);
    bool facedNorth_ = false;
    bool sawSwing_ = false;
    bool wasWindup_ = false;
    for (int i_ = 0; i_ < 120; ++i_) {
        sim_.DebugSetUnitPosition(north_, {620.0f, 250.0f});
        sim_.DebugSetUnitPosition(crown_, {620.0f, 360.0f});
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        const Rn::Unit* unit_ = sim_.FindUnit(crown_);
        CHECK(unit_ != nullptr);
        const bool windup_ = unit_->m_State == Rn::UnitState::Windup;
        if (windup_ && !wasWindup_) {
            sawSwing_ = true;
            CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::North);
            facedNorth_ = sprites_.Facing(crown_) == Rn::SpriteFacing::North;
            break;
        }
        wasWindup_ = windup_;
        if (sprites_.Facing(crown_) == Rn::SpriteFacing::North)
            facedNorth_ = true;
    }
    CHECK(sawSwing_);
    CHECK(facedNorth_);
    CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Idle);
}

TEST(ArcherWalkCadenceAndRowSelection)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    CHECK(def_.Find("crown_archer")->m_Walk == "assets/sprites/crown_archer_walk.png");
    CHECK(def_.Find("undead_archer")->m_Walk == "assets/sprites/undead_archer_walk.png");
    CHECK_EQ(def_.m_WalkFrames, 4);
    CHECK(def_.m_WalkPixelsPerFrame == 7.5f);
    CHECK_EQ(def_.Cell().m_AnchorX, 24);
    CHECK_EQ(def_.Cell().m_AnchorY, 47);

    struct WalkCase {
        Rn::Vec2 m_Player;
        Rn::SpriteFacing m_Facing;
        i32 m_Row;
        bool m_FlipX;
    };
    const WalkCase cases_[] = {
        {{640.0f, 680.0f}, Rn::SpriteFacing::South, 0, false},
        {{1200.0f, 360.0f}, Rn::SpriteFacing::East, 1, false},
        {{640.0f, 40.0f}, Rn::SpriteFacing::North, 2, false},
        {{80.0f, 360.0f}, Rn::SpriteFacing::West, 1, true},
    };

    for (const WalkCase& walk_ : cases_) {
        Rn::Sim sim_;
        std::string error_;
        CHECK(sim_.Start(LoadCatalogOrDie(), error_));
        Rn::UnitSprites sprites_;
        sprites_.Start(def_);
        sim_.DebugSetPlayerPosition(walk_.m_Player);
        const Rn::Vec2 crownSpawn_ =
            walk_.m_Facing == Rn::SpriteFacing::South   ? Rn::Vec2{600.0f, 220.0f}
            : walk_.m_Facing == Rn::SpriteFacing::North ? Rn::Vec2{600.0f, 500.0f}
            : walk_.m_Facing == Rn::SpriteFacing::East  ? Rn::Vec2{420.0f, 340.0f}
                                                        : Rn::Vec2{860.0f, 340.0f};
        const Rn::Vec2 undeadSpawn_{crownSpawn_.x + 48.0f, crownSpawn_.y + 36.0f};
        const u32 crown_ = sim_.DebugSpawn("crown_archer", crownSpawn_);
        const u32 undead_ = sim_.DebugSpawn("undead_archer", undeadSpawn_);
        sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
        sim_.DebugForceTarget(undead_, sim_.GetState().m_PlayerId);
        sprites_.Observe(sim_.GetState());
        const Rn::Vec2 crownStart_ = sim_.FindUnit(crown_)->m_Position;
        const Rn::Vec2 undeadStart_ = sim_.FindUnit(undead_)->m_Position;
        for (int i_ = 0; i_ < 56; ++i_) {
            sim_.DebugSetPlayerPosition(walk_.m_Player);
            sim_.Step({});
            sprites_.Observe(sim_.GetState());
        }
        const Rn::Unit* crownUnit_ = sim_.FindUnit(crown_);
        const Rn::Unit* undeadUnit_ = sim_.FindUnit(undead_);
        CHECK(crownUnit_ != nullptr);
        CHECK(undeadUnit_ != nullptr);
        if (crownUnit_ == nullptr || undeadUnit_ == nullptr)
            continue;
        CHECK(crownUnit_->m_State != Rn::UnitState::Windup);
        CHECK(crownUnit_->m_State != Rn::UnitState::Attack);
        const f32 crownMoved_ = Rn::Distance(crownUnit_->m_Position, crownStart_);
        const f32 undeadMoved_ = Rn::Distance(undeadUnit_->m_Position, undeadStart_);
        CHECK(crownMoved_ > 7.5f);
        CHECK(undeadMoved_ > 7.5f);
        CHECK(sprites_.WalkDistance(crown_) > 7.5f);
        CHECK(sprites_.WalkDistance(crown_) <= crownMoved_ + 0.05f);
        CHECK(sprites_.WalkDistance(undead_) <= undeadMoved_ + 0.05f);
        CHECK_EQ(sprites_.WalkFrame(crown_),
                 static_cast<i32>(sprites_.WalkDistance(crown_) / 7.5f) % 4);
        CHECK_EQ(sprites_.WalkFrame(undead_),
                 static_cast<i32>(sprites_.WalkDistance(undead_) / 7.5f) % 4);
        CHECK(sprites_.Walking(crown_));
        CHECK(sprites_.Walking(undead_));
        CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Walk);
        CHECK(sprites_.Pose(undead_).m_Sheet == Rn::SpriteSheet::Walk);
        CHECK(sprites_.Facing(crown_) == walk_.m_Facing);
        CHECK(sprites_.Facing(undead_) == walk_.m_Facing);
        CHECK_EQ(sprites_.Pose(crown_).m_Row, walk_.m_Row);
        CHECK_EQ(sprites_.Pose(undead_).m_Row, walk_.m_Row);
        CHECK(sprites_.Pose(crown_).m_FlipX == walk_.m_FlipX);
        CHECK(sprites_.Pose(undead_).m_FlipX == walk_.m_FlipX);
        CHECK_EQ(sprites_.Pose(crown_).m_Column, sprites_.WalkFrame(crown_));
        CHECK_EQ(sprites_.Pose(undead_).m_Column, sprites_.WalkFrame(undead_));

        const Rn::SpriteFacing held_ = sprites_.Facing(crown_);
        const Rn::Vec2 stopped_ = crownUnit_->m_Position;
        sim_.DebugSetUnitPosition(crown_, stopped_);
        sprites_.Observe(sim_.GetState());
        CHECK(!sprites_.Walking(crown_));
        CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Idle);
        CHECK(sprites_.Facing(crown_) == held_);
        CHECK_EQ(sprites_.Pose(crown_).m_Column, Rn::IdleAtlasColumn(held_));
        CHECK(sprites_.Pose(crown_).m_FlipX == walk_.m_FlipX);
    }
}

TEST(ArcherWindupKeepsIdleFacingTarget)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 foe_ = sim_.DebugSpawn("crown_shieldbearer", {500.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_archer", {620.0f, 360.0f});
    sim_.DebugForceTarget(crown_, foe_);
    sprites_.Observe(sim_.GetState());
    bool sawWindup_ = false;
    for (int i_ = 0; i_ < 30; ++i_) {
        sim_.DebugSetUnitPosition(foe_, {500.0f, 360.0f});
        sim_.DebugSetUnitPosition(crown_, {620.0f, 360.0f});
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        const Rn::Unit* unit_ = sim_.FindUnit(crown_);
        CHECK(unit_ != nullptr);
        if (unit_->m_State == Rn::UnitState::Windup || unit_->m_State == Rn::UnitState::Attack) {
            CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Idle);
            CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::West);
            sawWindup_ = true;
        }
    }
    CHECK(sawWindup_);
}

TEST(MixedFightFacingHoldsAfterAttack)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({640.0f, 400.0f});
    std::vector<u32> ids_;
    for (int i_ = 0; i_ < 6; ++i_) {
        ids_.push_back(sim_.DebugSpawn("undead_infantry",
                                       {600.0f + static_cast<f32>(i_) * 16.0f, 380.0f}));
    }
    for (int i_ = 0; i_ < 6; ++i_) {
        ids_.push_back(sim_.DebugSpawn("crown_infantry",
                                       {608.0f + static_cast<f32>(i_) * 16.0f, 330.0f}));
    }
    sprites_.Observe(sim_.GetState());
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {640.0f, 340.0f};
    sim_.Step(assault_);
    sprites_.Observe(sim_.GetState());

    std::vector<Rn::SpriteFacing> prev_(ids_.size(), Rn::SpriteFacing::South);
    std::vector<Rn::SpriteFacing> before_(ids_.size(), Rn::SpriteFacing::South);
    std::vector<i32> changedAt_(ids_.size(), -100);
    std::vector<char> seen_(ids_.size(), 0);
    for (Rn::usize i_ = 0; i_ < ids_.size(); ++i_)
        prev_[i_] = sprites_.Facing(ids_[i_]);

    i32 changes_ = 0;
    i32 samples_ = 0;
    i32 reversals_ = 0;
    i32 mismatches_ = 0;
    const i32 ticks_ = 600;
    for (int t_ = 0; t_ < ticks_; ++t_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        for (Rn::usize i_ = 0; i_ < ids_.size(); ++i_) {
            const Rn::Unit* unit_ = sim_.FindUnit(ids_[i_]);
            if (unit_ == nullptr || !unit_->m_Alive)
                continue;
            ++samples_;
            const Rn::SpriteFacing now_ = sprites_.Facing(ids_[i_]);
            if (sprites_.AttackColumn(ids_[i_]) == 1 && unit_->m_TargetId != 0) {
                const Rn::Unit* target_ = sim_.FindUnit(unit_->m_TargetId);
                if (target_ != nullptr && target_->m_Alive) {
                    // Band-aware: the strike may keep its held axis while the target is diagonal.
                    if (!Rn::CombatFacingValid(target_->m_Position - unit_->m_Position, now_,
                                               sprites_.Def().m_FacingAxisRatio,
                                               sprites_.Def().m_CombatAxisBandLow,
                                               sprites_.Def().m_CombatAxisBandHigh))
                        ++mismatches_;
                }
            }
            if (seen_[i_] && now_ != prev_[i_]) {
                ++changes_;
                if (changedAt_[i_] >= 0 && t_ - changedAt_[i_] < 10 && now_ == before_[i_])
                    ++reversals_;
                before_[i_] = prev_[i_];
                changedAt_[i_] = t_;
            }
            prev_[i_] = now_;
            seen_[i_] = 1;
        }
    }
    const f32 unitSeconds_ = static_cast<f32>(samples_) * Rn::kSimDt;
    const f32 rate_ = unitSeconds_ > 0.0f ? static_cast<f32>(changes_) / unitSeconds_ : 0.0f;
    std::printf("    mixed facing: %d changes, %.2f per unit per second, %d reversals, %d mismatches\n",
                changes_, rate_, reversals_, mismatches_);
    CHECK(samples_ > 0);
    CHECK(rate_ < 0.25f);
    CHECK_EQ(reversals_, 0);
    CHECK_EQ(mismatches_, 0);
}

TEST(WalkFrameCountUsesAtlasFrames)
{
    f32 distance_ = 0.0f;
    i32 frame_ = 0;
    bool moving_ = false;
    Rn::AdvanceWalk(distance_, frame_, moving_, 30.0f, 7.5f, 3, 0.75f);
    CHECK_EQ(frame_, 1);
    Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    def_.m_WalkFrames = 3;
    Rn::UnitSprites sprites_;
    sprites_.Start(def_);
    sprites_.DebugMove(9, {0.0f, 0.0f}, {30.0f, 0.0f});
    CHECK_EQ(sprites_.WalkFrame(9), 1);
}

TEST(MeleePoseColumnFollowsAttackPhase)
{
    MeleeFight fight_ = StartMelee("crown_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    fight_.m_Sim.DebugForceTarget(fight_.m_Attacker, fight_.m_Sim.GetState().m_PlayerId);
    fight_.m_Sim.DebugSetPlayerPosition({660.0f, 360.0f});
    fight_.m_Sim.DebugSetUnitPosition(fight_.m_Target, {980.0f, 360.0f});
    const i32 strikeTicks_ = Rn::SecondsToTicks(0.080f);
    const i32 recoveryTicks_ = Rn::SecondsToTicks(0.120f);
    i32 strikeSeen_ = 0;
    i32 recoverySeen_ = 0;
    bool leftRecovery_ = false;
    for (int i_ = 0; i_ < 40; ++i_) {
        StepMelee(fight_);
        const Rn::i32 column_ = fight_.m_Sprites.AttackColumn(fight_.m_Attacker);
        if (column_ == 1) {
            CHECK_EQ(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Column, 1);
            CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet == Rn::SpriteSheet::Attack);
            ++strikeSeen_;
        } else if (column_ == 2) {
            CHECK_EQ(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Column, 2);
            ++recoverySeen_;
        } else if (recoverySeen_ > 0 && column_ < 0) {
            leftRecovery_ = true;
            break;
        }
    }
    CHECK_EQ(strikeSeen_, strikeTicks_);
    CHECK_EQ(recoverySeen_, recoveryTicks_);
    CHECK(leftRecovery_);
}

TEST(MeleeDropsPoseWhenTargetDiesOrLeavesRange)
{
    MeleeFight fight_ = StartMelee("undead_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    bool struck_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        if (fight_.m_Sprites.AttackColumn(fight_.m_Attacker) == 1) {
            struck_ = true;
            break;
        }
    }
    CHECK(struck_);
    Rn::SimState far_ = fight_.m_Sim.GetState();
    for (Rn::Unit& unit_ : far_.m_Units) {
        if (unit_.m_Id == fight_.m_Target)
            unit_.m_Position = {980.0f, 360.0f};
        if (unit_.m_Id == fight_.m_Attacker)
            unit_.m_State = Rn::UnitState::Attack;
    }
    fight_.m_Sprites.Observe(far_);
    CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 0);

    fight_ = StartMelee("undead_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    struck_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        if (fight_.m_Sprites.AttackColumn(fight_.m_Attacker) == 1) {
            struck_ = true;
            break;
        }
    }
    CHECK(struck_);
    Rn::SimState dead_ = fight_.m_Sim.GetState();
    for (Rn::Unit& unit_ : dead_.m_Units) {
        if (unit_.m_Id == fight_.m_Target)
            unit_.m_Alive = false;
        if (unit_.m_Id == fight_.m_Attacker)
            unit_.m_State = Rn::UnitState::Attack;
    }
    fight_.m_Sprites.Observe(dead_);
    CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 0);
}

TEST(RisingAndDeadUnitsDropAttackPose)
{
    MeleeFight fight_ = StartMelee("undead_infantry", {640.0f, 360.0f}, {660.0f, 360.0f});
    bool struck_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        if (fight_.m_Sprites.AttackColumn(fight_.m_Attacker) == 1) {
            struck_ = true;
            break;
        }
    }
    CHECK(struck_);
    Rn::SimState rising_ = fight_.m_Sim.GetState();
    for (Rn::Unit& unit_ : rising_.m_Units) {
        if (unit_.m_Id == fight_.m_Attacker) {
            unit_.m_State = Rn::UnitState::Rising;
            unit_.m_RiseTicks = 12;
        }
    }
    fight_.m_Sprites.Observe(rising_);
    CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 0);
    CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet != Rn::SpriteSheet::Attack);

    Rn::SimState dead_ = fight_.m_Sim.GetState();
    for (Rn::Unit& unit_ : dead_.m_Units) {
        if (unit_.m_Id == fight_.m_Attacker) {
            unit_.m_Alive = true;
            unit_.m_State = Rn::UnitState::Dead;
        }
    }
    fight_.m_Sprites.Start(LoadUnitSpritesOrDie());
    fight_.m_Sprites.Observe(fight_.m_Sim.GetState());
    for (int i_ = 0; i_ < 4; ++i_)
        StepMelee(fight_);
    fight_.m_Sprites.Observe(dead_);
    CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 0);
}

TEST(UnitSpriteJsonRejectsWalkAndFacingEdges)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-unit-sprite-edges";
    std::filesystem::create_directories(dir_);
    const std::string base_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    Rn::UnitSpriteAtlasDef def_;
    std::string error_;

    std::string text_ = base_;
    CHECK(ReplaceOnce(text_, "assets/sprites/crown_infantry_walk.png",
                      "assets/sprites/crown_infantry_idle.png"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("walk") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"facingConfirmTicks\": 36", "\"facingConfirmTicks\": 61"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("facingConfirmTicks") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"combatFacingConfirmTicks\": 4", "\"combatFacingConfirmTicks\": 61"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("combatFacingConfirmTicks") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"walkMinDistance\": 0.75", "\"walkMinDistance\": -1"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("walkMinDistance") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"walk\": \"assets/sprites/crown_infantry_walk.png\"", "\"walk\": \"\""));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("walk") != std::string::npos);

    text_ = base_;
    error_.clear();
    CHECK(ReplaceOnce(text_, "\"walk\": \"assets/sprites/crown_infantry_walk.png\"", "\"walk\": 4"));
    WriteFile(dir_ / "unit_sprites.json", text_);
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, LoadCatalogOrDie(), def_,
                               error_));
    CHECK(error_.find("walk") != std::string::npos);
}

TEST(LifecycleAnchorSwitchAndRaiseTiming)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    const Rn::SpriteCell stand_ = sprites_.Def().Cell();
    const Rn::SpriteCell life_ = sprites_.LifecycleCell();
    CHECK_EQ(stand_.m_AnchorY, 47);
    CHECK_EQ(life_.m_AnchorY, 39);
    const Rn::Vec2 foot_{100.0f, 200.0f};
    const Rn::Vec2 standTop_ = Rn::SpriteCellTopLeft(foot_, stand_);
    const Rn::Vec2 lifeTop_ = Rn::SpriteCellTopLeft(foot_, life_);
    CHECK(standTop_.y == 153.0f);
    CHECK(lifeTop_.y == 161.0f);
    CHECK(standTop_.x == lifeTop_.x);

    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 enemy_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
    sim_.DebugDamage(enemy_, 100);
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    CHECK(!sim_.GetState().m_Corpses.empty());
    const Rn::Corpse& corpse_ = sim_.GetState().m_Corpses.front();
    Rn::SpritePose fall_{};
    CHECK(sprites_.CorpsePose(corpse_, sim_.GetState().m_Tick, fall_));
    CHECK_EQ(fall_.m_Column, 0);
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);

    const Rn::Vec2 corpsePos_ = corpse_.m_Position;
    sim_.DebugSetPlayerPosition({corpsePos_.x - 28.0f, corpsePos_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpsePos_;
    sim_.Step(raise_);
    sprites_.Observe(sim_.GetState());
    CHECK(sim_.GetState().m_Corpses.front().m_Consumed);
    CHECK(!sprites_.CorpsePose(sim_.GetState().m_Corpses.front(), sim_.GetState().m_Tick, fall_));
    CHECK(sprites_.CorpseHiddenByRise(sim_.GetState(), sim_.GetState().m_Corpses.front()));

    const Rn::Unit* rising_ = nullptr;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_State == Rn::UnitState::Rising)
            rising_ = &unit_;
    }
    CHECK(rising_ != nullptr);
    if (rising_ == nullptr)
        return;
    const i32 riseTicks_ = sim_.GetCatalog().m_Combat.m_Raise.m_RiseTicks;
    Rn::SpritePose pose_{};
    CHECK(sprites_.RaisePose(*rising_, riseTicks_, pose_));
    CHECK_EQ(pose_.m_Column, 0);
    bool sawKneel_ = false;
    bool sawLowAt179_ = true;
    while (rising_ != nullptr && rising_->m_State == Rn::UnitState::Rising) {
        const i32 elapsedMs_ = ((riseTicks_ - rising_->m_RiseTicks) * 1000) / Rn::kSimHz;
        CHECK(sprites_.RaisePose(*rising_, riseTicks_, pose_));
        if (elapsedMs_ < 180) {
            CHECK_EQ(pose_.m_Column, 0);
        } else {
            CHECK_EQ(pose_.m_Column, 1);
            sawKneel_ = true;
        }
        if (elapsedMs_ >= 180)
            sawLowAt179_ = false;
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        rising_ = nullptr;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_Faction == Rn::Faction::Ally)
                rising_ = &unit_;
        }
    }
    CHECK(sawKneel_);
    CHECK(rising_ != nullptr);
    CHECK(rising_->m_State != Rn::UnitState::Rising);
    CHECK(!sprites_.RaisePose(*rising_, riseTicks_, pose_));
    CHECK(sprites_.Pose(rising_->m_Id).m_Sheet == Rn::SpriteSheet::Idle ||
          sprites_.Pose(rising_->m_Id).m_Sheet == Rn::SpriteSheet::Walk);
    (void)sawLowAt179_;
}

TEST(UndeadDeathIsTransientAndNeverEligible)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
    const u32 undead_ = sim_.DebugSpawn("undead_infantry", {436.0f, 360.0f});
    sprites_.Observe(sim_.GetState());
    sim_.DebugDamage(crown_, 100);
    sim_.DebugDamage(undead_, 100);
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);
    CHECK_EQ(static_cast<i32>(sim_.GetState().m_Corpses.size()), 1);
    CHECK(sim_.GetState().m_Corpses.front().m_SourceUnit == "crown_infantry");
    CHECK(sprites_.HasUndeadDeath(undead_));
    CHECK(sprites_.UndeadDeathDefId(undead_) == "undead_infantry");
    Rn::SpritePose death_{};
    CHECK(sprites_.UndeadDeathPose(undead_, death_));
    const i32 deathTicks_ = Rn::SecondsToTicks(0.700f);
    for (int i_ = 0; i_ < deathTicks_ + 2; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        CHECK_EQ(sim_.CountEligibleCorpses(), 1);
    }
    CHECK(!sprites_.HasUndeadDeath(undead_));
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);

    sim_.DebugSetPlayerPosition({402.0f, 360.0f});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = {436.0f, 360.0f};
    const i32 before_ = sim_.CountEligibleCorpses();
    sim_.Step(raise_);
    CHECK(sim_.CountEligibleCorpses() < before_ || sim_.GetState().m_Corpses.front().m_Consumed);
    for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses)
        CHECK(corpse_.m_SourceUnit != "undead_infantry");
}

TEST(RaiseHidesOnlyTheConsumedCorpse)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 first_ = sim_.DebugSpawn("crown_infantry", {430.0f, 360.0f});
    const u32 second_ = sim_.DebugSpawn("crown_infantry", {433.0f, 360.0f});
    const u32 third_ = sim_.DebugSpawn("crown_infantry", {436.0f, 360.0f});
    const u32 neighbor_ = sim_.DebugSpawn("crown_infantry", {438.0f, 360.0f});
    sim_.DebugDamage(first_, 100);
    sim_.DebugDamage(second_, 100);
    sim_.DebugDamage(third_, 100);
    sim_.DebugDamage(neighbor_, 100);
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    CHECK_EQ(static_cast<i32>(sim_.GetState().m_Corpses.size()), 4);

    const Rn::Vec2 aim_{430.0f, 360.0f};
    u32 raisedId_ = 0;
    u32 neighborId_ = 0;
    f32 raisedDist_ = 1.0e9f;
    f32 neighborDist_ = -1.0f;
    for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
        const f32 dist_ = Rn::Distance(corpse_.m_Position, aim_);
        if (dist_ < raisedDist_) {
            raisedDist_ = dist_;
            raisedId_ = corpse_.m_Id;
        }
        if (dist_ > neighborDist_) {
            neighborDist_ = dist_;
            neighborId_ = corpse_.m_Id;
        }
    }
    CHECK(raisedId_ != 0);
    CHECK(neighborId_ != 0);
    CHECK(neighborId_ != raisedId_);
    sim_.DebugSetPlayerPosition({aim_.x - 28.0f, aim_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = aim_;
    sim_.Step(raise_);
    sprites_.Observe(sim_.GetState());

    const Rn::Corpse* consumed_ = nullptr;
    const Rn::Corpse* kept_ = nullptr;
    for (const Rn::Corpse& corpse_ : sim_.GetState().m_Corpses) {
        if (corpse_.m_Id == raisedId_)
            consumed_ = &corpse_;
        if (corpse_.m_Id == neighborId_)
            kept_ = &corpse_;
    }
    CHECK(consumed_ != nullptr);
    CHECK(kept_ != nullptr);
    CHECK(consumed_->m_Consumed);
    CHECK(!kept_->m_Consumed);
    CHECK(sprites_.CorpseHiddenByRise(sim_.GetState(), *consumed_));
    CHECK(!sprites_.CorpseHiddenByRise(sim_.GetState(), *kept_));
    Rn::SpritePose pose_{};
    CHECK(sprites_.CorpsePose(*kept_, sim_.GetState().m_Tick, pose_));
}

TEST(RealCombatFacingStaysStable)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({640.0f, 420.0f});
    std::vector<u32> ids_;
    for (int i_ = 0; i_ < 12; ++i_) {
        ids_.push_back(sim_.DebugSpawn("undead_infantry",
                                       {560.0f + static_cast<f32>(i_ % 6) * 18.0f,
                                        390.0f + static_cast<f32>(i_ / 6) * 18.0f}));
    }
    for (int i_ = 0; i_ < 12; ++i_) {
        ids_.push_back(sim_.DebugSpawn("crown_infantry",
                                       {568.0f + static_cast<f32>(i_ % 6) * 18.0f,
                                        330.0f + static_cast<f32>(i_ / 6) * 18.0f}));
    }
    for (int i_ = 0; i_ < 4; ++i_) {
        ids_.push_back(sim_.DebugSpawn("crown_archer",
                                       {600.0f + static_cast<f32>(i_) * 22.0f, 280.0f}));
    }
    sprites_.Observe(sim_.GetState());
    Rn::InputFrame assault_;
    assault_.m_Assault = true;
    assault_.m_Aim = {640.0f, 340.0f};
    sim_.Step(assault_);
    sprites_.Observe(sim_.GetState());

    // Skip the opening close, then measure every unit from 2 s through 10 s.
    for (int t_ = 0; t_ < 120; ++t_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
    }

    std::vector<Rn::SpriteFacing> prev_(ids_.size(), Rn::SpriteFacing::South);
    std::vector<Rn::SpriteFacing> before_(ids_.size(), Rn::SpriteFacing::South);
    std::vector<i32> changedAt_(ids_.size(), -100);
    std::vector<char> seen_(ids_.size(), 0);
    for (Rn::usize i_ = 0; i_ < ids_.size(); ++i_)
        prev_[i_] = sprites_.Facing(ids_[i_]);

    i32 changes_ = 0;
    i32 samples_ = 0;
    i32 reversals_ = 0;
    i32 strikeSamples_ = 0;
    i32 strikeMismatches_ = 0;
    i32 attackSamples_ = 0;
    i32 attackMismatches_ = 0;
    i32 longestEpisode_ = 0;
    std::vector<i32> episode_(ids_.size(), 0);
    const i32 ticks_ = 480;
    for (int t_ = 0; t_ < ticks_; ++t_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        for (Rn::usize i_ = 0; i_ < ids_.size(); ++i_) {
            const Rn::Unit* unit_ = sim_.FindUnit(ids_[i_]);
            if (unit_ == nullptr || !unit_->m_Alive) {
                episode_[i_] = 0;
                continue;
            }
            ++samples_;
            const Rn::SpriteFacing now_ = sprites_.Facing(ids_[i_]);
            const bool attackState_ = unit_->m_State == Rn::UnitState::Attack ||
                                      unit_->m_State == Rn::UnitState::Windup ||
                                      sprites_.AttackColumn(ids_[i_]) >= 0;
            bool mismatched_ = false;
            if (attackState_ && unit_->m_TargetId != 0) {
                const Rn::Unit* target_ = sim_.FindUnit(unit_->m_TargetId);
                if (target_ != nullptr && target_->m_Alive) {
                    ++attackSamples_;
                    // Band-aware: attack facing may keep its held axis while the target is diagonal.
                    mismatched_ = !Rn::CombatFacingValid(
                        target_->m_Position - unit_->m_Position, now_, sprites_.Def().m_FacingAxisRatio,
                        sprites_.Def().m_CombatAxisBandLow, sprites_.Def().m_CombatAxisBandHigh);
                    if (mismatched_)
                        ++attackMismatches_;
                    if (sprites_.AttackColumn(ids_[i_]) == 1) {
                        ++strikeSamples_;
                        if (mismatched_)
                            ++strikeMismatches_;
                    }
                }
            }
            if (mismatched_) {
                ++episode_[i_];
                if (episode_[i_] > longestEpisode_)
                    longestEpisode_ = episode_[i_];
            } else {
                episode_[i_] = 0;
            }
            if (seen_[i_] && now_ != prev_[i_]) {
                ++changes_;
                if (changedAt_[i_] >= 0 && t_ - changedAt_[i_] < 10 && now_ == before_[i_])
                    ++reversals_;
                before_[i_] = prev_[i_];
                changedAt_[i_] = t_;
            }
            prev_[i_] = now_;
            seen_[i_] = 1;
        }
    }
    const f32 unitSeconds_ = static_cast<f32>(samples_) * Rn::kSimDt;
    const f32 rate_ = unitSeconds_ > 0.0f ? static_cast<f32>(changes_) / unitSeconds_ : 0.0f;
    const f32 mismatchRate_ =
        attackSamples_ > 0 ? static_cast<f32>(attackMismatches_) / static_cast<f32>(attackSamples_) : 1.0f;
    std::printf("    real combat facing: %d changes, %.2f per unit per second, %d reversals, %d strike mismatches of %d, %d attack mismatches of %d (%.2f%%), longest episode %d\n",
                changes_, rate_, reversals_, strikeMismatches_, strikeSamples_, attackMismatches_,
                attackSamples_, mismatchRate_ * 100.0f, longestEpisode_);
    CHECK(samples_ > 0);
    CHECK(strikeSamples_ > 0);
    CHECK(attackSamples_ > 0);
    CHECK(rate_ <= 0.35f);
    CHECK(reversals_ <= 3);
    CHECK_EQ(strikeMismatches_, 0);
    CHECK(mismatchRate_ < 0.03f);
    CHECK(longestEpisode_ <= 8);
}

TEST(RealCombatFacingHarness)
{
    // Round-3 mixed-fight review harness: 18 undead and 12 Crown infantry, player away,
    // every alive sprite unit sampled, metrics over ticks 120..599 (2-10 s).
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    Rn::UnitSprites sprites_;
    sprites_.Start(def_);
    Rn::SimState& state_ = const_cast<Rn::SimState&>(sim_.GetState());
    state_.m_WaveWait = 100000;
    sim_.DebugSetPlayerPosition({100.0f, 650.0f});
    for (int i_ = 0; i_ < 18; ++i_) {
        sim_.DebugSpawn("undead_infantry",
                        {540.0f + 20.0f * static_cast<f32>(i_ % 6), 300.0f + 24.0f * static_cast<f32>(i_ / 6)});
    }
    for (int i_ = 0; i_ < 12; ++i_) {
        sim_.DebugSpawn("crown_infantry",
                        {540.0f + 26.0f * static_cast<f32>(i_ % 6), 430.0f + 26.0f * static_cast<f32>(i_ / 6)});
    }
    sprites_.Observe(sim_.GetState());

    std::unordered_map<u32, Rn::SpriteFacing> prev_;
    std::unordered_map<u32, Rn::SpriteFacing> older_;
    std::unordered_map<u32, i32> lastChange_;
    std::unordered_map<u32, i32> episode_;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units)
        prev_[unit_.m_Id] = sprites_.Facing(unit_.m_Id);

    i32 changes_ = 0;
    i32 samples_ = 0;
    i32 reversals_ = 0;
    i32 strikeSamples_ = 0;
    i32 strikeMismatches_ = 0;
    i32 attackSamples_ = 0;
    i32 attackMismatches_ = 0;
    i32 longestEpisode_ = 0;
    for (int t_ = 0; t_ < 600; ++t_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        const bool window_ = t_ >= 120;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (!unit_.m_Alive || !sprites_.HasSprite(unit_.m_DefId))
                continue;
            const Rn::SpriteFacing now_ = sprites_.Facing(unit_.m_Id);
            const Rn::Unit* target_ = unit_.m_TargetId != 0 ? sim_.FindUnit(unit_.m_TargetId) : nullptr;
            const bool liveTarget_ = target_ != nullptr && target_->m_Alive;
            const bool attacking_ =
                unit_.m_State == Rn::UnitState::Attack || unit_.m_State == Rn::UnitState::Windup;
            const bool mismatched_ =
                liveTarget_ &&
                !Rn::CombatFacingValid(target_->m_Position - unit_.m_Position, now_,
                                       def_.m_FacingAxisRatio, def_.m_CombatAxisBandLow,
                                       def_.m_CombatAxisBandHigh);
            if (window_) {
                ++samples_;
                if (now_ != prev_[unit_.m_Id]) {
                    ++changes_;
                    const auto olderIt_ = older_.find(unit_.m_Id);
                    if (olderIt_ != older_.end() && olderIt_->second == now_ &&
                        t_ - lastChange_[unit_.m_Id] < 10)
                        ++reversals_;
                    older_[unit_.m_Id] = prev_[unit_.m_Id];
                    lastChange_[unit_.m_Id] = t_;
                }
                if (attacking_ && liveTarget_) {
                    ++attackSamples_;
                    if (mismatched_)
                        ++attackMismatches_;
                }
                if (attacking_ && mismatched_) {
                    ++episode_[unit_.m_Id];
                    longestEpisode_ = std::max(longestEpisode_, episode_[unit_.m_Id]);
                } else {
                    episode_[unit_.m_Id] = 0;
                }
                if (sprites_.AttackColumn(unit_.m_Id) == 1 && liveTarget_) {
                    ++strikeSamples_;
                    if (mismatched_)
                        ++strikeMismatches_;
                }
            }
            prev_[unit_.m_Id] = now_;
        }
        for (Rn::Unit& unit_ : state_.m_Units) {
            if (unit_.m_Alive)
                unit_.m_Health = unit_.m_MaxHealth;
        }
    }
    const f32 unitSeconds_ = static_cast<f32>(samples_) * Rn::kSimDt;
    const f32 rate_ = unitSeconds_ > 0.0f ? static_cast<f32>(changes_) / unitSeconds_ : 0.0f;
    const f32 mismatchRate_ = attackSamples_ > 0
                                  ? static_cast<f32>(attackMismatches_) / static_cast<f32>(attackSamples_)
                                  : 1.0f;
    std::printf("    mixed-fight harness 2-10s: %d changes, %.2f per unit per second, %d reversals, "
                "%d strike mismatches of %d, %d attack mismatches of %d (%.2f%%), longest episode %d\n",
                changes_, rate_, reversals_, strikeMismatches_, strikeSamples_, attackMismatches_,
                attackSamples_, mismatchRate_ * 100.0f, longestEpisode_);
    CHECK(samples_ > 0);
    CHECK(strikeSamples_ > 0);
    CHECK(attackSamples_ > 0);
    CHECK(rate_ <= 0.35f);
    CHECK(reversals_ <= 3);
    CHECK_EQ(strikeMismatches_, 0);
    CHECK(mismatchRate_ < 0.03f);
    CHECK(longestEpisode_ <= 8);
}

TEST(ShieldbearerIdleAtlasLoadsAndAnchors)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    CHECK(def_.Find("crown_shieldbearer") != nullptr);
    CHECK(def_.Find("undead_shieldbearer") != nullptr);
    CHECK(def_.Find("crown_shieldbearer")->m_Idle == "assets/sprites/crown_shieldbearer_idle.png");
    CHECK(def_.Find("undead_shieldbearer")->m_Idle == "assets/sprites/undead_shieldbearer_idle.png");
    const Rn::SpriteCell cell_ = def_.Cell();
    CHECK_EQ(cell_.m_AnchorX, 24);
    CHECK_EQ(cell_.m_AnchorY, 47);
    const Rn::Vec2 top_ = Rn::SpriteCellTopLeft({100.0f, 200.0f}, cell_);
    CHECK(top_.x == 76.0f);
    CHECK(top_.y == 153.0f);
    CHECK_EQ(Rn::MirrorLocalX(0, 48), 47);
    CHECK_EQ(Rn::IdleAtlasColumn(Rn::SpriteFacing::West), Rn::IdleAtlasColumn(Rn::SpriteFacing::East));
    CHECK(Rn::IdleSpritePose(Rn::SpriteFacing::West).m_FlipX);
}

TEST(ShieldbearerSpritePresentSkipsPlaceholder)
{
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    CHECK(sprites_.HasSprite("crown_shieldbearer"));
    CHECK(sprites_.HasSprite("undead_shieldbearer"));
    CHECK(sprites_.HasSprite("crown_infantry"));
    CHECK(sprites_.HasSprite("crown_archer"));

    Rn::UnitSpriteAtlasDef omitted_ = LoadUnitSpritesOrDie();
    omitted_.m_Units.erase(std::remove_if(omitted_.m_Units.begin(), omitted_.m_Units.end(),
                                          [](const Rn::UnitSpriteDef& unit) {
                                              return unit.m_Id == "crown_shieldbearer" ||
                                                     unit.m_Id == "undead_shieldbearer";
                                          }),
                           omitted_.m_Units.end());
    sprites_.Start(omitted_);
    CHECK(!sprites_.HasSprite("crown_shieldbearer"));
    CHECK(!sprites_.HasSprite("undead_shieldbearer"));
    CHECK(sprites_.HasSprite("crown_infantry"));
}

TEST(ShieldbearerWalksThenAttacks)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 foe_ = sim_.DebugSpawn("undead_infantry", {420.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", {560.0f, 360.0f});
    sim_.DebugForceTarget(crown_, foe_);
    sprites_.Observe(sim_.GetState());
    bool sawWalk_ = false;
    for (int i_ = 0; i_ < 24; ++i_) {
        sim_.DebugSetUnitPosition(foe_, {420.0f, 360.0f});
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        if (sprites_.Walking(crown_) && sprites_.AttackColumn(crown_) < 0) {
            CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Walk);
            sawWalk_ = true;
        }
    }
    CHECK(sawWalk_);
    sim_.DebugSetUnitPosition(foe_, {500.0f, 360.0f});
    sim_.DebugSetUnitPosition(crown_, {520.0f, 360.0f});
    sim_.DebugForceTarget(crown_, foe_);
    bool sawStrike_ = false;
    for (int i_ = 0; i_ < 20; ++i_) {
        sim_.DebugSetUnitPosition(foe_, {500.0f, 360.0f});
        sim_.DebugSetUnitPosition(crown_, {520.0f, 360.0f});
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        if (sprites_.AttackColumn(crown_) == 1) {
            CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Attack);
            CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::West);
            CHECK(sprites_.Pose(crown_).m_FlipX);
            CHECK_EQ(sprites_.Pose(crown_).m_Column, 1);
            sawStrike_ = true;
            break;
        }
    }
    CHECK(sawStrike_);
}

TEST(ShieldbearerWestMirrorsEastAndKeepsIdleOnStop)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({200.0f, 200.0f});
    const u32 foe_ = sim_.DebugSpawn("crown_infantry", {500.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", {620.0f, 360.0f});
    sim_.DebugForceTarget(crown_, foe_);
    sprites_.Observe(sim_.GetState());
    for (int i_ = 0; i_ < 48; ++i_) {
        sim_.DebugSetUnitPosition(foe_, {500.0f, 360.0f});
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
    }
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::West);
    CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Walk);
    CHECK(sprites_.Pose(crown_).m_FlipX);
    CHECK_EQ(sprites_.Pose(crown_).m_Row, 1);
    const Rn::Unit* unit_ = sim_.FindUnit(crown_);
    CHECK(unit_ != nullptr);
    const Rn::Vec2 stopped_ = unit_->m_Position;
    sim_.DebugSetUnitPosition(crown_, stopped_);
    sprites_.Observe(sim_.GetState());
    CHECK(sprites_.Facing(crown_) == Rn::SpriteFacing::West);
    CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Idle);
    CHECK(sprites_.Pose(crown_).m_FlipX);
    const Rn::SpriteCell cell_ = sprites_.Def().Cell();
    const Rn::Vec2 top_ = Rn::SpriteCellTopLeft(stopped_, cell_);
    CHECK(std::fabs(top_.y - (stopped_.y - 47.0f)) < 0.001f);
}

TEST(ShieldbearerDeathAndRaiseFollowLifecycleRules)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", {430.0f, 360.0f});
    const u32 undead_ = sim_.DebugSpawn("undead_shieldbearer", {436.0f, 360.0f});
    sprites_.Observe(sim_.GetState());
    sim_.DebugDamage(crown_, 100);
    sim_.DebugDamage(undead_, 100);
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);
    CHECK_EQ(static_cast<i32>(sim_.GetState().m_Corpses.size()), 1);
    CHECK(sim_.GetState().m_Corpses.front().m_SourceUnit == "crown_shieldbearer");
    Rn::SpritePose pose_{};
    CHECK(sprites_.CorpsePose(sim_.GetState().m_Corpses.front(), sim_.GetState().m_Tick, pose_));
    CHECK_EQ(pose_.m_Column, 0);
    CHECK(sprites_.HasUndeadDeath(undead_));
    CHECK(sprites_.UndeadDeathDefId(undead_) == "undead_shieldbearer");
    const i32 deathTicks_ = Rn::SecondsToTicks(0.700f);
    for (int i_ = 0; i_ < deathTicks_ + 2; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
    }
    CHECK(!sprites_.HasUndeadDeath(undead_));
    CHECK(sprites_.CorpsePose(sim_.GetState().m_Corpses.front(), sim_.GetState().m_Tick, pose_));
    CHECK_EQ(pose_.m_Column, 1);

    const Rn::Vec2 corpsePos_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpsePos_.x - 28.0f, corpsePos_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpsePos_;
    sim_.Step(raise_);
    sprites_.Observe(sim_.GetState());
    CHECK(sim_.GetState().m_Corpses.front().m_Consumed);
    CHECK(sprites_.CorpseHiddenByRise(sim_.GetState(), sim_.GetState().m_Corpses.front()));
    const Rn::Unit* rising_ = nullptr;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_DefId == "undead_shieldbearer" &&
            unit_.m_State == Rn::UnitState::Rising)
            rising_ = &unit_;
    }
    CHECK(rising_ != nullptr);
    if (rising_ == nullptr)
        return;
    const i32 riseTicks_ = sim_.GetCatalog().m_Combat.m_Raise.m_RiseTicks;
    CHECK(sprites_.RaisePose(*rising_, riseTicks_, pose_));
    CHECK_EQ(pose_.m_Column, 0);
    bool sawKneel_ = false;
    while (rising_ != nullptr && rising_->m_State == Rn::UnitState::Rising) {
        const i32 elapsedMs_ = ((riseTicks_ - rising_->m_RiseTicks) * 1000) / Rn::kSimHz;
        CHECK(sprites_.RaisePose(*rising_, riseTicks_, pose_));
        if (elapsedMs_ < 180)
            CHECK_EQ(pose_.m_Column, 0);
        else {
            CHECK_EQ(pose_.m_Column, 1);
            sawKneel_ = true;
        }
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        rising_ = nullptr;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_DefId == "undead_shieldbearer")
                rising_ = &unit_;
        }
    }
    CHECK(sawKneel_);
    CHECK(rising_ != nullptr);
    CHECK(rising_->m_State != Rn::UnitState::Rising);
    CHECK(!sprites_.RaisePose(*rising_, riseTicks_, pose_));
}

TEST(ArcherDeathAndRaiseFollowLifecycleRules)
{
    const auto def_ = LoadUnitSpritesOrDie();
    CHECK(def_.Find("crown_archer")->m_Death == "assets/sprites/crown_archer_death.png");
    CHECK(def_.Find("crown_archer")->m_Raise.empty());
    CHECK(def_.Find("undead_archer")->m_Death == "assets/sprites/undead_archer_death.png");
    CHECK(def_.Find("undead_archer")->m_Raise == "assets/sprites/undead_archer_raise.png");
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({400.0f, 360.0f});
    const u32 crown_ = sim_.DebugSpawn("crown_archer", {430.0f, 360.0f});
    const u32 undead_ = sim_.DebugSpawn("undead_archer", {436.0f, 360.0f});
    sprites_.Observe(sim_.GetState());
    sim_.DebugDamage(crown_, 100);
    sim_.DebugDamage(undead_, 100);
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    CHECK_EQ(sim_.CountEligibleCorpses(), 1);
    CHECK_EQ(static_cast<i32>(sim_.GetState().m_Corpses.size()), 1);
    CHECK(sim_.GetState().m_Corpses.front().m_SourceUnit == "crown_archer");
    Rn::SpritePose pose_{};
    CHECK(sprites_.CorpsePose(sim_.GetState().m_Corpses.front(), sim_.GetState().m_Tick, pose_));
    CHECK_EQ(pose_.m_Column, 0);
    CHECK(sprites_.HasUndeadDeath(undead_));
    CHECK(sprites_.UndeadDeathDefId(undead_) == "undead_archer");
    const i32 deathTicks_ = Rn::SecondsToTicks(0.700f);
    for (int i_ = 0; i_ < deathTicks_ + 2; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
    }
    CHECK(!sprites_.HasUndeadDeath(undead_));
    CHECK(sprites_.CorpsePose(sim_.GetState().m_Corpses.front(), sim_.GetState().m_Tick, pose_));
    CHECK_EQ(pose_.m_Column, 1);

    const Rn::Vec2 corpsePos_ = sim_.GetState().m_Corpses.front().m_Position;
    sim_.DebugSetPlayerPosition({corpsePos_.x - 28.0f, corpsePos_.y});
    Rn::InputFrame raise_;
    raise_.m_Raise = true;
    raise_.m_Aim = corpsePos_;
    sim_.Step(raise_);
    sprites_.Observe(sim_.GetState());
    CHECK(sim_.GetState().m_Corpses.front().m_Consumed);
    CHECK(sprites_.CorpseHiddenByRise(sim_.GetState(), sim_.GetState().m_Corpses.front()));
    const Rn::Unit* rising_ = nullptr;
    for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
        if (unit_.m_Alive && unit_.m_DefId == "undead_archer" &&
            unit_.m_State == Rn::UnitState::Rising)
            rising_ = &unit_;
    }
    CHECK(rising_ != nullptr);
    if (rising_ == nullptr)
        return;
    const i32 riseTicks_ = sim_.GetCatalog().m_Combat.m_Raise.m_RiseTicks;
    CHECK(sprites_.RaisePose(*rising_, riseTicks_, pose_));
    CHECK_EQ(pose_.m_Column, 0);
    bool sawKneel_ = false;
    while (rising_ != nullptr && rising_->m_State == Rn::UnitState::Rising) {
        const i32 elapsedMs_ = ((riseTicks_ - rising_->m_RiseTicks) * 1000) / Rn::kSimHz;
        CHECK(sprites_.RaisePose(*rising_, riseTicks_, pose_));
        if (elapsedMs_ < 180)
            CHECK_EQ(pose_.m_Column, 0);
        else {
            CHECK_EQ(pose_.m_Column, 1);
            sawKneel_ = true;
        }
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        rising_ = nullptr;
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (unit_.m_Alive && unit_.m_DefId == "undead_archer")
                rising_ = &unit_;
        }
    }
    CHECK(sawKneel_);
    CHECK(rising_ != nullptr);
    CHECK(rising_->m_State != Rn::UnitState::Rising);
    CHECK(!sprites_.RaisePose(*rising_, riseTicks_, pose_));
}

TEST(ShieldbearerWalkCadenceAndRowSelection)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    CHECK(def_.Find("crown_shieldbearer")->m_Walk == "assets/sprites/crown_shieldbearer_walk.png");
    CHECK(def_.Find("undead_shieldbearer")->m_Walk == "assets/sprites/undead_shieldbearer_walk.png");
    CHECK_EQ(def_.m_WalkFrames, 4);
    CHECK(def_.m_WalkPixelsPerFrame == 7.5f);
    CHECK_EQ(def_.Cell().m_AnchorX, 24);
    CHECK_EQ(def_.Cell().m_AnchorY, 47);

    struct WalkCase {
        Rn::Vec2 m_Player;
        Rn::SpriteFacing m_Facing;
        i32 m_Row;
        bool m_FlipX;
    };
    const WalkCase cases_[] = {
        {{640.0f, 680.0f}, Rn::SpriteFacing::South, 0, false},
        {{1200.0f, 360.0f}, Rn::SpriteFacing::East, 1, false},
        {{640.0f, 40.0f}, Rn::SpriteFacing::North, 2, false},
        {{80.0f, 360.0f}, Rn::SpriteFacing::West, 1, true},
    };

    for (const WalkCase& walk_ : cases_) {
        Rn::Sim sim_;
        std::string error_;
        CHECK(sim_.Start(LoadCatalogOrDie(), error_));
        Rn::UnitSprites sprites_;
        sprites_.Start(def_);
        sim_.DebugSetPlayerPosition(walk_.m_Player);
        const Rn::Vec2 crownSpawn_ =
            walk_.m_Facing == Rn::SpriteFacing::South   ? Rn::Vec2{600.0f, 220.0f}
            : walk_.m_Facing == Rn::SpriteFacing::North ? Rn::Vec2{600.0f, 500.0f}
            : walk_.m_Facing == Rn::SpriteFacing::East  ? Rn::Vec2{420.0f, 340.0f}
                                                        : Rn::Vec2{860.0f, 340.0f};
        const Rn::Vec2 undeadSpawn_{crownSpawn_.x + 48.0f, crownSpawn_.y + 36.0f};
        const u32 crown_ = sim_.DebugSpawn("crown_shieldbearer", crownSpawn_);
        const u32 undead_ = sim_.DebugSpawn("undead_shieldbearer", undeadSpawn_);
        sim_.DebugForceTarget(crown_, sim_.GetState().m_PlayerId);
        sim_.DebugForceTarget(undead_, sim_.GetState().m_PlayerId);
        sprites_.Observe(sim_.GetState());
        const Rn::Vec2 crownStart_ = sim_.FindUnit(crown_)->m_Position;
        const Rn::Vec2 undeadStart_ = sim_.FindUnit(undead_)->m_Position;
        for (int i_ = 0; i_ < 64; ++i_) {
            sim_.DebugSetPlayerPosition(walk_.m_Player);
            sim_.Step({});
            sprites_.Observe(sim_.GetState());
        }
        const Rn::Unit* crownUnit_ = sim_.FindUnit(crown_);
        const Rn::Unit* undeadUnit_ = sim_.FindUnit(undead_);
        CHECK(crownUnit_ != nullptr);
        CHECK(undeadUnit_ != nullptr);
        if (crownUnit_ == nullptr || undeadUnit_ == nullptr)
            continue;
        CHECK(crownUnit_->m_State != Rn::UnitState::Attack);
        CHECK(undeadUnit_->m_State != Rn::UnitState::Attack);
        const f32 crownMoved_ = Rn::Distance(crownUnit_->m_Position, crownStart_);
        const f32 undeadMoved_ = Rn::Distance(undeadUnit_->m_Position, undeadStart_);
        CHECK(crownMoved_ > 7.5f);
        CHECK(undeadMoved_ > 7.5f);
        CHECK(sprites_.WalkDistance(crown_) > 7.5f);
        CHECK(sprites_.WalkDistance(crown_) <= crownMoved_ + 0.05f);
        CHECK(sprites_.WalkDistance(undead_) <= undeadMoved_ + 0.05f);
        CHECK_EQ(sprites_.WalkFrame(crown_),
                 static_cast<i32>(sprites_.WalkDistance(crown_) / 7.5f) % 4);
        CHECK_EQ(sprites_.WalkFrame(undead_),
                 static_cast<i32>(sprites_.WalkDistance(undead_) / 7.5f) % 4);
        CHECK(sprites_.Walking(crown_));
        CHECK(sprites_.Walking(undead_));
        CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Walk);
        CHECK(sprites_.Pose(undead_).m_Sheet == Rn::SpriteSheet::Walk);
        CHECK(sprites_.Facing(crown_) == walk_.m_Facing);
        CHECK(sprites_.Facing(undead_) == walk_.m_Facing);
        CHECK_EQ(sprites_.Pose(crown_).m_Row, walk_.m_Row);
        CHECK_EQ(sprites_.Pose(undead_).m_Row, walk_.m_Row);
        CHECK(sprites_.Pose(crown_).m_FlipX == walk_.m_FlipX);
        CHECK(sprites_.Pose(undead_).m_FlipX == walk_.m_FlipX);
        CHECK_EQ(sprites_.Pose(crown_).m_Column, sprites_.WalkFrame(crown_));
        CHECK_EQ(sprites_.Pose(undead_).m_Column, sprites_.WalkFrame(undead_));

        const Rn::SpriteFacing held_ = sprites_.Facing(crown_);
        const Rn::Vec2 stopped_ = crownUnit_->m_Position;
        sim_.DebugSetUnitPosition(crown_, stopped_);
        sprites_.Observe(sim_.GetState());
        CHECK(!sprites_.Walking(crown_));
        CHECK(sprites_.Pose(crown_).m_Sheet == Rn::SpriteSheet::Idle);
        CHECK(sprites_.Facing(crown_) == held_);
        CHECK_EQ(sprites_.Pose(crown_).m_Column, Rn::IdleAtlasColumn(held_));
        CHECK(sprites_.Pose(crown_).m_FlipX == walk_.m_FlipX);
    }
}

TEST(ShieldbearerMeleeFirstHitGoesStraightToStrike)
{
    MeleeFight fight_ = StartMelee("crown_shieldbearer", {640.0f, 360.0f}, {660.0f, 360.0f});
    fight_.m_Sim.DebugForceTarget(fight_.m_Attacker, fight_.m_Sim.GetState().m_PlayerId);
    fight_.m_Sim.DebugSetPlayerPosition({660.0f, 360.0f});
    fight_.m_Sim.DebugSetUnitPosition(fight_.m_Target, {980.0f, 360.0f});
    bool sawStrike_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        const Rn::Unit* unit_ = fight_.m_Sim.FindUnit(fight_.m_Attacker);
        CHECK(unit_ != nullptr);
        if (unit_ != nullptr && unit_->m_LastHitTick >= 0) {
            CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet == Rn::SpriteSheet::Attack);
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 1);
            sawStrike_ = true;
            break;
        }
        CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) != 0);
    }
    CHECK(sawStrike_);

    fight_ = StartMelee("undead_shieldbearer", {640.0f, 360.0f}, {660.0f, 360.0f});
    sawStrike_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        const Rn::Unit* unit_ = fight_.m_Sim.FindUnit(fight_.m_Attacker);
        if (unit_ != nullptr && unit_->m_LastHitTick >= 0) {
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 1);
            sawStrike_ = true;
            break;
        }
        CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) != 0);
    }
    CHECK(sawStrike_);
}

TEST(ShieldbearerMeleeRepeatHitWindupTiming)
{
    MeleeFight fight_ = StartMelee("undead_shieldbearer", {640.0f, 360.0f}, {660.0f, 360.0f});
    const i32 windupTicks_ = Rn::SecondsToTicks(0.260f);
    bool hit_ = false;
    bool sawWindup_ = false;
    for (int i_ = 0; i_ < 120; ++i_) {
        StepMelee(fight_);
        const Rn::Unit* unit_ = fight_.m_Sim.FindUnit(fight_.m_Attacker);
        CHECK(unit_ != nullptr);
        if (!hit_ && unit_->m_LastHitTick >= 0)
            hit_ = true;
        if (!hit_)
            continue;
        if (unit_->m_AttackCooldown > windupTicks_ &&
            fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 1)
            CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) != 0);
        if (unit_->m_AttackCooldown > 0 && unit_->m_AttackCooldown <= windupTicks_) {
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 0);
            sawWindup_ = true;
        }
        if (sawWindup_ && unit_->m_LastHitTick == fight_.m_Sim.GetState().m_Tick - 1 &&
            unit_->m_AttackCooldown > windupTicks_) {
            CHECK_EQ(fight_.m_Sprites.AttackColumn(fight_.m_Attacker), 1);
            break;
        }
    }
    CHECK(hit_);
    CHECK(sawWindup_);
}

TEST(ShieldbearerMeleeInvulnerableTargetHoldsWindup)
{
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(LoadCatalogOrDie(), error_));
    Rn::UnitSprites sprites_;
    sprites_.Start(LoadUnitSpritesOrDie());
    sim_.DebugSetPlayerPosition({640.0f, 360.0f});
    const u32 first_ = sim_.DebugSpawn("crown_shieldbearer", {620.0f, 360.0f});
    const u32 held_ = sim_.DebugSpawn("crown_shieldbearer", {660.0f, 360.0f});
    sim_.DebugForceTarget(first_, sim_.GetState().m_PlayerId);
    sim_.DebugForceTarget(held_, sim_.GetState().m_PlayerId);
    sprites_.Observe(sim_.GetState());
    sim_.Step({});
    sprites_.Observe(sim_.GetState());
    const Rn::Unit* waiter_ = sim_.FindUnit(held_);
    CHECK(waiter_ != nullptr);
    CHECK_EQ(waiter_->m_AttackCooldown, 0);
    CHECK(waiter_->m_LastHitTick < 0);
    CHECK(sim_.GetState().m_PlayerInvuln > 0);
    CHECK_EQ(sprites_.AttackColumn(held_), 0);
    bool landed_ = false;
    for (int i_ = 0; i_ < 20; ++i_) {
        sim_.Step({});
        sprites_.Observe(sim_.GetState());
        waiter_ = sim_.FindUnit(held_);
        if (waiter_ != nullptr && waiter_->m_LastHitTick >= 0) {
            CHECK_EQ(sprites_.AttackColumn(held_), 1);
            landed_ = true;
            break;
        }
        CHECK_EQ(sprites_.AttackColumn(held_), 0);
    }
    CHECK(landed_);
}

TEST(ShieldbearerMeleeMovementInterruptCutsAnimation)
{
    MeleeFight fight_ = StartMelee("undead_shieldbearer", {640.0f, 360.0f}, {660.0f, 360.0f});
    bool struck_ = false;
    for (int i_ = 0; i_ < 8; ++i_) {
        StepMelee(fight_);
        if (fight_.m_Sprites.AttackColumn(fight_.m_Attacker) == 1) {
            struck_ = true;
            break;
        }
    }
    CHECK(struck_);
    fight_.m_Sim.DebugSetUnitPosition(fight_.m_Target, {900.0f, 360.0f});
    StepMelee(fight_);
    CHECK(fight_.m_Sprites.AttackColumn(fight_.m_Attacker) < 0);
    CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet != Rn::SpriteSheet::Attack);
}

TEST(ShieldbearerMeleeWestMirrorsEastRow)
{
    MeleeFight fight_ = StartMelee("undead_shieldbearer", {680.0f, 360.0f}, {650.0f, 360.0f});
    bool mirrored_ = false;
    for (int i_ = 0; i_ < 50; ++i_) {
        StepMelee(fight_);
        if (fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet == Rn::SpriteSheet::Attack &&
            fight_.m_Sprites.Facing(fight_.m_Attacker) == Rn::SpriteFacing::West) {
            CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_FlipX);
            CHECK_EQ(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Row, 1);
            mirrored_ = true;
            break;
        }
    }
    CHECK(mirrored_);
}

TEST(ShieldbearerMeleePoseColumnFollowsAttackPhase)
{
    MeleeFight fight_ = StartMelee("crown_shieldbearer", {640.0f, 360.0f}, {660.0f, 360.0f});
    fight_.m_Sim.DebugForceTarget(fight_.m_Attacker, fight_.m_Sim.GetState().m_PlayerId);
    fight_.m_Sim.DebugSetPlayerPosition({660.0f, 360.0f});
    fight_.m_Sim.DebugSetUnitPosition(fight_.m_Target, {980.0f, 360.0f});
    const i32 strikeTicks_ = Rn::SecondsToTicks(0.080f);
    const i32 recoveryTicks_ = Rn::SecondsToTicks(0.120f);
    i32 strikeSeen_ = 0;
    i32 recoverySeen_ = 0;
    bool leftRecovery_ = false;
    for (int i_ = 0; i_ < 40; ++i_) {
        StepMelee(fight_);
        const Rn::i32 column_ = fight_.m_Sprites.AttackColumn(fight_.m_Attacker);
        if (column_ == 1) {
            CHECK_EQ(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Column, 1);
            CHECK(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Sheet == Rn::SpriteSheet::Attack);
            ++strikeSeen_;
        } else if (column_ == 2) {
            CHECK_EQ(fight_.m_Sprites.Pose(fight_.m_Attacker).m_Column, 2);
            ++recoverySeen_;
        } else if (recoverySeen_ > 0 && column_ < 0) {
            leftRecovery_ = true;
            break;
        }
    }
    CHECK_EQ(strikeSeen_, strikeTicks_);
    CHECK_EQ(recoverySeen_, recoveryTicks_);
    CHECK(leftRecovery_);
}

TEST(ShieldbearerVisualAttackFitsInterval)
{
    const Rn::Catalog catalog_ = LoadCatalogOrDie();
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    const Rn::UnitDef* crown_ = catalog_.FindUnit("crown_shieldbearer");
    const Rn::UnitDef* undead_ = catalog_.FindUnit("undead_shieldbearer");
    CHECK(crown_ != nullptr);
    CHECK(undead_ != nullptr);
    CHECK_EQ(crown_->m_AttackIntervalTicks, 69);
    CHECK_EQ(undead_->m_AttackIntervalTicks, 69);
    const i32 crownMs_ = def_.Find("crown_shieldbearer")->m_Attack.m_WindupMs +
                         def_.Find("crown_shieldbearer")->m_Attack.m_StrikeMs +
                         def_.Find("crown_shieldbearer")->m_Attack.m_RecoveryMs;
    const i32 undeadMs_ = def_.Find("undead_shieldbearer")->m_Attack.m_WindupMs +
                          def_.Find("undead_shieldbearer")->m_Attack.m_StrikeMs +
                          def_.Find("undead_shieldbearer")->m_Attack.m_RecoveryMs;
    CHECK_EQ(crownMs_, 290);
    CHECK_EQ(undeadMs_, 620);
    CHECK(crownMs_ < 1150);
    CHECK(undeadMs_ < 1150);
}

TEST(RoyalCommanderIdleUsesUnitAndSheetGeometry)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    const Rn::UnitSpriteDef* commander_ = def_.Find("royal_commander");
    CHECK(commander_ != nullptr);
    if (commander_ == nullptr)
        return;
    const Rn::SpriteCell cell_ = def_.CellFor(*commander_, Rn::SpriteSheet::Idle);
    CHECK_EQ(cell_.m_Width, 64);
    CHECK_EQ(cell_.m_Height, 64);
    CHECK_EQ(cell_.m_AnchorX, 32);
    CHECK_EQ(cell_.m_AnchorY, 63);
    CHECK_EQ(cell_.m_Scale, 1);
    CHECK_EQ(commander_->m_CharacterHeight, 58);
    CHECK(commander_->m_Idle == "assets/sprites/royal_commander_idle.png");
    CHECK(commander_->m_Walk == "assets/sprites/royal_commander_walk.png");
    CHECK(!commander_->m_Attack.Enabled());
    CHECK(commander_->m_Death.empty());
    CHECK(commander_->m_Raise.empty());
    CHECK(def_.Find("undead_royal_commander") == nullptr);

    const Rn::SpriteCell infantry_ =
        def_.CellFor(*def_.Find("crown_infantry"), Rn::SpriteSheet::Idle);
    CHECK_EQ(infantry_.m_Width, 48);
    CHECK_EQ(infantry_.m_Height, 48);
    CHECK_EQ(infantry_.m_AnchorX, 24);
    CHECK_EQ(infantry_.m_AnchorY, 47);
    Rn::UnitSprites sprites_;
    sprites_.Start(def_);
    const Rn::SpriteCell life_ = sprites_.LifecycleCell("undead_infantry");
    CHECK_EQ(life_.m_Width, 48);
    CHECK_EQ(life_.m_Height, 48);
    CHECK_EQ(life_.m_AnchorX, 24);
    CHECK_EQ(life_.m_AnchorY, 39);

    const Rn::Vec2 foot_{320.0f, 240.0f};
    const Rn::Vec2 anchored_ = Rn::LocalToWorld(foot_, 32, 63, cell_);
    CHECK(anchored_.x == foot_.x && anchored_.y == foot_.y);
    const Rn::Vec2 topLeft_ = Rn::SpriteCellTopLeft(foot_, cell_);
    CHECK(topLeft_.x == 288.0f && topLeft_.y == 177.0f);
    const Rn::SpritePose west_ = Rn::IdleSpritePose(Rn::SpriteFacing::West);
    CHECK_EQ(west_.m_Column, Rn::IdleSpritePose(Rn::SpriteFacing::East).m_Column);
    CHECK(west_.m_FlipX);

    const auto dir_ = std::filesystem::temp_directory_path() / "rn-commander-sprite";
    std::filesystem::create_directories(dir_);
    const auto path_ = dir_ / "unit_sprites.json";
    const std::string base_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    std::string error_;
    auto load_ = [&](const std::string& from, const std::string& to, Rn::UnitSpriteAtlasDef& out) {
        std::string text_ = base_;
        CHECK(ReplaceOnce(text_, from, to));
        WriteFile(path_, text_);
        error_.clear();
        return Rn::LoadUnitSprites(path_, RN_ROOT_DIR, catalog_, out, error_);
    };

    Rn::UnitSpriteAtlasDef changed_;
    const std::string marker_ = "\"previewOnly\": true,";
    CHECK(load_(marker_, marker_ + "\n      \"sheetGeometry\": { \"death\": { \"cellWidth\": 80, "
                "\"cellHeight\": 72, \"anchorX\": 40, \"anchorY\": 70 } },", changed_));
    if (changed_.Find("royal_commander") != nullptr) {
        const Rn::SpriteCell walk_ =
            changed_.CellFor(*changed_.Find("royal_commander"), Rn::SpriteSheet::Death);
        CHECK_EQ(walk_.m_Width, 80);
        CHECK_EQ(walk_.m_Height, 72);
        CHECK_EQ(walk_.m_AnchorX, 40);
        CHECK_EQ(walk_.m_AnchorY, 70);
    }

    const std::string undead_ = "\"idle\": \"assets/sprites/undead_infantry_idle.png\",";
    CHECK(load_(undead_, undead_ + "\n      \"sheetGeometry\": { "
                "\"death\": { \"anchorX\": 20, \"anchorY\": 35 }, "
                "\"raise\": { \"anchorX\": 22, \"anchorY\": 37 } },", changed_));
    sprites_.Start(changed_);
    CHECK_EQ(sprites_.LifecycleCell("undead_infantry").m_AnchorX, 20);
    CHECK_EQ(sprites_.LifecycleCell("undead_infantry").m_AnchorY, 35);
    if (changed_.Find("undead_infantry") != nullptr) {
        const Rn::SpriteCell raise_ =
            changed_.CellFor(*changed_.Find("undead_infantry"), Rn::SpriteSheet::Raise);
        CHECK_EQ(raise_.m_AnchorX, 22);
        CHECK_EQ(raise_.m_AnchorY, 37);
    }

    CHECK(!load_("\"anchorX\": 32", "\"anchorX\": 64", changed_));
    CHECK(!load_("\"cellWidth\": 64", "\"cellWidth\": 0", changed_));
    CHECK(!load_("\"cellWidth\": 64", "\"cellWidth\": 48", changed_));
    CHECK(!load_(marker_, marker_ + "\n      \"sheetGeometry\": { \"idle\": { \"anchorY\": 64 } },",
                 changed_));
    CHECK(!load_(marker_, marker_ + "\n      \"sheetGeometry\": { \"unknown\": {} },", changed_));

    if (catalog_.FindUnit("royal_commander") == nullptr) {
        CHECK(!load_("\"previewOnly\": true", "\"previewOnly\": false", changed_));
        CHECK(error_.find("unresolved unit reference") != std::string::npos);
    }
    CHECK(!load_("\"royal_commander\": {", "\"necromancer\": {", changed_));
}

TEST(RoyalCommanderMissingWalkAndAttackUseIdle)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    if (catalog_.FindUnit("royal_commander") == nullptr) {
        Rn::UnitDef commander_ = *catalog_.FindUnit("crown_infantry");
        commander_.m_Id = "royal_commander";
        commander_.m_RaisesTo.clear();
        catalog_.m_Units.push_back(commander_);
    }
    Rn::Sim sim_;
    std::string error_;
    CHECK(sim_.Start(catalog_, error_));
    // The shipped Commander now has walk art; remove it here to test the fallback.
    Rn::UnitSpriteAtlasDef missing_ = LoadUnitSpritesOrDie();
    for (Rn::UnitSpriteDef& unit_ : missing_.m_Units) {
        if (unit_.m_Id == "royal_commander")
            unit_.m_Walk.clear();
    }
    Rn::UnitSprites sprites_;
    sprites_.Start(missing_);
    const u32 id_ = sim_.DebugSpawn("royal_commander", {700.0f, 360.0f});
    Rn::SimState state_ = sim_.GetState();
    sprites_.Observe(state_);

    auto find_ = [&](Rn::SimState& state) -> Rn::Unit& {
        for (Rn::Unit& unit_ : state.m_Units) {
            if (unit_.m_Id == id_)
                return unit_;
        }
        return state.m_Units.front();
    };
    struct Direction {
        Rn::Vec2 m_Delta;
        i32 m_Column;
        bool m_Flip;
    };
    const std::vector<Direction> directions_ = {
        {{0.0f, 12.0f}, 0, false},
        {{12.0f, 0.0f}, 1, false},
        {{0.0f, -12.0f}, 2, false},
        {{-12.0f, 0.0f}, 1, true},
    };
    for (const Direction& direction_ : directions_) {
        sprites_.Start(missing_);
        find_(state_).m_State = Rn::UnitState::Idle;
        sprites_.Observe(state_);
        for (int i_ = 0; i_ < 120; ++i_) {
            find_(state_).m_Position += direction_.m_Delta;
            ++state_.m_Tick;
            sprites_.Observe(state_);
        }
        CHECK(sprites_.Walking(id_));
        Rn::SpritePose pose_ = sprites_.Pose(id_);
        CHECK(pose_.m_Sheet == Rn::SpriteSheet::Idle);
        CHECK_EQ(pose_.m_Column, direction_.m_Column);
        CHECK_EQ(pose_.m_FlipX, direction_.m_Flip);

        for (const Rn::UnitState attack_ : {Rn::UnitState::Windup, Rn::UnitState::Attack}) {
            find_(state_).m_State = attack_;
            ++state_.m_Tick;
            sprites_.Observe(state_);
            pose_ = sprites_.Pose(id_);
            CHECK(pose_.m_Sheet == Rn::SpriteSheet::Idle);
        }
    }

    sim_.DebugDamage(id_, 100000);
    sprites_.Observe(sim_.GetState());
    CHECK(sim_.GetState().m_Corpses.empty());
    CHECK_EQ(sim_.CountEligibleCorpses(), 0);
}

TEST(RoyalCommanderArtDoesNotDriveGameplay)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    std::erase_if(catalog_.m_Units,
                  [](const Rn::UnitDef& unit) { return unit.m_Id == "royal_commander"; });
    Rn::UnitDef commander_ = *catalog_.FindUnit("crown_infantry");
    commander_.m_Id = "royal_commander";
    commander_.m_Health = 80;
    commander_.m_Speed = 77.0f;
    commander_.m_Radius = 13.0f;
    commander_.m_AttackRange = 29.0f;
    commander_.m_AttackDamage = 7;
    commander_.m_RaisesTo.clear();
    catalog_.m_Units.push_back(commander_);

    std::string alternateText_ =
        ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(alternateText_, "assets/sprites/royal_commander_idle.png",
                      "assets/sprites/crown_infantry_idle.png"));
    CHECK(ReplaceOnce(alternateText_, "assets/sprites/royal_commander_walk.png",
                      "assets/sprites/crown_infantry_walk.png"));
    CHECK(ReplaceOnce(alternateText_, "\"characterHeight\": 58", "\"characterHeight\": 20"));
    CHECK(ReplaceOnce(alternateText_, "\"cellWidth\": 64", "\"cellWidth\": 48"));
    CHECK(ReplaceOnce(alternateText_, "\"cellHeight\": 64", "\"cellHeight\": 48"));
    CHECK(ReplaceOnce(alternateText_, "\"anchorX\": 32", "\"anchorX\": 20"));
    CHECK(ReplaceOnce(alternateText_, "\"anchorY\": 63", "\"anchorY\": 40"));
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-commander-gameplay";
    std::filesystem::create_directories(dir_);
    WriteFile(dir_ / "unit_sprites.json", alternateText_);

    auto run_ = [&](int mode) {
        Rn::UnitSpriteAtlasDef def_;
        std::string error_;
        const std::filesystem::path path_ =
            mode == 2 ? dir_ / "unit_sprites.json"
                      : std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json";
        CHECK(Rn::LoadUnitSprites(path_, RN_ROOT_DIR, catalog_, def_, error_));
        Rn::Sim sim_;
        CHECK(sim_.Start(catalog_, error_));
        Rn::UnitSprites sprites_;
        sprites_.Start(def_);
        sim_.DebugSetPlayerPosition({400.0f, 360.0f});
        const u32 id_ = sim_.DebugSpawn("royal_commander", {520.0f, 360.0f});
        const Rn::Unit* unit_ = sim_.FindUnit(id_);
        CHECK(unit_ != nullptr);
        if (unit_ != nullptr) {
            CHECK_EQ(unit_->m_Health, 80);
            CHECK_EQ(unit_->m_MaxHealth, 80);
            CHECK(unit_->m_Speed == 77.0f);
            CHECK(unit_->m_Radius == 13.0f);
            CHECK(unit_->m_AttackRange == 29.0f);
            CHECK_EQ(unit_->m_AttackDamage, 7);
        }
        std::vector<Rn::u64> hashes_;
        for (int i_ = 0; i_ < 180; ++i_) {
            Rn::InputFrame input_;
            input_.m_Aim = {700.0f, 360.0f};
            input_.m_Fire = (i_ % 20) == 0;
            sim_.Step(input_);
            const Rn::u64 before_ = sim_.Hash();
            if (mode != 0)
                sprites_.Observe(sim_.GetState());
            CHECK_EQ(sim_.Hash(), before_);
            hashes_.push_back(before_);
        }
        return hashes_;
    };
    const std::vector<Rn::u64> none_ = run_(0);
    CHECK(run_(1) == none_);
    CHECK(run_(2) == none_);
}

TEST(RoyalPriestessIdleIsPreviewOnly)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    const Rn::UnitSpriteDef* priestess_ = def_.Find("royal_priestess");
    CHECK(priestess_ != nullptr);
    if (priestess_ == nullptr)
        return;
    const Rn::SpriteCell cell_ = def_.CellFor(*priestess_, Rn::SpriteSheet::Idle);
    CHECK_EQ(cell_.m_Width, 64);
    CHECK_EQ(cell_.m_Height, 64);
    CHECK_EQ(cell_.m_AnchorX, 32);
    CHECK_EQ(cell_.m_AnchorY, 63);
    CHECK_EQ(cell_.m_Scale, 1);
    CHECK_EQ(priestess_->m_CharacterHeight, 48);
    CHECK(priestess_->m_Idle == "assets/sprites/royal_priestess_idle.png");
    CHECK(priestess_->m_Walk == "assets/sprites/royal_priestess_walk.png");
    CHECK(!priestess_->m_Attack.Enabled());
    CHECK(priestess_->m_Death.empty());
    CHECK(priestess_->m_Raise.empty());
    CHECK(def_.Find("undead_royal_priestess") == nullptr);

    Rn::Catalog catalog_ = LoadCatalogOrDie();
    CHECK(catalog_.FindUnit("royal_priestess") == nullptr);
    std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    CHECK(ReplaceOnce(text_, R"("royal_priestess": {
      "previewOnly": true,)", R"("royal_priestess": {
      "previewOnly": false,)"));
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-priestess-sprite";
    std::filesystem::create_directories(dir_);
    WriteFile(dir_ / "unit_sprites.json", text_);
    Rn::UnitSpriteAtlasDef changed_;
    std::string error_;
    CHECK(!Rn::LoadUnitSprites(dir_ / "unit_sprites.json", RN_ROOT_DIR, catalog_, changed_, error_));
    CHECK(error_.find("unresolved unit reference") != std::string::npos);

    Rn::UnitDef preview_ = *catalog_.FindUnit("crown_infantry");
    preview_.m_Id = "royal_priestess";
    preview_.m_RaisesTo.clear();
    catalog_.m_Units.push_back(preview_);
    Rn::Sim sim_;
    CHECK(sim_.Start(catalog_, error_));
    const u32 id_ = sim_.DebugSpawn("royal_priestess", {700.0f, 360.0f});
    CHECK(id_ != 0);
    Rn::UnitSprites sprites_;
    sprites_.Start(def_);
    sprites_.Observe(sim_.GetState());
    CHECK(sprites_.Pose(id_).m_Sheet == Rn::SpriteSheet::Idle);
    sim_.DebugDamage(id_, 100000);
    CHECK(sim_.GetState().m_Corpses.empty());
}

TEST(RoyalBossWalksAdvanceByDistanceAndStopToIdle)
{
    const Rn::UnitSpriteAtlasDef def_ = LoadUnitSpritesOrDie();
    const std::array<Rn::Vec2, 4> dirs_{Rn::Vec2{0.0f, 1.0f}, Rn::Vec2{1.0f, 0.0f},
                                        Rn::Vec2{0.0f, -1.0f}, Rn::Vec2{-1.0f, 0.0f}};
    struct Boss {
        const char* m_Id;
        f32 m_PixelsPerFrame;
    };
    const std::array<Boss, 3> units_{Boss{"royal_commander", 12.6f},
                                     Boss{"royal_priestess", 8.4f},
                                     Boss{"crown_infantry", def_.m_WalkPixelsPerFrame}};
    for (const Boss& boss_ : units_) {
        const Rn::UnitSpriteDef* sprite_ = def_.Find(boss_.m_Id);
        CHECK(sprite_ != nullptr);
        if (sprite_ == nullptr)
            return;
        if (std::string(boss_.m_Id) != "crown_infantry") {
            CHECK(sprite_->m_WalkPixelsPerFrame.has_value());
            const Rn::SpriteCell cell_ = def_.CellFor(*sprite_, Rn::SpriteSheet::Walk);
            CHECK_EQ(cell_.m_Width, 64);
            CHECK_EQ(cell_.m_Height, 64);
            CHECK_EQ(cell_.m_AnchorX, 32);
            CHECK_EQ(cell_.m_AnchorY, 63);
        } else {
            CHECK(!sprite_->m_WalkPixelsPerFrame.has_value());
        }
        for (Rn::usize d_ = 0; d_ < dirs_.size(); ++d_) {
            Rn::Catalog catalog_ = LoadCatalogOrDie();
            const Rn::UnitDef base_ = *catalog_.FindUnit("crown_infantry");
            if (catalog_.FindUnit(boss_.m_Id) == nullptr) {
                Rn::UnitDef preview_ = base_;
                preview_.m_Id = boss_.m_Id;
                catalog_.m_Units.push_back(preview_);
            }
            Rn::Sim sim_;
            std::string error_;
            CHECK(sim_.Start(catalog_, error_));
            Rn::Vec2 position_{600.0f, 360.0f};
            const u32 id_ = sim_.DebugSpawn(boss_.m_Id, position_);
            CHECK(id_ != 0);
            sim_.DebugForceTarget(id_, 0);
            Rn::UnitSprites sprites_;
            sprites_.Start(def_);
            const Rn::SpriteFacing facing_ = static_cast<Rn::SpriteFacing>(d_);
            sprites_.DebugAttack(id_, position_, position_ + dirs_[d_]);
            f32 distance_ = 0.0f;
            for (i32 tick_ = 0; tick_ < 64; ++tick_) {
                position_ += dirs_[d_] * (base_.m_Speed * Rn::kSimDt);
                sim_.DebugSetUnitPosition(id_, position_);
                distance_ += base_.m_Speed * Rn::kSimDt;
                const Rn::u64 hash_ = sim_.Hash();
                sprites_.Observe(sim_.GetState());
                CHECK_EQ(sim_.Hash(), hash_);
                const Rn::SpritePose pose_ = sprites_.Pose(id_);
                CHECK(pose_.m_Sheet == Rn::SpriteSheet::Walk);
                CHECK_EQ(pose_.m_Column,
                         static_cast<i32>(distance_ / boss_.m_PixelsPerFrame) % def_.m_WalkFrames);
                CHECK_EQ(pose_.m_Row, Rn::WalkSpritePose(facing_, 0).m_Row);
                CHECK_EQ(pose_.m_FlipX, facing_ == Rn::SpriteFacing::West);
            }
            sprites_.Observe(sim_.GetState());
            CHECK(sprites_.Pose(id_).m_Sheet == Rn::SpriteSheet::Idle);
            CHECK_EQ(sprites_.Pose(id_).m_Column, Rn::IdleSpritePose(facing_).m_Column);
            CHECK_EQ(sprites_.Pose(id_).m_FlipX, Rn::IdleSpritePose(facing_).m_FlipX);

            const Rn::usize next_ = (d_ + 1) % dirs_.size();
            sprites_.DebugAttack(id_, position_, position_ + dirs_[next_]);
            sprites_.Observe(sim_.GetState());
            const Rn::SpritePose turned_ = sprites_.Pose(id_);
            const Rn::SpritePose expected_ =
                Rn::IdleSpritePose(static_cast<Rn::SpriteFacing>(next_));
            CHECK(turned_.m_Sheet == Rn::SpriteSheet::Idle);
            CHECK_EQ(turned_.m_Column, expected_.m_Column);
            CHECK_EQ(turned_.m_FlipX, expected_.m_FlipX);
            position_ += dirs_[next_] * (base_.m_Speed * Rn::kSimDt);
            sim_.DebugSetUnitPosition(id_, position_);
            sprites_.Observe(sim_.GetState());
            CHECK(sprites_.Pose(id_).m_Sheet == Rn::SpriteSheet::Walk);
        }
    }
}

TEST(UnitSpriteWalkDistanceOverrideRejectsInvalidValues)
{
    const std::string text_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "unit_sprites.json");
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-boss-walk-sprite";
    std::filesystem::create_directories(dir_);
    const auto path_ = dir_ / "unit_sprites.json";
    const Rn::Catalog catalog_ = LoadCatalogOrDie();
    for (const char* value_ : {"0", "-1", "\"fast\"", "null"}) {
        std::string changedText_ = text_;
        CHECK(ReplaceOnce(changedText_, "\"walkPixelsPerFrame\": 12.6",
                          std::string("\"walkPixelsPerFrame\": ") + value_));
        WriteFile(path_, changedText_);
        Rn::UnitSpriteAtlasDef def_;
        std::string error_;
        CHECK(!Rn::LoadUnitSprites(path_, RN_ROOT_DIR, catalog_, def_, error_));
        CHECK(error_.find("royal_commander.walkPixelsPerFrame") != std::string::npos);
    }
}
