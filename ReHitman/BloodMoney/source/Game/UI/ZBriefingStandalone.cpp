#include <BloodMoney/Game/UI/ZBriefingStandalone.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZBriefingStandalone::ZBriefingStandalone(Glacier::ZMenuElements* elements)
        : ZStandardWindow(elements), m_bBriefingStarted(false)
    {
    }

    void ZBriefingStandalone::OpenWindow(Glacier::ZResourceManager* resources, bool reset,
        Glacier::ZWINGROUP* parent, bool focus)
    {
        Glacier::SysInput::instance->ResetTables(true);
        Glacier::Action::instance->DisableInputTimer(0.3f);
        if (Glacier::g_pSysInterface->m_pSoundDll)
            Glacier::g_pSysInterface->GetSoundDll()->Pause(false, true);
        auto& briefing = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl;
        briefing.HideInitialObjectives();
        ZStandardWindow::OpenWindow(resources, reset, parent, focus);
        if (!m_bBriefingStarted)
        {
            briefing.PlaySpeech(false);
            m_bBriefingStarted = true;
        }
    }

    void ZBriefingStandalone::CloseWindow(Glacier::ZResourceManager* resources, bool reset)
    {
        if (reset)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.StopSpeech();
        ZStandardWindow::CloseWindow(resources, reset);
        if (Glacier::g_pSysInterface->m_pSoundDll)
            Glacier::g_pSysInterface->GetSoundDll()->Pause(true, false);
    }

    bool ZBriefingStandalone::PopSubWindow()
    {
        return false;
    }
}
