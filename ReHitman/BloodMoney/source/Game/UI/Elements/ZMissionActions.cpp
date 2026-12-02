#include <BloodMoney/Game/UI/Elements/ZMissionActions.h>
#include <BloodMoney/Game/UI/Elements/ZButtonConfigurationList.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>
#include <BloodMoney/Game/UI/ZHM3Options.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZGui.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZMissionCompleted::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == 127)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->MissionCompleted();
    }

    ZCompleteMission::ZCompleteMission() : m_fFadeUpTime(0.0f), m_fFadeTime(0.0f) {}

    void ZCompleteMission::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZNavigator::readParams(params, elements);
        Glacier::GuiOption::readInt2(m_fFadeUpTime, params, "FadeUpTime");
    }

    Glacier::ZGUIElementLink ZCompleteMission::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        auto link = ZNavigator::Setup(position, resources, parent);
        m_fFadeTime = 0.0f;
        Fade(m_pButton, 0);
        return link;
    }

    void ZCompleteMission::Update(bool)
    {
        if (m_fFadeTime < m_fFadeUpTime)
        {
            Fade(m_pButton, static_cast<uint8_t>(static_cast<uint64_t>(m_fFadeTime / m_fFadeUpTime * 254.0f)));
            m_fFadeTime += Glacier::g_pSysInterface->m_fActualTimeDelta;
        }
    }

    void ZCompleteMission::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == m_iActivateButton)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->MissionCompleted();
    }

    void ZEnterGame::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZOpenWindow::readParams(params, elements);
        Glacier::GuiOption::readString(m_sRequiresProfileMenu, "RequiresProfileMenu", params);
    }

    void ZEnterGame::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) != m_iActivateButton)
            return;
        if (!*static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_szName)
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(m_sRequiresProfileMenu.c_str(), true, false);
        else
            ZOpenWindow::Click(event, value, system);
    }

    void ZGraphicTier::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZGraphic::readParams(params, elements);
        const char* keys[]{"Tier1", "Tier2", "Tier3", "Tier4", "Tier5"};
        for (int i = 0; i < 5; ++i)
            Glacier::GuiOption::readString(m_asTiers[i], keys[i], params);
    }

    Glacier::ZGUIElementLink ZGraphicTier::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_sGraphic = m_asTiers[static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pMoneySystem->GetCurrentTier()];
        return ZGraphic::Setup(position, resources, parent);
    }

    Glacier::ZGUIElementLink ZPressStart::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        return ZNavigator::Setup(position, resources, parent);
    }

    void ZSelectController::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) != m_iActivateButton)
            return;
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        Glacier::SysInput::instance->SetActiveController(game.m_pMenuElements->GetActivatedBy(m_iActivateButton));
        system->CloseWindow(false);
        Glacier::Action::instance->DisableInputTimer(0.5f);
        if (game.m_Gui)
            game.m_Gui->m_bSkipNextIngameMenu = true;
    }

    void ZDefaultButton::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != 127)
            return;
        Glacier::Action::instance->RevertToDefault();
        auto* menus = Glacier::g_pGameData->m_pMenuElements;
        auto* bindings = static_cast<ZButtonConfigurationList*>(menus->GetListDataInterface("ButtonConfigurationList"));
        bindings->m_bSkipClose = true;
        bindings->m_bResetToDefault = true;
        menus->m_pXMLGUISystem->GetTopWindow()->Invalidate();
    }

    void ZResetActiveController::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) == m_iActivateButton)
        {
            Glacier::SysInput::instance->SetActiveController(-1);
            if (static_cast<int>(event) == m_iActivateButton)
            {
                auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
                linking.Init(0, "", true);
                linking.WriteGlobals();
            }
        }
        ZOpenWindow::Click(event, value, system);
    }

    void ZDemoStartTraining::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != m_iActivateButton)
            return;
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        Glacier::SysInput::instance->SetActiveController(game.m_pMenuElements->GetActivatedBy(m_iActivateButton));
        game.m_LevelLinking.Init(1, "Hitman", true);
        LoadNextScene("NextScene");
    }

    void ZLevelCompletedBeforeLoadNextScene::Click(Glacier::eZWUserEvents event, int value,
        Glacier::ZXMLGUISystem* system)
    {
        const auto& profile = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile;
        if (static_cast<int>(event) == m_iActivateButton &&
            (profile.m_aDifficulties[profile.m_iDifficulty].m_bMissionPreviouslyCompleted || !profile.m_iDifficulty))
            LoadNextScene("NextScene");
        ZOpenWindow::Click(event, value, system);
    }

    void ZCheckForNonConcealableWeapons::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZLoadScene::readParams(params, elements);
        Glacier::GuiOption::readString(m_sWindow, "Window", params);
    }

    void ZCheckForNonConcealableWeapons::Click(Glacier::eZWUserEvents event, int value,
        Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) == m_iActivateButton)
        {
            auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
            linking.m_iSuitcaseIterator = 0;
            sSuitcaseItem item;
            while (linking.GetNextSuitcaseItem(item, false))
            {
                if (static_cast<int>(ZHM3ItemTool::GetItemCategory(static_cast<EHM3ItemType>(item.m_eItemType))) == 2 &&
                    item.m_eItemType != 4)
                {
                    Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(m_sWindow.c_str(), true, false);
                    return;
                }
            }
        }
        ZStartMission::Click(event, value, system);
    }

    void ZResetRenderDefault::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == m_iActivateButton)
            static_cast<ZHM3Options*>(Glacier::g_pGameData->m_pMenuElements->GetOptionsInterface())->ResetRenderDefaults();
    }
}
