#include <BloodMoney/Game/UI/Elements/ZLoadScene.h>
#include <BloodMoney/Game/UI/Elements/ZQuitLevel.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZQuitLevel::Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI)
    {
        if (eEvent == static_cast<Glacier::eZWUserEvents>(m_iActivateButton))
        {
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.ClearSuitcase();
            ZLoadScene::Click(eEvent, iSubId, pGUI);
        }
    }

    ZLoadScene::ZLoadScene() = default;

    void ZLoadScene::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        Glacier::ZNavigator::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sScene, "Scene", ppParams);
    }

    bool ZLoadScene::Use()
    {
        return !m_sScene.empty();
    }

    void ZLoadScene::Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI)
    {
        Glacier::ZNavigator::Click(eEvent, iSubId, pGUI);
        if (eEvent == static_cast<Glacier::eZWUserEvents>(m_iActivateButton))
        {
            LoadNextScene(m_sScene.c_str());
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->m_bUnpauseGame = false;
            if (Glacier::g_pSysInterface->m_pSoundDll)
                Glacier::g_pSysInterface->GetSoundDll()->Pause(true, true);
        }
    }
}
