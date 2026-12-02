#include <BloodMoney/Game/UI/Elements/ZSaveProfile.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    ZSaveProfile::ZSaveProfile()
        : m_bNewProfile(false)
    {
    }

    void ZSaveProfile::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZLoadSaveStateMachine::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sSaveErrorMenu, "SaveErrorMenu", ppParams);
        Glacier::GuiOption::readBool(&m_bNewProfile, ppParams, "NewProfile", false);
    }

    bool ZSaveProfile::ProcessState(int iState, bool bPerformAction)
    {
        if (iState != 1)
            return false;
        if (bPerformAction)
        {
            m_iResult = m_bNewProfile ? m_pSaveInterface->CreateNewProfile(false) : m_pSaveInterface->SaveProfile(false);
            return false;
        }
        if (m_iResult != 2)
            return false;
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(m_sSaveErrorMenu.c_str(), true, false);
        return true;
    }
}
