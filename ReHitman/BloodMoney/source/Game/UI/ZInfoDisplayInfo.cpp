#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

#ifdef PlaySound
#undef PlaySound
#endif

namespace Hitman
{
    void ZInfoDisplay::AddInfo(const char* message, float displayTime, bool playSound)
    {
        if (playSound)
            Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(19);
        m_bAddToQueue = true;
        Add(m_sInfoStr, message, displayTime, INFO, 6, playSound, nullptr);
    }

    void ZInfoDisplay::AddWarning(const char* message, float displayTime, bool playSound)
    {
        if (playSound)
            Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(19);
        m_bAddToQueue = true;
        Add(m_sWarningStr, message, displayTime, WARNING, 6, playSound, nullptr);
    }

    void ZInfoDisplay::AddHint(const char* message, float displayTime, bool addToQueue,
        int activeOsdElement, bool notify, const char* tutorialId)
    {
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(
            notify && (addToQueue || m_fExclamationVisibility != 0.0f) ? 18 : 19);
        m_bAddToQueue = addToQueue;
        m_bIsShowingText = std::strcmp(addToQueue ? m_sTotalString.c_str() : message, "") != 0;
        Add(m_sHintStr, message, displayTime, HINT, activeOsdElement, notify, tutorialId);
    }

    void ZInfoDisplay::Add(const char*, const char* message, float displayTime,
        eInfoType type, int activeOsdElement, bool notify, const char* tutorialId)
    {
        auto* system = Glacier::g_pSysInterface;
        auto* resources = system->m_pEngineData->m_pLocaleResources;
        const char* text = message;
        if (message && resources->HasResource(message))
            text = resources->GetResourceText(message, "");
        if (!m_bAddToQueue)
        {
            Glacier::zstring total;
            int color;
            if (type == INFO)
            {
                color = 47359;
                total = Glacier::zstring(m_sInfoStr);
                total.append(" ", 1);
            }
            else if (type == HINT)
            {
                color = 15527148;
            }
            else
            {
                color = 14426880;
                total = Glacier::zstring(m_sWarningStr);
                total.append(" ", 1);
            }
            total.append(text, static_cast<uint32_t>(std::strlen(text)));
            m_sTotalString = total;
            if (!m_pCurrentTextFront->GetText() || !*m_pCurrentTextFront->GetText())
            {
                m_szTargetText.clear();
                m_pCurrentTextFront->SetColor(color);
                SetText(total.c_str(), displayTime);
            }
            else
            {
                ChangeText(total, color, displayTime);
            }
            return;
        }
        if (notify)
        {
            const char* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelName();
            m_fExclamationDisplayTime = level && std::strcmp(level, "M00") == 0 ? 0.0f : 10.0f;
            m_fExclamationShowTime = static_cast<float>(system->FrameTime.secs) * (1.0f / 1024.0f);
            m_bExclamationFadingIn = true;
            m_fExclamationVisibility = 0.01f;
            m_fExclamationTargetVisibility = 1.0f;
            ActivateFrameUpdate(true);
        }
        for (uint32_t index = 0; index < m_InfoHistory.Count(); ++index)
        {
            if (std::strcmp(m_InfoHistory.Get(index)->m_pText, text) == 0)
            {
                m_InfoHistory.Remove(index);
                break;
            }
        }
        if (m_InfoHistory.Count() == 30)
            --m_InfoHistory.m_lNrEntries;
        SInfoRecord entry;
        entry.m_eType = type;
        entry.m_eActiveOsdElement = activeOsdElement;
        ZASSERT(std::strlen(text) < sizeof(entry.m_pText));
        std::strcpy(entry.m_pText, text);
        entry.m_iSRef = 0;
        if (tutorialId)
        {
            Glacier::zstring key("m00/Tutorials/");
            key.append(tutorialId, static_cast<uint32_t>(std::strlen(tutorialId)));
            if (std::strcmp(resources->GetResourceText(key.c_str(), ""), "") == 0)
                key.append("_PC", 3);
            if (resources->HasResource(key.c_str()))
            {
                Glacier::Resource resource;
                resources->GetResource(key.c_str(), &resource);
                entry.m_iSRef = resource.GetSoundResourceId();
            }
        }
        entry.m_fSavedTime = static_cast<float>(system->m_fActualTime.secs) * (1.0f / 1024.0f);
        m_InfoHistory.Add(&entry, system->m_fActualTime);
    }
}
