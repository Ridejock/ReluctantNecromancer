#include "Data.h"

#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string_view>

#include <nlohmann/json.hpp>

namespace Rn {
namespace {

using Json = nlohmann::json;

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

bool ParseFile(const std::filesystem::path& path, Json& out, std::string& error)
{
    std::string text_;
    if (!ReadFile(path, text_, error))
        return false;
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
    out = object.at(key).get<f32>();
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
    out = object.at(key).get<i32>();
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
    if (!RejectUnknown(root, {"units"}, path_, error))
        return false;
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
                            "attackRange", "attackInterval", "aggroRange", "raisesTo", "slotCost"},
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
        def_.m_AttackIntervalTicks = SecondsToTicks(interval_);
        if (!ReadNumber(item_, "aggroRange", itemPath_, def_.m_AggroRange, error))
            return false;
        if (!ReadString(item_, "raisesTo", itemPath_, def_.m_RaisesTo, error, false))
            return false;
        if (!ReadInt(item_, "slotCost", itemPath_, def_.m_SlotCost, error, false))
            return false;
        if (def_.m_Health <= 0)
            return Fail(error, itemPath_ + ".health", "health must be positive");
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
    if (!RejectUnknown(root, {"soulBolt", "raise", "player", "binding"}, path_, error))
        return false;

    if (!RequireField(root, "soulBolt", path_, error) || !RequireObject(root.at("soulBolt"), path_ + ".soulBolt", error))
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
    catalog.m_Combat.m_SoulBolt.m_IntervalTicks = SecondsToTicks(interval_);
    if (!ReadNumber(bolt_, "speed", path_ + ".soulBolt", catalog.m_Combat.m_SoulBolt.m_Speed, error))
        return false;
    if (!ReadNumber(bolt_, "radius", path_ + ".soulBolt", catalog.m_Combat.m_SoulBolt.m_Radius, error))
        return false;
    if (!ReadNumber(bolt_, "range", path_ + ".soulBolt", catalog.m_Combat.m_SoulBolt.m_Range, error))
        return false;

    if (!RequireField(root, "raise", path_, error) || !RequireObject(root.at("raise"), path_ + ".raise", error))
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
    catalog.m_Combat.m_Raise.m_CooldownTicks = SecondsToTicks(cooldown_);
    catalog.m_Combat.m_Raise.m_RiseTicks = SecondsToTicks(rise_);

    if (!RequireField(root, "player", path_, error) || !RequireObject(root.at("player"), path_ + ".player", error))
        return false;
    const Json& player_ = root.at("player");
    if (!RejectUnknown(player_, {"hitInvuln"}, path_ + ".player", error))
        return false;
    f32 invuln_ = 0.0f;
    if (!ReadNumber(player_, "hitInvuln", path_ + ".player", invuln_, error))
        return false;
    catalog.m_Combat.m_Player.m_HitInvulnTicks = SecondsToTicks(invuln_);

    if (!RequireField(root, "binding", path_, error) ||
        !RequireObject(root.at("binding"), path_ + ".binding", error))
        return false;
    const Json& binding_ = root.at("binding");
    if (!RejectUnknown(binding_, {"startingSlots"}, path_ + ".binding", error))
        return false;
    if (!ReadInt(binding_, "startingSlots", path_ + ".binding", catalog.m_Combat.m_StartingSlots,
                 error))
        return false;
    if (catalog.m_Combat.m_SoulBolt.m_Damage <= 0)
        return Fail(error, path_ + ".soulBolt.damage", "damage must be positive");
    if (catalog.m_Combat.m_Raise.m_MaxPerCast < 1)
        return Fail(error, path_ + ".raise.maxPerCast", "maxPerCast must be at least 1");
    if (catalog.m_Combat.m_StartingSlots < 1)
        return Fail(error, path_ + ".binding.startingSlots", "startingSlots must be at least 1");
    return true;
}

bool LoadEncounter(const Json& root, Catalog& catalog, std::string& error)
{
    const std::string path_ = "encounter";
    if (!RequireObject(root, path_, error))
        return false;
    if (!RejectUnknown(root, {"id", "arena", "player", "bindingSlots", "waves"}, path_, error))
        return false;

    EncounterDef& encounter_ = catalog.m_Encounter;
    if (!ReadString(root, "id", path_, encounter_.m_Id, error))
        return false;

    if (!RequireField(root, "arena", path_, error) || !RequireObject(root.at("arena"), path_ + ".arena", error))
        return false;
    if (!RejectUnknown(root.at("arena"), {"width", "height"}, path_ + ".arena", error))
        return false;
    if (!ReadNumber(root.at("arena"), "width", path_ + ".arena", encounter_.m_ArenaWidth, error))
        return false;
    if (!ReadNumber(root.at("arena"), "height", path_ + ".arena", encounter_.m_ArenaHeight, error))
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
    if (!ReadInt(root, "bindingSlots", path_, encounter_.m_BindingSlots, error))
        return false;

    if (!RequireField(root, "waves", path_, error) || !root.at("waves").is_array())
        return Fail(error, path_ + ".waves", "expected array");
    encounter_.m_Waves.clear();
    i32 waveIndex_ = 0;
    for (const Json& waveJson_ : root.at("waves")) {
        const std::string wavePath_ = path_ + ".waves[" + std::to_string(waveIndex_) + "]";
        if (!RequireObject(waveJson_, wavePath_, error))
            return false;
        if (!RejectUnknown(waveJson_, {"delay", "requireRaise", "raiseTimeout", "spawns"}, wavePath_,
                           error))
            return false;
        WaveDef wave_;
        f32 delay_ = 0.0f;
        f32 timeout_ = 0.0f;
        if (!ReadNumber(waveJson_, "delay", wavePath_, delay_, error))
            return false;
        wave_.m_DelayTicks = SecondsToTicks(delay_);
        if (!ReadBool(waveJson_, "requireRaise", wavePath_, wave_.m_RequireRaise, error, false))
            return false;
        if (!ReadNumber(waveJson_, "raiseTimeout", wavePath_, timeout_, error, false))
            return false;
        wave_.m_RaiseTimeoutTicks = timeout_ > 0.0f ? SecondsToTicks(timeout_) : 0;
        if (!RequireField(waveJson_, "spawns", wavePath_, error) || !waveJson_.at("spawns").is_array())
            return Fail(error, wavePath_ + ".spawns", "expected array");
        i32 spawnIndex_ = 0;
        for (const Json& spawnJson_ : waveJson_.at("spawns")) {
            const std::string spawnPath_ =
                wavePath_ + ".spawns[" + std::to_string(spawnIndex_) + "]";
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

bool ResolveReferences(const Catalog& catalog, std::string& error)
{
    const UnitDef* player_ = catalog.FindUnit(catalog.m_Encounter.m_PlayerUnit);
    if (player_ == nullptr)
        return Fail(error, "encounter.player.unit",
                    "unresolved unit reference '" + catalog.m_Encounter.m_PlayerUnit + "'");
    if (player_->m_Faction != Faction::Player)
        return Fail(error, "encounter.player.unit", "player unit must have faction 'player'");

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
    }

    i32 waveIndex_ = 0;
    for (const WaveDef& wave_ : catalog.m_Encounter.m_Waves) {
        i32 spawnIndex_ = 0;
        for (const SpawnDef& spawn_ : wave_.m_Spawns) {
            const UnitDef* def_ = catalog.FindUnit(spawn_.m_Unit);
            const std::string path_ = "encounter.waves[" + std::to_string(waveIndex_) + "].spawns[" +
                                      std::to_string(spawnIndex_) + "].unit";
            if (def_ == nullptr)
                return Fail(error, path_, "unresolved unit reference '" + spawn_.m_Unit + "'");
            if (def_->m_Faction != Faction::Enemy)
                return Fail(error, path_, "wave spawns must name enemy units");
            ++spawnIndex_;
        }
        ++waveIndex_;
    }
    return true;
}

} // namespace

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
    if (!LoadEncounter(encounter_, catalog, error))
        return false;
    return ResolveReferences(catalog, error);
}

bool LoadCatalog(const std::filesystem::path& dataDir, Catalog& catalog, std::string& error)
{
    const std::filesystem::path catalogPath_ = dataDir / "catalog.json";
    Json root_;
    if (!ParseFile(catalogPath_, root_, error))
        return false;
    if (!RequireObject(root_, "catalog", error))
        return false;
    if (!RejectUnknown(root_, {"units", "combat", "encounter"}, "catalog", error))
        return false;
    std::string units_;
    std::string combat_;
    std::string encounter_;
    if (!ReadString(root_, "units", "catalog", units_, error))
        return false;
    if (!ReadString(root_, "combat", "catalog", combat_, error))
        return false;
    if (!ReadString(root_, "encounter", "catalog", encounter_, error))
        return false;
    return LoadCatalogFromFiles(dataDir / units_, dataDir / combat_, dataDir / encounter_, catalog,
                                error);
}

} // namespace Rn
