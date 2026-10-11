#ifdef PlaySound
#    undef PlaySound
#endif
#include <Glacier/Audio/ZSDOwner.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

#ifdef PlaySound
#    undef PlaySound
#endif

namespace Hitman
{
    void LoadNextScene(const char* pszType)
    {
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            // TODO: Finish me after ZAudio_Definitions reversed.
            if (pGameData->m_pSoundDef_Effects)
                pGameData->m_pSoundDef_Effects->PlaySound(2);
            pGameData->m_pMenuElements->m_pXMLGUISystem->CloseWindow(true);
            Glacier::g_pEngineData->UnloadScene();

            Glacier::zstring scene;
            if (std::strcmp(pszType, "CurrentScene") == 0)
            {
                scene = Glacier::g_pEngineData->GetSceneName();
            }
            else if (std::strcmp(pszType, "PreviousScene") == 0)
            {
                const char* pLevelName = pGameData->m_LevelLinking.PreparePreviousScene();
                scene.format("%s/%s%s", pLevelName, pLevelName,
                    pGameData->m_LevelLinking.GetCurrentLevelNum() == 0 || pGameData->m_LevelLinking.GetCurrentLevelNum() == 12
                        ? "_Intro" : "_main");
            }
            else if (std::strcmp(pszType, "NextScene") == 0 || pGameData->m_LevelLinking.SetCurrentLevel(pszType) != -1)
            {
                scene = pGameData->m_LevelLinking.GetNextSceneHideout(false)
                    ? Glacier::zstring("HideOut/HideOut_Main")
                    : pGameData->m_LevelLinking.GetNextSceneName();
            }
            else
            {
                scene = pszType;
            }

        Glacier::g_pEngineData->LoadScene(scene.c_str());
    }

    ZLoadSaveStateMachine::ZLoadSaveStateMachine()
        : m_iState(0)
        , m_fStateTime(0.0f)
        , m_iResult(0)
        , m_iActionDelay(0)
        , m_pSaveInterface(nullptr)
        , m_bPushOnStack(true)
        , m_bWaitingForDialog(false)
        , m_bStartPending(false)
    {
    }

    void ZLoadSaveStateMachine::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        Glacier::ZTextBlock::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sWindow, "Window", ppParams);
        Glacier::GuiOption::readString(m_sScene, "Scene", ppParams);
        Glacier::GuiOption::readString(m_sReplayScene, "ReplayScene", ppParams);
        Glacier::GuiOption::readString(m_aStates[0].m_sMessage, "CheckMessage", ppParams);
        Glacier::GuiOption::readString(m_aStates[1].m_sMessage, "ActionMessage", ppParams);
        Glacier::GuiOption::readString(m_aStates[2].m_sMessage, "CompleteMessage", ppParams);
        Glacier::GuiOption::readBool(&m_bPushOnStack, ppParams, "PushOnStack", false);
    }

    Glacier::ZGUIElementLink ZLoadSaveStateMachine::Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup)
    {
        Glacier::SysInput::instance->SetIsDialogAllowed(false);
        m_bStartPending = true;
        m_bWaitingForDialog = false;
        m_iActionDelay = 0;
        m_fStateTime = 0.0f;
        m_iResult = 0;
        for (auto& state : m_aStates)
        {
            state.m_bShowMessage = true;
            state.m_bPerformAction = true;
        }
        m_aStates[0].m_iNextState = 1;
        m_aStates[1].m_iNextState = 2;
        m_aStates[2].m_iNextState = 3;
        m_iState = 0;
        while (m_iState < 3 && m_aStates[m_iState].m_sMessage.empty())
            ++m_iState;
        if (m_iState == 3)
            m_iState = 0;
        m_pSaveInterface = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_pSaveInterface;
        return Glacier::ZTextBlock::Setup(pfPos, pResourceManager, pGroup);
    }

    void ZLoadSaveStateMachine::ReleaseResources(Glacier::ZResourceManager* pResourceManager)
    {
        Glacier::ZTextBlock::ReleaseResources(pResourceManager);
        Glacier::SysInput::instance->SetIsDialogAllowed(true);
    }

    void ZLoadSaveStateMachine::Update(bool)
    {
        if (m_bWaitingForDialog)
        {
            ZASSERT(false);
            return;
        }
        if (m_bStartPending)
        {
            OnStart();
            m_bStartPending = false;
            return;
        }

        m_fStateTime += Glacier::g_pSysInterface->m_fActualTimeDelta;
        SLoadSaveState& state = m_aStates[m_iState];
        if (state.m_bShowMessage)
        {
            const char* pText = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface", state.m_sMessage.c_str());
            m_pWinGroupText->SetText(pText);
            state.m_bShowMessage = false;
            return;
        }
        if (state.m_bPerformAction)
        {
            if (m_iActionDelay == 2)
            {
                ProcessState(m_iState, true);
                state.m_bPerformAction = false;
            }
            else
                ++m_iActionDelay;
            return;
        }

        OnUpdate();
        if (m_fStateTime <= 2.0f && !Glacier::ZSysInterface::GetOption("DisableMenuTimers", nullptr))
            return;

        m_bWaitingForDialog = ProcessState(m_iState, false);
        if (m_bWaitingForDialog)
        {
            Glacier::SysInput::instance->SetIsDialogAllowed(true);
            return;
        }

        m_fStateTime = 0.0f;
        m_iActionDelay = 0;
        do
            m_iState = m_aStates[m_iState].m_iNextState;
        while (m_iState != 3 && m_aStates[m_iState].m_sMessage.empty());

        ZASSERT(m_iState < 4);
        if (m_iState == 3)
        {
            Glacier::SysInput::instance->SetIsDialogAllowed(true);
            Complete();
        }
    }

    void ZLoadSaveStateMachine::Complete()
    {
        if (!m_sWindow.empty())
        {
            RollBackIfOnStack(m_sWindow.c_str(), m_bPushOnStack, false);
            return;
        }

        if (!m_sScene.empty())
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            const char* pszScene = m_sScene.c_str();
            if (!m_sReplayScene.empty() && pGameData->m_LevelLinking.IsProfileValid())
            {
                pGameData->m_LevelLinking.ClearSuitcase();
                pszScene = m_sReplayScene.c_str();
            }
            LoadNextScene(pszScene);
            return;
        }

        CloseWindow(false);
    }

    void ZLoadSaveStateMachine::OnStart() {}
    void ZLoadSaveStateMachine::OnUpdate() {}
}
