#include <BloodMoney/Game/UI/Elements/ZSaveDeviceActions.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZGameData.h>

namespace Hitman
{
    void ZResetMCChange::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) == m_iActivateButton)
            static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_pSaveInterface->ForceCheckSaveDevice();
        ZOpenWindow::Click(event, value, system);
    }

    void ZForceDeviceCheck::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) == m_iActivateButton)
            static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_pSaveInterface->ProfileOnSaveDevice();
        ZOpenWindow::Click(event, value, system);
    }
}
