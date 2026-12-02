#include <BloodMoney/Game/UI/Elements/ZLimitSaves.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    ZLimitSaves::ZLimitSaves()
        : m_bLoadDisable(false)
    {
    }

    void ZLimitSaves::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        Glacier::ZOpenWindow::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sLimitSaveDialog, "LimitSaveDialog", ppParams);
        Glacier::GuiOption::readBool(&m_bLoadDisable, ppParams, "LoadDisable", false);
    }

    void ZLimitSaves::Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI)
    {
        if (eEvent != static_cast<Glacier::eZWUserEvents>(m_iActivateButton))
            return;

        auto* pSave = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_pSaveInterface;
        const bool limitReached = pSave && pSave->GetNumOfGameInfo() >= pSave->MaxNumberOfSaveGames();
        if ((m_bLoadDisable && pSave && pSave->GetStatus() == 3) || (!m_bLoadDisable && limitReached))
            pGUI->OpenWindow(m_sLimitSaveDialog.c_str(), true, false);
        else
            Glacier::ZOpenWindow::Click(eEvent, iSubId, pGUI);
    }
}
