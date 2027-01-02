#include "TerrainData.h"

#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

namespace Rn {
namespace {

using Json = nlohmann::json;

constexpr f32 kMaxAbsFloat = 100000.0f;

bool Fail(std::string& error, const std::string& path, const std::string& message)
{
    error = path + ": " + message;
    return false;
}

bool ReadFile(const std::filesystem::path& path, std::string& text, std::string& error)
{
    std::ifstream in_(path);
    if (!in_)
        return Fail(error, path.string(), "could not open file");
    std::ostringstream ss_;
    ss_ << in_.rdbuf();
    text = ss_.str();
    return true;
}

class DuplicateKeySax final : public nlohmann::json_sax<Json> {
public:
    explicit DuplicateKeySax(std::string& error) : m_Error(error) {}

    bool null() override { return true; }
    bool boolean(bool) override { return true; }
    bool number_integer(number_integer_t) override { return true; }
    bool number_unsigned(number_unsigned_t) override { return true; }
    bool number_float(number_float_t, const string_t&) override { return true; }
    bool string(string_t&) override { return true; }
    bool binary(binary_t&) override { return true; }
    bool start_object(std::size_t) override
    {
        m_Keys.emplace_back();
        return true;
    }
    bool key(string_t& val) override
    {
        if (m_Keys.empty())
            return true;
        if (!m_Keys.back().insert(val).second) {
            m_Error = "duplicate key '" + val + "'";
            return false;
        }
        return true;
    }
    bool end_object() override
    {
        if (!m_Keys.empty())
            m_Keys.pop_back();
        return true;
    }
    bool start_array(std::size_t) override { return true; }
    bool end_array() override { return true; }
    bool parse_error(std::size_t, const std::string&, const nlohmann::detail::exception& ex) override
    {
        m_Error = ex.what();
        return false;
    }

private:
    std::string& m_Error;
    std::vector<std::unordered_set<std::string>> m_Keys;
};

bool ParseFile(const std::filesystem::path& path, Json& out, std::string& error)
{
    std::string text_;
    if (!ReadFile(path, text_, error))
        return false;
    std::string saxError_;
    DuplicateKeySax sax_(saxError_);
    if (!Json::sax_parse(text_, &sax_)) {
        if (saxError_.find("duplicate key") != std::string::npos)
            return Fail(error, path.string(), saxError_);
        return Fail(error, path.string(),
                    saxError_.empty() ? "JSON parse error" : "JSON parse error: " + saxError_);
    }
    try {
        out = Json::parse(text_);
    } catch (const Json::parse_error& ex_) {
        return Fail(error, path.string(), std::string("JSON parse error: ") + ex_.what());
    }
    return true;
}

bool RequireObject(const Json& value, const std::string& path, std::string& error)
{
    if (!value.is_object())
        return Fail(error, path, "expected object");
    return true;
}

bool RejectUnknown(const Json& object, std::initializer_list<std::string_view> allowed,
                   const std::string& path, std::string& error)
{
    for (auto it_ = object.begin(); it_ != object.end(); ++it_) {
        bool known_ = false;
        for (std::string_view key_ : allowed) {
            if (it_.key() == key_) {
                known_ = true;
                break;
            }
        }
        if (!known_)
            return Fail(error, path + "." + it_.key(), "unknown field '" + it_.key() + "'");
    }
    return true;
}

bool RequireField(const Json& object, const char* key, const std::string& path, std::string& error)
{
    if (!object.contains(key))
        return Fail(error, path + "." + key, std::string("missing '") + key + "'");
    return true;
}

bool ReadString(const Json& object, const char* key, const std::string& path, std::string& out,
                std::string& error, bool required = true)
{
    if (!object.contains(key)) {
        if (required)
            return Fail(error, path + "." + key, std::string("missing '") + key + "'");
        return true;
    }
    if (!object.at(key).is_string())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be a string");
    out = object.at(key).get<std::string>();
    if (required && out.empty())
        return Fail(error, path + "." + key, std::string("'") + key + "' must not be empty");
    return true;
}

bool ReadNumber(const Json& object, const char* key, const std::string& path, f32& out,
                std::string& error, bool required = true)
{
    if (!object.contains(key)) {
        if (required)
            return Fail(error, path + "." + key, std::string("missing '") + key + "'");
        return true;
    }
    if (!object.at(key).is_number())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be a number");
    const f64 value_ = object.at(key).get<f64>();
    if (!std::isfinite(value_))
        return Fail(error, path + "." + key, std::string("'") + key + "' must be finite");
    if (value_ > static_cast<f64>(kMaxAbsFloat) || value_ < -static_cast<f64>(kMaxAbsFloat))
        return Fail(error, path + "." + key, std::string("'") + key + "' is too large");
    out = static_cast<f32>(value_);
    if (!std::isfinite(out))
        return Fail(error, path + "." + key, std::string("'") + key + "' must be finite");
    return true;
}

bool ReadInt(const Json& object, const char* key, const std::string& path, i32& out,
             std::string& error, bool required = true)
{
    if (!object.contains(key)) {
        if (required)
            return Fail(error, path + "." + key, std::string("missing '") + key + "'");
        return true;
    }
    if (object.at(key).is_number_unsigned()) {
        const u64 value_ = object.at(key).get<u64>();
        if (value_ > static_cast<u64>(std::numeric_limits<i32>::max()))
            return Fail(error, path + "." + key, std::string("'") + key + "' is out of 32-bit range");
        out = static_cast<i32>(value_);
        return true;
    }
    if (!object.at(key).is_number_integer())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be an integer");
    const i64 value_ = object.at(key).get<i64>();
    if (value_ < static_cast<i64>(std::numeric_limits<i32>::min()) ||
        value_ > static_cast<i64>(std::numeric_limits<i32>::max()))
        return Fail(error, path + "." + key, std::string("'") + key + "' is out of 32-bit range");
    out = static_cast<i32>(value_);
    return true;
}

bool ReadBool(const Json& object, const char* key, const std::string& path, bool& out,
              std::string& error, bool required = true)
{
    if (!object.contains(key)) {
        if (required)
            return Fail(error, path + "." + key, std::string("missing '") + key + "'");
        return true;
    }
    if (!object.at(key).is_boolean())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be a boolean");
    out = object.at(key).get<bool>();
    return true;
}

bool ReadIntArray4(const Json& object, const char* key, const std::string& path, TerrainRect& out,
                   std::string& error)
{
    if (!RequireField(object, key, path, error))
        return false;
    const Json& array_ = object.at(key);
    const std::string arrayPath_ = path + "." + key;
    if (!array_.is_array() || array_.size() != 4)
        return Fail(error, arrayPath_, "expected [x, y, w, h]");
    i32 values_[4]{};
    for (usize i_ = 0; i_ < 4; ++i_) {
        if (array_.at(i_).is_number_unsigned()) {
            const u64 value_ = array_.at(i_).get<u64>();
            if (value_ > static_cast<u64>(std::numeric_limits<i32>::max()))
                return Fail(error, arrayPath_ + "[" + std::to_string(i_) + "]", "out of 32-bit range");
            values_[i_] = static_cast<i32>(value_);
            continue;
        }
        if (!array_.at(i_).is_number_integer())
            return Fail(error, arrayPath_ + "[" + std::to_string(i_) + "]", "must be an integer");
        const i64 value_ = array_.at(i_).get<i64>();
        if (value_ < static_cast<i64>(std::numeric_limits<i32>::min()) ||
            value_ > static_cast<i64>(std::numeric_limits<i32>::max()))
            return Fail(error, arrayPath_ + "[" + std::to_string(i_) + "]", "out of 32-bit range");
        values_[i_] = static_cast<i32>(value_);
    }
    out.m_X = values_[0];
    out.m_Y = values_[1];
    out.m_W = values_[2];
    out.m_H = values_[3];
    return true;
}

bool ReadIntPair(const Json& object, const char* key, const std::string& path, i32& a, i32& b,
                 std::string& error)
{
    if (!RequireField(object, key, path, error))
        return false;
    const Json& array_ = object.at(key);
    const std::string arrayPath_ = path + "." + key;
    if (!array_.is_array() || array_.size() != 2)
        return Fail(error, arrayPath_, "expected [x, y]");
    i32 values_[2]{};
    for (usize i_ = 0; i_ < 2; ++i_) {
        if (!array_.at(i_).is_number_integer())
            return Fail(error, arrayPath_ + "[" + std::to_string(i_) + "]", "must be an integer");
        const i64 value_ = array_.at(i_).get<i64>();
        if (value_ < static_cast<i64>(std::numeric_limits<i32>::min()) ||
            value_ > static_cast<i64>(std::numeric_limits<i32>::max()))
            return Fail(error, arrayPath_ + "[" + std::to_string(i_) + "]", "out of 32-bit range");
        values_[i_] = static_cast<i32>(value_);
    }
    a = values_[0];
    b = values_[1];
    return true;
}

bool ReadPngSize(const std::filesystem::path& path, i32& width, i32& height, std::string& error)
{
    std::ifstream in_(path, std::ios::binary);
    if (!in_)
        return Fail(error, path.string(), "unresolved atlas reference");
    unsigned char header_[24]{};
    in_.read(reinterpret_cast<char*>(header_), 24);
    if (in_.gcount() != 24)
        return Fail(error, path.string(), "atlas is not a PNG");
    const unsigned char sig_[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    for (int i_ = 0; i_ < 8; ++i_) {
        if (header_[i_] != sig_[i_])
            return Fail(error, path.string(), "atlas is not a PNG");
    }
    width = (static_cast<i32>(header_[16]) << 24) | (static_cast<i32>(header_[17]) << 16) |
            (static_cast<i32>(header_[18]) << 8) | static_cast<i32>(header_[19]);
    height = (static_cast<i32>(header_[20]) << 24) | (static_cast<i32>(header_[21]) << 16) |
             (static_cast<i32>(header_[22]) << 8) | static_cast<i32>(header_[23]);
    if (width <= 0 || height <= 0)
        return Fail(error, path.string(), "atlas has an invalid size");
    return true;
}

bool SafeAssetPath(const std::string& relative, const std::string& path, std::string& error)
{
    const std::filesystem::path parsed_(relative);
    if (parsed_.empty() || parsed_.is_absolute())
        return Fail(error, path, "path must be relative to the asset root");
    for (const std::filesystem::path& part_ : parsed_) {
        if (part_ == "..")
            return Fail(error, path, "path must stay inside the asset root");
    }
    return true;
}

bool RectInside(const TerrainRect& inner, i32 width, i32 height)
{
    const i64 right_ = static_cast<i64>(inner.m_X) + static_cast<i64>(inner.m_W);
    const i64 bottom_ = static_cast<i64>(inner.m_Y) + static_cast<i64>(inner.m_H);
    return inner.m_W > 0 && inner.m_H > 0 && inner.m_X >= 0 && inner.m_Y >= 0 &&
           right_ <= static_cast<i64>(width) && bottom_ <= static_cast<i64>(height);
}

bool FootprintInsideCell(const TerrainRect& footprint, i32 width, i32 height)
{
    const i64 right_ = static_cast<i64>(footprint.m_X) + static_cast<i64>(footprint.m_W);
    const i64 bottom_ = static_cast<i64>(footprint.m_Y) + static_cast<i64>(footprint.m_H);
    return footprint.m_W > 0 && footprint.m_H > 0 && footprint.m_X >= 0 && footprint.m_Y >= 0 &&
           right_ <= static_cast<i64>(width) && bottom_ <= static_cast<i64>(height);
}

std::filesystem::path ResolvePath(const std::filesystem::path& path)
{
    std::error_code ec_;
    const std::filesystem::path resolved_ = std::filesystem::weakly_canonical(path, ec_);
    if (ec_)
        return path.lexically_normal();
    return resolved_;
}

bool ReadNumberField(const Json& object, const char* key, const std::string& path, f32& out,
                     std::string& error, bool required, f32 fallback)
{
    if (!object.contains(key)) {
        if (required)
            return Fail(error, path + "." + key, std::string("missing '") + key + "'");
        out = fallback;
        return true;
    }
    return ReadNumber(object, key, path, out, error, true);
}

bool ValidateLayerChrome(const Json& layer, const std::string& path, bool allowHidden,
                         std::string& error)
{
    bool visible_ = true;
    if (!ReadBool(layer, "visible", path, visible_, error, false))
        return false;
    if (!visible_ && !allowHidden)
        return Fail(error, path + ".visible", "layer must be visible");
    f32 opacity_ = 1.0f;
    if (!ReadNumberField(layer, "opacity", path, opacity_, error, false, 1.0f))
        return false;
    if (opacity_ != 1.0f)
        return Fail(error, path + ".opacity", "opacity must be 1");
    f32 offsetX_ = 0.0f;
    f32 offsetY_ = 0.0f;
    if (!ReadNumberField(layer, "offsetx", path, offsetX_, error, false, 0.0f))
        return false;
    if (!ReadNumberField(layer, "offsety", path, offsetY_, error, false, 0.0f))
        return false;
    if (offsetX_ != 0.0f || offsetY_ != 0.0f)
        return Fail(error, path, "offsetx and offsety must be 0");
    if (layer.contains("properties")) {
        if (!layer.at("properties").is_array())
            return Fail(error, path + ".properties", "expected array");
        if (!layer.at("properties").empty())
            return Fail(error, path + ".properties", "unknown custom properties are not allowed");
    }
    return true;
}

bool ValidateMapProperties(const Json& root, std::string& error)
{
    if (!root.contains("properties"))
        return true;
    if (!root.at("properties").is_array())
        return Fail(error, "map.properties", "expected array");
    i32 index_ = 0;
    for (const Json& prop_ : root.at("properties")) {
        const std::string propPath_ = "map.properties[" + std::to_string(index_) + "]";
        if (!RequireObject(prop_, propPath_, error))
            return false;
        if (!RejectUnknown(prop_, {"name", "type", "value", "propertytype"}, propPath_, error))
            return false;
        std::string name_;
        if (!ReadString(prop_, "name", propPath_, name_, error))
            return false;
        if (name_ != "purpose")
            return Fail(error, propPath_ + ".name", "unknown field '" + name_ + "'");
        std::string type_;
        if (!ReadString(prop_, "type", propPath_, type_, error))
            return false;
        if (type_ != "string")
            return Fail(error, propPath_ + ".type", "purpose must be a string");
        std::string value_;
        if (!ReadString(prop_, "value", propPath_, value_, error))
            return false;
        if (value_ != "Art/readability test only; not a production encounter or approved collision map.")
            return Fail(error, propPath_ + ".value",
                        "purpose must match the art-test map disclosure");
        ++index_;
    }
    return true;
}

bool DecodeGid(u32 raw, u32& gid, bool& flipX, bool& flipY, const std::string& path,
               std::string& error)
{
    if ((raw & kTileFlipD) != 0)
        return Fail(error, path, "rotation flag is not allowed");
    if ((raw & 0x10000000u) != 0)
        return Fail(error, path, "rotation flag is not allowed");
    gid = raw & kTileGidMask;
    flipX = (raw & kTileFlipH) != 0;
    flipY = (raw & kTileFlipV) != 0;
    return true;
}

bool ReadGidValue(const Json& value, u32& raw, const std::string& path, std::string& error)
{
    if (value.is_number_unsigned()) {
        const u64 wide_ = value.get<u64>();
        if (wide_ > static_cast<u64>(std::numeric_limits<u32>::max()))
            return Fail(error, path, "gid is out of 32-bit range");
        raw = static_cast<u32>(wide_);
        return true;
    }
    if (value.is_number_integer()) {
        const i64 signed_ = value.get<i64>();
        if (signed_ < 0)
            return Fail(error, path, "gid must not be negative");
        if (signed_ > static_cast<i64>(std::numeric_limits<u32>::max()))
            return Fail(error, path, "gid is out of 32-bit range");
        raw = static_cast<u32>(signed_);
        return true;
    }
    return Fail(error, path, "gid must be an integer");
}

bool LoadAtlasRegions(const Json& root, TerrainAtlas& atlas, std::string& error)
{
    const std::string path_ = "propRegions";
    if (!RequireObject(root, path_, error))
        return false;
    if (!RejectUnknown(root,
                       {"grid", "atlas", "size", "margin", "spacing", "groundTiles", "overlays",
                        "props", "notes"},
                       path_, error))
        return false;
    if (!ReadInt(root, "grid", path_, atlas.m_Grid, error))
        return false;
    if (atlas.m_Grid <= 0)
        return Fail(error, path_ + ".grid", "grid must be positive");
    if (!ReadString(root, "atlas", path_, atlas.m_Image, error))
        return false;
    i32 sizeX_ = 0;
    i32 sizeY_ = 0;
    if (!ReadIntPair(root, "size", path_, sizeX_, sizeY_, error))
        return false;
    atlas.m_Width = sizeX_;
    atlas.m_Height = sizeY_;
    if (atlas.m_Width <= 0 || atlas.m_Height <= 0)
        return Fail(error, path_ + ".size", "atlas size must be positive");
    if (!ReadInt(root, "margin", path_, atlas.m_Margin, error))
        return false;
    if (!ReadInt(root, "spacing", path_, atlas.m_Spacing, error))
        return false;
    if (atlas.m_Margin != 0)
        return Fail(error, path_ + ".margin", "margin must be 0");
    if (atlas.m_Spacing != 0)
        return Fail(error, path_ + ".spacing", "spacing must be 0");
    if (root.contains("notes") && !root.at("notes").is_string())
        return Fail(error, path_ + ".notes", "'notes' must be a string");

    if (!RequireField(root, "groundTiles", path_, error) || !root.at("groundTiles").is_array())
        return Fail(error, path_ + ".groundTiles", "expected array");
    atlas.m_GroundTiles.clear();
    i32 index_ = 0;
    for (const Json& item_ : root.at("groundTiles")) {
        const std::string itemPath_ = path_ + ".groundTiles[" + std::to_string(index_) + "]";
        if (!RequireObject(item_, itemPath_, error))
            return false;
        if (!RejectUnknown(item_, {"id", "rect"}, itemPath_, error))
            return false;
        TerrainAtlasRegion region_;
        i32 id_ = 0;
        if (!ReadInt(item_, "id", itemPath_, id_, error))
            return false;
        region_.m_Id = std::to_string(id_);
        if (!ReadIntArray4(item_, "rect", itemPath_, region_.m_Rect, error))
            return false;
        if (region_.m_Rect.m_W != atlas.m_Grid || region_.m_Rect.m_H != atlas.m_Grid)
            return Fail(error, itemPath_ + ".rect", "ground tile must be one grid cell");
        if (!RectInside(region_.m_Rect, atlas.m_Width, atlas.m_Height))
            return Fail(error, itemPath_ + ".rect", "rect is outside the atlas");
        atlas.m_GroundTiles.push_back(region_);
        ++index_;
    }
    if (atlas.m_GroundTiles.empty())
        return Fail(error, path_ + ".groundTiles", "at least one ground tile is required");

    if (!RequireField(root, "overlays", path_, error) || !root.at("overlays").is_array())
        return Fail(error, path_ + ".overlays", "expected array");
    atlas.m_Overlays.clear();
    index_ = 0;
    for (const Json& item_ : root.at("overlays")) {
        const std::string itemPath_ = path_ + ".overlays[" + std::to_string(index_) + "]";
        if (!RequireObject(item_, itemPath_, error))
            return false;
        if (!RejectUnknown(item_, {"id", "rect"}, itemPath_, error))
            return false;
        TerrainAtlasRegion region_;
        if (!ReadString(item_, "id", itemPath_, region_.m_Id, error))
            return false;
        if (!ReadIntArray4(item_, "rect", itemPath_, region_.m_Rect, error))
            return false;
        if (region_.m_Rect.m_W <= 0 || region_.m_Rect.m_H <= 0)
            return Fail(error, itemPath_ + ".rect", "overlay size must be positive");
        if (region_.m_Rect.m_W % atlas.m_Grid != 0 || region_.m_Rect.m_H % atlas.m_Grid != 0)
            return Fail(error, itemPath_ + ".rect", "overlay size must be a multiple of the grid");
        if (!RectInside(region_.m_Rect, atlas.m_Width, atlas.m_Height))
            return Fail(error, itemPath_ + ".rect", "rect is outside the atlas");
        atlas.m_Overlays.push_back(region_);
        ++index_;
    }

    if (!RequireField(root, "props", path_, error) || !root.at("props").is_array())
        return Fail(error, path_ + ".props", "expected array");
    atlas.m_Props.clear();
    index_ = 0;
    for (const Json& item_ : root.at("props")) {
        const std::string itemPath_ = path_ + ".props[" + std::to_string(index_) + "]";
        if (!RequireObject(item_, itemPath_, error))
            return false;
        if (!RejectUnknown(item_,
                           {"id", "w", "h", "x", "y", "anchor", "baseLine", "footprintRect", "rect",
                            "solid"},
                           itemPath_, error))
            return false;
        TerrainPropDef prop_;
        i32 w_ = 0;
        i32 h_ = 0;
        i32 x_ = 0;
        i32 y_ = 0;
        i32 anchorX_ = 0;
        i32 anchorY_ = 0;
        if (!ReadString(item_, "id", itemPath_, prop_.m_Id, error))
            return false;
        if (atlas.FindProp(prop_.m_Id) != nullptr)
            return Fail(error, itemPath_ + ".id", "duplicate prop id '" + prop_.m_Id + "'");
        if (!ReadInt(item_, "w", itemPath_, w_, error))
            return false;
        if (!ReadInt(item_, "h", itemPath_, h_, error))
            return false;
        if (!ReadInt(item_, "x", itemPath_, x_, error))
            return false;
        if (!ReadInt(item_, "y", itemPath_, y_, error))
            return false;
        if (!ReadIntPair(item_, "anchor", itemPath_, anchorX_, anchorY_, error))
            return false;
        if (!ReadInt(item_, "baseLine", itemPath_, prop_.m_BaseLine, error))
            return false;
        if (!ReadIntArray4(item_, "footprintRect", itemPath_, prop_.m_Footprint, error))
            return false;
        if (!ReadIntArray4(item_, "rect", itemPath_, prop_.m_Rect, error))
            return false;
        if (w_ <= 0 || h_ <= 0)
            return Fail(error, itemPath_, "prop size must be positive");
        if (prop_.m_Rect.m_X != x_ || prop_.m_Rect.m_Y != y_ || prop_.m_Rect.m_W != w_ ||
            prop_.m_Rect.m_H != h_)
            return Fail(error, itemPath_ + ".rect", "rect must match x, y, w, h");
        if (!RectInside(prop_.m_Rect, atlas.m_Width, atlas.m_Height))
            return Fail(error, itemPath_ + ".rect", "rect is outside the atlas");
        if (prop_.m_BaseLine < 0 || prop_.m_BaseLine >= h_)
            return Fail(error, itemPath_ + ".baseLine", "baseLine must lie inside the cell");
        if (anchorX_ < 0 || anchorX_ >= w_ || anchorY_ != prop_.m_BaseLine)
            return Fail(error, itemPath_ + ".anchor", "anchor must sit on the base line");
        if (!FootprintInsideCell(prop_.m_Footprint, w_, h_))
            return Fail(error, itemPath_ + ".footprintRect", "footprint must lie inside the cell");
        if (!ReadBool(item_, "solid", itemPath_, prop_.m_Solid, error))
            return false;
        prop_.m_AnchorX = anchorX_;
        atlas.m_Props.push_back(prop_);
        ++index_;
    }
    if (atlas.m_Props.empty())
        return Fail(error, path_ + ".props", "at least one prop is required");
    return true;
}

struct TilesetTile {
    i32 m_Id = 0;
    std::string m_Asset;
    i32 m_AnchorX = 0;
    i32 m_BaseLine = 0;
    i32 m_ImageWidth = 0;
    i32 m_ImageHeight = 0;
};

struct AtlasTileset {
    u32 m_FirstGid = 1;
    i32 m_TileWidth = 16;
    i32 m_TileHeight = 16;
    i32 m_TileCount = 0;
    i32 m_Columns = 0;
    i32 m_Margin = 0;
    i32 m_Spacing = 0;
    i32 m_ImageWidth = 0;
    i32 m_ImageHeight = 0;
    std::string m_Image;
};

struct PropTileset {
    u32 m_FirstGid = 1;
    std::string m_Alignment;
    std::vector<TilesetTile> m_Tiles;
};

bool LoadAtlasTileset(const Json& json, AtlasTileset& tileset, const std::string& path,
                      std::string& error)
{
    if (!RequireObject(json, path, error))
        return false;
    if (!RejectUnknown(json,
                       {"columns", "firstgid", "image", "imageheight", "imagewidth", "margin",
                        "name", "spacing", "tilecount", "tileheight", "tilewidth", "type", "class"},
                       path, error))
        return false;
    i32 firstGid_ = 0;
    if (!ReadInt(json, "firstgid", path, firstGid_, error))
        return false;
    if (firstGid_ <= 0)
        return Fail(error, path + ".firstgid", "firstgid must be positive");
    tileset.m_FirstGid = static_cast<u32>(firstGid_);
    if (!ReadInt(json, "tilewidth", path, tileset.m_TileWidth, error))
        return false;
    if (!ReadInt(json, "tileheight", path, tileset.m_TileHeight, error))
        return false;
    if (!ReadInt(json, "tilecount", path, tileset.m_TileCount, error))
        return false;
    if (!ReadInt(json, "columns", path, tileset.m_Columns, error))
        return false;
    if (!ReadInt(json, "margin", path, tileset.m_Margin, error))
        return false;
    if (!ReadInt(json, "spacing", path, tileset.m_Spacing, error))
        return false;
    if (!ReadString(json, "image", path, tileset.m_Image, error))
        return false;
    if (!ReadInt(json, "imagewidth", path, tileset.m_ImageWidth, error))
        return false;
    if (!ReadInt(json, "imageheight", path, tileset.m_ImageHeight, error))
        return false;
    std::string name_;
    if (!ReadString(json, "name", path, name_, error))
        return false;
    if (tileset.m_TileWidth <= 0 || tileset.m_TileHeight <= 0)
        return Fail(error, path, "tile size must be positive");
    if (tileset.m_Columns <= 0 || tileset.m_TileCount <= 0)
        return Fail(error, path, "atlas tileset must have columns and tilecount");
    if (tileset.m_Margin != 0 || tileset.m_Spacing != 0)
        return Fail(error, path, "atlas tileset margin and spacing must be 0");
    return true;
}

bool LoadPropTileset(const Json& json, PropTileset& tileset, const std::string& path,
                     std::string& error)
{
    if (!RequireObject(json, path, error))
        return false;
    if (!RejectUnknown(json,
                       {"columns", "firstgid", "name", "objectalignment", "tilecount", "tileheight",
                        "tiles", "tilewidth", "type", "class"},
                       path, error))
        return false;
    i32 firstGid_ = 0;
    if (!ReadInt(json, "firstgid", path, firstGid_, error))
        return false;
    if (firstGid_ <= 0)
        return Fail(error, path + ".firstgid", "firstgid must be positive");
    tileset.m_FirstGid = static_cast<u32>(firstGid_);
    std::string name_;
    if (!ReadString(json, "name", path, name_, error))
        return false;
    if (!ReadString(json, "objectalignment", path, tileset.m_Alignment, error))
        return false;
    if (tileset.m_Alignment != "bottom")
        return Fail(error, path + ".objectalignment",
                    "prop tileset must use bottom-center alignment");
    if (!RequireField(json, "tiles", path, error) || !json.at("tiles").is_array())
        return Fail(error, path + ".tiles", "expected array");
    tileset.m_Tiles.clear();
    std::unordered_set<i32> tileIds_;
    i32 index_ = 0;
    for (const Json& tileJson_ : json.at("tiles")) {
        const std::string tilePath_ = path + ".tiles[" + std::to_string(index_) + "]";
        if (!RequireObject(tileJson_, tilePath_, error))
            return false;
        if (!RejectUnknown(tileJson_,
                           {"id", "image", "imagewidth", "imageheight", "properties", "type",
                            "class"},
                           tilePath_, error))
            return false;
        TilesetTile tile_;
        if (!ReadInt(tileJson_, "id", tilePath_, tile_.m_Id, error))
            return false;
        if (!tileIds_.insert(tile_.m_Id).second)
            return Fail(error, tilePath_ + ".id", "duplicate prop tile id");
        std::string image_;
        if (!ReadString(tileJson_, "image", tilePath_, image_, error))
            return false;
        if (!ReadInt(tileJson_, "imagewidth", tilePath_, tile_.m_ImageWidth, error))
            return false;
        if (!ReadInt(tileJson_, "imageheight", tilePath_, tile_.m_ImageHeight, error))
            return false;
        if (!RequireField(tileJson_, "properties", tilePath_, error) ||
            !tileJson_.at("properties").is_array())
            return Fail(error, tilePath_ + ".properties", "expected array");
        bool sawAsset_ = false;
        bool sawAnchor_ = false;
        bool sawBase_ = false;
        std::unordered_set<std::string> propNames_;
        i32 propIndex_ = 0;
        for (const Json& propJson_ : tileJson_.at("properties")) {
            const std::string propPath_ =
                tilePath_ + ".properties[" + std::to_string(propIndex_) + "]";
            if (!RequireObject(propJson_, propPath_, error))
                return false;
            if (!RejectUnknown(propJson_, {"name", "type", "value", "propertytype"}, propPath_,
                               error))
                return false;
            std::string propName_;
            std::string propType_;
            if (!ReadString(propJson_, "name", propPath_, propName_, error))
                return false;
            if (!propNames_.insert(propName_).second)
                return Fail(error, propPath_ + ".name", "duplicate tileset property '" + propName_ + "'");
            if (!ReadString(propJson_, "type", propPath_, propType_, error))
                return false;
            if (!RequireField(propJson_, "value", propPath_, error))
                return false;
            if (propName_ == "asset") {
                if (propType_ != "string" || !propJson_.at("value").is_string())
                    return Fail(error, propPath_ + ".value", "asset must be a string");
                tile_.m_Asset = propJson_.at("value").get<std::string>();
                if (tile_.m_Asset.empty())
                    return Fail(error, propPath_ + ".value", "asset must not be empty");
                sawAsset_ = true;
            } else if (propName_ == "anchorX") {
                if (propType_ != "int" || !propJson_.at("value").is_number_integer())
                    return Fail(error, propPath_ + ".value", "anchorX must be an int");
                tile_.m_AnchorX = propJson_.at("value").get<i32>();
                sawAnchor_ = true;
            } else if (propName_ == "baseLine") {
                if (propType_ != "int" || !propJson_.at("value").is_number_integer())
                    return Fail(error, propPath_ + ".value", "baseLine must be an int");
                tile_.m_BaseLine = propJson_.at("value").get<i32>();
                sawBase_ = true;
            } else {
                return Fail(error, propPath_ + ".name", "unknown field '" + propName_ + "'");
            }
            ++propIndex_;
        }
        if (!sawAsset_ || !sawAnchor_ || !sawBase_)
            return Fail(error, tilePath_ + ".properties",
                        "prop tile must name asset, anchorX and baseLine");
        tileset.m_Tiles.push_back(tile_);
        ++index_;
    }
    if (tileset.m_Tiles.empty())
        return Fail(error, path + ".tiles", "prop tileset must list tiles");
    return true;
}

bool AtlasCellFromGid(const AtlasTileset& tileset, u32 gid, TerrainRect& cell, const std::string& path,
                      std::string& error)
{
    if (gid < tileset.m_FirstGid ||
        gid >= tileset.m_FirstGid + static_cast<u32>(tileset.m_TileCount))
        return Fail(error, path, "unresolved tile reference " + std::to_string(gid));
    const u32 local_ = gid - tileset.m_FirstGid;
    const i32 column_ = static_cast<i32>(local_ % static_cast<u32>(tileset.m_Columns));
    const i32 row_ = static_cast<i32>(local_ / static_cast<u32>(tileset.m_Columns));
    cell.m_X = tileset.m_Margin + column_ * (tileset.m_TileWidth + tileset.m_Spacing);
    cell.m_Y = tileset.m_Margin + row_ * (tileset.m_TileHeight + tileset.m_Spacing);
    cell.m_W = tileset.m_TileWidth;
    cell.m_H = tileset.m_TileHeight;
    if (!RectInside(cell, tileset.m_ImageWidth, tileset.m_ImageHeight))
        return Fail(error, path, "unresolved tile reference " + std::to_string(gid));
    return true;
}

bool LoadTileLayer(const Json& layer, const AtlasTileset& tileset, const TerrainAtlas& atlas,
                   bool overlay, i32 mapW, i32 mapH, std::vector<TerrainTile>& out,
                   const std::string& path, std::string& error)
{
    if (!RequireObject(layer, path, error))
        return false;
    if (!RejectUnknown(layer,
                       {"data", "height", "id", "name", "opacity", "type", "visible", "width", "x",
                        "y", "offsetx", "offsety", "properties", "class"},
                       path, error))
        return false;
    std::string type_;
    std::string name_;
    if (!ReadString(layer, "type", path, type_, error))
        return false;
    if (type_ != "tilelayer")
        return Fail(error, path + ".type", "expected tilelayer");
    if (!ReadString(layer, "name", path, name_, error))
        return false;
    if (!ValidateLayerChrome(layer, path, false, error))
        return false;
    i32 width_ = 0;
    i32 height_ = 0;
    if (!ReadInt(layer, "width", path, width_, error))
        return false;
    if (!ReadInt(layer, "height", path, height_, error))
        return false;
    if (width_ != mapW || height_ != mapH)
        return Fail(error, path, "layer size must match the map");
    if (layer.contains("encoding") || layer.contains("compression") || layer.contains("chunks"))
        return Fail(error, path, "compressed or infinite tile data is not supported");
    if (!RequireField(layer, "data", path, error) || !layer.at("data").is_array())
        return Fail(error, path + ".data", "expected array");
    const Json& data_ = layer.at("data");
    const usize expected_ = static_cast<usize>(mapW) * static_cast<usize>(mapH);
    if (data_.size() != expected_)
        return Fail(error, path + ".data", "tile count must equal width times height");
    out.clear();
    out.resize(expected_);
    for (usize i_ = 0; i_ < expected_; ++i_) {
        const std::string cellPath_ = path + ".data[" + std::to_string(i_) + "]";
        u32 raw_ = 0;
        if (!ReadGidValue(data_.at(i_), raw_, cellPath_, error))
            return false;
        TerrainTile tile_;
        u32 gid_ = 0;
        if (!DecodeGid(raw_, gid_, tile_.m_FlipX, tile_.m_FlipY, cellPath_, error))
            return false;
        tile_.m_Gid = gid_;
        if (gid_ == 0) {
            if (!overlay)
                return Fail(error, cellPath_, "floor tile must not be empty");
            out[i_] = tile_;
            continue;
        }
        if (!AtlasCellFromGid(tileset, gid_, tile_.m_Atlas, cellPath_, error))
            return false;
        if (overlay) {
            if (!atlas.OverlayContains(tile_.m_Atlas))
                return Fail(error, cellPath_,
                            "unresolved tile reference " + std::to_string(gid_));
        } else if (atlas.FindGroundByRect(tile_.m_Atlas) == nullptr) {
            return Fail(error, cellPath_, "unresolved tile reference " + std::to_string(gid_));
        }
        out[i_] = tile_;
    }
    return true;
}

const TilesetTile* FindPropTile(const PropTileset& tileset, u32 gid)
{
    if (gid < tileset.m_FirstGid)
        return nullptr;
    const i32 local_ = static_cast<i32>(gid - tileset.m_FirstGid);
    for (const TilesetTile& tile_ : tileset.m_Tiles) {
        if (tile_.m_Id == local_)
            return &tile_;
    }
    return nullptr;
}

bool LoadPropLayer(const Json& layer, const PropTileset& tileset, const TerrainAtlas& atlas,
                   TerrainMap& map, const std::string& path, std::string& error)
{
    if (!RequireObject(layer, path, error))
        return false;
    if (!RejectUnknown(layer,
                       {"draworder", "id", "name", "objects", "opacity", "type", "visible",
                        "offsetx", "offsety", "properties", "class"},
                       path, error))
        return false;
    std::string type_;
    if (!ReadString(layer, "type", path, type_, error))
        return false;
    if (type_ != "objectgroup")
        return Fail(error, path + ".type", "expected objectgroup");
    if (!ValidateLayerChrome(layer, path, false, error))
        return false;
    if (!RequireField(layer, "objects", path, error) || !layer.at("objects").is_array())
        return Fail(error, path + ".objects", "expected array");
    map.m_Props.clear();
    i32 index_ = 0;
    for (const Json& object_ : layer.at("objects")) {
        const std::string objectPath_ = path + ".objects[" + std::to_string(index_) + "]";
        if (!RequireObject(object_, objectPath_, error))
            return false;
        if (!RejectUnknown(object_,
                           {"gid", "height", "id", "name", "properties", "rotation", "type",
                            "visible", "width", "x", "y", "class"},
                           objectPath_, error))
            return false;
        TerrainProp prop_;
        if (!ReadInt(object_, "id", objectPath_, prop_.m_ObjectId, error))
            return false;
        std::string name_;
        if (!ReadString(object_, "name", objectPath_, name_, error))
            return false;
        f32 rotation_ = 0.0f;
        if (!ReadNumber(object_, "rotation", objectPath_, rotation_, error))
            return false;
        if (rotation_ != 0.0f)
            return Fail(error, objectPath_ + ".rotation", "rotation is not allowed");
        bool visible_ = true;
        if (!ReadBool(object_, "visible", objectPath_, visible_, error, false))
            return false;
        if (!visible_)
            return Fail(error, objectPath_ + ".visible", "prop must be visible");
        if (!RequireField(object_, "gid", objectPath_, error))
            return Fail(error, objectPath_ + ".gid", "missing 'gid'");
        u32 raw_ = 0;
        if (!ReadGidValue(object_.at("gid"), raw_, objectPath_ + ".gid", error))
            return false;
        u32 gid_ = 0;
        if (!DecodeGid(raw_, gid_, prop_.m_FlipX, prop_.m_FlipY, objectPath_ + ".gid", error))
            return false;
        if (prop_.m_FlipY)
            return Fail(error, objectPath_ + ".gid", "vertical flip is not allowed on props");
        const TilesetTile* tile_ = FindPropTile(tileset, gid_);
        if (tile_ == nullptr)
            return Fail(error, objectPath_ + ".gid",
                        "unresolved prop reference " + std::to_string(gid_));
        const TerrainPropDef* def_ = atlas.FindProp(tile_->m_Asset);
        if (def_ == nullptr)
            return Fail(error, objectPath_ + ".gid",
                        "unknown prop '" + tile_->m_Asset + "'");
        if (name_ != def_->m_Id)
            return Fail(error, objectPath_ + ".name",
                        "prop name must match asset '" + def_->m_Id + "'");
        if (tile_->m_BaseLine != def_->m_BaseLine)
            return Fail(error, objectPath_ + ".gid",
                        "tileset baseLine does not match prop regions");
        if (tile_->m_AnchorX != def_->m_AnchorX)
            return Fail(error, objectPath_ + ".gid",
                        "tileset anchorX does not match prop regions");
        if (tile_->m_ImageWidth != def_->m_Rect.m_W || tile_->m_ImageHeight != def_->m_Rect.m_H)
            return Fail(error, objectPath_ + ".gid",
                        "prop image size does not match atlas region");
        if (!ReadNumber(object_, "x", objectPath_, prop_.m_TiledX, error))
            return false;
        if (!ReadNumber(object_, "y", objectPath_, prop_.m_TiledY, error))
            return false;
        if (!ReadNumber(object_, "width", objectPath_, prop_.m_Width, error))
            return false;
        if (!ReadNumber(object_, "height", objectPath_, prop_.m_Height, error))
            return false;
        if (prop_.m_Width != static_cast<f32>(def_->m_Rect.m_W) ||
            prop_.m_Height != static_cast<f32>(def_->m_Rect.m_H))
            return Fail(error, objectPath_, "prop size must match the atlas region");
        // Bottom-center: Tiled x is the horizontal center, y is the bottom edge.
        prop_.m_Left = prop_.m_TiledX - prop_.m_Width * 0.5f;
        prop_.m_Top = prop_.m_TiledY - prop_.m_Height;
        prop_.m_BaseLine = PropWorldBaseLine(prop_, *def_);
        if (prop_.m_BaseLine != TiledBottomToBaseLine(prop_.m_TiledY) &&
            def_->m_BaseLine == def_->m_Rect.m_H - 1)
            return Fail(error, objectPath_ + ".y", "base line must equal Tiled y-1");
        prop_.m_Asset = def_->m_Id;
        prop_.m_Atlas = def_->m_Rect;
        prop_.m_Footprint = def_->m_Footprint;
        prop_.m_Solid = def_->m_Solid;
        if (object_.contains("properties")) {
            if (!object_.at("properties").is_array())
                return Fail(error, objectPath_ + ".properties", "expected array");
            i32 propIndex_ = 0;
            bool sawSortY_ = false;
            for (const Json& custom_ : object_.at("properties")) {
                const std::string customPath_ =
                    objectPath_ + ".properties[" + std::to_string(propIndex_) + "]";
                if (!RequireObject(custom_, customPath_, error))
                    return false;
                if (!RejectUnknown(custom_, {"name", "type", "value", "propertytype"}, customPath_,
                                   error))
                    return false;
                std::string customName_;
                if (!ReadString(custom_, "name", customPath_, customName_, error))
                    return false;
                if (customName_ != "sortY")
                    return Fail(error, customPath_ + ".name",
                                "unknown field '" + customName_ + "'");
                if (sawSortY_)
                    return Fail(error, customPath_ + ".name", "duplicate sortY property");
                if (!RequireField(custom_, "value", customPath_, error))
                    return false;
                i32 sortY_ = 0;
                if (!ReadInt(custom_, "value", customPath_, sortY_, error))
                    return false;
                if (static_cast<f32>(sortY_) != prop_.m_BaseLine)
                    return Fail(error, customPath_ + ".value",
                                "sortY must equal the prop base line");
                sawSortY_ = true;
                ++propIndex_;
            }
        }
        map.m_Props.push_back(prop_);
        ++index_;
    }
    return true;
}

bool LoadCollisionLayer(const Json& layer, const TerrainMap& map, TerrainMap& out,
                        const std::string& path, std::string& error)
{
    if (!RequireObject(layer, path, error))
        return false;
    if (!RejectUnknown(layer,
                       {"draworder", "id", "name", "objects", "opacity", "type", "visible",
                        "offsetx", "offsety", "properties", "class"},
                       path, error))
        return false;
    std::string type_;
    if (!ReadString(layer, "type", path, type_, error))
        return false;
    if (type_ != "objectgroup")
        return Fail(error, path + ".type", "expected objectgroup");
    if (!ValidateLayerChrome(layer, path, true, error))
        return false;
    if (!RequireField(layer, "objects", path, error) || !layer.at("objects").is_array())
        return Fail(error, path + ".objects", "expected array");
    out.m_CollisionCandidates.clear();
    std::unordered_map<i32, const TerrainProp*> propsById_;
    std::unordered_set<i32> usedPropIds_;
    for (const TerrainProp& prop_ : map.m_Props)
        propsById_.emplace(prop_.m_ObjectId, &prop_);
    i32 index_ = 0;
    for (const Json& object_ : layer.at("objects")) {
        const std::string objectPath_ = path + ".objects[" + std::to_string(index_) + "]";
        if (!RequireObject(object_, objectPath_, error))
            return false;
        if (!RejectUnknown(object_,
                           {"height", "id", "name", "properties", "rotation", "type", "visible",
                            "width", "x", "y", "class"},
                           objectPath_, error))
            return false;
        TerrainCollision collision_;
        if (!ReadInt(object_, "id", objectPath_, collision_.m_ObjectId, error))
            return false;
        if (!ReadString(object_, "name", objectPath_, collision_.m_Name, error))
            return false;
        f32 rotation_ = 0.0f;
        if (!ReadNumber(object_, "rotation", objectPath_, rotation_, error))
            return false;
        if (rotation_ != 0.0f)
            return Fail(error, objectPath_ + ".rotation", "rotation is not allowed");
        if (!ReadNumber(object_, "x", objectPath_, collision_.m_X, error))
            return false;
        if (!ReadNumber(object_, "y", objectPath_, collision_.m_Y, error))
            return false;
        if (!ReadNumber(object_, "width", objectPath_, collision_.m_W, error))
            return false;
        if (!ReadNumber(object_, "height", objectPath_, collision_.m_H, error))
            return false;
        if (collision_.m_W <= 0.0f || collision_.m_H <= 0.0f)
            return Fail(error, objectPath_, "collision size must be positive");
        if (!RequireField(object_, "properties", objectPath_, error) ||
            !object_.at("properties").is_array())
            return Fail(error, objectPath_ + ".properties", "expected array");
        bool sawProp_ = false;
        i32 propIndex_ = 0;
        for (const Json& custom_ : object_.at("properties")) {
            const std::string customPath_ =
                objectPath_ + ".properties[" + std::to_string(propIndex_) + "]";
            if (!RequireObject(custom_, customPath_, error))
                return false;
            if (!RejectUnknown(custom_, {"name", "type", "value", "propertytype"}, customPath_,
                               error))
                return false;
            std::string customName_;
            std::string customType_;
            if (!ReadString(custom_, "name", customPath_, customName_, error))
                return false;
            if (!ReadString(custom_, "type", customPath_, customType_, error))
                return false;
            if (customName_ != "propObjectId")
                return Fail(error, customPath_ + ".name", "unknown field '" + customName_ + "'");
            if (sawProp_)
                return Fail(error, customPath_ + ".name", "duplicate propObjectId property");
            if (!RequireField(custom_, "value", customPath_, error))
                return false;
            if (customType_ != "object" || !custom_.at("value").is_number_integer())
                return Fail(error, customPath_ + ".value", "propObjectId must be an object id");
            if (!ReadInt(custom_, "value", customPath_, collision_.m_PropObjectId, error))
                return false;
            sawProp_ = true;
            ++propIndex_;
        }
        if (!sawProp_)
            return Fail(error, objectPath_ + ".properties", "missing propObjectId");
        if (!usedPropIds_.insert(collision_.m_PropObjectId).second)
            return Fail(error, objectPath_,
                        "duplicate collision propObjectId " +
                            std::to_string(collision_.m_PropObjectId));
        const auto propIt_ = propsById_.find(collision_.m_PropObjectId);
        if (propIt_ == propsById_.end())
            return Fail(error, objectPath_,
                        "unresolved prop reference " + std::to_string(collision_.m_PropObjectId));
        const TerrainProp& prop_ = *propIt_->second;
        const i32 footX_ = prop_.m_FlipX ? (prop_.m_Footprint.m_W > 0
                                                ? static_cast<i32>(prop_.m_Width) -
                                                      prop_.m_Footprint.m_X - prop_.m_Footprint.m_W
                                                : 0)
                                         : prop_.m_Footprint.m_X;
        const f32 expectX_ = prop_.m_Left + static_cast<f32>(footX_);
        const f32 expectY_ = prop_.m_Top + static_cast<f32>(prop_.m_Footprint.m_Y);
        const f32 expectW_ = static_cast<f32>(prop_.m_Footprint.m_W);
        const f32 expectH_ = static_cast<f32>(prop_.m_Footprint.m_H);
        if (collision_.m_X != expectX_ || collision_.m_Y != expectY_ || collision_.m_W != expectW_ ||
            collision_.m_H != expectH_)
            return Fail(error, objectPath_, "collision rectangle must match the prop footprint");
        out.m_CollisionCandidates.push_back(collision_);
        ++index_;
    }
    return true;
}

bool LoadMapJson(const Json& root, const TerrainAtlas& atlas, const std::filesystem::path& mapDir,
                 TerrainMap& map, std::string& error)
{
    const std::string path_ = "map";
    if (!RequireObject(root, path_, error))
        return false;
    if (!RejectUnknown(root,
                       {"height", "infinite", "layers", "nextlayerid", "nextobjectid", "orientation",
                        "properties", "renderorder", "tiledversion", "tileheight", "tilesets",
                        "tilewidth", "type", "version", "width", "class", "backgroundcolor"},
                       path_, error))
        return false;
    if (!ValidateMapProperties(root, error))
        return false;
    std::string orientation_;
    if (!ReadString(root, "orientation", path_, orientation_, error))
        return false;
    if (orientation_ != "orthogonal")
        return Fail(error, path_ + ".orientation", "map must be orthogonal");
    bool infinite_ = false;
    if (!ReadBool(root, "infinite", path_, infinite_, error))
        return false;
    if (infinite_)
        return Fail(error, path_ + ".infinite", "infinite maps are not supported");
    if (!ReadInt(root, "width", path_, map.m_Width, error))
        return false;
    if (!ReadInt(root, "height", path_, map.m_Height, error))
        return false;
    if (!ReadInt(root, "tilewidth", path_, map.m_TileWidth, error))
        return false;
    if (!ReadInt(root, "tileheight", path_, map.m_TileHeight, error))
        return false;
    if (map.m_Width <= 0 || map.m_Height <= 0)
        return Fail(error, path_, "map size must be positive");
    if (map.m_TileWidth != atlas.m_Grid || map.m_TileHeight != atlas.m_Grid)
        return Fail(error, path_, "tile size must match the atlas grid");

    if (!RequireField(root, "tilesets", path_, error) || !root.at("tilesets").is_array())
        return Fail(error, path_ + ".tilesets", "expected array");
    if (root.at("tilesets").size() != 2)
        return Fail(error, path_ + ".tilesets", "expected an atlas tileset and a prop tileset");

    AtlasTileset atlasSet_;
    PropTileset propSet_;
    if (!LoadAtlasTileset(root.at("tilesets").at(0), atlasSet_, path_ + ".tilesets[0]", error))
        return false;
    if (!LoadPropTileset(root.at("tilesets").at(1), propSet_, path_ + ".tilesets[1]", error))
        return false;
    if (atlasSet_.m_TileWidth != atlas.m_Grid || atlasSet_.m_TileHeight != atlas.m_Grid)
        return Fail(error, path_ + ".tilesets[0]", "atlas tileset tile size must match the grid");
    if (atlasSet_.m_ImageWidth != atlas.m_Width || atlasSet_.m_ImageHeight != atlas.m_Height)
        return Fail(error, path_ + ".tilesets[0]", "atlas tileset image size must match regions");
    const std::filesystem::path atlasPath_ = ResolvePath(mapDir / atlasSet_.m_Image);
    if (atlas.m_ResolvedImage.empty() || atlasPath_ != std::filesystem::path(atlas.m_ResolvedImage))
        return Fail(error, path_ + ".tilesets[0].image",
                    "atlas image must match prop regions atlas");
    map.m_AtlasImage = atlas.m_Image;

    i32 pngW_ = 0;
    i32 pngH_ = 0;
    if (!ReadPngSize(atlasPath_, pngW_, pngH_, error))
        return false;
    if (pngW_ != atlas.m_Width || pngH_ != atlas.m_Height)
        return Fail(error, atlasPath_.string(), "atlas PNG size must match prop regions");

    for (const TilesetTile& tile_ : propSet_.m_Tiles) {
        if (atlas.FindProp(tile_.m_Asset) == nullptr)
            return Fail(error, path_ + ".tilesets[1]", "unknown prop '" + tile_.m_Asset + "'");
    }

    if (!RequireField(root, "layers", path_, error) || !root.at("layers").is_array())
        return Fail(error, path_ + ".layers", "expected array");
    bool sawFloor_ = false;
    bool sawOverlays_ = false;
    bool sawProps_ = false;
    bool sawCollision_ = false;
    i32 layerIndex_ = 0;
    Json floorJson_;
    Json overlayJson_;
    Json propJson_;
    Json collisionJson_;
    for (const Json& layer_ : root.at("layers")) {
        const std::string layerPath_ = path_ + ".layers[" + std::to_string(layerIndex_) + "]";
        if (!RequireObject(layer_, layerPath_, error))
            return false;
        std::string name_;
        if (!ReadString(layer_, "name", layerPath_, name_, error))
            return false;
        if (name_ == "Floor") {
            if (sawFloor_)
                return Fail(error, layerPath_, "duplicate layer 'Floor'");
            floorJson_ = layer_;
            sawFloor_ = true;
        } else if (name_ == "Overlays") {
            if (sawOverlays_)
                return Fail(error, layerPath_, "duplicate layer 'Overlays'");
            overlayJson_ = layer_;
            sawOverlays_ = true;
        } else if (name_ == "Props_Y_Sort") {
            if (sawProps_)
                return Fail(error, layerPath_, "duplicate layer 'Props_Y_Sort'");
            propJson_ = layer_;
            sawProps_ = true;
        } else if (name_ == "Collision_CANDIDATE_NOT_APPROVED") {
            if (sawCollision_)
                return Fail(error, layerPath_,
                            "duplicate layer 'Collision_CANDIDATE_NOT_APPROVED'");
            collisionJson_ = layer_;
            sawCollision_ = true;
        } else {
            return Fail(error, layerPath_ + ".name", "unknown layer '" + name_ + "'");
        }
        ++layerIndex_;
    }
    if (!sawFloor_)
        return Fail(error, path_ + ".layers", "missing layer 'Floor'");
    if (!sawOverlays_)
        return Fail(error, path_ + ".layers", "missing layer 'Overlays'");
    if (!sawProps_)
        return Fail(error, path_ + ".layers", "missing layer 'Props_Y_Sort'");
    if (!sawCollision_)
        return Fail(error, path_ + ".layers",
                    "missing layer 'Collision_CANDIDATE_NOT_APPROVED'");

    if (!LoadTileLayer(floorJson_, atlasSet_, atlas, false, map.m_Width, map.m_Height, map.m_Floor,
                       path_ + ".layers.Floor", error))
        return false;
    if (!LoadTileLayer(overlayJson_, atlasSet_, atlas, true, map.m_Width, map.m_Height,
                       map.m_Overlays, path_ + ".layers.Overlays", error))
        return false;
    if (!LoadPropLayer(propJson_, propSet_, atlas, map, path_ + ".layers.Props_Y_Sort", error))
        return false;
    if (!LoadCollisionLayer(collisionJson_, map, map, path_ + ".layers.Collision_CANDIDATE_NOT_APPROVED",
                            error))
        return false;
    return true;
}

} // namespace

bool LoadTerrainAtlas(const std::filesystem::path& path, TerrainAtlas& atlas, std::string& error)
{
    atlas = {};
    try {
        Json root_;
        if (!ParseFile(path, root_, error))
            return false;
        if (!LoadAtlasRegions(root_, atlas, error))
            return false;
        if (!SafeAssetPath(atlas.m_Image, path.string() + ".atlas", error))
            return false;
        const std::filesystem::path imagePath_ = ResolvePath(path.parent_path() / atlas.m_Image);
        i32 width_ = 0;
        i32 height_ = 0;
        if (!ReadPngSize(imagePath_, width_, height_, error))
            return false;
        if (width_ != atlas.m_Width || height_ != atlas.m_Height)
            return Fail(error, imagePath_.string(), "atlas PNG size must match size");
        atlas.m_ResolvedImage = imagePath_.generic_string();
        return true;
    } catch (const Json::exception& ex_) {
        return Fail(error, path.string(), std::string("JSON error: ") + ex_.what());
    }
}

bool LoadTerrainMap(const std::filesystem::path& path, const TerrainAtlas& atlas, TerrainMap& map,
                    std::string& error)
{
    map = {};
    try {
        Json root_;
        if (!ParseFile(path, root_, error))
            return false;
        return LoadMapJson(root_, atlas, path.parent_path(), map, error);
    } catch (const Json::exception& ex_) {
        return Fail(error, path.string(), std::string("JSON error: ") + ex_.what());
    }
}

} // namespace Rn
