#include "UnitSpriteData.h"

#include <array>
#include <cmath>
#include <utility>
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

bool ReadRing(const Json& object, const char* key, const std::string& path, UnitRingDef& out,
              std::string& error)
{
    if (!RequireField(object, key, path, error) ||
        !RequireObject(object.at(key), path + "." + key, error))
        return false;
    const Json& ring_ = object.at(key);
    const std::string ringPath_ = path + "." + key;
    if (!RejectUnknown(ring_, {"radiusScale", "radiusPad", "radiusGrow", "color"}, ringPath_, error))
        return false;
    if (!ReadNumber(ring_, "radiusScale", ringPath_, out.m_RadiusScale, error))
        return false;
    if (!ReadNumber(ring_, "radiusPad", ringPath_, out.m_RadiusPad, error))
        return false;
    if (!ReadNumber(ring_, "radiusGrow", ringPath_, out.m_RadiusGrow, error))
        return false;
    if (!ReadColor(ring_, "color", ringPath_, out.m_Color, error))
        return false;
    if (!(out.m_RadiusScale > 0.0f) || out.m_RadiusScale > 4.0f)
        return Fail(error, ringPath_ + ".radiusScale", "must be in (0, 4]");
    if (out.m_RadiusPad < 0.0f || out.m_RadiusPad > 16.0f)
        return Fail(error, ringPath_ + ".radiusPad", "must be between 0 and 16");
    if (out.m_RadiusGrow < 0.0f || out.m_RadiusGrow > 16.0f)
        return Fail(error, ringPath_ + ".radiusGrow", "must be between 0 and 16");
    return true;
}

bool RequireSprite(const std::filesystem::path& assetRoot, const std::string& relative, i64 expectW,
                   i64 expectH, const std::string& path, std::string& error)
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

} // namespace

bool LoadUnitSprites(const std::filesystem::path& path, const std::filesystem::path& assetRoot,
                     const Catalog& catalog, UnitSpriteAtlasDef& def, std::string& error)
{
    def = {};
    Json root_;
    if (!ParseFile(path, root_, error))
        return false;
    if (!RequireObject(root_, "unitSprites", error))
        return false;
    if (!RejectUnknown(root_,
                       {"cellWidth", "cellHeight", "anchorX", "anchorY", "scale", "healthBarPad",
                        "healthBarWidth", "healthBarHeight", "hideFullHealthBar", "facingHold",
                        "facingMinSpeed", "facingMinDistance", "facingAxisRatio",
                        "facingConfirmTicks", "combatFacingConfirmTicks", "combatAxisBandLow",
                        "combatAxisBandHigh", "walkFrames",
                        "walkPixelsPerFrame", "walkMinDistance", "riseStartAlpha", "riseStartReveal",
                        "riseFxDim", "riseReadFraction", "lifecycleAnchorX", "lifecycleAnchorY",
                        "fallMs", "raiseLowMs", "undeadDeathMs", "allyRing", "windupRing",
                        "undeadTint", "severanceGlyph", "units", "bossDefeats"},
                       "unitSprites", error))
        return false;
    if (!ReadInt(root_, "cellWidth", "unitSprites", def.m_CellWidth, error))
        return false;
    if (!ReadInt(root_, "cellHeight", "unitSprites", def.m_CellHeight, error))
        return false;
    if (!ReadInt(root_, "anchorX", "unitSprites", def.m_AnchorX, error))
        return false;
    if (!ReadInt(root_, "anchorY", "unitSprites", def.m_AnchorY, error))
        return false;
    if (!ReadInt(root_, "scale", "unitSprites", def.m_Scale, error))
        return false;
    if (!ReadInt(root_, "healthBarPad", "unitSprites", def.m_HealthBarPad, error))
        return false;
    if (!ReadInt(root_, "healthBarWidth", "unitSprites", def.m_HealthBarWidth, error))
        return false;
    if (!ReadInt(root_, "healthBarHeight", "unitSprites", def.m_HealthBarHeight, error))
        return false;
    if (!ReadBool(root_, "hideFullHealthBar", "unitSprites", def.m_HideFullHealthBar, error))
        return false;
    if (!ReadNumber(root_, "facingHold", "unitSprites", def.m_FacingHold, error))
        return false;
    if (!ReadNumber(root_, "facingMinSpeed", "unitSprites", def.m_FacingMinSpeed, error))
        return false;
    if (!ReadNumber(root_, "facingMinDistance", "unitSprites", def.m_FacingMinDistance, error))
        return false;
    if (!ReadNumber(root_, "facingAxisRatio", "unitSprites", def.m_FacingAxisRatio, error))
        return false;
    if (!ReadInt(root_, "facingConfirmTicks", "unitSprites", def.m_FacingConfirmTicks, error))
        return false;
    if (!ReadInt(root_, "combatFacingConfirmTicks", "unitSprites", def.m_CombatFacingConfirmTicks,
                 error))
        return false;
    if (root_.contains("combatAxisBandLow") &&
        !ReadNumber(root_, "combatAxisBandLow", "unitSprites", def.m_CombatAxisBandLow, error))
        return false;
    if (root_.contains("combatAxisBandHigh") &&
        !ReadNumber(root_, "combatAxisBandHigh", "unitSprites", def.m_CombatAxisBandHigh, error))
        return false;
    if (!ReadInt(root_, "walkFrames", "unitSprites", def.m_WalkFrames, error))
        return false;
    if (!ReadNumber(root_, "walkPixelsPerFrame", "unitSprites", def.m_WalkPixelsPerFrame, error))
        return false;
    if (!ReadNumber(root_, "walkMinDistance", "unitSprites", def.m_WalkMinDistance, error))
        return false;
    if (!ReadNumber(root_, "riseStartAlpha", "unitSprites", def.m_RiseStartAlpha, error))
        return false;
    if (!ReadNumber(root_, "riseStartReveal", "unitSprites", def.m_RiseStartReveal, error))
        return false;
    if (!ReadNumber(root_, "riseFxDim", "unitSprites", def.m_RiseFxDim, error))
        return false;
    if (!ReadNumber(root_, "riseReadFraction", "unitSprites", def.m_RiseReadFraction, error))
        return false;
    if (!ReadInt(root_, "lifecycleAnchorX", "unitSprites", def.m_LifecycleAnchorX, error))
        return false;
    if (!ReadInt(root_, "lifecycleAnchorY", "unitSprites", def.m_LifecycleAnchorY, error))
        return false;
    if (!ReadInt(root_, "fallMs", "unitSprites", def.m_FallMs, error))
        return false;
    if (!ReadInt(root_, "raiseLowMs", "unitSprites", def.m_RaiseLowMs, error))
        return false;
    if (!ReadInt(root_, "undeadDeathMs", "unitSprites", def.m_UndeadDeathMs, error))
        return false;
    if (def.m_CellWidth <= 0 || def.m_CellHeight <= 0)
        return Fail(error, "unitSprites.cellWidth", "cell size must be positive");
    if (def.m_AnchorX < 0 || def.m_AnchorX >= def.m_CellWidth)
        return Fail(error, "unitSprites.anchorX", "must lie inside the cell");
    if (def.m_AnchorY < 0 || def.m_AnchorY >= def.m_CellHeight)
        return Fail(error, "unitSprites.anchorY", "must lie inside the cell");
    if (def.m_Scale != 1)
        return Fail(error, "unitSprites.scale", "must be 1");
    if (def.m_HealthBarPad < 0)
        return Fail(error, "unitSprites.healthBarPad", "must not be negative");
    if (def.m_HealthBarWidth < 8 || def.m_HealthBarWidth > 48)
        return Fail(error, "unitSprites.healthBarWidth", "must be an integer from 8 to 48");
    if (def.m_HealthBarHeight < 1 || def.m_HealthBarHeight > 8)
        return Fail(error, "unitSprites.healthBarHeight", "must be an integer from 1 to 8");
    if (def.m_FacingHold < 0.0f || def.m_FacingHold > 1.5f)
        return Fail(error, "unitSprites.facingHold", "must be between 0 and 1.5");
    if (def.m_FacingMinSpeed < 0.0f || def.m_FacingMinSpeed > 120.0f)
        return Fail(error, "unitSprites.facingMinSpeed", "must be between 0 and 120");
    if (def.m_FacingMinDistance < 0.0f || def.m_FacingMinDistance > 24.0f)
        return Fail(error, "unitSprites.facingMinDistance", "must be between 0 and 24");
    if (def.m_FacingAxisRatio < 0.0f || def.m_FacingAxisRatio > 2.0f)
        return Fail(error, "unitSprites.facingAxisRatio", "must be between 0 and 2");
    if (def.m_FacingConfirmTicks < 1 || def.m_FacingConfirmTicks > 60)
        return Fail(error, "unitSprites.facingConfirmTicks", "must be an integer from 1 to 60");
    if (def.m_CombatAxisBandLow < 0.0f || def.m_CombatAxisBandHigh > 4.0f ||
        def.m_CombatAxisBandLow > def.m_CombatAxisBandHigh)
        return Fail(error, "unitSprites.combatAxisBand",
                    "must satisfy 0 <= combatAxisBandLow <= combatAxisBandHigh <= 4");
    if (def.m_CombatFacingConfirmTicks < 1 || def.m_CombatFacingConfirmTicks > 60)
        return Fail(error, "unitSprites.combatFacingConfirmTicks", "must be an integer from 1 to 60");
    if (def.m_WalkFrames < 1 || def.m_WalkFrames > 16)
        return Fail(error, "unitSprites.walkFrames", "must be an integer from 1 to 16");
    if (!(def.m_WalkPixelsPerFrame > 0.0f))
        return Fail(error, "unitSprites.walkPixelsPerFrame", "must be positive");
    if (def.m_WalkMinDistance < 0.0f || def.m_WalkMinDistance > 8.0f)
        return Fail(error, "unitSprites.walkMinDistance", "must be between 0 and 8");
    if (!(def.m_RiseStartAlpha > 0.0f) || def.m_RiseStartAlpha > 1.0f)
        return Fail(error, "unitSprites.riseStartAlpha", "must be in (0, 1]");
    if (!(def.m_RiseStartReveal > 0.0f) || def.m_RiseStartReveal > 1.0f)
        return Fail(error, "unitSprites.riseStartReveal", "must be in (0, 1]");
    if (def.m_RiseFxDim < 0.0f || def.m_RiseFxDim > 1.0f)
        return Fail(error, "unitSprites.riseFxDim", "must be between 0 and 1");
    if (def.m_LifecycleAnchorX < 0 || def.m_LifecycleAnchorX >= def.m_CellWidth)
        return Fail(error, "unitSprites.lifecycleAnchorX", "must lie inside the cell");
    if (def.m_LifecycleAnchorY < 0 || def.m_LifecycleAnchorY >= def.m_CellHeight)
        return Fail(error, "unitSprites.lifecycleAnchorY", "must lie inside the cell");
    if (def.m_FallMs < 1 || def.m_FallMs > 400)
        return Fail(error, "unitSprites.fallMs", "must be an integer from 1 to 400");
    if (def.m_RaiseLowMs < 1 || def.m_RaiseLowMs > 399)
        return Fail(error, "unitSprites.raiseLowMs", "must be an integer from 1 to 399");
    if (def.m_UndeadDeathMs < 1 || def.m_UndeadDeathMs > 2000)
        return Fail(error, "unitSprites.undeadDeathMs", "must be an integer from 1 to 2000");
    if (!(def.m_RiseReadFraction > 0.0f) || def.m_RiseReadFraction > 1.0f)
        return Fail(error, "unitSprites.riseReadFraction", "must be in (0, 1]");
    if (root_.contains("severanceGlyph")) {
        const Json& glyph_ = root_["severanceGlyph"];
        if (!RequireObject(glyph_, "unitSprites.severanceGlyph", error) ||
            !RejectUnknown(glyph_, {"scale", "offsetY", "outlinePx"}, "unitSprites.severanceGlyph", error))
            return false;
        if (glyph_.contains("scale") &&
            !ReadNumber(glyph_, "scale", "unitSprites.severanceGlyph", def.m_SeveranceGlyph.m_Scale, error))
            return false;
        if (glyph_.contains("offsetY") &&
            !ReadNumber(glyph_, "offsetY", "unitSprites.severanceGlyph", def.m_SeveranceGlyph.m_OffsetY, error))
            return false;
        if (glyph_.contains("outlinePx") &&
            !ReadInt(glyph_, "outlinePx", "unitSprites.severanceGlyph", def.m_SeveranceGlyph.m_OutlinePx, error))
            return false;
        if (def.m_SeveranceGlyph.m_Scale <= 0.0f || def.m_SeveranceGlyph.m_OutlinePx < 0)
            return Fail(error, "unitSprites.severanceGlyph", "scale must be positive and outlinePx not negative");
    }
    if (!ReadRing(root_, "allyRing", "unitSprites", def.m_AllyRing, error))
        return false;
    if (!ReadRing(root_, "windupRing", "unitSprites", def.m_WindupRing, error))
        return false;
    if (!RequireField(root_, "undeadTint", "unitSprites", error) ||
        !RequireObject(root_.at("undeadTint"), "unitSprites.undeadTint", error))
        return false;
    const Json& tint_ = root_.at("undeadTint");
    if (!RejectUnknown(tint_, {"enabled", "radius", "color"}, "unitSprites.undeadTint", error))
        return false;
    if (!ReadBool(tint_, "enabled", "unitSprites.undeadTint", def.m_UndeadTint.m_Enabled, error))
        return false;
    if (!ReadNumber(tint_, "radius", "unitSprites.undeadTint", def.m_UndeadTint.m_Radius, error))
        return false;
    if (!ReadColor(tint_, "color", "unitSprites.undeadTint", def.m_UndeadTint.m_Color, error))
        return false;
    if (!(def.m_UndeadTint.m_Radius > 0.0f) || def.m_UndeadTint.m_Radius > 24.0f)
        return Fail(error, "unitSprites.undeadTint.radius", "must be in (0, 24]");
    if (!RequireField(root_, "units", "unitSprites", error) ||
        !RequireObject(root_.at("units"), "unitSprites.units", error))
        return false;
    const Json& units_ = root_.at("units");
    if (units_.empty())
        return Fail(error, "unitSprites.units", "must list infantry sprites");

    for (auto it_ = units_.begin(); it_ != units_.end(); ++it_) {
        const std::string unitPath_ = "unitSprites.units." + it_.key();
        if (!RequireObject(it_.value(), unitPath_, error))
            return false;
        if (!RejectUnknown(it_.value(),
                           {"idle", "walk", "death", "raise", "characterHeight", "attack",
                            "cellWidth", "cellHeight", "anchorX", "anchorY", "sheetGeometry",
                            "previewOnly", "sweep", "sweepWindupFrameMs", "groundCast", "castInvocationFrameMs", "severance",
                            "severanceChannelFrameMs", "topClearance",
                            "walkPixelsPerFrame", "note"},
                           unitPath_, error))
            return false;
        bool previewOnly_ = false;
        if (it_.value().contains("previewOnly") &&
            !ReadBool(it_.value(), "previewOnly", unitPath_, previewOnly_, error))
            return false;
        const UnitDef* catalogUnit_ = catalog.FindUnit(it_.key());
        if (catalogUnit_ == nullptr && !previewOnly_)
            return Fail(error, unitPath_, "unresolved unit reference '" + it_.key() + "'");
        if (catalogUnit_ != nullptr && catalogUnit_->m_Role != UnitRole::Infantry &&
            catalogUnit_->m_Role != UnitRole::Archer &&
            catalogUnit_->m_Role != UnitRole::Shieldbearer)
            return Fail(error, unitPath_,
                        "sprite is only defined for infantry, archers and shieldbearers");
        UnitSpriteDef unit_;
        unit_.m_Id = it_.key();
        if (catalogUnit_ != nullptr)
            unit_.m_Faction = catalogUnit_->m_Faction;
        if (!ReadString(it_.value(), "idle", unitPath_, unit_.m_Idle, error))
            return false;
        if (it_.value().contains("walk") &&
            !ReadString(it_.value(), "walk", unitPath_, unit_.m_Walk, error))
            return false;
        if (it_.value().contains("groundCast") &&
            !ReadString(it_.value(), "groundCast", unitPath_, unit_.m_GroundCast, error))
            return false;
        if (it_.value().contains("sweep") &&
            !ReadString(it_.value(), "sweep", unitPath_, unit_.m_Sweep, error))
            return false;
        if (it_.value().contains("severance") &&
            !ReadString(it_.value(), "severance", unitPath_, unit_.m_Severance, error))
            return false;
        if (it_.value().contains("sweepWindupFrameMs")) {
            if (!ReadInt(it_.value(), "sweepWindupFrameMs", unitPath_, unit_.m_SweepWindupFrameMs, error))
                return false;
            if (unit_.m_SweepWindupFrameMs <= 0)
                return Fail(error, unitPath_ + ".sweepWindupFrameMs", "must be positive");
        }
        if (it_.value().contains("castInvocationFrameMs")) {
            if (!ReadInt(it_.value(), "castInvocationFrameMs", unitPath_, unit_.m_CastInvocationFrameMs, error))
                return false;
            if (unit_.m_CastInvocationFrameMs <= 0)
                return Fail(error, unitPath_ + ".castInvocationFrameMs", "must be positive");
        }
        if (it_.value().contains("severanceChannelFrameMs")) {
            if (!ReadInt(it_.value(), "severanceChannelFrameMs", unitPath_, unit_.m_SeveranceChannelFrameMs, error))
                return false;
            if (unit_.m_SeveranceChannelFrameMs <= 0)
                return Fail(error, unitPath_ + ".severanceChannelFrameMs", "must be positive");
        }
        if (it_.value().contains("topClearance")) {
            if (!ReadInt(it_.value(), "topClearance", unitPath_, unit_.m_TopClearance, error))
                return false;
            if (unit_.m_TopClearance < 0)
                return Fail(error, unitPath_ + ".topClearance", "must not be negative");
        }
        if (it_.value().contains("death") &&
            !ReadString(it_.value(), "death", unitPath_, unit_.m_Death, error))
            return false;
        if (it_.value().contains("raise") &&
            !ReadString(it_.value(), "raise", unitPath_, unit_.m_Raise, error))
            return false;
        auto readGeometry_ = [&](const Json& object, const std::string& path, SpriteCell& cell) {
            const std::array<std::pair<const char*, i32*>, 4> fields_{{
                {"cellWidth", &cell.m_Width},
                {"cellHeight", &cell.m_Height},
                {"anchorX", &cell.m_AnchorX},
                {"anchorY", &cell.m_AnchorY},
            }};
            for (const auto& [key_, value_] : fields_) {
                if (object.contains(key_) && !ReadInt(object, key_, path, *value_, error))
                    return false;
            }
            return true;
        };
        auto validateGeometry_ = [&](const SpriteCell& cell, const std::string& path) {
            if (cell.m_Width <= 0 || cell.m_Height <= 0)
                return Fail(error, path, "cell size must be positive");
            if (cell.m_AnchorX < 0 || cell.m_AnchorX >= cell.m_Width)
                return Fail(error, path + ".anchorX", "must lie inside the cell");
            if (cell.m_AnchorY < 0 || cell.m_AnchorY >= cell.m_Height)
                return Fail(error, path + ".anchorY", "must lie inside the cell");
            return true;
        };

        SpriteCell unitCell_ = def.Cell();
        if (!readGeometry_(it_.value(), unitPath_, unitCell_) ||
            !validateGeometry_(unitCell_, unitPath_))
            return false;

        const std::array<std::pair<const char*, SpriteSheet>, 8> sheets_{{{"idle", SpriteSheet::Idle},
                                                                          {"severance", SpriteSheet::Severance},
                                                                          {"sweep", SpriteSheet::Sweep},
                                                                          {"groundCast", SpriteSheet::GroundCast},
                                                                          {"walk", SpriteSheet::Walk},
                                                                          {"attack", SpriteSheet::Attack},
                                                                          {"death", SpriteSheet::Death},
                                                                          {"raise", SpriteSheet::Raise}}};
        const bool hasGeometry_ = it_.value().contains("sheetGeometry");
        Json emptyGeometry_ = Json::object();
        if (hasGeometry_) {
            if (!RequireObject(it_.value().at("sheetGeometry"), unitPath_ + ".sheetGeometry", error) ||
                !RejectUnknown(it_.value().at("sheetGeometry"),
                               {"idle", "walk", "attack", "death", "raise", "sweep", "groundCast", "severance"},
                               unitPath_ + ".sheetGeometry", error))
                return false;
        }
        const Json& geometry_ = hasGeometry_ ? it_.value().at("sheetGeometry") : emptyGeometry_;
        for (const auto& [name_, sheet_] : sheets_) {
            const bool lifecycle_ = sheet_ == SpriteSheet::Death || sheet_ == SpriteSheet::Raise;
            SpriteCell cell_ = unitCell_;
            if (lifecycle_) {
                if (!it_.value().contains("anchorX"))
                    cell_.m_AnchorX = def.m_LifecycleAnchorX;
                if (!it_.value().contains("anchorY"))
                    cell_.m_AnchorY = def.m_LifecycleAnchorY;
            }
            const std::string sheetPath_ = unitPath_ + ".sheetGeometry." + name_;
            if (geometry_.contains(name_)) {
                const Json& override_ = geometry_.at(name_);
                if (!RequireObject(override_, sheetPath_, error) ||
                    !RejectUnknown(override_, {"cellWidth", "cellHeight", "anchorX", "anchorY"},
                                   sheetPath_, error) ||
                    !readGeometry_(override_, sheetPath_, cell_) ||
                    !validateGeometry_(cell_, sheetPath_))
                    return false;
            } else if (lifecycle_ && it_.value().contains(name_) &&
                       !validateGeometry_(cell_, unitPath_ + "." + name_)) {
                return false;
            }
            // The sweep sheet has its own fixed 64 px cells unless sheetGeometry.sweep says otherwise.
            if ((sheet_ == SpriteSheet::Sweep || sheet_ == SpriteSheet::GroundCast) &&
                !geometry_.contains(name_))
                cell_ = SpriteCell{64, 64, 32, 63};
            unit_.m_SheetCells[static_cast<usize>(sheet_)] = cell_;
        }
        auto cellFor_ = [&](SpriteSheet sheet) -> const SpriteCell& {
            return *unit_.m_SheetCells[static_cast<usize>(sheet)];
        };
        auto sheetWidth_ = [&](SpriteSheet sheet, i32 columns) -> i64 {
            return static_cast<i64>(cellFor_(sheet).m_Width) * columns;
        };

        if (it_.value().contains("walkPixelsPerFrame")) {
            f32 pixels_ = 0.0f;
            if (!ReadNumber(it_.value(), "walkPixelsPerFrame", unitPath_, pixels_, error))
                return false;
            if (!(pixels_ > 0.0f))
                return Fail(error, unitPath_ + ".walkPixelsPerFrame", "must be positive");
            unit_.m_WalkPixelsPerFrame = pixels_;
        }
        if (it_.value().contains("note")) {
            std::string note_;
            if (!ReadString(it_.value(), "note", unitPath_, note_, error))
                return false;
        }
        if (!ReadInt(it_.value(), "characterHeight", unitPath_, unit_.m_CharacterHeight, error))
            return false;
        if (unit_.m_CharacterHeight <= 0 || unit_.m_CharacterHeight > cellFor_(SpriteSheet::Idle).m_Height)
            return Fail(error, unitPath_ + ".characterHeight", "must be between 1 and cellHeight");
        if (!RequireSprite(assetRoot, unit_.m_Idle, sheetWidth_(SpriteSheet::Idle, 3), cellFor_(SpriteSheet::Idle).m_Height,
                           unitPath_ + ".idle", error))
            return false;
        if (!unit_.m_Walk.empty() &&
            !RequireSprite(assetRoot, unit_.m_Walk, sheetWidth_(SpriteSheet::Walk, def.m_WalkFrames), static_cast<i64>(cellFor_(SpriteSheet::Walk).m_Height) * 3, unitPath_ + ".walk", error))
            return false;
        if (!unit_.m_Severance.empty() &&
            !RequireSprite(assetRoot, unit_.m_Severance, sheetWidth_(SpriteSheet::Severance, 5),
                           static_cast<i64>(cellFor_(SpriteSheet::Severance).m_Height) * 3,
                           unitPath_ + ".severance", error))
            return false;
        if (!unit_.m_Sweep.empty() &&
            !RequireSprite(assetRoot, unit_.m_Sweep, sheetWidth_(SpriteSheet::Sweep, 5),
                           static_cast<i64>(cellFor_(SpriteSheet::Sweep).m_Height) * 3,
                           unitPath_ + ".sweep", error))
            return false;
        if (!unit_.m_GroundCast.empty() &&
            !RequireSprite(assetRoot, unit_.m_GroundCast, sheetWidth_(SpriteSheet::GroundCast, 5),
                           static_cast<i64>(cellFor_(SpriteSheet::GroundCast).m_Height) * 3,
                           unitPath_ + ".groundCast", error))
            return false;
        if (!unit_.m_Death.empty()) {
            const bool raisable_ = catalogUnit_ != nullptr && !catalogUnit_->m_RaisesTo.empty();
            const i64 deathW_ = sheetWidth_(SpriteSheet::Death, raisable_ ? 2 : 1);
            if (!RequireSprite(assetRoot, unit_.m_Death, deathW_, cellFor_(SpriteSheet::Death).m_Height, unitPath_ + ".death",
                               error))
                return false;
        }
        if (!unit_.m_Raise.empty() &&
            !RequireSprite(assetRoot, unit_.m_Raise, sheetWidth_(SpriteSheet::Raise, 2), cellFor_(SpriteSheet::Raise).m_Height,
                           unitPath_ + ".raise", error))
            return false;
        if (it_.value().contains("attack") && catalogUnit_ != nullptr &&
            catalogUnit_->m_Role == UnitRole::Archer) {
            const std::string attackPath_ = unitPath_ + ".attack";
            if (!RequireObject(it_.value().at("attack"), attackPath_, error))
                return false;
            const Json& attack_ = it_.value().at("attack");
            if (!RejectUnknown(attack_,
                               {"sprite", "nockMs", "fullDrawMs", "releaseMs", "recoveryMs",
                                "arrowAlignMs", "releaseAnchors", "arrow"},
                               attackPath_, error))
                return false;
            UnitRangedAttackDef& ranged_ = unit_.m_RangedAttack;
            if (!ReadString(attack_, "sprite", attackPath_, ranged_.m_Sprite, error))
                return false;
            const std::array<std::pair<const char*, i32*>, 5> timings_{{{"nockMs", &ranged_.m_NockMs},
                                                                       {"fullDrawMs", &ranged_.m_FullDrawMs},
                                                                       {"releaseMs", &ranged_.m_ReleaseMs},
                                                                       {"recoveryMs", &ranged_.m_RecoveryMs},
                                                                       {"arrowAlignMs", &ranged_.m_ArrowAlignMs}}};
            for (const auto& [key_, value_] : timings_) {
                if (!ReadInt(attack_, key_, attackPath_, *value_, error))
                    return false;
                if (*value_ < 1 || *value_ > 2000)
                    return Fail(error, attackPath_ + "." + key_, "must be an integer from 1 to 2000 ms");
            }
            const std::string anchorsPath_ = attackPath_ + ".releaseAnchors";
            if (!RequireField(attack_, "releaseAnchors", attackPath_, error) ||
                !RequireObject(attack_.at("releaseAnchors"), anchorsPath_, error) ||
                !RejectUnknown(attack_.at("releaseAnchors"), {"south", "east", "north"}, anchorsPath_, error))
                return false;
            const Json& anchors_ = attack_.at("releaseAnchors");
            const SpriteCell& cell_ = cellFor_(SpriteSheet::Attack);
            constexpr std::array<const char*, 3> directions_{"south", "east", "north"};
            for (usize i_ = 0; i_ < directions_.size(); ++i_) {
                const char* direction_ = directions_[i_];
                const std::string path_ = anchorsPath_ + "." + direction_;
                SpritePoint& point_ = ranged_.m_ReleaseAnchors[i_];
                if (!RequireField(anchors_, direction_, anchorsPath_, error) ||
                    !RequireObject(anchors_.at(direction_), path_, error) ||
                    !RejectUnknown(anchors_.at(direction_), {"x", "y"}, path_, error) ||
                    !ReadInt(anchors_.at(direction_), "x", path_, point_.m_X, error) ||
                    !ReadInt(anchors_.at(direction_), "y", path_, point_.m_Y, error))
                    return false;
                if (point_.m_X < 0 || point_.m_X >= cell_.m_Width || point_.m_Y < 0 ||
                    point_.m_Y >= cell_.m_Height)
                    return Fail(error, path_, "must lie inside the cell");
            }
            if (!RequireSprite(assetRoot, ranged_.m_Sprite, sheetWidth_(SpriteSheet::Attack, 4),
                               static_cast<i64>(cell_.m_Height) * 3, attackPath_ + ".sprite", error))
                return false;
            if (attack_.contains("arrow")) {
                const std::string arrowPath_ = attackPath_ + ".arrow";
                const Json& arrow_ = attack_.at("arrow");
                ArrowSpriteDef& out_ = ranged_.m_Arrow;
                if (!RequireObject(arrow_, arrowPath_, error) ||
                    !RejectUnknown(arrow_, {"sprite", "cellWidth", "cellHeight", "pivotX", "pivotY"}, arrowPath_,
                                   error) ||
                    !ReadString(arrow_, "sprite", arrowPath_, out_.m_Sprite, error) ||
                    !ReadInt(arrow_, "cellWidth", arrowPath_, out_.m_CellWidth, error) ||
                    !ReadInt(arrow_, "cellHeight", arrowPath_, out_.m_CellHeight, error) ||
                    !ReadInt(arrow_, "pivotX", arrowPath_, out_.m_PivotX, error) ||
                    !ReadInt(arrow_, "pivotY", arrowPath_, out_.m_PivotY, error))
                    return false;
                if (out_.m_CellWidth < 1 || out_.m_CellWidth > 256 || out_.m_CellHeight < 1 ||
                    out_.m_CellHeight > 256)
                    return Fail(error, arrowPath_, "cell size must be from 1 to 256");
                if (out_.m_PivotX < 0 || out_.m_PivotX > out_.m_CellWidth || out_.m_PivotY < 0 ||
                    out_.m_PivotY > out_.m_CellHeight)
                    return Fail(error, arrowPath_, "pivot must lie within the cell");
                if (!RequireSprite(assetRoot, out_.m_Sprite, static_cast<i64>(out_.m_CellWidth) * kArrowDirections,
                                   out_.m_CellHeight, arrowPath_ + ".sprite", error))
                    return false;
            }
        } else if (it_.value().contains("attack")) {
            const std::string attackPath_ = unitPath_ + ".attack";
            if (!RequireObject(it_.value().at("attack"), attackPath_, error))
                return false;
            const Json& attack_ = it_.value().at("attack");
            if (!RejectUnknown(attack_, {"sprite", "windupMs", "strikeMs", "recoveryMs"}, attackPath_,
                               error))
                return false;
            if (!ReadString(attack_, "sprite", attackPath_, unit_.m_Attack.m_Sprite, error))
                return false;
            if (!ReadInt(attack_, "windupMs", attackPath_, unit_.m_Attack.m_WindupMs, error))
                return false;
            if (!ReadInt(attack_, "strikeMs", attackPath_, unit_.m_Attack.m_StrikeMs, error))
                return false;
            if (!ReadInt(attack_, "recoveryMs", attackPath_, unit_.m_Attack.m_RecoveryMs, error))
                return false;
            if (unit_.m_Attack.m_WindupMs < 1 || unit_.m_Attack.m_WindupMs > 2000 ||
                unit_.m_Attack.m_StrikeMs < 1 || unit_.m_Attack.m_StrikeMs > 2000 ||
                unit_.m_Attack.m_RecoveryMs < 1 || unit_.m_Attack.m_RecoveryMs > 2000)
                return Fail(error, attackPath_, "timings must be integers from 1 to 2000 ms");
            if (!RequireSprite(assetRoot, unit_.m_Attack.m_Sprite, sheetWidth_(SpriteSheet::Attack, 3),
                               static_cast<i64>(cellFor_(SpriteSheet::Attack).m_Height) * 3, attackPath_ + ".sprite", error))
                return false;
        }
        def.m_Units.push_back(unit_);
    }

    for (const UnitDef& catalogUnit_ : catalog.m_Units) {
        if (catalogUnit_.m_Role != UnitRole::Infantry && catalogUnit_.m_Role != UnitRole::Archer)
            continue;
        if (def.Find(catalogUnit_.m_Id) == nullptr)
            return Fail(error, "unitSprites.units." + catalogUnit_.m_Id,
                        "unresolved unit reference '" + catalogUnit_.m_Id + "'");
    }

    if (root_.contains("bossDefeats")) {
        const std::string path_ = "unitSprites.bossDefeats";
        if (!RequireObject(root_.at("bossDefeats"), path_, error) ||
            !RejectUnknown(root_.at("bossDefeats"), {"fadeMs", "units"}, path_, error))
            return false;
        const Json& defeats_ = root_.at("bossDefeats");
        if (!ReadInt(defeats_, "fadeMs", path_, def.m_BossDefeats.m_FadeMs, error))
            return false;
        if (def.m_BossDefeats.m_FadeMs < 1 || def.m_BossDefeats.m_FadeMs > 5000)
            return Fail(error, path_ + ".fadeMs", "must be an integer from 1 to 5000 ms");
        if (!RequireField(defeats_, "units", path_, error) ||
            !RequireObject(defeats_.at("units"), path_ + ".units", error))
            return false;
        const Json& defeatUnits_ = defeats_.at("units");
        for (auto it_ = defeatUnits_.begin(); it_ != defeatUnits_.end(); ++it_) {
            const std::string unitPath_ = path_ + ".units." + it_.key();
            if (!RequireObject(it_.value(), unitPath_, error) ||
                !RejectUnknown(it_.value(),
                               {"sprite", "buckleMs", "cellWidth", "cellHeight", "anchorX", "anchorY",
                                "mirrorEast"},
                               unitPath_, error))
                return false;
            BossDefeatDef defeat_;
            defeat_.m_Id = it_.key();
            if (!ReadString(it_.value(), "sprite", unitPath_, defeat_.m_Sprite, error) ||
                !ReadInt(it_.value(), "buckleMs", unitPath_, defeat_.m_BuckleMs, error) ||
                !ReadInt(it_.value(), "cellWidth", unitPath_, defeat_.m_Cell.m_Width, error) ||
                !ReadInt(it_.value(), "cellHeight", unitPath_, defeat_.m_Cell.m_Height, error) ||
                !ReadInt(it_.value(), "anchorX", unitPath_, defeat_.m_Cell.m_AnchorX, error) ||
                !ReadInt(it_.value(), "anchorY", unitPath_, defeat_.m_Cell.m_AnchorY, error) ||
                !ReadBool(it_.value(), "mirrorEast", unitPath_, defeat_.m_MirrorEast, error))
                return false;
            if (defeat_.m_BuckleMs < 1 || defeat_.m_BuckleMs > 2000)
                return Fail(error, unitPath_ + ".buckleMs", "must be an integer from 1 to 2000 ms");
            const SpriteCell& cell_ = defeat_.m_Cell;
            if (cell_.m_Width <= 0 || cell_.m_Height <= 0)
                return Fail(error, unitPath_, "cell size must be positive");
            if (cell_.m_AnchorX < 0 || cell_.m_AnchorX >= cell_.m_Width || cell_.m_AnchorY < 0 ||
                cell_.m_AnchorY >= cell_.m_Height)
                return Fail(error, unitPath_, "anchor must lie inside the cell");
            // Two columns: buckle and final pose. One canonical orientation, so one row.
            if (!RequireSprite(assetRoot, defeat_.m_Sprite, static_cast<i64>(cell_.m_Width) * 2,
                               cell_.m_Height, unitPath_ + ".sprite", error))
                return false;
            def.m_BossDefeats.m_Units.push_back(defeat_);
        }
    }
    return true;
}

} // namespace Rn
