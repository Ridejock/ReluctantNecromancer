#include "Campaign.h"

namespace Rn {

bool Campaign::Start(const Catalog& catalog, std::string& error)
{
    m_Catalog = catalog;
    if (m_Catalog.m_Encounters.empty() && !m_Catalog.m_Encounter.m_Id.empty())
        m_Catalog.m_Encounters.push_back(m_Catalog.m_Encounter);
    if (m_Catalog.m_Encounters.empty()) {
        error = "campaign.encounters: campaign must list at least one encounter";
        return false;
    }
    m_Complete = false;
    m_Started = false;
    m_CapacityIncreased = false;
    m_PreviousCapacity = 0;
    const bool ok_ = StartEncounter(0, {}, error);
    m_Started = ok_;
    return ok_;
}

bool Campaign::StartEncounter(i32 index, const std::vector<RosterMember>& roster, std::string& error)
{
    if (index < 0 || index >= static_cast<i32>(m_Catalog.m_Encounters.size())) {
        error = "campaign.encounters: encounter index out of range";
        return false;
    }
    const i32 previousCapacity_ = m_Started ? m_Sim.GetState().m_BindingMax : 0;
    m_EncounterIndex = index;
    m_EntryRoster = roster;
    m_Catalog.m_Encounter = m_Catalog.m_Encounters[static_cast<usize>(index)];
    if (!m_Sim.StartWithRoster(m_Catalog, roster, error))
        return false;
    m_EntryHash = m_Sim.Hash();
    m_PreviousCapacity = previousCapacity_;
    m_CapacityIncreased =
        previousCapacity_ > 0 && m_Sim.GetState().m_BindingMax > previousCapacity_;
    return true;
}

bool Campaign::Advance(std::string& error)
{
    if (m_Sim.GetState().m_Phase != BattlePhase::Victory)
        return false;
    if (m_EncounterIndex + 1 >= EncounterCount()) {
        m_Complete = true;
        m_CapacityIncreased = false;
        return true;
    }
    const std::vector<RosterMember> roster_ = m_Sim.LivingBoundRoster();
    return StartEncounter(m_EncounterIndex + 1, roster_, error);
}

void Campaign::Step(const InputFrame& input)
{
    if (!m_Started)
        return;
    if (input.m_Retry) {
        std::string error_;
        if (!StartEncounter(m_EncounterIndex, m_EntryRoster, error_))
            return;
        m_CapacityIncreased = false;
        return;
    }
    if (input.m_Continue && m_Sim.GetState().m_Phase == BattlePhase::Victory) {
        std::string error_;
        if (!Advance(error_))
            return;
        return;
    }
    m_CapacityIncreased = false;
    m_Sim.Step(input);
}

} // namespace Rn
