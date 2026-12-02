#include <BloodMoney/Game/UI/Elements/ZLoadProfile.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZLoadProfile::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZLoadSaveStateMachine::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sLoadErrorMenu, "LoadErrorMenu", ppParams);
        Glacier::GuiOption::readString(m_sCorruptDataMenu, "CorruptDataMenu", ppParams);
    }

    bool ZLoadProfile::ProcessState(int iState, bool bPerformAction)
    {
        if (iState != 1)
            return false;

        if (bPerformAction)
        {
            m_iResult = m_pSaveInterface->LoadProfile(false);
            return false;
        }

        const char* pszMenu = nullptr;
        if (m_iResult == 10 && !m_sCorruptDataMenu.empty())
            pszMenu = m_sCorruptDataMenu.c_str();
        else if (m_iResult == 1 || m_iResult == 13)
            pszMenu = m_sLoadErrorMenu.c_str();

        if (!pszMenu)
            return false;

        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(pszMenu, true, false);
        return true;
    }

    void ZLoadProfile::Complete()
    {
        // PC 0x688E20: settings can replace the saved binding pairs.
        auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        linking.ResetControlBindings(false);
        m_pSaveInterface->LoadSettings();
        linking.ApplyControlBindings();

        int monitorRef = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("rLoadProfileMonitor", &monitorRef);
        if (Glacier::ZGEOM* pMonitor = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(monitorRef)))
        {
            const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg(
                "ProfileLoaded", 0, __FILE__, __LINE__);
            pMonitor->SendCommand(message, nullptr, nullptr);
        }

        linking.WriteGlobals();
        RollBackIfOnStack(m_sWindow.c_str(), true, false);
    }
}
