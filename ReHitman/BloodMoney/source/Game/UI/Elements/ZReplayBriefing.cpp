#include <BloodMoney/Game/UI/Elements/ZReplayBriefing.h>
#include <BloodMoney/Game/ZHM3GameData.h>

namespace Hitman
{
    ZReplayBriefing::ZReplayBriefing() = default;

    void ZReplayBriefing::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == m_iActivateButton)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.PlaySpeech(true);
    }
}
