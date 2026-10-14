#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    void ZInfoDisplay::AddInfo(const char* message, float, bool playSound)
    {
        // Inline the always-queued INFO arm of PC Add (0x670630). AddInfo
        // explicitly enables queueing; its duration/tutorial args are unused there.
        if (playSound) Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(19);
        m_bAddToQueue = true;
        auto* system = Glacier::g_pSysInterface;
        auto* resources = system->m_pEngineData->m_pLocaleResources;
        const char* text = message;
        if (message && resources->HasResource(message)) text = resources->GetResourceText(message, "");
        if (playSound)
        {
            const auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelName();
            m_fExclamationDisplayTime = level && std::strcmp(level, "M00") == 0 ? 0.0f : 10.0f;
            m_fExclamationShowTime = static_cast<float>(system->FrameTime.secs) * (1.0f / 1024.0f);
            m_bExclamationFadingIn = true;
            m_fExclamationVisibility = 0.01f;
            m_fExclamationTargetVisibility = 1.0f;
            ActivateFrameUpdate(true);
        }
        for (uint32_t i = 0; i < m_InfoHistory.Count(); ++i)
        {
            if (std::strcmp(m_InfoHistory.Get(i)->m_pText, text) == 0)
            {
                m_InfoHistory.Remove(i);
                break;
            }
        }
        if (m_InfoHistory.Count() == 30) --m_InfoHistory.m_lNrEntries;
        SInfoRecord entry;
        entry.m_eType = 0;
        entry.m_eActiveOsdElement = 6;
        ZASSERT(std::strlen(text) < sizeof(entry.m_pText));
        std::strcpy(entry.m_pText, text);
        entry.m_iSRef = 0;
        entry.m_fSavedTime = static_cast<float>(system->m_fActualTime.secs) * (1.0f / 1024.0f);
        m_InfoHistory.Add(&entry, system->m_fActualTime);
    }
}
