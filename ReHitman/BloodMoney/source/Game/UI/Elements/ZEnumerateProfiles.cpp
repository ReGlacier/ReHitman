#include <BloodMoney/Game/UI/Elements/ZEnumerateProfiles.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    void ZEnumerateProfiles::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZLoadSaveStateMachine::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sMCNotAvailableMenu, "MCNotAvailableMenu", ppParams);
        Glacier::GuiOption::readString(m_sMCUnformattedMenu, "MCUnformattedMenu", ppParams);
        Glacier::GuiOption::readString(m_sNoSaveDataMenu, "NoSaveDataMenu", ppParams);
        Glacier::GuiOption::readString(m_sLoadErrorMenu, "LoadErrorMenu", ppParams);
    }

    bool ZEnumerateProfiles::ProcessState(int iState, bool bPerformAction)
    {
        if (iState != 0)
            return false;

        if (bPerformAction)
        {
            m_iResult = m_pSaveInterface->EnumerateProfiles(false);
            return false;
        }

        return HandleStatus(m_iResult);
    }

    void ZEnumerateProfiles::OnStart()
    {
        m_iResult = m_pSaveInterface->EnumerateProfiles(false);
        if (!HandleStatus(m_iResult))
            Complete();
    }

    bool ZEnumerateProfiles::HandleStatus(int iStatus)
    {
        const char* pszMenu = nullptr;
        switch (iStatus)
        {
        case 1:
            pszMenu = m_sLoadErrorMenu.c_str();
            break;
        case 5:
            pszMenu = m_sNoSaveDataMenu.c_str();
            break;
        case 7:
            pszMenu = m_sMCUnformattedMenu.c_str();
            break;
        case 8:
        case 9:
            pszMenu = m_sMCNotAvailableMenu.c_str();
            break;
        default:
            return false;
        }

        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(pszMenu, true, false);
        return true;
    }
}
