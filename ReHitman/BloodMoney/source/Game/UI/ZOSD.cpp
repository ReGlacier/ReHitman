#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>

#include <bit>
#include <cstring>


namespace Hitman
{
    namespace
    {
        int HighestTensionLevel(ZOSD& osd)
        {
            for (int level = 5; level > 1; --level)
            {
                if (osd.m_aActorTensionLevels[level] > 0)
                    return level;
            }
            return 0;
        }
    }

    void ZOSD::AddInfo(const char* message, bool shouldPlayNotificationSound)
    {
        m_pInfoDisplay->AddInfo(message, 10.0f, shouldPlayNotificationSound);
    }

    void ZOSD::AddWarning(const char* message, bool shouldPlayNotificationSound)
    {
        m_pInfoDisplay->AddWarning(message, 10.0f, shouldPlayNotificationSound);
    }

    void ZOSD::AddHint(const char* message, bool addToQueue, bool, int osdElement, bool notify, const char* tutorialId)
    {
        // PC 0x660F40 does not forward the notification-sound argument.
        if (addToQueue)
            m_pInfoDisplay->AddHint(message, 10.0f, true, osdElement, notify, tutorialId);
        else
            m_pInfoDisplay->AddHint(message, 0.0f, false, 6, true, nullptr);
    }

    bool ZOSD::SetSubtitle(const char* text, float duration)
    {
        const bool enabled = Glacier::CConfiguration::m_bSubtitles;
        Glacier::g_pSysInterface->GetConfiguration();
        m_bSubtitlesActive = enabled;
        if (!enabled)
        {
            ClearSubtitle();
            return false;
        }
        if (!m_pSubtitles)
            return false;
        if (!text || !*text)
        {
            ClearSubtitle();
            return false;
        }

        auto* resources = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        if (resources->HasResource(text))
            text = resources->GetResourceText(text, "");
        m_fSubtitleStartTime = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->m_fActualTime.secs) / 1024.0);
        const float displayTime = duration <= 0.0f
            ? static_cast<float>(static_cast<double>(std::strlen(text)) * 0.050000001f + 2.0) : duration;
        m_fSubtitleDuration = displayTime;
        m_pSubtitles->SetText(text);
        m_pSubtitleOutline->SetText(m_pSubtitles->GetText());
        m_fSubtitleFade = 0.0f;
        m_pSubtitles->SetAlpha(0);
        m_pSubtitleOutline->SetAlpha(0);
        m_bSubtitleFadingIn = true;
        m_bSubtitlesActive = true;
        return true;
    }

    void ZOSD::SetTension(int interestLevel)
    {
        if (interestLevel > 1)
            ++m_aActorTensionLevels[interestLevel];
        if (interestLevel < HighestTensionLevel(*this))
            return;

        float tension;
        switch (interestLevel)
        {
        case 0:
        case 1:
            m_bTensionDecaying = true;
            return;
        case 2:
            tension = 30.0f;
            break;
        case 3:
            tension = 60.0f;
            break;
        case 4:
        case 5:
            tension = 100.0f;
            break;
        default:
            // PC's default arm reads the same argument word as a float.
            tension = std::bit_cast<float>(interestLevel);
            if (!(tension > 29.0f))
            {
                m_bTensionDecaying = true;
                return;
            }
            break;
        }
        m_fTargetTension = tension;
        m_bTensionDecaying = false;
    }

    void ZOSD::SetTensionf(float tension)
    {
        // PC 0x660B90 only raises the target; it does not change the decay mode.
        if (tension > 100.0f)
            tension = 100.0f;
        if (tension > m_fTargetTension)
            m_fTargetTension = tension;
    }

    void ZOSD::IncreaseTension(int interestLevel, float amount)
    {
        if (interestLevel == HighestTensionLevel(*this))
            m_fTargetTension += amount;
        if (m_fTargetTension > 100.0f)
            m_fTargetTension = 100.0f;
    }

    void ZOSD::ReleaseTension(int interestLevel)
    {
        if (interestLevel > 1)
            --m_aActorTensionLevels[interestLevel];
    }

    void ZOSD::UpdateTension()
    {
        // The native display advances by a fixed amount per update, not by frame delta.
        if (!(m_fTargetTension > 1.0f))
            m_fTargetTension = 0.0f;
        else if (m_bTensionDecaying)
            m_fTargetTension *= 0.99800003f;

        if (!(m_fDisplayedTension >= m_fTargetTension))
        {
            const double increasedTension = static_cast<double>(m_fDisplayedTension) + 2.0;
            m_fDisplayedTension = static_cast<float>(increasedTension > 100.0 ? 100.0 : increasedTension);
        }
        else if (m_fDisplayedTension > m_fTargetTension)
        {
            m_fLastTensionDecreaseTime = static_cast<float>(
                static_cast<double>(Glacier::g_pSysInterface->m_fActualTime.secs) / 1024.0);
            const double decreasedTension = static_cast<double>(m_fDisplayedTension) - 2.0;
            m_fDisplayedTension = static_cast<float>(decreasedTension >= 0.0 ? decreasedTension : 0.0);
        }
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        gameData->m_fTension = m_fTargetTension;
        gameData->m_fTensionDelta = m_fTargetTension - m_fDisplayedTension;
    }

    void ZOSD::DrawOSD(bool draw, bool lockDrawing, bool force)
    {
        if (!draw || !m_bDrawingLocked || force)
        {
            m_bDrawOSD = draw;
            m_bDrawingLocked = lockDrawing;
        }
    }

    void ZOSD::AddTickoffMark()
    {
        m_pInfoDisplay->ShowTickoffMark(true, 10.0f);
    }

    ZWeaponDisplay* ZOSD::GetWeaponDisplay()
    {
        return m_pWeaponDisplay;
    }

    void ZOSD::ClearSubtitle()
    {
        // PC 0x660A90.
        m_fSubtitleFade = 0.99000001f;
        m_bSubtitleFadingIn = false;
        m_fSubtitleDuration = 0.0f;
        m_fSubtitleStartTime = 0.0f;
    }
}