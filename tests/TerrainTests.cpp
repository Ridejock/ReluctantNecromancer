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
    const bool ok_ = Rn::LoadTerrainAtlas(TerrainDir() / "burial_grounds_prop_regions.json",
                                          RN_ROOT_DIR, atlas_, error_);
    CHECK(ok_);
    if (!ok_)
        std::printf("    atlas load error: %s\n", error_.c_str());
    return atlas_;
}

Rn::TerrainMap LoadMapOrDie(const Rn::TerrainAtlas& atlas)
{
    Rn::TerrainMap map_;
    std::string error_;
    const bool ok_ = Rn::LoadTerrainMap(TerrainDir() / "burial_grounds_art_test.tmj", atlas,
                                        RN_ROOT_DIR, map_, error_);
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
    CHECK(!map_.CollisionAffectsSim());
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
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", dir_, atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, dir_, map_, error_);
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
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", dir_, atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, dir_, map_, error_);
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
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", dir_, atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, dir_, map_, error_);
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
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", dir_, atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, dir_, map_, error_);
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
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", dir_, atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, dir_, map_, error_);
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
}

TEST(TerrainCollisionExcludedFromRuntime)
{
    const Rn::TerrainAtlas atlas_ = LoadAtlasOrDie();
    const Rn::TerrainMap map_ = LoadMapOrDie(atlas_);
    CHECK(!map_.m_CollisionCandidates.empty());
    CHECK(!map_.CollisionAffectsSim());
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
    CHECK(!map_.CollisionAffectsSim());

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
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", dir_, atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, dir_, map_, error_);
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
    CHECK(Rn::LoadTerrainAtlas(dir_ / "burial_grounds_prop_regions.json", dir_, atlas_, error_));
    const bool ok_ = Rn::LoadTerrainMap(dir_ / "burial_grounds_art_test.tmj", atlas_, dir_, map_, error_);
    CHECK(!ok_);
    CHECK(error_.find("rotation") != std::string::npos);
}
