#include <BloodMoney/Game/UI/Elements/ZSaveCheck.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    ZSaveCheck::ZSaveCheck()
        : m_bEnumerateSaveGames(true)
    {
    }

    void ZSaveCheck::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZLoadSaveStateMachine::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sMCNotAvailableMenu, "MCNotAvailableMenu", ppParams);
        Glacier::GuiOption::readString(m_sWriteSaveDataMenu, "WriteSaveDataMenu", ppParams);
        Glacier::GuiOption::readString(m_sOverwriteSaveDataMenu, "OverwriteSaveDataMenu", ppParams);
        Glacier::GuiOption::readString(m_sCreateNewProfileMenu, "CreateNewProfileMenu", ppParams);
        Glacier::GuiOption::readBool(&m_bEnumerateSaveGames, ppParams, "EnumerateSaveGames", false);
    }

    bool ZSaveCheck::ProcessState(int iState, bool bPerformAction)
    {
        if (iState != 0)
            return false;
        if (bPerformAction)
        {
            m_iResult = m_pSaveInterface->LoadProfile(false);
            if (m_iResult != 5 && m_iResult != 8)
            {
                m_iResult = m_pSaveInterface->SaveProfile(true);
                if (m_iResult == 3 && m_bEnumerateSaveGames)
                    m_pSaveInterface->EnumerateGames(false);
            }
            return false;
        }

        const char* pMenu = m_iResult == 3 ? m_sOverwriteSaveDataMenu.c_str()
            : (m_iResult == 8 ? m_sMCNotAvailableMenu.c_str() : m_sWriteSaveDataMenu.c_str());
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(pMenu, true, false);
        return true;
    }

    void ZSaveCheck::OnStart()
    {
        m_iResult = m_pSaveInterface->GetNumOfGameInfo();
        if (m_iResult == 8)
        {
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(m_sMCNotAvailableMenu.c_str(), m_bPushOnStack, false);
            return;
        }
        if (!m_pSaveInterface->SaveDeviceChangeSinceLastSave() || !m_pSaveInterface->CheckSaveDevice())
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(m_sCreateNewProfileMenu.c_str(), true, false);
        else
            Complete();
    }
}
