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

bool SafeAssetPath(const std::string& relative, const std::string& path, std::string& error)
{
    const std::filesystem::path parsed_(relative);
    if (parsed_.empty() || parsed_.is_absolute())
        return Fail(error, path, "sprite path must be relative to the asset root");
    for (const std::filesystem::path& part_ : parsed_) {
        if (part_ == "..")
            return Fail(error, path, "sprite path must stay inside the asset root");
    }
    return true;
}

bool RequireSprite(const std::filesystem::path& assetRoot, const std::string& relative,
                   i32 expectW, i32 expectH, const std::string& path, std::string& error)
{
    if (!SafeAssetPath(relative, path, error))
        return false;
    const std::filesystem::path file_ = assetRoot / relative;
    std::error_code ec_;
    const std::filesystem::path root_ = std::filesystem::weakly_canonical(assetRoot, ec_);
    const std::filesystem::path resolved_ = std::filesystem::weakly_canonical(file_, ec_);
    const std::string rootText_ = root_.generic_string();
    const std::string resolvedText_ = resolved_.generic_string();
    if (resolvedText_.size() < rootText_.size() ||
        resolvedText_.compare(0, rootText_.size(), rootText_) != 0 ||
        (resolvedText_.size() > rootText_.size() && resolvedText_[rootText_.size()] != '/'))
        return Fail(error, path, "sprite path must stay inside the asset root");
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

bool ReadBool(const Json& object, const char* key, const std::string& path, bool& out,
              std::string& error)
{
    if (!RequireField(object, key, path, error))
        return false;
    if (!object.at(key).is_boolean())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be a boolean");
    out = object.at(key).get<bool>();
    return true;
}

bool ReadColor(const Json& object, const char* key, const std::string& path, SpriteColor& out,
               std::string& error)
{
    if (!RequireField(object, key, path, error) ||
        !RequireObject(object.at(key), path + "." + key, error))
        return false;
    const Json& color_ = object.at(key);
    const std::string colorPath_ = path + "." + key;
    if (!RejectUnknown(color_, {"r", "g", "b", "a"}, colorPath_, error))
        return false;
    if (!ReadNumber(color_, "r", colorPath_, out.m_R, error))
        return false;
    if (!ReadNumber(color_, "g", colorPath_, out.m_G, error))
        return false;
    if (!ReadNumber(color_, "b", colorPath_, out.m_B, error))
        return false;
    if (!ReadNumber(color_, "a", colorPath_, out.m_A, error))
        return false;
    if (out.m_R < 0.0f || out.m_R > 1.0f || out.m_G < 0.0f || out.m_G > 1.0f || out.m_B < 0.0f ||
        out.m_B > 1.0f || out.m_A < 0.0f || out.m_A > 1.0f)
        return Fail(error, colorPath_, "channels must be between 0 and 1");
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
                       {"idle", "walk", "cast", "hit", "death", "cellWidth", "cellHeight", "anchorX", "anchorY",
                        "scale", "characterHeight", "healthBarPad", "walkFrames", "walkPixelsPerFrame",
                        "castFps", "boltDrawDecay", "muzzleOffsetPx", "muzzleRadius", "palm", "marker"},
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
    if (!ReadInt(root_, "characterHeight", "playerSprite", def.m_CharacterHeight, error))
        return false;
    if (!ReadInt(root_, "healthBarPad", "playerSprite", def.m_HealthBarPad, error))
        return false;
    if (!ReadInt(root_, "walkFrames", "playerSprite", def.m_WalkFrames, error))
        return false;
    if (!ReadNumber(root_, "walkPixelsPerFrame", "playerSprite", def.m_WalkPixelsPerFrame, error))
        return false;
    if (!ReadNumber(root_, "castFps", "playerSprite", def.m_CastFps, error))
        return false;
    if (!ReadNumber(root_, "boltDrawDecay", "playerSprite", def.m_BoltDrawDecay, error))
        return false;
    if (!ReadNumber(root_, "muzzleOffsetPx", "playerSprite", def.m_MuzzleOffsetPx, error))
        return false;
    if (!ReadNumber(root_, "muzzleRadius", "playerSprite", def.m_MuzzleRadius, error))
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
    if (def.m_CharacterHeight <= 0)
        return Fail(error, "playerSprite.characterHeight", "must be positive");
    if (def.m_HealthBarPad < 0)
        return Fail(error, "playerSprite.healthBarPad", "must not be negative");
    if (def.m_WalkFrames < 1 || def.m_WalkFrames > 16)
        return Fail(error, "playerSprite.walkFrames", "must be an integer from 1 to 16");
    if (!(def.m_BoltDrawDecay > 0.0f) || def.m_BoltDrawDecay >= 1.0f)
        return Fail(error, "playerSprite.boltDrawDecay", "must be in (0, 1)");
    if (def.m_MuzzleOffsetPx < 0.0f || def.m_MuzzleOffsetPx > 24.0f)
        return Fail(error, "playerSprite.muzzleOffsetPx", "must be between 0 and 24");
    if (!(def.m_MuzzleRadius > 0.0f) || def.m_MuzzleRadius > 16.0f)
        return Fail(error, "playerSprite.muzzleRadius", "must be in (0, 16]");
    if (!RequireField(root_, "marker", "playerSprite", error) ||
        !RequireObject(root_.at("marker"), "playerSprite.marker", error))
        return false;
    const Json& marker_ = root_.at("marker");
    if (!RejectUnknown(marker_, {"enabled", "radius", "reduceAlpha", "color"}, "playerSprite.marker",
                       error))
        return false;
    if (!ReadBool(marker_, "enabled", "playerSprite.marker", def.m_Marker.m_Enabled, error))
        return false;
    if (!ReadNumber(marker_, "radius", "playerSprite.marker", def.m_Marker.m_Radius, error))
        return false;
    if (!ReadNumber(marker_, "reduceAlpha", "playerSprite.marker", def.m_Marker.m_ReduceAlpha, error))
        return false;
    if (!ReadColor(marker_, "color", "playerSprite.marker", def.m_Marker.m_Color, error))
        return false;
    if (!(def.m_Marker.m_Radius > 0.0f))
        return Fail(error, "playerSprite.marker.radius", "must be positive");
    if (def.m_Marker.m_ReduceAlpha < 0.0f || def.m_Marker.m_ReduceAlpha > 1.0f)
        return Fail(error, "playerSprite.marker.reduceAlpha", "must be between 0 and 1");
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
    if (def.m_PalmWest.m_X != MirrorLocalX(def.m_PalmEast.m_X, def.m_CellWidth))
        return Fail(error, "playerSprite.palm.west.x", "must equal cellWidth-1 minus east.x");
    if (def.m_PalmWest.m_Y != def.m_PalmEast.m_Y)
        return Fail(error, "playerSprite.palm.west.y", "must match east.y");
    if (!RequireSprite(assetRoot, def.m_Idle, def.m_CellWidth * 3, def.m_CellHeight,
                       "playerSprite.idle", error))
        return false;
    if (!RequireSprite(assetRoot, def.m_Walk, def.m_CellWidth * def.m_WalkFrames, def.m_CellHeight * 3,
                       "playerSprite.walk", error))
        return false;
    if (!RequireSprite(assetRoot, def.m_Cast, def.m_CellWidth * 3, def.m_CellHeight * 3,
                       "playerSprite.cast", error))
        return false;

    PlayerHitDef& hit_ = def.m_Hit;
    if (!RequireField(root_, "hit", "playerSprite", error) ||
        !RequireObject(root_.at("hit"), "playerSprite.hit", error))
        return false;
    const Json& hitJson_ = root_.at("hit");
    if (!RejectUnknown(hitJson_, {"sprite", "anchorX", "anchorY", "recoilMs", "recoverMs"},
                       "playerSprite.hit", error) ||
        !ReadString(hitJson_, "sprite", "playerSprite.hit", hit_.m_Sprite, error) ||
        !ReadInt(hitJson_, "anchorX", "playerSprite.hit", hit_.m_AnchorX, error) ||
        !ReadInt(hitJson_, "anchorY", "playerSprite.hit", hit_.m_AnchorY, error) ||
        !ReadInt(hitJson_, "recoilMs", "playerSprite.hit", hit_.m_RecoilMs, error) ||
        !ReadInt(hitJson_, "recoverMs", "playerSprite.hit", hit_.m_RecoverMs, error))
        return false;

    PlayerDeathDef& death_ = def.m_Death;
    if (!RequireField(root_, "death", "playerSprite", error) ||
        !RequireObject(root_.at("death"), "playerSprite.death", error))
        return false;
    const Json& deathJson_ = root_.at("death");
    if (!RejectUnknown(deathJson_,
                       {"sprite", "anchorX", "anchorY", "falterMs", "kneesMs", "holdMs", "mirrorEast"},
                       "playerSprite.death", error) ||
        !ReadString(deathJson_, "sprite", "playerSprite.death", death_.m_Sprite, error) ||
        !ReadInt(deathJson_, "anchorX", "playerSprite.death", death_.m_AnchorX, error) ||
        !ReadInt(deathJson_, "anchorY", "playerSprite.death", death_.m_AnchorY, error) ||
        !ReadInt(deathJson_, "falterMs", "playerSprite.death", death_.m_FalterMs, error) ||
        !ReadInt(deathJson_, "kneesMs", "playerSprite.death", death_.m_KneesMs, error) ||
        !ReadInt(deathJson_, "holdMs", "playerSprite.death", death_.m_HoldMs, error) ||
        !ReadBool(deathJson_, "mirrorEast", "playerSprite.death", death_.m_MirrorEast, error))
        return false;

    struct FieldCheck {
        const char* m_Path;
        i32 m_Value;
        i32 m_Min;
        i64 m_Max;
    };
    constexpr i32 kMaxAnimationMs = 60000;
    const FieldCheck checks_[] = {
        {"playerSprite.hit.anchorX", hit_.m_AnchorX, 0, static_cast<i64>(def.m_CellWidth) - 1},
        {"playerSprite.hit.anchorY", hit_.m_AnchorY, 0, static_cast<i64>(def.m_CellHeight) - 1},
        {"playerSprite.hit.recoilMs", hit_.m_RecoilMs, 1, kMaxAnimationMs},
        {"playerSprite.hit.recoverMs", hit_.m_RecoverMs, 1, kMaxAnimationMs},
        {"playerSprite.death.anchorX", death_.m_AnchorX, 0, static_cast<i64>(def.m_CellWidth) - 1},
        {"playerSprite.death.anchorY", death_.m_AnchorY, 0, static_cast<i64>(def.m_CellHeight) - 1},
        {"playerSprite.death.falterMs", death_.m_FalterMs, 1, kMaxAnimationMs},
        {"playerSprite.death.kneesMs", death_.m_KneesMs, 1, kMaxAnimationMs},
        {"playerSprite.death.holdMs", death_.m_HoldMs, 0, kMaxAnimationMs},
    };
    for (const FieldCheck& check_ : checks_) {
        if (check_.m_Value < check_.m_Min || check_.m_Value > check_.m_Max)
            return Fail(error, check_.m_Path, "value is outside the allowed range");
    }
    if (!RequireSprite(assetRoot, hit_.m_Sprite, def.m_CellWidth * 2, def.m_CellHeight * 3,
                       "playerSprite.hit.sprite", error) ||
        !RequireSprite(assetRoot, death_.m_Sprite, def.m_CellWidth * 3, def.m_CellHeight,
                       "playerSprite.death.sprite", error))
        return false;
    return true;
}

} // namespace Rn
