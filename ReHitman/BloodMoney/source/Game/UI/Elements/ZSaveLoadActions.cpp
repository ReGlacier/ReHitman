#include <BloodMoney/Game/UI/Elements/ZSaveLoadActions.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        void OpenSaveMenu(const Glacier::zstring& menu, bool push)
        {
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(menu.c_str(), push, false);
        }
    }

    bool ZGUISaveGame::m_bDefaultProfileCreated = false;

    ZGUISaveGame::ZGUISaveGame() {}
    ZGUILoadGame::ZGUILoadGame() {}
    ZDeleteProfile::ZDeleteProfile() {}
    ZLoadGameCheck::ZLoadGameCheck() {}
    ZFormatMC::ZFormatMC() : m_bFormatSucceeded(false) {}
    ZOnMCChange::ZOnMCChange() : m_bOnRemoval(false) {}

    void ZGUISaveGame::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZLoadSaveStateMachine::readParams(params, elements);
        Glacier::GuiOption::readString(m_sSaveErrorMenu, "SaveErrorMenu", params);
    }

    bool ZGUISaveGame::ProcessState(int state, bool perform)
    {
        if (state != 1)
            return false;
        if (perform)
        {
            if (Glacier::ZSysInterface::GetOption("CreateDefaultProfile", nullptr) && !m_bDefaultProfileCreated)
            {
                m_bDefaultProfileCreated = true;
                m_pSaveInterface->ResetProfileOnSaveDevice();
                m_pSaveInterface->CreateNewProfile(true);
                static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_iDifficulty = 2;
                m_pSaveInterface->CreateNewProfile(false);
            }
            m_iResult = m_pSaveInterface->SaveGame(false);
        }
        else if (m_iResult)
            OpenSaveMenu(m_sSaveErrorMenu, true);
        return false;
    }

    void ZGUISaveGame::Complete()
    {
        m_pSaveInterface->IncNumOfSaves();
        ZLoadSaveStateMachine::Complete();
    }

    bool ZGUILoadGame::ProcessState(int state, bool)
    {
        if (state == 0)
            m_pSaveInterface->LoadGame(true);
        else if (state == 1)
            m_pSaveInterface->LoadGame(false);
        return false;
    }

    void ZDeleteProfile::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZLoadSaveStateMachine::readParams(params, elements);
        Glacier::GuiOption::readString(m_sDeleteErrorMenu, "DeleteErrorMenu", params);
    }

    bool ZDeleteProfile::ProcessState(int state, bool perform)
    {
        if (state != 1)
            return false;
        if (perform)
        {
            m_iResult = m_pSaveInterface->DeleteProfile(false);
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.Init(0, "", true);
            return false;
        }
        if (m_iResult != 12)
            return false;
        OpenSaveMenu(m_sDeleteErrorMenu, true);
        return true;
    }

    void ZFormatMC::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZLoadSaveStateMachine::readParams(params, elements);
        Glacier::GuiOption::readString(m_sFormatSuccessMenu, "FormatSuccessMenu", params);
        Glacier::GuiOption::readString(m_sFormatFailureMenu, "FormatFailureMenu", params);
    }

    bool ZFormatMC::ProcessState(int state, bool perform)
    {
        if (state != 1)
            return false;
        if (perform)
        {
            m_bFormatSucceeded = m_pSaveInterface->Format(true) == 0 && m_pSaveInterface->Format(false) == 0;
            return false;
        }
        OpenSaveMenu(m_bFormatSucceeded ? m_sFormatSuccessMenu : m_sFormatFailureMenu, false);
        return true;
    }

    void ZLoadGameCheck::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZLoadSaveStateMachine::readParams(params, elements);
        Glacier::GuiOption::readString(m_sMCNotAvailableMenu, "MCNotAvailableMenu", params);
        Glacier::GuiOption::readString(m_sNoProfileMenu, "NoProfileMenu", params);
        Glacier::GuiOption::readString(m_sMCUnformattedMenu, "MCUnformattedMenu", params);
        Glacier::GuiOption::readString(m_sDataCorruptMenu, "DataCorruptMenu", params);
        Glacier::GuiOption::readString(m_sNoSaveDataPresetMenu, "NoSaveDataPresetMenu", params);
    }

    bool ZLoadGameCheck::HandleStatus(int status)
    {
        switch (status)
        {
        case 8: OpenSaveMenu(m_sMCNotAvailableMenu, true); return true;
        case 7: OpenSaveMenu(m_sMCUnformattedMenu, true); return true;
        case 5: OpenSaveMenu(m_sNoSaveDataPresetMenu, true); return true;
        default: break;
        }
        const char* name = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_szName;
        for (const auto& profile : *m_pSaveInterface->GetEnumeratedProfiles())
        {
            if (std::strcmp(profile.sProfileName.c_str(), name) != 0)
                continue;
            if (!profile.bCorrupt)
                return false;
            OpenSaveMenu(m_sDataCorruptMenu, true);
            return true;
        }
        OpenSaveMenu(m_sNoProfileMenu, true);
        return true;
    }

    bool ZLoadGameCheck::ProcessState(int state, bool perform)
    {
        if (state != 0)
            return false;
        if (perform)
        {
            m_iResult = m_pSaveInterface->ResetProfileOnSaveDevice();
            return false;
        }
        const bool waiting = HandleStatus(m_iResult);
        if (!waiting)
            m_pSaveInterface->EnumerateGames(false);
        return waiting;
    }

    void ZLoadGameCheck::OnStart()
    {
        if (Glacier::ZSysInterface::GetOption("DisableSaveGameFilter", nullptr))
            return;
        m_pSaveInterface->GetStatus();
        if (m_pSaveInterface->DoSaveDeviceCheck())
            return;
        m_iResult = m_pSaveInterface->ResetProfileOnSaveDevice();
        if (!HandleStatus(m_iResult))
            Complete();
    }

    void ZOnMCChange::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZOpenWindow::readParams(params, elements);
        Glacier::GuiOption::readBool(&m_bOnRemoval, params, "OnRemoval", false);
        Glacier::GuiOption::readString(m_sRecheckMenu, "RecheckMenu", params);
    }

    void ZOnMCChange::Update(bool)
    {
        auto* save = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_pSaveInterface;
        if (!save)
            return;
        const bool removed = save->GetStatus() == 8;
        if (removed != m_bOnRemoval)
            return;
        Execute();
        Glacier::SysInput::instance->ResetTables(1);
        Glacier::Action::instance->DisableInputTimer(0.3f);
    }

    Glacier::ZGUIElementLink ZOnMCChange::Setup(float*, Glacier::ZResourceManager*, Glacier::ZWINGROUP*)
    {
        return {};
    }
}
