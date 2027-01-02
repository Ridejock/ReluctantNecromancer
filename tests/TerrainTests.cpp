#include "Test.h"

#include "Fx/Terrain.h"
#include "Fx/TerrainData.h"
#include "Sim/Data.h"
#include "Sim/Sim.h"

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

namespace {

std::filesystem::path TerrainDir()
{
    return std::filesystem::path(RN_ROOT_DIR) / "assets" / "terrain";
}

std::string ReadAll(const std::filesystem::path& path)
{
    std::ifstream in_(path);
    return std::string((std::istreambuf_iterator<char>(in_)), std::istreambuf_iterator<char>());
}

void WriteFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream out_(path);
    out_ << text;
}

void CopyTerrainPack(const std::filesystem::path& dest)
{
    std::filesystem::create_directories(dest);
    const auto src_ = TerrainDir();
    std::filesystem::copy_file(src_ / "burial_grounds_atlas.png", dest / "burial_grounds_atlas.png",
                               std::filesystem::copy_options::overwrite_existing);
    std::filesystem::copy_file(src_ / "burial_grounds_prop_regions.json",
                               dest / "burial_grounds_prop_regions.json",
                               std::filesystem::copy_options::overwrite_existing);
    std::filesystem::copy_file(src_ / "burial_grounds_art_test.tmj", dest / "burial_grounds_art_test.tmj",
                               std::filesystem::copy_options::overwrite_existing);
}

Rn::TerrainAtlas LoadAtlasOrDie()
{
    Rn::TerrainAtlas atlas_;
    std::string error_;
    const bool ok_ = Rn::LoadTerrainAtlas(TerrainDir() / "burial_grounds_prop_regions.json", atlas_,
                                          error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    atlas load error: %s\n", error_.c_str());
    return atlas_;
}

Rn::TerrainMap LoadMapOrDie(const Rn::TerrainAtlas& atlas)
{
    Rn::TerrainMap map_;
    std::string error_;
    const bool ok_ = Rn::LoadTerrainMap(TerrainDir() / "burial_grounds_art_test.tmj", atlas, map_,
                                        error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    map load error: %s\n", error_.c_str());
    return map_;
}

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

} // namespace

TEST(TerrainMapLoads)
{
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    CHECK_EQ(atlas_.m_Grid, 16);
    CHECK_EQ(atlas_.m_Width, 128);
    CHECK_EQ(atlas_.m_Height, 128);
    CHECK_EQ(atlas_.m_GroundTiles.size(), static_cast<Rn::usize>(4));
    CHECK_EQ(atlas_.m_Props.size(), static_cast<Rn::usize>(8));
    const Rn::TerrainPropDef* mausoleum_ = atlas_.FindProp("mausoleum");
    CHECK(mausoleum_ != nullptr);
    if (mausoleum_ != nullptr) {
        CHECK_EQ(mausoleum_->m_BaseLine, 63);
        CHECK_EQ(mausoleum_->m_Footprint.m_H, 18);
        CHECK_EQ(mausoleum_->m_Rect.m_W, 48);
        CHECK_EQ(mausoleum_->m_Rect.m_H, 64);
    }

    const Rn::TerrainMap map_ = LoadMapOrDie(atlas_);
    CHECK_EQ(map_.m_Width, 80);
    CHECK_EQ(map_.m_Height, 45);
    CHECK_EQ(map_.m_TileWidth, 16);
    CHECK_EQ(map_.m_TileHeight, 16);
    CHECK_EQ(map_.m_Floor.size(), static_cast<Rn::usize>(80 * 45));
    CHECK_EQ(map_.m_Overlays.size(), static_cast<Rn::usize>(80 * 45));
    CHECK_EQ(map_.m_Props.size(), static_cast<Rn::usize>(79));
    CHECK_EQ(map_.m_CollisionCandidates.size(), static_cast<Rn::usize>(79));
    CHECK_EQ(map_.PixelWidth(), 1280.0f);
    CHECK_EQ(map_.PixelHeight(), 720.0f);
}

TEST(TerrainBaseLineIsTiledYMinusOne)
{
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    const Rn::TerrainMap map_ = LoadMapOrDie(atlas_);
    CHECK(!map_.m_Props.empty());
    const Rn::TerrainProp& first_ = map_.m_Props.front();
    CHECK_EQ(first_.m_Asset, std::string("mausoleum"));
    CHECK_EQ(first_.m_TiledY, 113.0f);
    CHECK_EQ(first_.m_BaseLine, Rn::TiledBottomToBaseLine(first_.m_TiledY));
    CHECK_EQ(first_.m_BaseLine, 112.0f);
    CHECK_EQ(first_.m_Top, 49.0f);
    CHECK_EQ(first_.m_Left, 616.0f);
    for (const Rn::TerrainProp& prop_ : map_.m_Props) {
        const Rn::TerrainPropDef* def_ = atlas_.FindProp(prop_.m_Asset);
        CHECK(def_ != nullptr);
        if (def_ == nullptr)
            continue;
        CHECK_EQ(def_->m_BaseLine, def_->m_Rect.m_H - 1);
        CHECK_EQ(prop_.m_BaseLine, Rn::TiledBottomToBaseLine(prop_.m_TiledY));
        CHECK_EQ(prop_.m_BaseLine, Rn::PropWorldBaseLine(prop_, *def_));
    }
}

TEST(TerrainBadTileIdFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-bad-tile";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"data\": [");
    CHECK(pos_ != std::string::npos);
    const auto first_ = text_.find_first_of("1234", pos_);
    CHECK(first_ != std::string::npos);
    text_.replace(first_, 1, "99");
    WriteFile(dir_ / "burial_grounds_art_test.tmj", text_);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, map_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unresolved tile reference") != std::string::npos);
}

TEST(TerrainUnknownPropFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-unknown-prop";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"gid\": 72");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"gid\": 72").size(), "\"gid\": 99");
    WriteFile(dir_ / "burial_grounds_art_test.tmj", text_);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, map_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unresolved prop reference") != std::string::npos);
}

TEST(TerrainRotationFlagFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-rotation";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"rotation\": 0");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"rotation\": 0").size(), "\"rotation\": 90");
    WriteFile(dir_ / "burial_grounds_art_test.tmj", text_);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, map_, error_);
    CHECK(!ok_);
    CHECK(error_.find("rotation") != std::string::npos);
}

TEST(TerrainUnknownFieldFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-unknown-field";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"width\": 80");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"width\": 80").size(), "\"width\": 80, \"extra\": 1");
    WriteFile(dir_ / "burial_grounds_art_test.tmj", text_);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, map_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown field") != std::string::npos);
}

TEST(TerrainUnknownLayerFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-unknown-layer";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"Floor\"");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"name\": \"Floor\"").size(), "\"name\": \"Nope\"");
    WriteFile(dir_ / "burial_grounds_art_test.tmj", text_);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, map_, error_);
    CHECK(!ok_);
    CHECK(error_.find("unknown layer") != std::string::npos);
}

TEST(TerrainSortOrderAndTieBreak)
{
    std::vector<Rn::DrawItem> items_{
        {20.0f, Rn::DrawKind::Unit, 1, 0},
        {10.0f, Rn::DrawKind::Player, 0, 1},
        {20.0f, Rn::DrawKind::Prop, 2, 2},
        {20.0f, Rn::DrawKind::Corpse, 3, 3},
        {15.0f, Rn::DrawKind::Fx, 4, 4},
        {20.0f, Rn::DrawKind::Prop, 5, 5},
        {20.0f, Rn::DrawKind::Death, 6, 6},
    };
    Rn::SortDrawItems(items_);
    CHECK_EQ(items_[0].m_Kind, Rn::DrawKind::Player);
    CHECK_EQ(items_[1].m_Kind, Rn::DrawKind::Fx);
    CHECK_EQ(items_[2].m_Kind, Rn::DrawKind::Prop);
    CHECK_EQ(items_[2].m_Index, 2);
    CHECK_EQ(items_[3].m_Kind, Rn::DrawKind::Prop);
    CHECK_EQ(items_[3].m_Index, 5);
    CHECK_EQ(items_[4].m_Kind, Rn::DrawKind::Unit);
    CHECK_EQ(items_[5].m_Kind, Rn::DrawKind::Corpse);
    CHECK_EQ(items_[6].m_Kind, Rn::DrawKind::Death);
}

TEST(TerrainCollisionExcludedFromRuntime)
{
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    const Rn::TerrainMap map_ = LoadMapOrDie(atlas_);
    CHECK(!map_.m_CollisionCandidates.empty());
    bool foundMausoleum_ = false;
    for (const Rn::TerrainCollision& collision_ : map_.m_CollisionCandidates) {
        if (collision_.m_Name == "mausoleum_footprint") {
            foundMausoleum_ = true;
            CHECK_EQ(collision_.m_W, 40.0f);
            CHECK_EQ(collision_.m_H, 18.0f);
        }
    }
    CHECK(foundMausoleum_);
}

TEST(TerrainPropsDoNotAffectSim)
{
    const Rn::Catalog catalog_ = LoadCatalogOrDie();
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    const Rn::TerrainMap map_ = LoadMapOrDie(atlas_);

    Rn::Sim withMap_;
    Rn::Sim withoutMap_;
    std::string error_;
    CHECK(withMap_.Start(catalog_, error_));
    CHECK(withoutMap_.Start(catalog_, error_));

    const Rn::TerrainProp* mausoleum_ = nullptr;
    for (const Rn::TerrainProp& prop_ : map_.m_Props) {
        if (prop_.m_Asset == "mausoleum")
            mausoleum_ = &prop_;
    }
    CHECK(mausoleum_ != nullptr);
    const Rn::Vec2 throughProp_ =
        mausoleum_ != nullptr
            ? Rn::Vec2{mausoleum_->m_Left + mausoleum_->m_Width * 0.5f, mausoleum_->m_BaseLine}
            : Rn::Vec2{640.0f, 112.0f};

    withMap_.DebugSetPlayerPosition(throughProp_);
    withoutMap_.DebugSetPlayerPosition(throughProp_);
    const Rn::u32 enemyA_ = withMap_.DebugSpawn("crown_infantry", throughProp_ + Rn::Vec2{24.0f, 0.0f});
    const Rn::u32 enemyB_ =
        withoutMap_.DebugSpawn("crown_infantry", throughProp_ + Rn::Vec2{24.0f, 0.0f});
    CHECK(enemyA_ != 0);
    CHECK(enemyB_ != 0);

    Rn::InputFrame frame_;
    frame_.m_MoveY = 1.0f;
    frame_.m_Aim = throughProp_ + Rn::Vec2{40.0f, 0.0f};
    for (int i_ = 0; i_ < 45; ++i_) {
        withMap_.Step(frame_);
        withoutMap_.Step(frame_);
    }
    CHECK_EQ(withMap_.Hash(), withoutMap_.Hash());
    const Rn::Unit* playerA_ = withMap_.Player();
    const Rn::Unit* playerB_ = withoutMap_.Player();
    CHECK(playerA_ != nullptr && playerB_ != nullptr);
    if (playerA_ != nullptr && playerB_ != nullptr) {
        CHECK_EQ(playerA_->m_Position.x, playerB_->m_Position.x);
        CHECK_EQ(playerA_->m_Position.y, playerB_->m_Position.y);
        CHECK(playerA_->m_Position.y > throughProp_.y);
    }
}

TEST(TerrainFlipFlagsSupported)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-flip";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"gid\": 72");
    CHECK(pos_ != std::string::npos);
    // Horizontal flip bit on the mausoleum gid.
    text_.replace(pos_, std::string("\"gid\": 72").size(), "\"gid\": 2147483720");
    WriteFile(dir_ / "burial_grounds_art_test.tmj", text_);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, map_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    flip load error: %s\n", error_.c_str());
    CHECK(!map_.m_Props.empty());
    if (!map_.m_Props.empty()) {
        CHECK(map_.m_Props.front().m_FlipX);
        CHECK(!map_.m_Props.front().m_FlipY);
        CHECK_EQ(map_.m_Props.front().m_Asset, std::string("mausoleum"));
    }
}

TEST(TerrainDiagonalFlipRejected)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-diag";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"data\": [");
    CHECK(pos_ != std::string::npos);
    const auto first_ = text_.find_first_of("1234", pos_);
    CHECK(first_ != std::string::npos);
    // 1 | 0x20000000 = 536870913
    text_.replace(first_, 1, "536870913");
    WriteFile(dir_ / "burial_grounds_art_test.tmj", text_);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, map_, error_);
    CHECK(!ok_);
    CHECK(error_.find("rotation") != std::string::npos);
}

bool LoadMutatedMap(const std::filesystem::path& dir, const std::string& text, std::string& error)
{
    WriteFile(dir / "burial_grounds_art_test.tmj", text);
    Rn::TerrainAtlas atlas_;
    Rn::TerrainMap map_;
    if (!Rn::LoadTerrainAtlas(dir / "burial_grounds_prop_regions.json", atlas_, error))
        return false;
    return Rn::LoadTerrainMap(dir / "burial_grounds_art_test.tmj", atlas_, map_, error);
}

TEST(TerrainUnknownMapPropertyFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-map-prop";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"purpose\"");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"name\": \"purpose\"").size(), "\"name\": \"extra\"");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("unknown field") != std::string::npos);
}

TEST(TerrainPurposeTypeAndValueFail)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-purpose";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto typePos_ = text_.find("\"name\": \"purpose\",\n      \"type\": \"string\"");
    CHECK(typePos_ != std::string::npos);
    std::string badType_ = text_;
    badType_.replace(typePos_, std::string("\"name\": \"purpose\",\n      \"type\": \"string\"").size(),
                     "\"name\": \"purpose\",\n      \"type\": \"int\"");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, badType_, error_));
    CHECK(error_.find("purpose must be a string") != std::string::npos);

    const auto valuePos_ = text_.find(
        "\"value\": \"Art/readability test only; not a production encounter or approved collision map.\"");
    CHECK(valuePos_ != std::string::npos);
    std::string badValue_ = text_;
    badValue_.replace(
        valuePos_,
        std::string("\"value\": \"Art/readability test only; not a production encounter or approved collision map.\"")
            .size(),
        "\"value\": \"production encounter\"");
    error_.clear();
    CHECK(!LoadMutatedMap(dir_, badValue_, error_));
    CHECK(error_.find("purpose must match the art-test map disclosure") != std::string::npos);
}

TEST(TerrainRepeatedSortYFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-sorty";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"sortY\",\n              \"type\": \"int\",\n              \"value\": 112");
    CHECK(pos_ != std::string::npos);
    const std::string once_ =
        "\"name\": \"sortY\",\n              \"type\": \"int\",\n              \"value\": 112";
    text_.replace(pos_, once_.size(), once_ + "\n            },\n            {\n              " + once_);
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("duplicate sortY") != std::string::npos);
}

TEST(TerrainDuplicateCollisionPropObjectIdFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-dup-collision";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto first_ = text_.find("\"name\": \"propObjectId\",\n              \"type\": \"object\",\n              \"value\": 1");
    CHECK(first_ != std::string::npos);
    const auto second_ = text_.find("\"name\": \"propObjectId\",\n              \"type\": \"object\",\n              \"value\": 3");
    CHECK(second_ != std::string::npos);
    text_.replace(second_,
                  std::string("\"name\": \"propObjectId\",\n              \"type\": \"object\",\n              \"value\": 3")
                      .size(),
                  "\"name\": \"propObjectId\",\n              \"type\": \"object\",\n              \"value\": 1");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("duplicate collision propObjectId") != std::string::npos);
}

TEST(TerrainHiddenFloorFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-hidden-floor";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"Floor\"");
    CHECK(pos_ != std::string::npos);
    const auto vis_ = text_.find("\"visible\": true", pos_);
    CHECK(vis_ != std::string::npos);
    text_.replace(vis_, std::string("\"visible\": true").size(), "\"visible\": false");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("visible") != std::string::npos);
}

TEST(TerrainHiddenCollisionLayerAllowed)
{
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    const Rn::TerrainMap map_ = LoadMapOrDie(atlas_);
    CHECK_EQ(map_.m_CollisionCandidates.size(), static_cast<Rn::usize>(79));
}

TEST(TerrainOpacityNotOneFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-opacity";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"Floor\"");
    CHECK(pos_ != std::string::npos);
    const auto op_ = text_.find("\"opacity\": 1", pos_);
    CHECK(op_ != std::string::npos);
    text_.replace(op_, std::string("\"opacity\": 1").size(), "\"opacity\": 0.5");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("opacity") != std::string::npos);
}

TEST(TerrainNonzeroOffsetFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-offset";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"Floor\"");
    CHECK(pos_ != std::string::npos);
    text_.insert(pos_, "\"offsetx\": 4,\n      ");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("offset") != std::string::npos);
}

TEST(TerrainDuplicatePropTileIdFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-dup-tile";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"id\": 1,");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"id\": 1,").size(), "\"id\": 0,");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("duplicate prop tile id") != std::string::npos);
}

TEST(TerrainDuplicateTilesetPropertyFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-dup-prop";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"anchorX\"");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"name\": \"anchorX\"").size(), "\"name\": \"asset\"");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("duplicate tileset property") != std::string::npos);
}

TEST(TerrainCollisionMissingValueFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-missing-value";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"propObjectId\"");
    CHECK(pos_ != std::string::npos);
    const auto type_ = text_.find("\"type\": \"object\",", pos_);
    CHECK(type_ != std::string::npos);
    const auto value_ = text_.find("\"value\": 1", type_);
    CHECK(value_ != std::string::npos);
    text_.replace(type_, value_ + std::string("\"value\": 1").size() - type_, "\"type\": \"object\"");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("missing 'value'") != std::string::npos);
}

TEST(TerrainUnsignedAboveIntMaxFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-uint";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_prop_regions.json");
    const auto pos_ = text_.find("\"grid\": 16");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"grid\": 16").size(), "\"grid\": 3000000000");
    WriteFile(dir_ / "burial_grounds_prop_regions.json", text_);
    Rn::TerrainAtlas atlas_;
    std::string error_;
    CHECK(!Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    CHECK(error_.find("32-bit") != std::string::npos);
}

TEST(TerrainVerticalPropFlipFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-vflip";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"gid\": 72");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"gid\": 72").size(), "\"gid\": 1073741896");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("vertical flip") != std::string::npos);
}

TEST(TerrainCollisionFootprintMismatchFails)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-footprint";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"name\": \"mausoleum_footprint\"");
    CHECK(pos_ != std::string::npos);
    const auto width_ = text_.find("\"width\": 40", pos_);
    CHECK(width_ != std::string::npos);
    text_.replace(width_, std::string("\"width\": 40").size(), "\"width\": 39");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("footprint") != std::string::npos);
}

TEST(TerrainAtlasPathMustMatchResolvedFile)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-atlas-path";
    CopyTerrainPack(dir_);
    std::filesystem::create_directories(dir_ / "other");
    std::filesystem::copy_file(dir_ / "burial_grounds_atlas.png",
                               dir_ / "other" / "burial_grounds_atlas.png",
                               std::filesystem::copy_options::overwrite_existing);
    std::string text_ = ReadAll(dir_ / "burial_grounds_art_test.tmj");
    const auto pos_ = text_.find("\"image\": \"burial_grounds_atlas.png\"");
    CHECK(pos_ != std::string::npos);
    text_.replace(pos_, std::string("\"image\": \"burial_grounds_atlas.png\"").size(),
                  "\"image\": \"other/burial_grounds_atlas.png\"");
    std::string error_;
    CHECK(!LoadMutatedMap(dir_, text_, error_));
    CHECK(error_.find("atlas image must match") != std::string::npos);
}

TEST(ShippedEncounterLoadsThroughEachEntryPoint)
{
    const auto dataDir_ = std::filesystem::path(RN_DATA_DIR);
    const auto encounterPath_ = dataDir_ / "encounters" / "m1_first_playable.json";
    Rn::Catalog fromFiles_;
    std::string error_;
    CHECK(Rn::LoadCatalogFromFiles(dataDir_ / "units.json", dataDir_ / "combat.json", encounterPath_,
                                   fromFiles_, error_));
    if (!error_.empty())
        std::printf("    LoadCatalogFromFiles error: %s\n", error_.c_str());
    CHECK_EQ(fromFiles_.m_Encounter.m_Terrain,
             std::string("assets/terrain/burial_grounds_art_test.tmj"));
    CHECK_EQ(fromFiles_.m_Encounter.m_Id, std::string("m1_first_playable"));

    Rn::Catalog fromCatalog_ = LoadCatalogOrDie();
    error_.clear();
    CHECK(Rn::LoadEncounterFile(dataDir_ / "encounters" / "m2_archer_test.json", fromCatalog_,
                                error_));
    if (!error_.empty())
        std::printf("    LoadEncounterFile error: %s\n", error_.c_str());
    CHECK_EQ(fromCatalog_.m_Encounter.m_Terrain,
             std::string("assets/terrain/burial_grounds_art_test.tmj"));
    CHECK_EQ(fromCatalog_.m_Encounter.m_Id, std::string("m2_archer_test"));
}

TEST(EncounterTerrainRequiredAndSized)
{
    Rn::Catalog catalog_ = LoadCatalogOrDie();
    CHECK_EQ(catalog_.m_Encounter.m_Terrain, std::string("assets/terrain/burial_grounds_art_test.tmj"));
    CHECK_EQ(catalog_.m_Encounter.m_ArenaWidth, 1280.0f);
    CHECK_EQ(catalog_.m_Encounter.m_ArenaHeight, 720.0f);

    const auto dir_ = std::filesystem::temp_directory_path() / "rn-encounter-terrain";
    std::filesystem::create_directories(dir_);
    WriteFile(dir_ / "units.json", ReadAll(std::filesystem::path(RN_DATA_DIR) / "units.json"));
    WriteFile(dir_ / "combat.json", ReadAll(std::filesystem::path(RN_DATA_DIR) / "combat.json"));
    std::string encounter_ = ReadAll(std::filesystem::path(RN_DATA_DIR) / "encounters" /
                                     "m1_first_playable.json");
    const auto terrainPos_ =
        encounter_.find("\"terrain\": \"assets/terrain/burial_grounds_art_test.tmj\",");
    CHECK(terrainPos_ != std::string::npos);
    std::string missing_ = encounter_;
    missing_.replace(terrainPos_,
                     std::string("\"terrain\": \"assets/terrain/burial_grounds_art_test.tmj\",").size(),
                     "");
    WriteFile(dir_ / "encounter.json", missing_);
    Rn::Catalog bad_;
    std::string error_;
    CHECK(!Rn::LoadCatalogFromFiles(dir_ / "units.json", dir_ / "combat.json", dir_ / "encounter.json",
                                    bad_, error_));
    CHECK(error_.find("terrain") != std::string::npos);

    WriteFile(dir_ / "stub.tmj",
              "{\n  \"width\": 10,\n  \"height\": 10,\n  \"tilewidth\": 16,\n  \"tileheight\": 16\n}\n");
    std::string mismatch_ = encounter_;
    mismatch_.replace(terrainPos_,
                      std::string("\"terrain\": \"assets/terrain/burial_grounds_art_test.tmj\",").size(),
                      "\"terrain\": \"stub.tmj\",");
    WriteFile(dir_ / "encounter.json", mismatch_);
    error_.clear();
    CHECK(!Rn::LoadCatalogFromFiles(dir_ / "units.json", dir_ / "combat.json", dir_ / "encounter.json",
                                    bad_, error_));
    CHECK(error_.find("terrain pixel size must match the arena") != std::string::npos);
}

TEST(SimSourcesDoNotIncludeTerrain)
{
    const auto simDir_ = std::filesystem::path(RN_ROOT_DIR) / "src" / "Sim";
    CHECK(std::filesystem::exists(simDir_));
    for (const auto& entry_ : std::filesystem::directory_iterator(simDir_)) {
        if (!entry_.is_regular_file())
            continue;
        const std::string text_ = ReadAll(entry_.path());
        CHECK(text_.find("Terrain.h") == std::string::npos);
        CHECK(text_.find("TerrainData.h") == std::string::npos);
        CHECK(text_.find("Fx/Terrain") == std::string::npos);
    }
}

TEST(PropSolidFlagsAreSelective)
{
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    struct Expected {
        const char* m_Id;
        bool m_Solid;
    };
    for (const Expected& expected_ : {Expected{"mausoleum", true}, Expected{"pillar", true},
                                     Expected{"wall_low", true}, Expected{"wall_end", true},
                                     Expected{"headstone_round", false},
                                     Expected{"headstone_cross", false},
                                     Expected{"headstone_broken", false},
                                     Expected{"grave_slab", false}}) {
        const Rn::TerrainPropDef* def_ = atlas_.FindProp(expected_.m_Id);
        CHECK(def_ != nullptr);
        if (def_ != nullptr)
            CHECK_EQ(def_->m_Solid, expected_.m_Solid);
    }
    const Rn::TerrainPropDef* mausoleum_ = atlas_.FindProp("mausoleum");
    CHECK(mausoleum_ != nullptr);
    if (mausoleum_ != nullptr) {
        CHECK_EQ(mausoleum_->m_Footprint.m_W, 40);
        CHECK_EQ(mausoleum_->m_Footprint.m_H, 18);
    }

    Rn::TerrainMap map_;
    std::string error_;
    CHECK(Rn::LoadTerrainMap(TerrainDir() / "burial_grounds_art_test.tmj", atlas_, map_, error_));
    Rn::usize solid_ = 0;
    for (const Rn::TerrainProp& prop_ : map_.m_Props) {
        if (!prop_.m_Solid)
            continue;
        ++solid_;
        const Rn::TerrainCollision footprint_ = Rn::PropWorldFootprint(prop_);
        CHECK(footprint_.m_H <= 18.0f);
        CHECK(footprint_.m_H < prop_.m_Height);
    }
    CHECK_EQ(solid_, static_cast<Rn::usize>(45));
}

TEST(PropSolidFieldRequiredAndBoolean)
{
    const auto dir_ = std::filesystem::temp_directory_path() / "rn-terrain-solid";
    CopyTerrainPack(dir_);
    std::string text_ = ReadAll(dir_ / "burial_grounds_prop_regions.json");
    const auto pos_ = text_.find("\"solid\": true");
    CHECK(pos_ != std::string::npos);
    std::string missing_ = text_;
    missing_.replace(pos_, std::string("\"solid\": true").size(), "\"solidMissing\": true");
    WriteFile(dir_ / "burial_grounds_prop_regions.json", missing_);
    Rn::TerrainAtlas atlas_;
    std::string error_;
    CHECK(!Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    CHECK(error_.find("solid") != std::string::npos || error_.find("unknown field") != std::string::npos);

    std::string bad_ = text_;
    bad_.replace(pos_, std::string("\"solid\": true").size(), "\"solid\": 1");
    WriteFile(dir_ / "burial_grounds_prop_regions.json", bad_);
    error_.clear();
    CHECK(!Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", atlas_, error_));
    CHECK(error_.find("boolean") != std::string::npos);
}

namespace {

Rn::SolidFootprint FootprintOf(const Rn::TerrainMap& map, const std::string& asset, Rn::usize occurrence = 0)
{
    Rn::usize seen_ = 0;
    for (const Rn::TerrainProp& prop_ : map.m_Props) {
        if (prop_.m_Asset != asset || !prop_.m_Solid)
            continue;
        if (seen_++ != occurrence)
            continue;
        const Rn::TerrainCollision footprint_ = Rn::PropWorldFootprint(prop_);
        return {footprint_.m_X, footprint_.m_Y, footprint_.m_W, footprint_.m_H};
    }
    return {};
}

bool OverlapsFootprint(const Rn::Vec2& position, Rn::f32 radius, const Rn::SolidFootprint& solid)
{
    const Rn::f32 closestX_ = Rn::Clamp(position.x, solid.m_X, solid.m_X + solid.m_W);
    const Rn::f32 closestY_ = Rn::Clamp(position.y, solid.m_Y, solid.m_Y + solid.m_H);
    const Rn::f32 dx_ = position.x - closestX_;
    const Rn::f32 dy_ = position.y - closestY_;
    return dx_ * dx_ + dy_ * dy_ < radius * radius - 0.01f;
}

} // namespace

TEST(TerrainCollisionOffByDefaultAndBlocksWhenEnabled)
{
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    Rn::TerrainMap map_;
    CHECK(Rn::LoadTerrainMap(TerrainDir() / "burial_grounds_art_test.tmj", atlas_, map_, error_));
    const Rn::SolidFootprint mausoleum_ = FootprintOf(map_, "mausoleum");
    CHECK(mausoleum_.m_W == 40.0f);
    CHECK(mausoleum_.m_H == 18.0f);

    const Rn::Vec2 inside_{mausoleum_.m_X + mausoleum_.m_W * 0.5f,
                           mausoleum_.m_Y + mausoleum_.m_H * 0.5f};

    Rn::Sim off_;
    CHECK(off_.Start(catalog_, error_));
    CHECK(off_.SolidFootprints().empty());
    off_.DebugSetPlayerPosition(inside_);
    CHECK(Rn::Distance(off_.Player()->m_Position, inside_) < 0.01f);

    Rn::Sim on_;
    CHECK(on_.Start(catalog_, error_));
    std::vector<Rn::SolidFootprint> solids_;
    for (const Rn::TerrainProp& prop_ : map_.m_Props) {
        if (!prop_.m_Solid)
            continue;
        const Rn::TerrainCollision footprint_ = Rn::PropWorldFootprint(prop_);
        solids_.push_back({footprint_.m_X, footprint_.m_Y, footprint_.m_W, footprint_.m_H});
    }
    on_.SetSolidFootprints(solids_);
    CHECK(!OverlapsFootprint(on_.Player()->m_Position, on_.Player()->m_Radius, mausoleum_));
    on_.DebugSetPlayerPosition(inside_);
    // Debug placement is not movement; stepping resolves overlap.
    on_.Step({});
    CHECK(!OverlapsFootprint(on_.Player()->m_Position, on_.Player()->m_Radius, mausoleum_));
}

TEST(UnitsSteerAroundMausoleumWhenCollisionEnabled)
{
    Rn::Catalog catalog_;
    std::string error_;
    CHECK(Rn::LoadCatalog(RN_DATA_DIR, catalog_, error_));
    catalog_.m_Encounter.m_Waves.clear();
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    Rn::TerrainMap map_;
    CHECK(Rn::LoadTerrainMap(TerrainDir() / "burial_grounds_art_test.tmj", atlas_, map_, error_));
    const Rn::SolidFootprint mausoleum_ = FootprintOf(map_, "mausoleum");

    Rn::Sim sim_;
    CHECK(sim_.Start(catalog_, error_));
    std::vector<Rn::SolidFootprint> solids_;
    for (const Rn::TerrainProp& prop_ : map_.m_Props) {
        if (!prop_.m_Solid)
            continue;
        const Rn::TerrainCollision footprint_ = Rn::PropWorldFootprint(prop_);
        solids_.push_back({footprint_.m_X, footprint_.m_Y, footprint_.m_W, footprint_.m_H});
    }
    sim_.SetSolidFootprints(solids_);

    const Rn::f32 centerX_ = mausoleum_.m_X + mausoleum_.m_W * 0.5f;
    sim_.DebugSetPlayerPosition({centerX_, mausoleum_.m_Y + mausoleum_.m_H + 90.0f});
    std::vector<Rn::u32> crowd_;
    for (Rn::i32 i_ = 0; i_ < 8; ++i_) {
        const Rn::f32 x_ = centerX_ - 28.0f + static_cast<Rn::f32>(i_) * 8.0f;
        crowd_.push_back(sim_.DebugSpawn("crown_infantry", {x_, mausoleum_.m_Y - 70.0f}));
    }
    Rn::i32 overlaps_ = 0;
    for (Rn::i32 tick_ = 0; tick_ < 900; ++tick_) {
        sim_.Step({});
        for (const Rn::Unit& unit_ : sim_.GetState().m_Units) {
            if (!unit_.m_Alive)
                continue;
            for (const Rn::SolidFootprint& solid_ : solids_) {
                if (OverlapsFootprint(unit_.m_Position, unit_.m_Radius, solid_))
                    ++overlaps_;
            }
        }
    }
    CHECK_EQ(overlaps_, 0);
    Rn::i32 crossed_ = 0;
    for (Rn::u32 id_ : crowd_) {
        const Rn::Unit* unit_ = sim_.FindUnit(id_);
        CHECK(unit_ != nullptr);
        if (unit_ != nullptr && unit_->m_Position.y > mausoleum_.m_Y + mausoleum_.m_H)
            ++crossed_;
    }
    std::printf("    mausoleum crowd crossed=%d/%zu\n", crossed_, crowd_.size());
    CHECK(crossed_ >= 6);
}
