#include <BloodMoney/Game/UI/Elements/ZSignOutProfile.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>

namespace Hitman
{
    void ZSignOutProfile::Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI)
    {
        if (eEvent == static_cast<Glacier::eZWUserEvents>(m_iActivateButton))
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            pGameData->m_LevelLinking.Init(0, "", true);
            pGameData->m_LevelLinking.WriteGlobals();
        }

        ZOpenWindow::Click(eEvent, iSubId, pGUI);
    }
}
