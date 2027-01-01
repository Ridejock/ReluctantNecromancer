#include "PlayerSpriteData.h"

#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <sstream>
#include <string_view>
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

bool ReadNumber(const Json& object, const char* key, const std::string& path, f32& out,
                std::string& error)
{
    if (!RequireField(object, key, path, error))
        return false;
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
             std::string& error)
{
    if (!RequireField(object, key, path, error))
        return false;
    if (!object.at(key).is_number_integer())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be an integer");
    const i64 value_ = object.at(key).get<i64>();
    if (value_ < static_cast<i64>(std::numeric_limits<i32>::min()) ||
        value_ > static_cast<i64>(std::numeric_limits<i32>::max()))
        return Fail(error, path + "." + key, std::string("'") + key + "' is out of 32-bit range");
    out = static_cast<i32>(value_);
    return true;
}

bool ReadString(const Json& object, const char* key, const std::string& path, std::string& out,
                std::string& error)
{
    if (!RequireField(object, key, path, error))
        return false;
    if (!object.at(key).is_string())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be a string");
    out = object.at(key).get<std::string>();
    if (out.empty())
        return Fail(error, path + "." + key, "must not be empty");
    return true;
}

bool ReadPngSize(const std::filesystem::path& path, i32& width, i32& height, std::string& error)
{
    std::ifstream in_(path, std::ios::binary);
    if (!in_)
        return Fail(error, path.string(), "unresolved sprite reference");
    unsigned char header_[24]{};
    in_.read(reinterpret_cast<char*>(header_), 24);
    if (in_.gcount() != 24)
        return Fail(error, path.string(), "sprite is not a PNG");
    const unsigned char sig_[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    for (int i_ = 0; i_ < 8; ++i_) {
        if (header_[i_] != sig_[i_])
            return Fail(error, path.string(), "sprite is not a PNG");
    }
    width = (static_cast<i32>(header_[16]) << 24) | (static_cast<i32>(header_[17]) << 16) |
            (static_cast<i32>(header_[18]) << 8) | static_cast<i32>(header_[19]);
    height = (static_cast<i32>(header_[20]) << 24) | (static_cast<i32>(header_[21]) << 16) |
             (static_cast<i32>(header_[22]) << 8) | static_cast<i32>(header_[23]);
    if (width <= 0 || height <= 0)
        return Fail(error, path.string(), "sprite has an invalid size");
    return true;
}

bool RequireSprite(const std::filesystem::path& assetRoot, const std::string& relative,
                   i32 expectW, i32 expectH, const std::string& path, std::string& error)
{
    const std::filesystem::path file_ = assetRoot / relative;
    if (!std::filesystem::exists(file_))
        return Fail(error, path, "unresolved sprite reference '" + relative + "'");
    i32 width_ = 0;
    i32 height_ = 0;
    if (!ReadPngSize(file_, width_, height_, error))
        return false;
    if (width_ != expectW || height_ != expectH)
        return Fail(error, path, "sprite size must be " + std::to_string(expectW) + "x" +
                                     std::to_string(expectH));
    return true;
}

bool ReadPalm(const Json& object, const char* key, const std::string& path, SpritePoint& out,
              i32 cellW, i32 cellH, std::string& error)
{
    if (!RequireField(object, key, path, error) ||
        !RequireObject(object.at(key), path + "." + key, error))
        return false;
    const Json& palm_ = object.at(key);
    const std::string palmPath_ = path + "." + key;
    if (!RejectUnknown(palm_, {"x", "y"}, palmPath_, error))
        return false;
    if (!ReadInt(palm_, "x", palmPath_, out.m_X, error))
        return false;
    if (!ReadInt(palm_, "y", palmPath_, out.m_Y, error))
        return false;
    if (out.m_X < 0 || out.m_X >= cellW || out.m_Y < 0 || out.m_Y >= cellH)
        return Fail(error, palmPath_, "must lie inside the cell");
    return true;
}

} // namespace

bool LoadPlayerSprite(const std::filesystem::path& path, const std::filesystem::path& assetRoot,
                      PlayerSpriteDef& def, std::string& error)
{
    def = {};
    Json root_;
    if (!ParseFile(path, root_, error))
        return false;
    if (!RequireObject(root_, "playerSprite", error))
        return false;
    if (!RejectUnknown(root_,
                       {"idle", "walk", "cast", "cellWidth", "cellHeight", "anchorX", "anchorY",
                        "scale", "walkPixelsPerFrame", "castFps", "palm"},
                       "playerSprite", error))
        return false;
    if (!ReadString(root_, "idle", "playerSprite", def.m_Idle, error))
        return false;
    if (!ReadString(root_, "walk", "playerSprite", def.m_Walk, error))
        return false;
    if (!ReadString(root_, "cast", "playerSprite", def.m_Cast, error))
        return false;
    if (!ReadInt(root_, "cellWidth", "playerSprite", def.m_CellWidth, error))
        return false;
    if (!ReadInt(root_, "cellHeight", "playerSprite", def.m_CellHeight, error))
        return false;
    if (!ReadInt(root_, "anchorX", "playerSprite", def.m_AnchorX, error))
        return false;
    if (!ReadInt(root_, "anchorY", "playerSprite", def.m_AnchorY, error))
        return false;
    if (!ReadInt(root_, "scale", "playerSprite", def.m_Scale, error))
        return false;
    if (!ReadNumber(root_, "walkPixelsPerFrame", "playerSprite", def.m_WalkPixelsPerFrame, error))
        return false;
    if (!ReadNumber(root_, "castFps", "playerSprite", def.m_CastFps, error))
        return false;
    if (def.m_CellWidth <= 0 || def.m_CellHeight <= 0)
        return Fail(error, "playerSprite.cellWidth", "cell size must be positive");
    if (def.m_AnchorX < 0 || def.m_AnchorX >= def.m_CellWidth)
        return Fail(error, "playerSprite.anchorX", "must lie inside the cell");
    if (def.m_AnchorY < 0 || def.m_AnchorY >= def.m_CellHeight)
        return Fail(error, "playerSprite.anchorY", "must lie inside the cell");
    if (def.m_Scale < 1 || def.m_Scale > 8)
        return Fail(error, "playerSprite.scale", "must be an integer from 1 to 8");
    if (!(def.m_WalkPixelsPerFrame > 0.0f))
        return Fail(error, "playerSprite.walkPixelsPerFrame", "must be positive");
    if (!(def.m_CastFps > 0.0f))
        return Fail(error, "playerSprite.castFps", "must be positive");
    if (!RequireField(root_, "palm", "playerSprite", error) ||
        !RequireObject(root_.at("palm"), "playerSprite.palm", error))
        return false;
    const Json& palm_ = root_.at("palm");
    if (!RejectUnknown(palm_, {"south", "east", "north", "west"}, "playerSprite.palm", error))
        return false;
    if (!ReadPalm(palm_, "south", "playerSprite.palm", def.m_PalmSouth, def.m_CellWidth,
                  def.m_CellHeight, error))
        return false;
    if (!ReadPalm(palm_, "east", "playerSprite.palm", def.m_PalmEast, def.m_CellWidth,
                  def.m_CellHeight, error))
        return false;
    if (!ReadPalm(palm_, "north", "playerSprite.palm", def.m_PalmNorth, def.m_CellWidth,
                  def.m_CellHeight, error))
        return false;
    if (!ReadPalm(palm_, "west", "playerSprite.palm", def.m_PalmWest, def.m_CellWidth,
                  def.m_CellHeight, error))
        return false;
    if (def.m_PalmWest.m_X != (def.m_CellWidth - 1) - def.m_PalmEast.m_X)
        return Fail(error, "playerSprite.palm.west.x", "must equal cellWidth-1 minus east.x");
    if (def.m_PalmWest.m_Y != def.m_PalmEast.m_Y)
        return Fail(error, "playerSprite.palm.west.y", "must match east.y");
    if (!RequireSprite(assetRoot, def.m_Idle, def.m_CellWidth * 3, def.m_CellHeight,
                       "playerSprite.idle", error))
        return false;
    if (!RequireSprite(assetRoot, def.m_Walk, def.m_CellWidth * 4, def.m_CellHeight * 3,
                       "playerSprite.walk", error))
        return false;
    if (!RequireSprite(assetRoot, def.m_Cast, def.m_CellWidth * 3, def.m_CellHeight * 3,
                       "playerSprite.cast", error))
        return false;
    return true;
}

} // namespace Rn
