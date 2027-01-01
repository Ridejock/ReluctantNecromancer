#include "EffectsData.h"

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

bool RequirePositive(f32 value, const std::string& path, std::string& error)
{
    if (!(value > 0.0f) || !std::isfinite(value))
        return Fail(error, path, "must be positive");
    return true;
}

bool RequireNonNegative(f32 value, const std::string& path, std::string& error)
{
    if (value < 0.0f || !std::isfinite(value))
        return Fail(error, path, "must not be negative");
    return true;
}

bool RequireUnit(f32 value, const std::string& path, std::string& error)
{
    if (value < 0.0f || value > 1.0f || !std::isfinite(value))
        return Fail(error, path, "must be between 0 and 1");
    return true;
}

bool RequireCount(i32 value, i32 minValue, i32 maxValue, const std::string& path, std::string& error)
{
    if (value < minValue || value > maxValue)
        return Fail(error, path, "is out of range");
    return true;
}

bool ReadColor(const Json& object, const char* key, const std::string& path, FxColor& out,
               std::string& error)
{
    if (!RequireField(object, key, path, error))
        return false;
    const std::string colorPath_ = path + "." + key;
    if (!RequireObject(object.at(key), colorPath_, error))
        return false;
    const Json& color_ = object.at(key);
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
    if (!RequireUnit(out.m_R, colorPath_ + ".r", error))
        return false;
    if (!RequireUnit(out.m_G, colorPath_ + ".g", error))
        return false;
    if (!RequireUnit(out.m_B, colorPath_ + ".b", error))
        return false;
    if (!RequireUnit(out.m_A, colorPath_ + ".a", error))
        return false;
    return true;
}

bool LoadPool(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.pool";
    if (!RequireField(root, "pool", "effects", error) ||
        !RequireObject(root.at("pool"), path_, error))
        return false;
    const Json& pool_ = root.at("pool");
    if (!RejectUnknown(pool_, {"capacity", "seed"}, path_, error))
        return false;
    if (!ReadInt(pool_, "capacity", path_, def.m_Pool.m_Capacity, error))
        return false;
    i32 seed_ = 0;
    if (!ReadInt(pool_, "seed", path_, seed_, error))
        return false;
    if (!RequireCount(def.m_Pool.m_Capacity, 8, 4096, path_ + ".capacity", error))
        return false;
    if (seed_ < 0)
        return Fail(error, path_ + ".seed", "must not be negative");
    def.m_Pool.m_Seed = static_cast<u32>(seed_ == 0 ? 1 : seed_);
    return true;
}

bool RequireScale(f32 value, const std::string& path, std::string& error)
{
    if (value <= 0.0f || value > 1.0f)
        return Fail(error, path, "must be in (0, 1]");
    return true;
}

bool LoadReduce(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.reduce";
    if (!RequireField(root, "reduce", "effects", error) ||
        !RequireObject(root.at("reduce"), path_, error))
        return false;
    const Json& reduce_ = root.at("reduce");
    if (!RejectUnknown(reduce_,
                       {"particleScale", "flashScale", "runeScale", "trailScale", "hudPulseScale"},
                       path_, error))
        return false;
    if (!ReadNumber(reduce_, "particleScale", path_, def.m_Reduce.m_ParticleScale, error))
        return false;
    if (!ReadNumber(reduce_, "flashScale", path_, def.m_Reduce.m_FlashScale, error))
        return false;
    if (!ReadNumber(reduce_, "runeScale", path_, def.m_Reduce.m_RuneScale, error))
        return false;
    if (!ReadNumber(reduce_, "trailScale", path_, def.m_Reduce.m_TrailScale, error))
        return false;
    if (!ReadNumber(reduce_, "hudPulseScale", path_, def.m_Reduce.m_HudPulseScale, error))
        return false;
    if (!RequireScale(def.m_Reduce.m_ParticleScale, path_ + ".particleScale", error))
        return false;
    if (!RequireScale(def.m_Reduce.m_FlashScale, path_ + ".flashScale", error))
        return false;
    if (!RequireScale(def.m_Reduce.m_RuneScale, path_ + ".runeScale", error))
        return false;
    if (!RequireScale(def.m_Reduce.m_TrailScale, path_ + ".trailScale", error))
        return false;
    if (!RequireScale(def.m_Reduce.m_HudPulseScale, path_ + ".hudPulseScale", error))
        return false;
    return true;
}

bool LoadBurst(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.burst";
    if (!RequireField(root, "burst", "effects", error) ||
        !RequireObject(root.at("burst"), path_, error))
        return false;
    const Json& burst_ = root.at("burst");
    if (!RejectUnknown(burst_,
                       {"biasMix", "speedMin", "speedSpan", "lifeMin", "lifeSpan", "sizeMin", "sizeSpan",
                        "riseLift", "sparkDrag", "wispDrag"},
                       path_, error))
        return false;
    BurstDef& out_ = def.m_Burst;
    if (!ReadNumber(burst_, "biasMix", path_, out_.m_BiasMix, error))
        return false;
    if (!ReadNumber(burst_, "speedMin", path_, out_.m_SpeedMin, error))
        return false;
    if (!ReadNumber(burst_, "speedSpan", path_, out_.m_SpeedSpan, error))
        return false;
    if (!ReadNumber(burst_, "lifeMin", path_, out_.m_LifeMin, error))
        return false;
    if (!ReadNumber(burst_, "lifeSpan", path_, out_.m_LifeSpan, error))
        return false;
    if (!ReadNumber(burst_, "sizeMin", path_, out_.m_SizeMin, error))
        return false;
    if (!ReadNumber(burst_, "sizeSpan", path_, out_.m_SizeSpan, error))
        return false;
    if (!ReadNumber(burst_, "riseLift", path_, out_.m_RiseLift, error))
        return false;
    if (!ReadNumber(burst_, "sparkDrag", path_, out_.m_SparkDrag, error))
        return false;
    if (!ReadNumber(burst_, "wispDrag", path_, out_.m_WispDrag, error))
        return false;
    if (!RequireNonNegative(out_.m_BiasMix, path_ + ".biasMix", error))
        return false;
    if (!RequirePositive(out_.m_SpeedMin, path_ + ".speedMin", error))
        return false;
    if (!RequireNonNegative(out_.m_SpeedSpan, path_ + ".speedSpan", error))
        return false;
    if (!RequirePositive(out_.m_LifeMin, path_ + ".lifeMin", error))
        return false;
    if (!RequireNonNegative(out_.m_LifeSpan, path_ + ".lifeSpan", error))
        return false;
    if (!RequirePositive(out_.m_SizeMin, path_ + ".sizeMin", error))
        return false;
    if (!RequireNonNegative(out_.m_SizeSpan, path_ + ".sizeSpan", error))
        return false;
    if (!RequireNonNegative(out_.m_RiseLift, path_ + ".riseLift", error))
        return false;
    if (!RequireNonNegative(out_.m_SparkDrag, path_ + ".sparkDrag", error))
        return false;
    if (!RequireNonNegative(out_.m_WispDrag, path_ + ".wispDrag", error))
        return false;
    return true;
}

bool LoadRaise(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.raise";
    if (!RequireField(root, "raise", "effects", error) ||
        !RequireObject(root.at("raise"), path_, error))
        return false;
    const Json& raise_ = root.at("raise");
    if (!RejectUnknown(raise_,
                       {"runeRadius", "runeRadiusScale", "runeDuration", "runeSpin", "particleCount",
                        "particleLife", "particleSpeed", "particleSize", "flashDuration", "castDuration",
                        "castSparks", "castSparkSpeed", "color", "flashColor"},
                       path_, error))
        return false;
    RaiseFxDef& out_ = def.m_Raise;
    if (!ReadNumber(raise_, "runeRadius", path_, out_.m_RuneRadius, error))
        return false;
    if (!ReadNumber(raise_, "runeRadiusScale", path_, out_.m_RuneRadiusScale, error))
        return false;
    if (!ReadNumber(raise_, "runeDuration", path_, out_.m_RuneDuration, error))
        return false;
    if (!ReadNumber(raise_, "runeSpin", path_, out_.m_RuneSpin, error))
        return false;
    if (!ReadInt(raise_, "particleCount", path_, out_.m_ParticleCount, error))
        return false;
    if (!ReadNumber(raise_, "particleLife", path_, out_.m_ParticleLife, error))
        return false;
    if (!ReadNumber(raise_, "particleSpeed", path_, out_.m_ParticleSpeed, error))
        return false;
    if (!ReadNumber(raise_, "particleSize", path_, out_.m_ParticleSize, error))
        return false;
    if (!ReadNumber(raise_, "flashDuration", path_, out_.m_FlashDuration, error))
        return false;
    if (!ReadNumber(raise_, "castDuration", path_, out_.m_CastDuration, error))
        return false;
    if (!ReadInt(raise_, "castSparks", path_, out_.m_CastSparks, error))
        return false;
    if (!ReadNumber(raise_, "castSparkSpeed", path_, out_.m_CastSparkSpeed, error))
        return false;
    if (!ReadColor(raise_, "color", path_, out_.m_Color, error))
        return false;
    if (!ReadColor(raise_, "flashColor", path_, out_.m_FlashColor, error))
        return false;
    if (!RequirePositive(out_.m_RuneRadius, path_ + ".runeRadius", error))
        return false;
    if (!RequirePositive(out_.m_RuneRadiusScale, path_ + ".runeRadiusScale", error))
        return false;
    if (!RequirePositive(out_.m_RuneDuration, path_ + ".runeDuration", error))
        return false;
    if (!RequirePositive(out_.m_RuneSpin, path_ + ".runeSpin", error))
        return false;
    if (!RequireCount(out_.m_ParticleCount, 1, 64, path_ + ".particleCount", error))
        return false;
    if (!RequirePositive(out_.m_ParticleLife, path_ + ".particleLife", error))
        return false;
    if (!RequirePositive(out_.m_ParticleSpeed, path_ + ".particleSpeed", error))
        return false;
    if (!RequirePositive(out_.m_ParticleSize, path_ + ".particleSize", error))
        return false;
    if (!RequirePositive(out_.m_FlashDuration, path_ + ".flashDuration", error))
        return false;
    if (!RequirePositive(out_.m_CastDuration, path_ + ".castDuration", error))
        return false;
    if (!RequireCount(out_.m_CastSparks, 0, 32, path_ + ".castSparks", error))
        return false;
    if (!RequirePositive(out_.m_CastSparkSpeed, path_ + ".castSparkSpeed", error))
        return false;
    return true;
}

bool LoadSoulBolt(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.soulBolt";
    if (!RequireField(root, "soulBolt", "effects", error) ||
        !RequireObject(root.at("soulBolt"), path_, error))
        return false;
    const Json& bolt_ = root.at("soulBolt");
    if (!RejectUnknown(bolt_,
                       {"trailLife", "trailWidth", "muzzleLife", "muzzleRadius", "muzzleSparks",
                        "muzzleSpeed", "impactSparks", "impactLife", "impactSpeed", "dissipateSparks",
                        "dissipateLife", "dissipateSpeed", "dissipatePad", "particleSize", "color",
                        "impactColor"},
                       path_, error))
        return false;
    SoulBoltFxDef& out_ = def.m_SoulBolt;
    if (!ReadNumber(bolt_, "trailLife", path_, out_.m_TrailLife, error))
        return false;
    if (!ReadNumber(bolt_, "trailWidth", path_, out_.m_TrailWidth, error))
        return false;
    if (!ReadNumber(bolt_, "muzzleLife", path_, out_.m_MuzzleLife, error))
        return false;
    if (!ReadNumber(bolt_, "muzzleRadius", path_, out_.m_MuzzleRadius, error))
        return false;
    if (!ReadInt(bolt_, "muzzleSparks", path_, out_.m_MuzzleSparks, error))
        return false;
    if (!ReadNumber(bolt_, "muzzleSpeed", path_, out_.m_MuzzleSpeed, error))
        return false;
    if (!ReadInt(bolt_, "impactSparks", path_, out_.m_ImpactSparks, error))
        return false;
    if (!ReadNumber(bolt_, "impactLife", path_, out_.m_ImpactLife, error))
        return false;
    if (!ReadNumber(bolt_, "impactSpeed", path_, out_.m_ImpactSpeed, error))
        return false;
    if (!ReadInt(bolt_, "dissipateSparks", path_, out_.m_DissipateSparks, error))
        return false;
    if (!ReadNumber(bolt_, "dissipateLife", path_, out_.m_DissipateLife, error))
        return false;
    if (!ReadNumber(bolt_, "dissipateSpeed", path_, out_.m_DissipateSpeed, error))
        return false;
    if (!ReadNumber(bolt_, "dissipatePad", path_, out_.m_DissipatePad, error))
        return false;
    if (!ReadNumber(bolt_, "particleSize", path_, out_.m_ParticleSize, error))
        return false;
    if (!ReadColor(bolt_, "color", path_, out_.m_Color, error))
        return false;
    if (!ReadColor(bolt_, "impactColor", path_, out_.m_ImpactColor, error))
        return false;
    if (!RequirePositive(out_.m_TrailLife, path_ + ".trailLife", error))
        return false;
    if (!RequirePositive(out_.m_TrailWidth, path_ + ".trailWidth", error))
        return false;
    if (!RequirePositive(out_.m_MuzzleLife, path_ + ".muzzleLife", error))
        return false;
    if (!RequirePositive(out_.m_MuzzleRadius, path_ + ".muzzleRadius", error))
        return false;
    if (!RequireCount(out_.m_MuzzleSparks, 0, 32, path_ + ".muzzleSparks", error))
        return false;
    if (!RequirePositive(out_.m_MuzzleSpeed, path_ + ".muzzleSpeed", error))
        return false;
    if (!RequireCount(out_.m_ImpactSparks, 0, 32, path_ + ".impactSparks", error))
        return false;
    if (!RequirePositive(out_.m_ImpactLife, path_ + ".impactLife", error))
        return false;
    if (!RequirePositive(out_.m_ImpactSpeed, path_ + ".impactSpeed", error))
        return false;
    if (!RequireCount(out_.m_DissipateSparks, 0, 32, path_ + ".dissipateSparks", error))
        return false;
    if (!RequirePositive(out_.m_DissipateLife, path_ + ".dissipateLife", error))
        return false;
    if (!RequirePositive(out_.m_DissipateSpeed, path_ + ".dissipateSpeed", error))
        return false;
    if (!RequireNonNegative(out_.m_DissipatePad, path_ + ".dissipatePad", error))
        return false;
    if (!RequirePositive(out_.m_ParticleSize, path_ + ".particleSize", error))
        return false;
    return true;
}

bool LoadHit(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.hit";
    if (!RequireField(root, "hit", "effects", error) || !RequireObject(root.at("hit"), path_, error))
        return false;
    const Json& hit_ = root.at("hit");
    if (!RejectUnknown(hit_,
                       {"flashDuration", "sparkCount", "sparkLife", "sparkSpeed", "sparkSize", "biasPad",
                        "playerKick", "playerKickDuration", "playerTrauma", "traumaCap", "flashColor",
                        "sparkColor"},
                       path_, error))
        return false;
    HitFxDef& out_ = def.m_Hit;
    if (!ReadNumber(hit_, "flashDuration", path_, out_.m_FlashDuration, error))
        return false;
    if (!ReadInt(hit_, "sparkCount", path_, out_.m_SparkCount, error))
        return false;
    if (!ReadNumber(hit_, "sparkLife", path_, out_.m_SparkLife, error))
        return false;
    if (!ReadNumber(hit_, "sparkSpeed", path_, out_.m_SparkSpeed, error))
        return false;
    if (!ReadNumber(hit_, "sparkSize", path_, out_.m_SparkSize, error))
        return false;
    if (!ReadNumber(hit_, "biasPad", path_, out_.m_BiasPad, error))
        return false;
    if (!ReadNumber(hit_, "playerKick", path_, out_.m_PlayerKick, error))
        return false;
    if (!ReadNumber(hit_, "playerKickDuration", path_, out_.m_PlayerKickDuration, error))
        return false;
    if (!ReadNumber(hit_, "playerTrauma", path_, out_.m_PlayerTrauma, error))
        return false;
    if (!ReadNumber(hit_, "traumaCap", path_, out_.m_TraumaCap, error))
        return false;
    if (!ReadColor(hit_, "flashColor", path_, out_.m_FlashColor, error))
        return false;
    if (!ReadColor(hit_, "sparkColor", path_, out_.m_SparkColor, error))
        return false;
    if (!RequirePositive(out_.m_FlashDuration, path_ + ".flashDuration", error))
        return false;
    if (!RequireCount(out_.m_SparkCount, 0, 32, path_ + ".sparkCount", error))
        return false;
    if (!RequirePositive(out_.m_SparkLife, path_ + ".sparkLife", error))
        return false;
    if (!RequirePositive(out_.m_SparkSpeed, path_ + ".sparkSpeed", error))
        return false;
    if (!RequirePositive(out_.m_SparkSize, path_ + ".sparkSize", error))
        return false;
    if (!RequireNonNegative(out_.m_BiasPad, path_ + ".biasPad", error))
        return false;
    if (!RequireNonNegative(out_.m_PlayerKick, path_ + ".playerKick", error))
        return false;
    if (out_.m_PlayerKick > 8.0f)
        return Fail(error, path_ + ".playerKick", "must be at most 8");
    if (!RequirePositive(out_.m_PlayerKickDuration, path_ + ".playerKickDuration", error))
        return false;
    if (out_.m_PlayerTrauma < 0.0f || out_.m_PlayerTrauma > 0.4f)
        return Fail(error, path_ + ".playerTrauma", "must be between 0 and 0.4");
    if (out_.m_TraumaCap < 0.0f || out_.m_TraumaCap > 0.4f)
        return Fail(error, path_ + ".traumaCap", "must be between 0 and 0.4");
    return true;
}

bool LoadDeath(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.death";
    if (!RequireField(root, "death", "effects", error) ||
        !RequireObject(root.at("death"), path_, error))
        return false;
    const Json& death_ = root.at("death");
    if (!RejectUnknown(death_,
                       {"enemyBurst", "enemyLife", "enemySpeed", "allyWisps", "allyLife", "allySpeed",
                        "corpseGlow", "glowRadius", "glowInnerRadius", "ringPad", "particleSize",
                        "enemyColor", "allyColor", "corpseColor"},
                       path_, error))
        return false;
    DeathFxDef& out_ = def.m_Death;
    if (!ReadInt(death_, "enemyBurst", path_, out_.m_EnemyBurst, error))
        return false;
    if (!ReadNumber(death_, "enemyLife", path_, out_.m_EnemyLife, error))
        return false;
    if (!ReadNumber(death_, "enemySpeed", path_, out_.m_EnemySpeed, error))
        return false;
    if (!ReadInt(death_, "allyWisps", path_, out_.m_AllyWisps, error))
        return false;
    if (!ReadNumber(death_, "allyLife", path_, out_.m_AllyLife, error))
        return false;
    if (!ReadNumber(death_, "allySpeed", path_, out_.m_AllySpeed, error))
        return false;
    if (!ReadNumber(death_, "corpseGlow", path_, out_.m_CorpseGlow, error))
        return false;
    if (!ReadNumber(death_, "glowRadius", path_, out_.m_GlowRadius, error))
        return false;
    if (!ReadNumber(death_, "glowInnerRadius", path_, out_.m_GlowInnerRadius, error))
        return false;
    if (!ReadNumber(death_, "ringPad", path_, out_.m_RingPad, error))
        return false;
    if (!ReadNumber(death_, "particleSize", path_, out_.m_ParticleSize, error))
        return false;
    if (!ReadColor(death_, "enemyColor", path_, out_.m_EnemyColor, error))
        return false;
    if (!ReadColor(death_, "allyColor", path_, out_.m_AllyColor, error))
        return false;
    if (!ReadColor(death_, "corpseColor", path_, out_.m_CorpseColor, error))
        return false;
    if (!RequireCount(out_.m_EnemyBurst, 0, 48, path_ + ".enemyBurst", error))
        return false;
    if (!RequirePositive(out_.m_EnemyLife, path_ + ".enemyLife", error))
        return false;
    if (!RequirePositive(out_.m_EnemySpeed, path_ + ".enemySpeed", error))
        return false;
    if (!RequireCount(out_.m_AllyWisps, 0, 48, path_ + ".allyWisps", error))
        return false;
    if (!RequirePositive(out_.m_AllyLife, path_ + ".allyLife", error))
        return false;
    if (!RequirePositive(out_.m_AllySpeed, path_ + ".allySpeed", error))
        return false;
    if (!RequireUnit(out_.m_CorpseGlow, path_ + ".corpseGlow", error))
        return false;
    if (!RequirePositive(out_.m_GlowRadius, path_ + ".glowRadius", error))
        return false;
    if (!RequirePositive(out_.m_GlowInnerRadius, path_ + ".glowInnerRadius", error))
        return false;
    if (!RequireNonNegative(out_.m_RingPad, path_ + ".ringPad", error))
        return false;
    if (!RequirePositive(out_.m_ParticleSize, path_ + ".particleSize", error))
        return false;
    return true;
}

bool LoadRelease(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.release";
    if (!RequireField(root, "release", "effects", error) ||
        !RequireObject(root.at("release"), path_, error))
        return false;
    const Json& release_ = root.at("release");
    if (!RejectUnknown(release_,
                       {"wispCount", "wispLife", "wispSpeed", "wispSize", "ringLifeScale", "ringPad",
                        "color"},
                       path_, error))
        return false;
    ReleaseFxDef& out_ = def.m_Release;
    if (!ReadInt(release_, "wispCount", path_, out_.m_WispCount, error))
        return false;
    if (!ReadNumber(release_, "wispLife", path_, out_.m_WispLife, error))
        return false;
    if (!ReadNumber(release_, "wispSpeed", path_, out_.m_WispSpeed, error))
        return false;
    if (!ReadNumber(release_, "wispSize", path_, out_.m_WispSize, error))
        return false;
    if (!ReadNumber(release_, "ringLifeScale", path_, out_.m_RingLifeScale, error))
        return false;
    if (!ReadNumber(release_, "ringPad", path_, out_.m_RingPad, error))
        return false;
    if (!ReadColor(release_, "color", path_, out_.m_Color, error))
        return false;
    if (!RequireCount(out_.m_WispCount, 0, 48, path_ + ".wispCount", error))
        return false;
    if (!RequirePositive(out_.m_WispLife, path_ + ".wispLife", error))
        return false;
    if (!RequirePositive(out_.m_WispSpeed, path_ + ".wispSpeed", error))
        return false;
    if (!RequirePositive(out_.m_WispSize, path_ + ".wispSize", error))
        return false;
    if (!RequirePositive(out_.m_RingLifeScale, path_ + ".ringLifeScale", error))
        return false;
    if (!RequireNonNegative(out_.m_RingPad, path_ + ".ringPad", error))
        return false;
    return true;
}

bool LoadOrders(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.orders";
    if (!RequireField(root, "orders", "effects", error) ||
        !RequireObject(root.at("orders"), path_, error))
        return false;
    const Json& orders_ = root.at("orders");
    if (!RejectUnknown(orders_,
                       {"assaultPulse", "assaultRadius", "recallRipple", "recallRadius", "assaultColor",
                        "recallColor"},
                       path_, error))
        return false;
    OrderFxDef& out_ = def.m_Orders;
    if (!ReadNumber(orders_, "assaultPulse", path_, out_.m_AssaultPulse, error))
        return false;
    if (!ReadNumber(orders_, "assaultRadius", path_, out_.m_AssaultRadius, error))
        return false;
    if (!ReadNumber(orders_, "recallRipple", path_, out_.m_RecallRipple, error))
        return false;
    if (!ReadNumber(orders_, "recallRadius", path_, out_.m_RecallRadius, error))
        return false;
    if (!ReadColor(orders_, "assaultColor", path_, out_.m_AssaultColor, error))
        return false;
    if (!ReadColor(orders_, "recallColor", path_, out_.m_RecallColor, error))
        return false;
    if (!RequirePositive(out_.m_AssaultPulse, path_ + ".assaultPulse", error))
        return false;
    if (!RequirePositive(out_.m_AssaultRadius, path_ + ".assaultRadius", error))
        return false;
    if (!RequirePositive(out_.m_RecallRipple, path_ + ".recallRipple", error))
        return false;
    if (!RequirePositive(out_.m_RecallRadius, path_ + ".recallRadius", error))
        return false;
    return true;
}

bool LoadArrows(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.arrows";
    if (!RequireField(root, "arrows", "effects", error) ||
        !RequireObject(root.at("arrows"), path_, error))
        return false;
    const Json& arrows_ = root.at("arrows");
    if (!RejectUnknown(arrows_,
                       {"trailLife", "trailWidth", "impactSparks", "impactLife", "impactSpeed",
                        "windupLife", "windupCooldown", "windupPad", "sparkSize", "enemyColor",
                        "allyColor", "windupColor"},
                       path_, error))
        return false;
    ArrowFxDef& out_ = def.m_Arrows;
    if (!ReadNumber(arrows_, "trailLife", path_, out_.m_TrailLife, error))
        return false;
    if (!ReadNumber(arrows_, "trailWidth", path_, out_.m_TrailWidth, error))
        return false;
    if (!ReadInt(arrows_, "impactSparks", path_, out_.m_ImpactSparks, error))
        return false;
    if (!ReadNumber(arrows_, "impactLife", path_, out_.m_ImpactLife, error))
        return false;
    if (!ReadNumber(arrows_, "impactSpeed", path_, out_.m_ImpactSpeed, error))
        return false;
    if (!ReadNumber(arrows_, "windupLife", path_, out_.m_WindupLife, error))
        return false;
    if (!ReadNumber(arrows_, "windupCooldown", path_, out_.m_WindupCooldown, error))
        return false;
    if (!ReadNumber(arrows_, "windupPad", path_, out_.m_WindupPad, error))
        return false;
    if (!ReadNumber(arrows_, "sparkSize", path_, out_.m_SparkSize, error))
        return false;
    if (!ReadColor(arrows_, "enemyColor", path_, out_.m_EnemyColor, error))
        return false;
    if (!ReadColor(arrows_, "allyColor", path_, out_.m_AllyColor, error))
        return false;
    if (!ReadColor(arrows_, "windupColor", path_, out_.m_WindupColor, error))
        return false;
    if (!RequirePositive(out_.m_TrailLife, path_ + ".trailLife", error))
        return false;
    if (!RequirePositive(out_.m_TrailWidth, path_ + ".trailWidth", error))
        return false;
    if (!RequireCount(out_.m_ImpactSparks, 0, 32, path_ + ".impactSparks", error))
        return false;
    if (!RequirePositive(out_.m_ImpactLife, path_ + ".impactLife", error))
        return false;
    if (!RequirePositive(out_.m_ImpactSpeed, path_ + ".impactSpeed", error))
        return false;
    if (!RequirePositive(out_.m_WindupLife, path_ + ".windupLife", error))
        return false;
    if (!RequirePositive(out_.m_WindupCooldown, path_ + ".windupCooldown", error))
        return false;
    if (!RequireNonNegative(out_.m_WindupPad, path_ + ".windupPad", error))
        return false;
    if (!RequirePositive(out_.m_SparkSize, path_ + ".sparkSize", error))
        return false;
    return true;
}

bool LoadAmbient(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.ambient";
    if (!RequireField(root, "ambient", "effects", error) ||
        !RequireObject(root.at("ambient"), path_, error))
        return false;
    const Json& ambient_ = root.at("ambient");
    if (!RejectUnknown(ambient_,
                       {"moteCount", "moteSpeed", "moteSize", "moteLifeMin", "moteLifeSpan", "moteDrag",
                        "moteVerticalScale", "fogBands", "fogAlpha", "fogSize", "fogSpeed", "vignette",
                        "moteColor", "fogColor"},
                       path_, error))
        return false;
    AmbientFxDef& out_ = def.m_Ambient;
    if (!ReadInt(ambient_, "moteCount", path_, out_.m_MoteCount, error))
        return false;
    if (!ReadNumber(ambient_, "moteSpeed", path_, out_.m_MoteSpeed, error))
        return false;
    if (!ReadNumber(ambient_, "moteSize", path_, out_.m_MoteSize, error))
        return false;
    if (!ReadNumber(ambient_, "moteLifeMin", path_, out_.m_MoteLifeMin, error))
        return false;
    if (!ReadNumber(ambient_, "moteLifeSpan", path_, out_.m_MoteLifeSpan, error))
        return false;
    if (!ReadNumber(ambient_, "moteDrag", path_, out_.m_MoteDrag, error))
        return false;
    if (!ReadNumber(ambient_, "moteVerticalScale", path_, out_.m_MoteVerticalScale, error))
        return false;
    if (!ReadInt(ambient_, "fogBands", path_, out_.m_FogBands, error))
        return false;
    if (!ReadNumber(ambient_, "fogAlpha", path_, out_.m_FogAlpha, error))
        return false;
    if (!ReadNumber(ambient_, "fogSize", path_, out_.m_FogSize, error))
        return false;
    if (!ReadNumber(ambient_, "fogSpeed", path_, out_.m_FogSpeed, error))
        return false;
    if (!ReadNumber(ambient_, "vignette", path_, out_.m_Vignette, error))
        return false;
    if (!ReadColor(ambient_, "moteColor", path_, out_.m_MoteColor, error))
        return false;
    if (!ReadColor(ambient_, "fogColor", path_, out_.m_FogColor, error))
        return false;
    if (!RequireCount(out_.m_MoteCount, 0, 128, path_ + ".moteCount", error))
        return false;
    if (!RequirePositive(out_.m_MoteSpeed, path_ + ".moteSpeed", error))
        return false;
    if (!RequirePositive(out_.m_MoteSize, path_ + ".moteSize", error))
        return false;
    if (!RequirePositive(out_.m_MoteLifeMin, path_ + ".moteLifeMin", error))
        return false;
    if (!RequireNonNegative(out_.m_MoteLifeSpan, path_ + ".moteLifeSpan", error))
        return false;
    if (!RequireNonNegative(out_.m_MoteDrag, path_ + ".moteDrag", error))
        return false;
    if (!RequireNonNegative(out_.m_MoteVerticalScale, path_ + ".moteVerticalScale", error))
        return false;
    if (!RequireCount(out_.m_FogBands, 0, 8, path_ + ".fogBands", error))
        return false;
    if (!RequireUnit(out_.m_FogAlpha, path_ + ".fogAlpha", error))
        return false;
    if (!RequirePositive(out_.m_FogSize, path_ + ".fogSize", error))
        return false;
    if (!RequireNonNegative(out_.m_FogSpeed, path_ + ".fogSpeed", error))
        return false;
    if (!RequireUnit(out_.m_Vignette, path_ + ".vignette", error))
        return false;
    return true;
}

bool LoadHud(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.hud";
    if (!RequireField(root, "hud", "effects", error) || !RequireObject(root.at("hud"), path_, error))
        return false;
    const Json& hud_ = root.at("hud");
    if (!RejectUnknown(hud_, {"slotPulse", "healthFlash", "healthShake", "bannerFade", "toastDuration"},
                       path_, error))
        return false;
    HudFxDef& out_ = def.m_Hud;
    if (!ReadNumber(hud_, "slotPulse", path_, out_.m_SlotPulse, error))
        return false;
    if (!ReadNumber(hud_, "healthFlash", path_, out_.m_HealthFlash, error))
        return false;
    if (!ReadNumber(hud_, "healthShake", path_, out_.m_HealthShake, error))
        return false;
    if (!ReadNumber(hud_, "bannerFade", path_, out_.m_BannerFade, error))
        return false;
    if (!ReadNumber(hud_, "toastDuration", path_, out_.m_ToastDuration, error))
        return false;
    if (!RequirePositive(out_.m_SlotPulse, path_ + ".slotPulse", error))
        return false;
    if (!RequirePositive(out_.m_HealthFlash, path_ + ".healthFlash", error))
        return false;
    if (!RequireNonNegative(out_.m_HealthShake, path_ + ".healthShake", error))
        return false;
    if (out_.m_HealthShake > 8.0f)
        return Fail(error, path_ + ".healthShake", "must be at most 8");
    if (!RequirePositive(out_.m_BannerFade, path_ + ".bannerFade", error))
        return false;
    if (!RequirePositive(out_.m_ToastDuration, path_ + ".toastDuration", error))
        return false;
    return true;
}

bool LoadCamera(const Json& root, EffectsDef& def, std::string& error)
{
    const std::string path_ = "effects.camera";
    if (!RequireField(root, "camera", "effects", error) ||
        !RequireObject(root.at("camera"), path_, error))
        return false;
    const Json& camera_ = root.at("camera");
    if (!RejectUnknown(camera_, {"shakeMaxOffset", "shakeMaxAngle", "shakeDecay"}, path_, error))
        return false;
    CameraFxDef& out_ = def.m_Camera;
    if (!ReadNumber(camera_, "shakeMaxOffset", path_, out_.m_ShakeMaxOffset, error))
        return false;
    if (!ReadNumber(camera_, "shakeMaxAngle", path_, out_.m_ShakeMaxAngle, error))
        return false;
    if (!ReadNumber(camera_, "shakeDecay", path_, out_.m_ShakeDecay, error))
        return false;
    if (!RequireNonNegative(out_.m_ShakeMaxOffset, path_ + ".shakeMaxOffset", error))
        return false;
    if (out_.m_ShakeMaxOffset > 8.0f)
        return Fail(error, path_ + ".shakeMaxOffset", "must be at most 8");
    if (!RequireNonNegative(out_.m_ShakeMaxAngle, path_ + ".shakeMaxAngle", error))
        return false;
    if (out_.m_ShakeMaxAngle > 0.04f)
        return Fail(error, path_ + ".shakeMaxAngle", "must be at most 0.04");
    if (!RequirePositive(out_.m_ShakeDecay, path_ + ".shakeDecay", error))
        return false;
    return true;
}

} // namespace

bool LoadEffects(const std::filesystem::path& path, EffectsDef& def, std::string& error)
{
    def = {};
    Json root_;
    if (!ParseFile(path, root_, error))
        return false;
    if (!RequireObject(root_, "effects", error))
        return false;
    if (!RejectUnknown(root_,
                       {"pool", "reduce", "burst", "raise", "soulBolt", "hit", "death", "release",
                        "orders", "arrows", "ambient", "hud", "camera"},
                       "effects", error))
        return false;
    if (!LoadPool(root_, def, error))
        return false;
    if (!LoadReduce(root_, def, error))
        return false;
    if (!LoadBurst(root_, def, error))
        return false;
    if (!LoadRaise(root_, def, error))
        return false;
    if (!LoadSoulBolt(root_, def, error))
        return false;
    if (!LoadHit(root_, def, error))
        return false;
    if (!LoadDeath(root_, def, error))
        return false;
    if (!LoadRelease(root_, def, error))
        return false;
    if (!LoadOrders(root_, def, error))
        return false;
    if (!LoadArrows(root_, def, error))
        return false;
    if (!LoadAmbient(root_, def, error))
        return false;
    if (!LoadHud(root_, def, error))
        return false;
    if (!LoadCamera(root_, def, error))
        return false;
    return true;
}

} // namespace Rn
