#include "TutorialData.h"

#include <fstream>
#include <sstream>
#include <string_view>
#include <unordered_set>
#include <vector>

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

bool ReadString(const Json& object, const char* key, const std::string& path, std::string& out,
                std::string& error)
{
    if (!object.contains(key))
        return Fail(error, path + "." + key, std::string("missing '") + key + "'");
    if (!object.at(key).is_string())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be a string");
    out = object.at(key).get<std::string>();
    if (out.empty())
        return Fail(error, path + "." + key, std::string("'") + key + "' must not be empty");
    return true;
}

bool ReadNumber(const Json& object, const char* key, const std::string& path, f32& out,
                std::string& error)
{
    if (!object.contains(key))
        return Fail(error, path + "." + key, std::string("missing '") + key + "'");
    if (!object.at(key).is_number())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be a number");
    out = object.at(key).get<f32>();
    if (!(out > 0.0f))
        return Fail(error, path + "." + key, std::string("'") + key + "' must be positive");
    return true;
}

bool ReadInt(const Json& object, const char* key, const std::string& path, i32& out, std::string& error)
{
    if (!object.contains(key))
        return Fail(error, path + "." + key, std::string("missing '") + key + "'");
    if (!object.at(key).is_number_integer())
        return Fail(error, path + "." + key, std::string("'") + key + "' must be an integer");
    out = object.at(key).get<i32>();
    if (out < 1)
        return Fail(error, path + "." + key, std::string("'") + key + "' must be at least 1");
    return true;
}

bool ReadBool(const Json& object, const char* key, const std::string& path, bool& out,
              std::string& error, bool required)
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

bool ParseTrigger(const std::string& text, TutorialTrigger& trigger, const std::string& path,
                  std::string& error)
{
    if (text == "playing") {
        trigger = TutorialTrigger::Playing;
        return true;
    }
    if (text == "first_corpse") {
        trigger = TutorialTrigger::FirstCorpse;
        return true;
    }
    if (text == "has_allies_in_combat") {
        trigger = TutorialTrigger::HasAlliesInCombat;
        return true;
    }
    if (text == "at_capacity") {
        trigger = TutorialTrigger::AtCapacity;
        return true;
    }
    if (text == "victory_with_allies") {
        trigger = TutorialTrigger::VictoryWithAllies;
        return true;
    }
    if (text == "victory") {
        trigger = TutorialTrigger::Victory;
        return true;
    }
    return Fail(error, path, "unknown trigger '" + text + "'");
}

bool ParseComplete(const std::string& text, TutorialComplete& complete, const std::string& path,
                   std::string& error)
{
    if (text == "moved_and_fired") {
        complete = TutorialComplete::MovedAndFired;
        return true;
    }
    if (text == "raised") {
        complete = TutorialComplete::Raised;
        return true;
    }
    if (text == "issued_assault") {
        complete = TutorialComplete::IssuedAssault;
        return true;
    }
    if (text == "issued_recall") {
        complete = TutorialComplete::IssuedRecall;
        return true;
    }
    if (text == "raise_at_capacity") {
        complete = TutorialComplete::RaiseAtCapacity;
        return true;
    }
    if (text == "released") {
        complete = TutorialComplete::Released;
        return true;
    }
    if (text == "continued") {
        complete = TutorialComplete::Continued;
        return true;
    }
    return Fail(error, path, "unknown completion '" + text + "'");
}

} // namespace

bool LoadTutorial(const std::filesystem::path& path, TutorialDef& def, std::string& error)
{
    Json root_;
    if (!ParseFile(path, root_, error))
        return false;
    if (!root_.is_object())
        return Fail(error, "tutorial", "expected object");
    if (!RejectUnknown(root_,
                       {"placeholder", "dismissHint", "pauseTitle", "pauseReplayHint",
                        "pauseToggleHint", "capacityIncrease", "panel", "prompts"},
                       "tutorial", error))
        return false;

    def = {};
    if (!ReadBool(root_, "placeholder", "tutorial", def.m_Placeholder, error, false))
        return false;
    if (!ReadString(root_, "dismissHint", "tutorial", def.m_DismissHint, error))
        return false;
    if (!ReadString(root_, "pauseTitle", "tutorial", def.m_PauseTitle, error))
        return false;
    if (!ReadString(root_, "pauseReplayHint", "tutorial", def.m_PauseReplayHint, error))
        return false;
    if (!ReadString(root_, "pauseToggleHint", "tutorial", def.m_PauseToggleHint, error))
        return false;
    if (!ReadString(root_, "capacityIncrease", "tutorial", def.m_CapacityIncrease, error))
        return false;
    if (!root_.contains("panel") || !root_.at("panel").is_object())
        return Fail(error, "tutorial.panel", "expected object");
    const Json& panel_ = root_.at("panel");
    if (!RejectUnknown(panel_,
                       {"width", "height", "marginX", "bottom", "textScale", "hintScale", "pauseScale"},
                       "tutorial.panel", error))
        return false;
    if (!ReadNumber(panel_, "width", "tutorial.panel", def.m_Panel.m_Width, error))
        return false;
    if (!ReadNumber(panel_, "height", "tutorial.panel", def.m_Panel.m_Height, error))
        return false;
    if (!ReadNumber(panel_, "marginX", "tutorial.panel", def.m_Panel.m_MarginX, error))
        return false;
    if (!ReadNumber(panel_, "bottom", "tutorial.panel", def.m_Panel.m_Bottom, error))
        return false;
    if (!ReadInt(panel_, "textScale", "tutorial.panel", def.m_Panel.m_TextScale, error))
        return false;
    if (!ReadInt(panel_, "hintScale", "tutorial.panel", def.m_Panel.m_HintScale, error))
        return false;
    if (!ReadInt(panel_, "pauseScale", "tutorial.panel", def.m_Panel.m_PauseScale, error))
        return false;
    if (!root_.contains("prompts") || !root_.at("prompts").is_array())
        return Fail(error, "tutorial.prompts", "expected array");
    if (root_.at("prompts").empty())
        return Fail(error, "tutorial.prompts", "at least one prompt is required");

    i32 index_ = 0;
    for (const Json& item_ : root_.at("prompts")) {
        const std::string itemPath_ = "tutorial.prompts[" + std::to_string(index_) + "]";
        if (!item_.is_object())
            return Fail(error, itemPath_, "expected object");
        if (!RejectUnknown(item_, {"id", "text", "trigger", "complete", "pause"}, itemPath_, error))
            return false;
        TutorialPromptDef prompt_;
        std::string trigger_;
        std::string complete_;
        if (!ReadString(item_, "id", itemPath_, prompt_.m_Id, error))
            return false;
        if (!ReadString(item_, "text", itemPath_, prompt_.m_Text, error))
            return false;
        if (!ReadString(item_, "trigger", itemPath_, trigger_, error))
            return false;
        if (!ParseTrigger(trigger_, prompt_.m_Trigger, itemPath_ + ".trigger", error))
            return false;
        if (!ReadString(item_, "complete", itemPath_, complete_, error))
            return false;
        if (!ParseComplete(complete_, prompt_.m_Complete, itemPath_ + ".complete", error))
            return false;
        if (!ReadBool(item_, "pause", itemPath_, prompt_.m_Pause, error, false))
            return false;
        for (const TutorialPromptDef& existing_ : def.m_Prompts) {
            if (existing_.m_Id == prompt_.m_Id)
                return Fail(error, itemPath_ + ".id", "duplicate prompt id '" + prompt_.m_Id + "'");
        }
        def.m_Prompts.push_back(prompt_);
        ++index_;
    }
    return true;
}

} // namespace Rn
