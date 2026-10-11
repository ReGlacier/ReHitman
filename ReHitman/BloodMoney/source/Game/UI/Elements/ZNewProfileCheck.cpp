#include <BloodMoney/Game/UI/Elements/ZNewProfileCheck.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    void ZNewProfileCheck::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZLoadSaveStateMachine::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sMCUnformattedMenu, "MCUnformattedMenu", ppParams);
        Glacier::GuiOption::readString(m_sMCNotAvailableMenu, "MCNotAvailableMenu", ppParams);
        Glacier::GuiOption::readString(m_sMCInsufficientSpaceMenu, "MCInsufficientSpaceMenu", ppParams);
        Glacier::GuiOption::readString(m_sProfileExistsMenu, "ProfileExistsMenu", ppParams);
        Glacier::GuiOption::readString(m_sSaveErrorMenu, "SaveErrorMenu", ppParams);
        Glacier::GuiOption::readString(m_sNoAvailableProfilesMenu, "NoAvailableProfilesMenu", ppParams);
    }

    bool ZNewProfileCheck::ProcessState(int iState, bool bPerformAction)
    {
        if (iState != 0)
            return false;

        if (bPerformAction)
        {
            m_pSaveInterface->ResetProfileOnSaveDevice();
            m_iResult = m_pSaveInterface->CreateNewProfile(true);
            return false;
        }

        return HandleStatus(m_iResult);
    }

    void ZNewProfileCheck::OnStart()
    {
        m_iResult = m_pSaveInterface->GetStatus();
        if (HandleStatus(m_iResult))
            return;

        if (!m_pSaveInterface->CheckSaveDevice())
        {
            m_iResult = m_pSaveInterface->CreateNewProfile(true);
            if (HandleStatus(m_iResult))
                return;
        }

        Complete();
    }

    bool ZNewProfileCheck::HandleStatus(int iStatus)
    {
        const char* pszMenu = nullptr;
        switch (iStatus)
        {
        case 3:
            pszMenu = m_sProfileExistsMenu.c_str();
            break;
        case 4:
            pszMenu = m_sNoAvailableProfilesMenu.c_str();
            break;
        case 7:
            pszMenu = m_sMCUnformattedMenu.c_str();
            break;
        case 8:
            pszMenu = m_sMCNotAvailableMenu.c_str();
            break;
        case 14:
            pszMenu = m_sMCInsufficientSpaceMenu.c_str();
            break;
        default:
            return false;
        }

        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(pszMenu, true, false);
        return true;
    }
}
