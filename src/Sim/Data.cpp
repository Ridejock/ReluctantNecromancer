#include "Data.h"

#include <array>
#include "Ui/TutorialData.h"

#include <cmath>
#include <tuple>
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

bool ConvertInterval(f32 seconds, i32& ticks, bool allowZero, const std::string& path,
                     std::string& error)
{
    if (!std::isfinite(seconds))
        return Fail(error, path, "interval must be finite");
    if (seconds < 0.0f)
        return Fail(error, path, "interval must not be negative");
    if (seconds == 0.0f) {
        if (!allowZero)
            return Fail(error, path, "interval must be positive");
        ticks = 0;
        return true;
    }
    const f64 raw_ = static_cast<f64>(seconds) * static_cast<f64>(kSimHz);
    if (raw_ > static_cast<f64>(std::numeric_limits<i32>::max() - 1))
        return Fail(error, path, "interval overflows tick count");
    const i32 rounded_ = static_cast<i32>(raw_ + 0.5);
    if (rounded_ <= 0)
        return Fail(error, path, "interval rounds to 0 ticks");
    ticks = rounded_;
    return true;
}

bool RequirePositive(f32 value, const std::string& path, std::string& error)
{
    if (!(value > 0.0f) || !std::isfinite(value))
        return Fail(error, path, "must be positive");
    return true;
}

bool ParseRole(const std::string& text, UnitRole& role, Faction& faction, const std::string& path,
               std::string& error)
{
    if (text == "player") {
        role = UnitRole::Player;
        faction = Faction::Player;
        return true;
    }
    if (text == "infantry") {
        role = UnitRole::Infantry;
        return true;
    }
    if (text == "archer") {
        role = UnitRole::Archer;
        return true;
    }
    if (text == "shieldbearer") {
        role = UnitRole::Shieldbearer;
        return true;
    }
    return Fail(error, path, "unknown role '" + text + "'");
}

bool ParseFaction(const std::string& text, Faction& faction, const std::string& path,
                  std::string& error)
{
    if (text == "player") {
        faction = Faction::Player;
        return true;
    }
    if (text == "enemy") {
        faction = Faction::Enemy;
        return true;
    }
    if (text == "ally") {
        faction = Faction::Ally;
        return true;
    }
    return Fail(error, path, "unknown faction '" + text + "'");
}

bool LoadUnits(const Json& root, Catalog& catalog, std::string& error)
{
    const std::string path_ = "units";
    if (!RequireObject(root, path_, error))
        return false;
    if (!RejectUnknown(root, {"units", "attackTypes"}, path_, error))
        return false;
    if (root.contains("attackTypes")) {
        const Json& types_ = root.at("attackTypes");
        if (!RequireObject(types_, "units.attackTypes", error))
            return false;
        for (auto it_ = types_.begin(); it_ != types_.end(); ++it_) {
            const std::string typePath_ = "units.attackTypes." + it_.key();
            if (!RequireObject(it_.value(), typePath_, error) ||
                !RejectUnknown(it_.value(),
                               {"kind", "radius", "arcDegrees", "damage", "braceMs", "windupMs",
                                "sweepMs", "recoveryMs", "knockback", "tickMs", "lifetimeMs",
                                "gatherMs", "invocationMs", "releaseMs", "stunMs", "cooldownMs",
                                "channelMs"},
                               typePath_, error))
                return false;
            std::string kind_;
            if (!ReadString(it_.value(), "kind", typePath_, kind_, error))
                return false;
            if (kind_ == "ground") {
                if (!RejectUnknown(it_.value(),
                                   {"kind", "radius", "damage", "tickMs", "lifetimeMs", "gatherMs",
                                    "invocationMs", "releaseMs", "recoveryMs"},
                                   typePath_, error))
                    return false;
                GroundDef ground_;
                f32 tick_ = 0.0f, lifetime_ = 0.0f, gather_ = 0.0f, invocation_ = 0.0f;
                f32 release_ = 0.0f, recovery_ = 0.0f;
                if (!ReadNumber(it_.value(), "radius", typePath_, ground_.m_Radius, error) ||
                    !ReadInt(it_.value(), "damage", typePath_, ground_.m_Damage, error) ||
                    !ReadNumber(it_.value(), "tickMs", typePath_, tick_, error) ||
                    !ReadNumber(it_.value(), "lifetimeMs", typePath_, lifetime_, error) ||
                    !ReadNumber(it_.value(), "gatherMs", typePath_, gather_, error) ||
                    !ReadNumber(it_.value(), "invocationMs", typePath_, invocation_, error) ||
                    !ReadNumber(it_.value(), "releaseMs", typePath_, release_, error) ||
                    !ReadNumber(it_.value(), "recoveryMs", typePath_, recovery_, error))
                    return false;
                if (!(ground_.m_Radius > 0.0f))
                    return Fail(error, typePath_ + ".radius", "must be positive");
                if (ground_.m_Damage < 0)
                    return Fail(error, typePath_ + ".damage", "must not be negative");
                const std::array<std::tuple<const char*, f32, i32*>, 6> groundTimings_{{
                    {"tickMs", tick_, &ground_.m_TickIntervalTicks},
                    {"lifetimeMs", lifetime_, &ground_.m_LifetimeTicks},
                    {"gatherMs", gather_, &ground_.m_GatherTicks},
                    {"invocationMs", invocation_, &ground_.m_InvocationTicks},
                    {"releaseMs", release_, &ground_.m_ReleaseTicks},
                    {"recoveryMs", recovery_, &ground_.m_RecoveryTicks},
                }};
                for (const auto& [name_, ms_, ticks_] : groundTimings_) {
                    if (!ConvertInterval(ms_ / 1000.0f, *ticks_, false, typePath_ + "." + name_, error))
                        return false;
                }
                // The zone must tick at least once, and the last tick must fall before it expires.
                if (ground_.m_LifetimeTicks <= ground_.m_TickIntervalTicks)
                    return Fail(error, typePath_ + ".lifetimeMs", "must be longer than tickMs");
                AttackTypeDef type_;
                type_.m_Id = it_.key();
                type_.m_Ground = ground_;
                catalog.m_AttackTypes.push_back(type_);
                continue;
            }
            if (kind_ == "severance") {
                if (!RejectUnknown(it_.value(),
                                   {"kind", "radius", "stunMs", "cooldownMs", "gatherMs",
                                    "channelMs", "releaseMs", "recoveryMs"},
                                   typePath_, error))
                    return false;
                SeveranceDef severance_;
                f32 stun_ = 0.0f, cooldown_ = 0.0f, gather_ = 0.0f, channel_ = 0.0f;
                f32 release_ = 0.0f, recovery_ = 0.0f;
                if (!ReadNumber(it_.value(), "radius", typePath_, severance_.m_Radius, error) ||
                    !ReadNumber(it_.value(), "stunMs", typePath_, stun_, error) ||
                    !ReadNumber(it_.value(), "cooldownMs", typePath_, cooldown_, error) ||
                    !ReadNumber(it_.value(), "gatherMs", typePath_, gather_, error) ||
                    !ReadNumber(it_.value(), "channelMs", typePath_, channel_, error) ||
                    !ReadNumber(it_.value(), "releaseMs", typePath_, release_, error) ||
                    !ReadNumber(it_.value(), "recoveryMs", typePath_, recovery_, error))
                    return false;
                if (!(severance_.m_Radius > 0.0f))
                    return Fail(error, typePath_ + ".radius", "must be positive");
                const std::array<std::tuple<const char*, f32, i32*>, 6> severanceTimings_{{
                    {"stunMs", stun_, &severance_.m_StunTicks},
                    {"cooldownMs", cooldown_, &severance_.m_CooldownTicks},
                    {"gatherMs", gather_, &severance_.m_GatherTicks},
                    {"channelMs", channel_, &severance_.m_ChannelTicks},
                    {"releaseMs", release_, &severance_.m_ReleaseTicks},
                    {"recoveryMs", recovery_, &severance_.m_RecoveryTicks},
                }};
                for (const auto& [name_, ms_, ticks_] : severanceTimings_) {
                    if (!ConvertInterval(ms_ / 1000.0f, *ticks_, false, typePath_ + "." + name_, error))
                        return false;
                }
                AttackTypeDef type_;
                type_.m_Id = it_.key();
                type_.m_Severance = severance_;
                catalog.m_AttackTypes.push_back(type_);
                continue;
            }
            if (kind_ != "sweep")
                return Fail(error, typePath_ + ".kind", "unknown attack kind '" + kind_ + "'");
            if (!RejectUnknown(it_.value(),
                               {"kind", "radius", "arcDegrees", "damage", "braceMs", "windupMs",
                                "sweepMs", "recoveryMs", "knockback"},
                               typePath_, error))
                return false;
            SweepDef sweep_;
            f32 brace_ = 0.0f, windup_ = 0.0f, sweepMs_ = 0.0f, recovery_ = 0.0f;
            if (!ReadNumber(it_.value(), "radius", typePath_, sweep_.m_Radius, error) ||
                !ReadNumber(it_.value(), "arcDegrees", typePath_, sweep_.m_ArcDegrees, error) ||
                !ReadInt(it_.value(), "damage", typePath_, sweep_.m_Damage, error) ||
                !ReadNumber(it_.value(), "braceMs", typePath_, brace_, error) ||
                !ReadNumber(it_.value(), "windupMs", typePath_, windup_, error) ||
                !ReadNumber(it_.value(), "sweepMs", typePath_, sweepMs_, error) ||
                !ReadNumber(it_.value(), "recoveryMs", typePath_, recovery_, error) ||
                !ReadNumber(it_.value(), "knockback", typePath_, sweep_.m_Knockback, error))
                return false;
            if (!(sweep_.m_Radius > 0.0f))
                return Fail(error, typePath_ + ".radius", "must be positive");
            if (!(sweep_.m_ArcDegrees > 0.0f) || sweep_.m_ArcDegrees > 360.0f)
                return Fail(error, typePath_ + ".arcDegrees", "must be in (0, 360]");
            if (sweep_.m_Damage < 0)
                return Fail(error, typePath_ + ".damage", "must not be negative");
            if (sweep_.m_Knockback < 0.0f || sweep_.m_Knockback > 8.0f)
                return Fail(error, typePath_ + ".knockback", "must be in [0, 8]");
            const std::array<std::tuple<const char*, f32, i32*>, 4> timings_{{
                {"braceMs", brace_, &sweep_.m_BraceTicks},
                {"windupMs", windup_, &sweep_.m_WindupTicks},
                {"sweepMs", sweepMs_, &sweep_.m_SweepTicks},
                {"recoveryMs", recovery_, &sweep_.m_RecoveryTicks},
            }};
            for (const auto& [name_, ms_, ticks_] : timings_) {
                if (!ConvertInterval(ms_ / 1000.0f, *ticks_, false, typePath_ + "." + name_, error))
                    return false;
            }
            catalog.m_AttackTypes.push_back({it_.key(), sweep_, std::nullopt, std::nullopt});
        }
    }
    if (!RequireField(root, "units", path_, error))
        return false;
    if (!root.at("units").is_array())
        return Fail(error, path_ + ".units", "expected array");

    catalog.m_Units.clear();
    i32 index_ = 0;
    for (const Json& item_ : root.at("units")) {
        const std::string itemPath_ = path_ + ".units[" + std::to_string(index_) + "]";
        if (!RequireObject(item_, itemPath_, error))
            return false;
        if (!RejectUnknown(item_,
                           {"id", "role", "faction", "health", "speed", "radius", "attackDamage",
                            "attackRange", "attackInterval", "aggroRange", "raisesTo", "slotCost",
                            "projectileSpeed", "projectileRadius", "windup", "preferredRange",
                            "minRange", "repositionDistance", "hysteresis", "presence",
                            "attackType", "bossDefeat"},
                           itemPath_, error))
            return false;

        UnitDef def_;
        std::string roleText_;
        std::string factionText_;
        f32 interval_ = 0.0f;
        if (!ReadString(item_, "id", itemPath_, def_.m_Id, error))
            return false;
        if (!ReadString(item_, "role", itemPath_, roleText_, error))
            return false;
        if (!ParseRole(roleText_, def_.m_Role, def_.m_Faction, itemPath_ + ".role", error))
            return false;
        if (!ReadString(item_, "faction", itemPath_, factionText_, error))
            return false;
        if (!ParseFaction(factionText_, def_.m_Faction, itemPath_ + ".faction", error))
            return false;
        if (!ReadInt(item_, "health", itemPath_, def_.m_Health, error))
            return false;
        if (!ReadNumber(item_, "speed", itemPath_, def_.m_Speed, error))
            return false;
        if (!ReadNumber(item_, "radius", itemPath_, def_.m_Radius, error))
            return false;
        if (!ReadInt(item_, "attackDamage", itemPath_, def_.m_AttackDamage, error))
            return false;
        if (!ReadNumber(item_, "attackRange", itemPath_, def_.m_AttackRange, error))
            return false;
        if (!ReadNumber(item_, "attackInterval", itemPath_, interval_, error))
            return false;
        const bool allowZeroInterval_ = def_.m_Faction == Faction::Player;
        if (!ConvertInterval(interval_, def_.m_AttackIntervalTicks, allowZeroInterval_,
                             itemPath_ + ".attackInterval", error))
            return false;
        if (!ReadNumber(item_, "aggroRange", itemPath_, def_.m_AggroRange, error))
            return false;
        if (item_.contains("bossDefeat") &&
            !ReadBool(item_, "bossDefeat", itemPath_, def_.m_BossDefeat, error))
            return false;
        if (def_.m_BossDefeat && item_.contains("raisesTo"))
            return Fail(error, itemPath_ + ".raisesTo", "a boss defeat unit cannot be raised");
        if (item_.contains("raisesTo")) {
            if (!ReadString(item_, "raisesTo", itemPath_, def_.m_RaisesTo, error, false))
                return false;
            if (def_.m_RaisesTo.empty())
                return Fail(error, itemPath_ + ".raisesTo", "raisesTo must not be empty");
        }
        if (item_.contains("attackType")) {
            std::string type_;
            if (!ReadString(item_, "attackType", itemPath_, type_, error))
                return false;
            const AttackTypeDef* found_ = nullptr;
            for (const AttackTypeDef& candidate_ : catalog.m_AttackTypes) {
                if (candidate_.m_Id == type_)
                    found_ = &candidate_;
            }
            if (found_ == nullptr)
                return Fail(error, itemPath_ + ".attackType", "unknown attack type '" + type_ + "'");
            if (def_.m_Faction != Faction::Enemy)
                return Fail(error, itemPath_ + ".attackType", "attack types are only valid on Crown enemy units");
            if (found_->m_Ground)
                def_.m_Ground = found_->m_Ground;
            else if (found_->m_Severance)
                def_.m_Severance = found_->m_Severance;
            else
                def_.m_Sweep = found_->m_Sweep;
        }
        if (item_.contains("presence")) {
            const std::string presencePath_ = itemPath_ + ".presence";
            const Json& presence_ = item_.at("presence");
            PresenceDef value_;
            if (!RequireObject(presence_, presencePath_, error) ||
                !RejectUnknown(presence_, {"radius", "strength"}, presencePath_, error) ||
                !ReadNumber(presence_, "radius", presencePath_, value_.m_Radius, error) ||
                !ReadNumber(presence_, "strength", presencePath_, value_.m_Strength, error))
                return false;
            if (def_.m_Faction != Faction::Enemy)
                return Fail(error, presencePath_, "presence is only valid on Crown enemy units");
            if (value_.m_Radius <= def_.m_Radius)
                return Fail(error, presencePath_ + ".radius", "must be greater than the unit radius");
            if (value_.m_Strength <= 0.0f || value_.m_Strength > 1.0f)
                return Fail(error, presencePath_ + ".strength", "must be in (0, 1]");
            def_.m_Presence = value_;
        }
        if (!ReadInt(item_, "slotCost", itemPath_, def_.m_SlotCost, error, false))
            return false;
        const bool archer_ = def_.m_Role == UnitRole::Archer;
        f32 windup_ = 0.0f;
        if (!ReadNumber(item_, "projectileSpeed", itemPath_, def_.m_ProjectileSpeed, error, archer_))
            return false;
        if (!ReadNumber(item_, "projectileRadius", itemPath_, def_.m_ProjectileRadius, error, archer_))
            return false;
        if (!ReadNumber(item_, "windup", itemPath_, windup_, error, archer_))
            return false;
        if (archer_ &&
            !ConvertInterval(windup_, def_.m_WindupTicks, false, itemPath_ + ".windup", error))
            return false;
        if (!ReadNumber(item_, "preferredRange", itemPath_, def_.m_PreferredRange, error, archer_))
            return false;
        if (!ReadNumber(item_, "minRange", itemPath_, def_.m_MinRange, error, archer_))
            return false;
        if (!ReadNumber(item_, "repositionDistance", itemPath_, def_.m_RepositionDistance, error,
                        archer_))
            return false;
        if (!ReadNumber(item_, "hysteresis", itemPath_, def_.m_Hysteresis, error, archer_))
            return false;
        if (archer_) {
            if (!RequirePositive(def_.m_ProjectileSpeed, itemPath_ + ".projectileSpeed", error))
                return false;
            if (!RequirePositive(def_.m_ProjectileRadius, itemPath_ + ".projectileRadius", error))
                return false;
            if (!RequirePositive(def_.m_PreferredRange, itemPath_ + ".preferredRange", error))
                return false;
            if (!RequirePositive(def_.m_MinRange, itemPath_ + ".minRange", error))
                return false;
            if (!RequirePositive(def_.m_RepositionDistance, itemPath_ + ".repositionDistance", error))
                return false;
            if (!RequirePositive(def_.m_Hysteresis, itemPath_ + ".hysteresis", error))
                return false;
            if (def_.m_PreferredRange > def_.m_AttackRange)
                return Fail(error, itemPath_ + ".preferredRange",
                            "preferredRange must not exceed attackRange");
            if (def_.m_MinRange >= def_.m_PreferredRange)
                return Fail(error, itemPath_ + ".minRange", "minRange must be below preferredRange");
        } else if (item_.contains("projectileSpeed") || item_.contains("projectileRadius") ||
                   item_.contains("windup") || item_.contains("preferredRange") ||
                   item_.contains("minRange") || item_.contains("repositionDistance") ||
                   item_.contains("hysteresis")) {
            return Fail(error, itemPath_, "ranged fields are only valid on archers");
        }
        if (def_.m_Health <= 0)
            return Fail(error, itemPath_ + ".health", "health must be positive");
        if (!RequirePositive(def_.m_Speed, itemPath_ + ".speed", error))
            return false;
        if (!RequirePositive(def_.m_Radius, itemPath_ + ".radius", error))
            return false;
        if (def_.m_AttackDamage < 0)
            return Fail(error, itemPath_ + ".attackDamage", "attackDamage must not be negative");
        if (def_.m_AttackRange < 0.0f)
            return Fail(error, itemPath_ + ".attackRange", "attackRange must not be negative");
        if (def_.m_AggroRange < 0.0f)
            return Fail(error, itemPath_ + ".aggroRange", "aggroRange must not be negative");
        if (def_.m_SlotCost < 1)
            return Fail(error, itemPath_ + ".slotCost", "slotCost must be at least 1");
        if (catalog.FindUnit(def_.m_Id) != nullptr)
            return Fail(error, itemPath_ + ".id", "duplicate unit id '" + def_.m_Id + "'");
        catalog.m_Units.push_back(def_);
        ++index_;
    }
    if (catalog.m_Units.empty())
        return Fail(error, path_ + ".units", "at least one unit is required");
    return true;
}

bool LoadCombat(const Json& root, Catalog& catalog, std::string& error)
{
    const std::string path_ = "combat";
    if (!RequireObject(root, path_, error))
        return false;
    if (!RejectUnknown(root,
                       {"soulBolt", "raise", "player", "orders", "crowd", "arrows", "carry", "stuck"},
                       path_, error))
        return false;

    if (!RequireField(root, "soulBolt", path_, error) ||
        !RequireObject(root.at("soulBolt"), path_ + ".soulBolt", error))
        return false;
    const Json& bolt_ = root.at("soulBolt");
    if (!RejectUnknown(bolt_, {"damage", "interval", "speed", "radius", "range"}, path_ + ".soulBolt",
                       error))
        return false;
    f32 interval_ = 0.0f;
    if (!ReadInt(bolt_, "damage", path_ + ".soulBolt", catalog.m_Combat.m_SoulBolt.m_Damage, error))
        return false;
    if (!ReadNumber(bolt_, "interval", path_ + ".soulBolt", interval_, error))
        return false;
    if (!ConvertInterval(interval_, catalog.m_Combat.m_SoulBolt.m_IntervalTicks, false,
                         path_ + ".soulBolt.interval", error))
        return false;
    if (!ReadNumber(bolt_, "speed", path_ + ".soulBolt", catalog.m_Combat.m_SoulBolt.m_Speed, error))
        return false;
    if (!ReadNumber(bolt_, "radius", path_ + ".soulBolt", catalog.m_Combat.m_SoulBolt.m_Radius, error))
        return false;
    if (!ReadNumber(bolt_, "range", path_ + ".soulBolt", catalog.m_Combat.m_SoulBolt.m_Range, error))
        return false;

    if (!RequireField(root, "raise", path_, error) ||
        !RequireObject(root.at("raise"), path_ + ".raise", error))
        return false;
    const Json& raise_ = root.at("raise");
    if (!RejectUnknown(raise_, {"castRange", "radius", "maxPerCast", "cooldown", "riseTime"},
                       path_ + ".raise", error))
        return false;
    f32 cooldown_ = 0.0f;
    f32 rise_ = 0.0f;
    if (!ReadNumber(raise_, "castRange", path_ + ".raise", catalog.m_Combat.m_Raise.m_CastRange, error))
        return false;
    if (!ReadNumber(raise_, "radius", path_ + ".raise", catalog.m_Combat.m_Raise.m_Radius, error))
        return false;
    if (!ReadInt(raise_, "maxPerCast", path_ + ".raise", catalog.m_Combat.m_Raise.m_MaxPerCast, error))
        return false;
    if (!ReadNumber(raise_, "cooldown", path_ + ".raise", cooldown_, error))
        return false;
    if (!ReadNumber(raise_, "riseTime", path_ + ".raise", rise_, error))
        return false;
    if (!ConvertInterval(cooldown_, catalog.m_Combat.m_Raise.m_CooldownTicks, false,
                         path_ + ".raise.cooldown", error))
        return false;
    if (!ConvertInterval(rise_, catalog.m_Combat.m_Raise.m_RiseTicks, false, path_ + ".raise.riseTime",
                         error))
        return false;

    if (!RequireField(root, "player", path_, error) ||
        !RequireObject(root.at("player"), path_ + ".player", error))
        return false;
    const Json& player_ = root.at("player");
    if (!RejectUnknown(player_, {"hitInvuln"}, path_ + ".player", error))
        return false;
    f32 invuln_ = 0.0f;
    if (!ReadNumber(player_, "hitInvuln", path_ + ".player", invuln_, error))
        return false;
    if (!ConvertInterval(invuln_, catalog.m_Combat.m_Player.m_HitInvulnTicks, true,
                         path_ + ".player.hitInvuln", error))
        return false;

    if (!RequireField(root, "orders", path_, error) ||
        !RequireObject(root.at("orders"), path_ + ".orders", error))
        return false;
    const Json& orders_ = root.at("orders");
    if (!RejectUnknown(orders_, {"recallFollow", "recallLeash", "assaultHold", "assaultEngage"},
                       path_ + ".orders", error))
        return false;
    if (!ReadNumber(orders_, "recallFollow", path_ + ".orders", catalog.m_Combat.m_Orders.m_RecallFollow,
                    error))
        return false;
    if (!ReadNumber(orders_, "recallLeash", path_ + ".orders", catalog.m_Combat.m_Orders.m_RecallLeash,
                    error))
        return false;
    if (!ReadNumber(orders_, "assaultHold", path_ + ".orders", catalog.m_Combat.m_Orders.m_AssaultHold,
                    error))
        return false;
    if (!ReadNumber(orders_, "assaultEngage", path_ + ".orders",
                    catalog.m_Combat.m_Orders.m_AssaultEngage, error))
        return false;

    if (catalog.m_Combat.m_SoulBolt.m_Damage <= 0)
        return Fail(error, path_ + ".soulBolt.damage", "damage must be positive");
    if (!RequirePositive(catalog.m_Combat.m_SoulBolt.m_Speed, path_ + ".soulBolt.speed", error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_SoulBolt.m_Radius, path_ + ".soulBolt.radius", error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_SoulBolt.m_Range, path_ + ".soulBolt.range", error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Raise.m_CastRange, path_ + ".raise.castRange", error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Raise.m_Radius, path_ + ".raise.radius", error))
        return false;
    if (catalog.m_Combat.m_Raise.m_MaxPerCast < 1)
        return Fail(error, path_ + ".raise.maxPerCast", "maxPerCast must be at least 1");
    if (!RequirePositive(catalog.m_Combat.m_Orders.m_RecallFollow, path_ + ".orders.recallFollow",
                         error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Orders.m_RecallLeash, path_ + ".orders.recallLeash", error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Orders.m_AssaultHold, path_ + ".orders.assaultHold", error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Orders.m_AssaultEngage, path_ + ".orders.assaultEngage",
                         error))
        return false;

    if (!RequireField(root, "crowd", path_, error) ||
        !RequireObject(root.at("crowd"), path_ + ".crowd", error))
        return false;
    const Json& crowd_ = root.at("crowd");
    if (!RejectUnknown(crowd_, {"playerPassPush", "allySoftPush"}, path_ + ".crowd", error))
        return false;
    if (!ReadNumber(crowd_, "playerPassPush", path_ + ".crowd",
                    catalog.m_Combat.m_Crowd.m_PlayerPassPush, error))
        return false;
    if (!ReadNumber(crowd_, "allySoftPush", path_ + ".crowd", catalog.m_Combat.m_Crowd.m_AllySoftPush,
                    error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Crowd.m_PlayerPassPush, path_ + ".crowd.playerPassPush",
                         error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Crowd.m_AllySoftPush, path_ + ".crowd.allySoftPush",
                         error))
        return false;

    if (!RequireField(root, "arrows", path_, error) ||
        !RequireObject(root.at("arrows"), path_ + ".arrows", error))
        return false;
    const Json& arrows_ = root.at("arrows");
    if (!RejectUnknown(arrows_, {"rangePadding"}, path_ + ".arrows", error))
        return false;
    if (!ReadNumber(arrows_, "rangePadding", path_ + ".arrows",
                    catalog.m_Combat.m_Arrows.m_RangePadding, error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Arrows.m_RangePadding, path_ + ".arrows.rangePadding",
                         error))
        return false;

    if (!RequireField(root, "carry", path_, error) ||
        !RequireObject(root.at("carry"), path_ + ".carry", error))
        return false;
    const Json& carry_ = root.at("carry");
    if (!RejectUnknown(carry_, {"offsetX", "offsetY", "spacing", "columns"}, path_ + ".carry", error))
        return false;
    if (!ReadNumber(carry_, "offsetX", path_ + ".carry", catalog.m_Combat.m_Carry.m_OffsetX, error))
        return false;
    if (!ReadNumber(carry_, "offsetY", path_ + ".carry", catalog.m_Combat.m_Carry.m_OffsetY, error))
        return false;
    if (!ReadNumber(carry_, "spacing", path_ + ".carry", catalog.m_Combat.m_Carry.m_Spacing, error))
        return false;
    if (!ReadInt(carry_, "columns", path_ + ".carry", catalog.m_Combat.m_Carry.m_Columns, error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Carry.m_Spacing, path_ + ".carry.spacing", error))
        return false;
    if (catalog.m_Combat.m_Carry.m_Columns < 1)
        return Fail(error, path_ + ".carry.columns", "columns must be at least 1");

    if (!RequireField(root, "stuck", path_, error) ||
        !RequireObject(root.at("stuck"), path_ + ".stuck", error))
        return false;
    const Json& stuck_ = root.at("stuck");
    if (!RejectUnknown(stuck_, {"ticks", "minProgress", "sidestep"}, path_ + ".stuck", error))
        return false;
    if (!ReadInt(stuck_, "ticks", path_ + ".stuck", catalog.m_Combat.m_Stuck.m_Ticks, error))
        return false;
    if (!ReadNumber(stuck_, "minProgress", path_ + ".stuck", catalog.m_Combat.m_Stuck.m_MinProgress,
                    error))
        return false;
    if (!ReadNumber(stuck_, "sidestep", path_ + ".stuck", catalog.m_Combat.m_Stuck.m_Sidestep, error))
        return false;
    if (catalog.m_Combat.m_Stuck.m_Ticks < 1)
        return Fail(error, path_ + ".stuck.ticks", "ticks must be at least 1");
    if (!RequirePositive(catalog.m_Combat.m_Stuck.m_MinProgress, path_ + ".stuck.minProgress", error))
        return false;
    if (!RequirePositive(catalog.m_Combat.m_Stuck.m_Sidestep, path_ + ".stuck.sidestep", error))
        return false;
    return true;
}

bool InsideArena(const EncounterDef& encounter, const Vec2& position)
{
    return position.x >= 0.0f && position.y >= 0.0f && position.x <= encounter.m_ArenaWidth &&
           position.y <= encounter.m_ArenaHeight;
}

bool SafeRelativePath(const std::string& relative, const std::string& path, std::string& error)
{
    const std::filesystem::path parsed_(relative);
    if (parsed_.empty() || parsed_.is_absolute())
        return Fail(error, path, "terrain path must be relative");
    for (const std::filesystem::path& part_ : parsed_) {
        if (part_ == "..")
            return Fail(error, path, "terrain path must stay inside the content root");
    }
    return true;
}

bool ValidateEncounterTerrain(const EncounterDef& encounter, const std::filesystem::path& contentRoot,
                              const std::string& path, std::string& error)
{
    if (!SafeRelativePath(encounter.m_Terrain, path + ".terrain", error))
        return false;
    std::filesystem::path mapPath_ = contentRoot / encounter.m_Terrain;
    if (!std::filesystem::exists(mapPath_))
        mapPath_ = contentRoot.parent_path() / encounter.m_Terrain;
    Json map_;
    if (!ParseFile(mapPath_, map_, error))
        return false;
    if (!map_.is_object())
        return Fail(error, mapPath_.string(), "expected object");
    i32 width_ = 0;
    i32 height_ = 0;
    i32 tileW_ = 0;
    i32 tileH_ = 0;
    if (!ReadInt(map_, "width", mapPath_.string(), width_, error))
        return false;
    if (!ReadInt(map_, "height", mapPath_.string(), height_, error))
        return false;
    if (!ReadInt(map_, "tilewidth", mapPath_.string(), tileW_, error))
        return false;
    if (!ReadInt(map_, "tileheight", mapPath_.string(), tileH_, error))
        return false;
    if (width_ <= 0 || height_ <= 0 || tileW_ <= 0 || tileH_ <= 0)
        return Fail(error, path + ".terrain", "terrain map size must be positive");
    const f32 pixelW_ = static_cast<f32>(width_) * static_cast<f32>(tileW_);
    const f32 pixelH_ = static_cast<f32>(height_) * static_cast<f32>(tileH_);
    if (pixelW_ != encounter.m_ArenaWidth || pixelH_ != encounter.m_ArenaHeight)
        return Fail(error, path + ".terrain", "terrain pixel size must match the arena");
    return true;
}

bool LoadEncounter(const Json& root, Catalog& catalog, std::string& error,
                   const std::filesystem::path& contentRoot, const std::string& path = "encounter")
{
    const std::string path_ = path;
    if (!RequireObject(root, path_, error))
        return false;
    if (!RejectUnknown(root,
                       {"id", "title", "placeholder", "objective", "arena", "player", "bindingSlots",
                        "terrain", "waves"},
                       path_, error))
        return false;

    EncounterDef& encounter_ = catalog.m_Encounter;
    if (!ReadString(root, "id", path_, encounter_.m_Id, error))
        return false;
    if (!ReadString(root, "title", path_, encounter_.m_Title, error, false))
        return false;
    if (!ReadBool(root, "placeholder", path_, encounter_.m_Placeholder, error, false))
        return false;
    if (!ReadString(root, "objective", path_, encounter_.m_Objective, error, false))
        return false;
    if (encounter_.m_Objective.empty())
        encounter_.m_Objective = "eliminate";
    if (encounter_.m_Objective != "eliminate")
        return Fail(error, path_ + ".objective",
                    "unknown objective '" + encounter_.m_Objective + "'");

    if (!RequireField(root, "arena", path_, error) ||
        !RequireObject(root.at("arena"), path_ + ".arena", error))
        return false;
    if (!RejectUnknown(root.at("arena"), {"width", "height"}, path_ + ".arena", error))
        return false;
    if (!ReadNumber(root.at("arena"), "width", path_ + ".arena", encounter_.m_ArenaWidth, error))
        return false;
    if (!ReadNumber(root.at("arena"), "height", path_ + ".arena", encounter_.m_ArenaHeight, error))
        return false;
    if (!RequirePositive(encounter_.m_ArenaWidth, path_ + ".arena.width", error))
        return false;
    if (!RequirePositive(encounter_.m_ArenaHeight, path_ + ".arena.height", error))
        return false;

    if (!RequireField(root, "player", path_, error) ||
        !RequireObject(root.at("player"), path_ + ".player", error))
        return false;
    if (!RejectUnknown(root.at("player"), {"unit", "x", "y"}, path_ + ".player", error))
        return false;
    if (!ReadString(root.at("player"), "unit", path_ + ".player", encounter_.m_PlayerUnit, error))
        return false;
    if (!ReadNumber(root.at("player"), "x", path_ + ".player", encounter_.m_PlayerPosition.x, error))
        return false;
    if (!ReadNumber(root.at("player"), "y", path_ + ".player", encounter_.m_PlayerPosition.y, error))
        return false;
    if (!InsideArena(encounter_, encounter_.m_PlayerPosition))
        return Fail(error, path_ + ".player", "player spawn is outside the arena");
    if (!ReadInt(root, "bindingSlots", path_, encounter_.m_BindingSlots, error))
        return false;
    if (encounter_.m_BindingSlots < 1)
        return Fail(error, path_ + ".bindingSlots", "bindingSlots must be at least 1");
    if (!ReadString(root, "terrain", path_, encounter_.m_Terrain, error))
        return false;
    if (!ValidateEncounterTerrain(encounter_, contentRoot, path_, error))
        return false;

    if (!RequireField(root, "waves", path_, error) || !root.at("waves").is_array())
        return Fail(error, path_ + ".waves", "expected array");
    encounter_.m_Waves.clear();
    i32 waveIndex_ = 0;
    for (const Json& waveJson_ : root.at("waves")) {
        const std::string wavePath_ = path_ + ".waves[" + std::to_string(waveIndex_) + "]";
        if (!RequireObject(waveJson_, wavePath_, error))
            return false;
        if (!RejectUnknown(waveJson_, {"delay", "requireRaise", "raiseTimeout", "side", "spawns"},
                           wavePath_, error))
            return false;
        WaveDef wave_;
        f32 delay_ = 0.0f;
        f32 timeout_ = 0.0f;
        if (!ReadNumber(waveJson_, "delay", wavePath_, delay_, error))
            return false;
        if (!ConvertInterval(delay_, wave_.m_DelayTicks, true, wavePath_ + ".delay", error))
            return false;
        if (!ReadBool(waveJson_, "requireRaise", wavePath_, wave_.m_RequireRaise, error, false))
            return false;
        if (!ReadNumber(waveJson_, "raiseTimeout", wavePath_, timeout_, error, false))
            return false;
        if (!ReadString(waveJson_, "side", wavePath_, wave_.m_Side, error, false))
            return false;
        if (!wave_.m_Side.empty() && wave_.m_Side != "west" && wave_.m_Side != "east" &&
            wave_.m_Side != "north" && wave_.m_Side != "south" && wave_.m_Side != "center" &&
            wave_.m_Side != "mixed")
            return Fail(error, wavePath_ + ".side", "unknown spawn side '" + wave_.m_Side + "'");
        if (waveJson_.contains("raiseTimeout") &&
            !ConvertInterval(timeout_, wave_.m_RaiseTimeoutTicks, true, wavePath_ + ".raiseTimeout",
                             error))
            return false;
        if (!RequireField(waveJson_, "spawns", wavePath_, error) || !waveJson_.at("spawns").is_array())
            return Fail(error, wavePath_ + ".spawns", "expected array");
        i32 spawnIndex_ = 0;
        for (const Json& spawnJson_ : waveJson_.at("spawns")) {
            const std::string spawnPath_ = wavePath_ + ".spawns[" + std::to_string(spawnIndex_) + "]";
            if (!RequireObject(spawnJson_, spawnPath_, error))
                return false;
            if (!RejectUnknown(spawnJson_, {"unit", "x", "y"}, spawnPath_, error))
                return false;
            SpawnDef spawn_;
            if (!ReadString(spawnJson_, "unit", spawnPath_, spawn_.m_Unit, error))
                return false;
            if (!ReadNumber(spawnJson_, "x", spawnPath_, spawn_.m_Position.x, error))
                return false;
            if (!ReadNumber(spawnJson_, "y", spawnPath_, spawn_.m_Position.y, error))
                return false;
            if (!InsideArena(encounter_, spawn_.m_Position))
                return Fail(error, spawnPath_, "spawn is outside the arena");
            wave_.m_Spawns.push_back(spawn_);
            ++spawnIndex_;
        }
        if (wave_.m_Spawns.empty())
            return Fail(error, wavePath_ + ".spawns", "wave must spawn at least one unit");
        encounter_.m_Waves.push_back(wave_);
        ++waveIndex_;
    }
    if (encounter_.m_Waves.empty())
        return Fail(error, path_ + ".waves", "encounter must have at least one wave");
    return true;
}

bool ResolveEncounter(const Catalog& catalog, const EncounterDef& encounter, const std::string& path,
                      std::string& error)
{
    const UnitDef* player_ = catalog.FindUnit(encounter.m_PlayerUnit);
    if (player_ == nullptr)
        return Fail(error, path + ".player.unit",
                    "unresolved unit reference '" + encounter.m_PlayerUnit + "'");
    if (player_->m_Faction != Faction::Player)
        return Fail(error, path + ".player.unit", "player unit must have faction 'player'");

    i32 waveIndex_ = 0;
    for (const WaveDef& wave_ : encounter.m_Waves) {
        i32 spawnIndex_ = 0;
        for (const SpawnDef& spawn_ : wave_.m_Spawns) {
            const UnitDef* def_ = catalog.FindUnit(spawn_.m_Unit);
            const std::string spawnPath_ = path + ".waves[" + std::to_string(waveIndex_) +
                                           "].spawns[" + std::to_string(spawnIndex_) + "].unit";
            if (def_ == nullptr)
                return Fail(error, spawnPath_, "unresolved unit reference '" + spawn_.m_Unit + "'");
            if (def_->m_Faction != Faction::Enemy)
                return Fail(error, spawnPath_, "wave spawns must name enemy units");
            ++spawnIndex_;
        }
        ++waveIndex_;
    }
    return true;
}

bool ResolveReferences(const Catalog& catalog, std::string& error)
{
    for (const UnitDef& unit_ : catalog.m_Units) {
        if (unit_.m_RaisesTo.empty())
            continue;
        const UnitDef* raised_ = catalog.FindUnit(unit_.m_RaisesTo);
        if (raised_ == nullptr)
            return Fail(error, "units." + unit_.m_Id + ".raisesTo",
                        "unresolved unit reference '" + unit_.m_RaisesTo + "'");
        if (raised_->m_Faction != Faction::Ally)
            return Fail(error, "units." + unit_.m_Id + ".raisesTo",
                        "raisesTo must name an ally unit");
        if (raised_->m_Role != unit_.m_Role)
            return Fail(error, "units." + unit_.m_Id + ".raisesTo",
                        "raisesTo must keep the same role");
        if (raised_->m_SlotCost != 1)
            return Fail(error, "units." + raised_->m_Id + ".slotCost",
                        "standard undead must occupy one slot");
    }

    if (!catalog.m_Encounters.empty()) {
        for (usize i_ = 0; i_ < catalog.m_Encounters.size(); ++i_) {
            if (!ResolveEncounter(catalog, catalog.m_Encounters[i_],
                                  "campaign.encounters[" + std::to_string(i_) + "]", error))
                return false;
        }
        return true;
    }
    return ResolveEncounter(catalog, catalog.m_Encounter, "encounter", error);
}

} // namespace

// LoadCatalog resolves terrain from the data directory. Encounter files live in
// data/encounters, so walk up to that same content root instead of treating the
// encounter folder as the root.
static std::filesystem::path CatalogContentRoot(const std::filesystem::path& start)
{
    std::filesystem::path dir_ =
        start.has_parent_path() ? start.parent_path() : std::filesystem::path(".");
    for (;;) {
        if (std::filesystem::exists(dir_ / "catalog.json") ||
            std::filesystem::exists(dir_ / "units.json"))
            return dir_;
        const std::filesystem::path parent_ = dir_.parent_path();
        if (parent_.empty() || parent_ == dir_)
            break;
        dir_ = parent_;
    }
    return start.has_parent_path() ? start.parent_path() : std::filesystem::path(".");
}

bool LoadCatalogFromFiles(const std::filesystem::path& unitsPath,
                          const std::filesystem::path& combatPath,
                          const std::filesystem::path& encounterPath, Catalog& catalog,
                          std::string& error)
{
    catalog = {};
    Json units_;
    Json combat_;
    Json encounter_;
    if (!ParseFile(unitsPath, units_, error))
        return false;
    if (!ParseFile(combatPath, combat_, error))
        return false;
    if (!ParseFile(encounterPath, encounter_, error))
        return false;
    if (!LoadUnits(units_, catalog, error))
        return false;
    if (!LoadCombat(combat_, catalog, error))
        return false;
    // Fixture catalogs sometimes copy units.json into a temp folder while the
    // encounter stays in the shipped data directory. Resolve terrain from the
    // units root when that root has the map, otherwise from the encounter file.
    std::filesystem::path terrainRoot_ = CatalogContentRoot(unitsPath);
    const std::filesystem::path encounterRoot_ = CatalogContentRoot(encounterPath);
    if (encounter_.is_object() && encounter_.contains("terrain") && encounter_["terrain"].is_string()) {
        const std::string terrain_ = encounter_["terrain"].get<std::string>();
        const auto hasMap_ = [&](const std::filesystem::path& root) {
            return std::filesystem::exists(root / terrain_) ||
                   std::filesystem::exists(root.parent_path() / terrain_);
        };
        if (!hasMap_(terrainRoot_) && hasMap_(encounterRoot_))
            terrainRoot_ = encounterRoot_;
    }
    if (!LoadEncounter(encounter_, catalog, error, terrainRoot_))
        return false;
    catalog.m_Encounters = {catalog.m_Encounter};
    return ResolveReferences(catalog, error);
}

bool LoadEncounterFile(const std::filesystem::path& encounterPath, Catalog& catalog,
                       std::string& error)
{
    Json encounter_;
    if (!ParseFile(encounterPath, encounter_, error))
        return false;
    if (!LoadEncounter(encounter_, catalog, error, CatalogContentRoot(encounterPath)))
        return false;
    return ResolveEncounter(catalog, catalog.m_Encounter, "encounter", error);
}

bool LoadCatalog(const std::filesystem::path& dataDir, Catalog& catalog, std::string& error)
{
    const std::filesystem::path catalogPath_ = dataDir / "catalog.json";
    Json root_;
    if (!ParseFile(catalogPath_, root_, error))
        return false;
    if (!RequireObject(root_, "catalog", error))
        return false;
    if (!RejectUnknown(root_, {"units", "combat", "campaign", "tutorial"}, "catalog", error))
        return false;
    std::string units_;
    std::string combat_;
    std::string campaign_;
    std::string tutorial_;
    if (!ReadString(root_, "units", "catalog", units_, error))
        return false;
    if (!ReadString(root_, "combat", "catalog", combat_, error))
        return false;
    if (!ReadString(root_, "campaign", "catalog", campaign_, error))
        return false;
    if (!ReadString(root_, "tutorial", "catalog", tutorial_, error))
        return false;

    catalog = {};
    Json unitsJson_;
    Json combatJson_;
    Json campaignJson_;
    if (!ParseFile(dataDir / units_, unitsJson_, error))
        return false;
    if (!ParseFile(dataDir / combat_, combatJson_, error))
        return false;
    if (!ParseFile(dataDir / campaign_, campaignJson_, error))
        return false;
    if (!LoadUnits(unitsJson_, catalog, error))
        return false;
    if (!LoadCombat(combatJson_, catalog, error))
        return false;

    if (!RequireObject(campaignJson_, "campaign", error))
        return false;
    if (!RejectUnknown(campaignJson_, {"encounters"}, "campaign", error))
        return false;
    if (!RequireField(campaignJson_, "encounters", "campaign", error) ||
        !campaignJson_.at("encounters").is_array())
        return Fail(error, "campaign.encounters", "expected array");
    if (campaignJson_.at("encounters").empty())
        return Fail(error, "campaign.encounters", "campaign must list at least one encounter");

    catalog.m_Encounters.clear();
    i32 index_ = 0;
    for (const Json& item_ : campaignJson_.at("encounters")) {
        const std::string itemPath_ = "campaign.encounters[" + std::to_string(index_) + "]";
        if (!item_.is_string() || item_.get<std::string>().empty())
            return Fail(error, itemPath_, "encounter path must be a non-empty string");
        Json encounterJson_;
        if (!ParseFile(dataDir / item_.get<std::string>(), encounterJson_, error))
            return false;
        Catalog scratch_ = catalog;
        if (!LoadEncounter(encounterJson_, scratch_, error, dataDir, itemPath_))
            return false;
        catalog.m_Encounters.push_back(scratch_.m_Encounter);
        ++index_;
    }
    catalog.m_Encounter = catalog.m_Encounters.front();
    if (!ResolveReferences(catalog, error))
        return false;
    TutorialDef tutorialDef_;
    return LoadTutorial(dataDir / tutorial_, tutorialDef_, error);
}

} // namespace Rn
