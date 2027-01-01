#include "Tutorial.h"

namespace Rn {
namespace {

bool FlagAt(const std::vector<u8>& flags, i32 index)
{
    return index >= 0 && static_cast<usize>(index) < flags.size() &&
           flags[static_cast<usize>(index)] != 0;
}

} // namespace

void TutorialDirector::Start(const TutorialDef& def)
{
    m_Def = def;
    m_View = {};
    m_Completed.assign(m_Def.m_Prompts.size(), 0);
    m_Seen.assign(m_Def.m_Prompts.size(), 0);
    m_ReplayId.clear();
    m_ActiveId.clear();
    m_Enabled = true;
    m_Moved = false;
    m_Fired = false;
    m_Assaulted = false;
    m_Recalled = false;
    m_Released = false;
    m_Continued = false;
    m_RaisedEver = false;
    m_RaiseAtCapacity = false;
    m_BlockedRaise = false;
    m_SawBlockedRaise = false;
    m_LastEncounter = -1;
    m_LastAllyCount = 0;
}

void TutorialDirector::SetEnabled(bool enabled)
{
    m_Enabled = enabled;
    if (!m_Enabled) {
        m_ReplayId.clear();
        m_ActiveId.clear();
        m_View = {};
    }
}

void TutorialDirector::ToggleEnabled()
{
    SetEnabled(!m_Enabled);
}

void TutorialDirector::Dismiss()
{
    if (!m_View.m_Visible)
        return;
    const i32 index_ = FindPrompt(m_View.m_Id);
    if (index_ >= 0) {
        m_Seen[static_cast<usize>(index_)] = 1;
        m_Completed[static_cast<usize>(index_)] = 1;
    }
    m_ReplayId.clear();
    m_ActiveId.clear();
    m_View = {};
}

bool TutorialDirector::Replay(const std::string& id)
{
    if (FindPrompt(id) < 0)
        return false;
    m_ReplayId = id;
    m_Enabled = true;
    ShowPrompt(id);
    return true;
}

bool TutorialDirector::ReplayIndex(i32 index)
{
    if (index < 0 || index >= static_cast<i32>(m_Def.m_Prompts.size()))
        return false;
    return Replay(m_Def.m_Prompts[static_cast<usize>(index)].m_Id);
}

bool TutorialDirector::Completed(const std::string& id) const
{
    return FlagAt(m_Completed, FindPrompt(id));
}

bool TutorialDirector::Seen(const std::string& id) const
{
    return FlagAt(m_Seen, FindPrompt(id));
}

i32 TutorialDirector::FindPrompt(const std::string& id) const
{
    for (usize i_ = 0; i_ < m_Def.m_Prompts.size(); ++i_) {
        if (m_Def.m_Prompts[i_].m_Id == id)
            return static_cast<i32>(i_);
    }
    return -1;
}

bool TutorialDirector::Triggered(const TutorialPromptDef& prompt, const Campaign& campaign) const
{
    const Sim& sim_ = campaign.GetSim();
    const SimState& state_ = sim_.GetState();
    if (prompt.m_Trigger == TutorialTrigger::Playing)
        return state_.m_Phase == BattlePhase::Playing;
    if (prompt.m_Trigger == TutorialTrigger::FirstCorpse)
        return state_.m_Phase != BattlePhase::Defeat && sim_.CountEligibleCorpses() > 0;
    if (prompt.m_Trigger == TutorialTrigger::HasAlliesInCombat)
        return state_.m_Phase == BattlePhase::Playing && sim_.CountLiving(Faction::Ally) > 0;
    if (prompt.m_Trigger == TutorialTrigger::AtCapacity)
        return state_.m_Phase != BattlePhase::Defeat && m_SawBlockedRaise;
    if (prompt.m_Trigger == TutorialTrigger::VictoryWithAllies)
        return state_.m_Phase == BattlePhase::Victory && sim_.CountLiving(Faction::Ally) > 0;
    if (prompt.m_Trigger == TutorialTrigger::Victory)
        return state_.m_Phase == BattlePhase::Victory;
    return false;
}

bool TutorialDirector::Finished(const TutorialPromptDef& prompt, const Campaign& campaign,
                                const InputFrame&) const
{
    const Sim& sim_ = campaign.GetSim();
    if (prompt.m_Complete == TutorialComplete::MovedAndFired)
        return m_Moved && m_Fired;
    if (prompt.m_Complete == TutorialComplete::Raised)
        return sim_.GetState().m_HasRaised || m_RaisedEver;
    if (prompt.m_Complete == TutorialComplete::IssuedAssault)
        return m_Assaulted;
    if (prompt.m_Complete == TutorialComplete::IssuedRecall)
        return m_Recalled;
    if (prompt.m_Complete == TutorialComplete::RaiseAtCapacity)
        return m_RaiseAtCapacity;
    if (prompt.m_Complete == TutorialComplete::Released)
        return m_Released;
    if (prompt.m_Complete == TutorialComplete::Continued)
        return m_Continued;
    return false;
}

void TutorialDirector::ShowPrompt(const std::string& id)
{
    const i32 index_ = FindPrompt(id);
    m_View = {};
    if (index_ < 0)
        return;
    const TutorialPromptDef& prompt_ = m_Def.m_Prompts[static_cast<usize>(index_)];
    if (m_ActiveId != prompt_.m_Id) {
        m_Moved = false;
        m_Fired = false;
        m_Assaulted = false;
        m_Recalled = false;
        m_Released = false;
        m_Continued = false;
        m_RaisedEver = false;
        m_RaiseAtCapacity = false;
    }
    m_ActiveId = prompt_.m_Id;
    m_View.m_Visible = true;
    m_View.m_PauseSim = prompt_.m_Pause;
    m_View.m_Id = prompt_.m_Id;
    m_View.m_Text = prompt_.m_Text;
    m_View.m_Hint = m_Def.m_DismissHint;
}

void TutorialDirector::Observe(const Campaign& campaign, const InputFrame& input, bool dismissed)
{
    if (campaign.EncounterIndex() != m_LastEncounter) {
        if (m_LastEncounter >= 0)
            m_Continued = true;
        m_LastEncounter = campaign.EncounterIndex();
        m_Released = false;
        m_RaiseAtCapacity = false;
    }

    if (m_View.m_Visible) {
        if (input.m_MoveX != 0.0f || input.m_MoveY != 0.0f)
            m_Moved = true;
        if (input.m_Fire)
            m_Fired = true;
        if (input.m_Assault)
            m_Assaulted = true;
        if (input.m_Recall)
            m_Recalled = true;
        if (campaign.GetSim().GetState().m_HasRaised)
            m_RaisedEver = true;
        if (input.m_Continue && campaign.GetSim().GetState().m_Phase == BattlePhase::Victory)
            m_Continued = true;
    }

    const i32 allies_ = campaign.GetSim().CountLiving(Faction::Ally);
    if (m_View.m_Visible && campaign.GetSim().GetState().m_Phase == BattlePhase::Victory &&
        m_LastAllyCount > 0 && allies_ < m_LastAllyCount)
        m_Released = true;
    m_LastAllyCount = allies_;

    m_BlockedRaise = false;
    if (input.m_Raise && campaign.GetSim().QueryRaise(input.m_Aim) == RaiseBlock::SlotsFull) {
        m_BlockedRaise = true;
        m_SawBlockedRaise = true;
    }

    if (dismissed)
        Dismiss();

    const bool promptShowing_ = m_View.m_Visible && !m_ActiveId.empty();
    for (usize i_ = 0; i_ < m_Def.m_Prompts.size(); ++i_) {
        if (m_Completed[i_] != 0)
            continue;
        const bool showingThis_ = promptShowing_ && m_ActiveId == m_Def.m_Prompts[i_].m_Id;
        if (!showingThis_)
            continue;
        if (m_Def.m_Prompts[i_].m_Complete == TutorialComplete::RaiseAtCapacity) {
            if (!m_BlockedRaise)
                continue;
        } else if (!Finished(m_Def.m_Prompts[i_], campaign, input)) {
            continue;
        }
        if (m_Def.m_Prompts[i_].m_Complete == TutorialComplete::RaiseAtCapacity)
            m_RaiseAtCapacity = true;
        m_Completed[i_] = 1;
        m_Seen[i_] = 1;
        m_ActiveId.clear();
        m_View = {};
        if (m_ReplayId == m_Def.m_Prompts[i_].m_Id)
            m_ReplayId.clear();
    }

    if (!m_Enabled) {
        m_View = {};
        return;
    }

    if (!m_ReplayId.empty()) {
        ShowPrompt(m_ReplayId);
        return;
    }

    if (!m_ActiveId.empty()) {
        const i32 active_ = FindPrompt(m_ActiveId);
        if (active_ >= 0 && m_Completed[static_cast<usize>(active_)] == 0 &&
            Triggered(m_Def.m_Prompts[static_cast<usize>(active_)], campaign)) {
            ShowPrompt(m_ActiveId);
            return;
        }
        m_ActiveId.clear();
        m_View = {};
    }

    for (usize i_ = 0; i_ < m_Def.m_Prompts.size(); ++i_) {
        if (m_Completed[i_] != 0 || m_Seen[i_] != 0)
            continue;
        if (!Triggered(m_Def.m_Prompts[i_], campaign))
            continue;
        m_Seen[i_] = 1;
        ShowPrompt(m_Def.m_Prompts[i_].m_Id);
        return;
    }
}

} // namespace Rn
