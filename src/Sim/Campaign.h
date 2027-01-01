#pragma once

#include "Sim.h"

#include <string>
#include <vector>

namespace Rn {

class Campaign {
public:
    [[nodiscard]] bool Start(const Catalog& catalog, std::string& error);
    void Step(const InputFrame& input);

    [[nodiscard]] const Sim& GetSim() const { return m_Sim; }
    [[nodiscard]] Sim& GetSim() { return m_Sim; }
    [[nodiscard]] const Catalog& GetCatalog() const { return m_Catalog; }
    [[nodiscard]] i32 EncounterIndex() const { return m_EncounterIndex; }
    [[nodiscard]] i32 EncounterCount() const
    {
        return static_cast<i32>(m_Catalog.m_Encounters.size());
    }
    [[nodiscard]] bool CampaignComplete() const { return m_Complete; }
    [[nodiscard]] const std::vector<RosterMember>& EntryRoster() const { return m_EntryRoster; }
    [[nodiscard]] u64 EntryHash() const { return m_EntryHash; }
    [[nodiscard]] i32 PreviousCapacity() const { return m_PreviousCapacity; }
    [[nodiscard]] bool CapacityIncreased() const { return m_CapacityIncreased; }

private:
    [[nodiscard]] bool StartEncounter(i32 index, const std::vector<RosterMember>& roster,
                                      std::string& error);
    [[nodiscard]] bool Advance(std::string& error);

    Catalog m_Catalog;
    Sim m_Sim;
    i32 m_EncounterIndex = 0;
    std::vector<RosterMember> m_EntryRoster;
    u64 m_EntryHash = 0;
    i32 m_PreviousCapacity = 0;
    bool m_CapacityIncreased = false;
    bool m_Complete = false;
    bool m_Started = false;
};

} // namespace Rn
