#pragma once

#include "Sim/Campaign.h"
#include "Sim/Types.h"

#include <string>
#include <vector>

namespace Rn {

enum class TutorialTrigger : u8 {
    Playing,
    FirstCorpse,
    HasAlliesInCombat,
    AtCapacity,
    VictoryWithAllies,
    Victory
};

enum class TutorialComplete : u8 {
    MovedAndFired,
    Raised,
    IssuedAssault,
    IssuedRecall,
    RaiseAtCapacity,
    Released,
    Continued
};

struct TutorialPromptDef {
    std::string m_Id;
    std::string m_Text;
    TutorialTrigger m_Trigger = TutorialTrigger::Playing;
    TutorialComplete m_Complete = TutorialComplete::MovedAndFired;
    bool m_Pause = false;
};

struct TutorialPanelDef {
    f32 m_Width = 640.0f;
    f32 m_Height = 72.0f;
    f32 m_MarginX = 360.0f;
    f32 m_Bottom = 168.0f;
    i32 m_TextScale = 2;
    i32 m_HintScale = 1;
    i32 m_PauseScale = 2;
};

struct TutorialDef {
    bool m_Placeholder = false;
    std::string m_DismissHint;
    std::string m_PauseTitle;
    std::string m_PauseReplayHint;
    std::string m_PauseToggleHint;
    std::string m_CapacityIncrease;
    TutorialPanelDef m_Panel;
    std::vector<TutorialPromptDef> m_Prompts;
};

struct TutorialView {
    bool m_Visible = false;
    bool m_PauseSim = false;
    std::string m_Id;
    std::string m_Text;
    std::string m_Hint;
};

class TutorialDirector {
public:
    void Start(const TutorialDef& def);
    void SetEnabled(bool enabled);
    [[nodiscard]] bool Enabled() const { return m_Enabled; }
    void ToggleEnabled();
    void Dismiss();
    [[nodiscard]] bool Replay(const std::string& id);
    [[nodiscard]] bool ReplayIndex(i32 index);
    void Observe(const Campaign& campaign, const InputFrame& input, bool dismissed);

    [[nodiscard]] const TutorialDef& Def() const { return m_Def; }
    [[nodiscard]] const TutorialView& View() const { return m_View; }
    [[nodiscard]] bool Completed(const std::string& id) const;
    [[nodiscard]] bool Seen(const std::string& id) const;

private:
    [[nodiscard]] bool Triggered(const TutorialPromptDef& prompt, const Campaign& campaign) const;
    [[nodiscard]] bool Finished(const TutorialPromptDef& prompt, const Campaign& campaign,
                                const InputFrame& input) const;
    void ShowPrompt(const std::string& id);
    [[nodiscard]] i32 FindPrompt(const std::string& id) const;

    TutorialDef m_Def;
    TutorialView m_View;
    std::vector<u8> m_Completed;
    std::vector<u8> m_Seen;
    std::string m_ReplayId;
    std::string m_ActiveId;
    bool m_Enabled = true;
    bool m_Moved = false;
    bool m_Fired = false;
    bool m_Assaulted = false;
    bool m_Recalled = false;
    bool m_Released = false;
    bool m_Continued = false;
    bool m_RaisedEver = false;
    bool m_RaiseAtCapacity = false;
    bool m_BlockedRaise = false;
    bool m_SawBlockedRaise = false;
    i32 m_LastEncounter = -1;
    i32 m_LastAllyCount = 0;
};

} // namespace Rn
