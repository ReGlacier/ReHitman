#include <BloodMoney/Game/UI/ZDefaultOptions.h>

#include <Glacier/Audio/IAudioUserOptions.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZDevice.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstdlib>
#include <cstring>


namespace Hitman
{
    namespace
    {
        const char* s_apszAudioGroups[] = {
            "SFX_User",
            "Dialog_User",
            "Music_User",
            "Ambient_User",
            "Movie"
        };
    }

    ZDefaultOptions::ZDefaultOptions()
        : m_pConfiguration(Glacier::g_pSysInterface->GetConfiguration())
        , m_apszDefaultOptions{
            "Audio_Volume_Sfx",
            "Audio_Volume_Dialog",
            "Audio_Volume_Music",
            "Audio_Volume_Ambience",
            "Audio_Volume_Movie",
            "UseEAX",
            "MouseSensitivity",
            "InvertVertical",
            "InvertHorizontal",
            "Subtitles",
            "ShowBlood",
            "Vibration"
        }
        , m_pAudioUserOptions(nullptr)
        , m_bLoadingOptions(false)
        , m_bFeedback(true)
    {
        if (m_pConfiguration->GetGenericOption("WantBlood"))
            Glacier::g_pSysInterface->m_bWantBlood = m_pConfiguration->GetGenericBool("WantBlood", true);
    }

    ZDefaultOptions::~ZDefaultOptions()
    {
        ZUniMemory::Delete(m_pAudioUserOptions);
        m_pAudioUserOptions = nullptr;
    }

    int32_t ZDefaultOptions::GetDefaultEnum(const char* pszName) const
    {
        for (int32_t i = 0; i < EDEFAULT_OPTION_COUNT; ++i)
        {
            if (m_apszDefaultOptions[i] && std::strcmp(pszName, m_apszDefaultOptions[i]) == 0)
                return i;
        }

        return EDEFAULT_OPTION_COUNT;
    }

    int32_t ZDefaultOptions::GetDefaultOptionValue(EDEFAULT_OPTION eOption, int32_t iPlayer) const
    {
        switch (eOption)
        {
        case EDEFAULT_OPTION_SFX_VOLUME:
        case EDEFAULT_OPTION_DIALOG_VOLUME:
        case EDEFAULT_OPTION_MUSIC_VOLUME:
        case EDEFAULT_OPTION_AMBIENCE_VOLUME:
        case EDEFAULT_OPTION_MOVIE_VOLUME:
            return static_cast<int32_t>(m_pConfiguration->GetGenericFloat(m_apszDefaultOptions[eOption], 0.0f));
        case EDEFAULT_OPTION_USE_EAX:
            return m_pConfiguration->GetGenericBool(m_apszDefaultOptions[eOption], true);
        case EDEFAULT_OPTION_MOUSE_SENSITIVITY:
            return static_cast<int32_t>(Glacier::CConfiguration::m_fMouseSpeed * 5.0f + 0.5f);
        case EDEFAULT_OPTION_INVERT_VERTICAL:
            return Glacier::CConfiguration::m_bInvertVertical[iPlayer];
        case EDEFAULT_OPTION_INVERT_HORIZONTAL:
            return Glacier::CConfiguration::m_bInvertHorizontal[iPlayer];
        case EDEFAULT_OPTION_SUBTITLES:
            return Glacier::CConfiguration::m_bSubtitles;
        case EDEFAULT_OPTION_SHOW_BLOOD:
            return Glacier::g_pSysInterface->m_bWantBlood;
        case EDEFAULT_OPTION_VIBRATION:
            return m_pConfiguration->GetGenericBool("VibrationMode", false);
        default:
            ZASSERT(false);
            return 0;
        }
    }

    void ZDefaultOptions::SetDefaultOptionValue(EDEFAULT_OPTION eOption, int32_t iValue, int32_t iPlayer)
    {
        switch (eOption)
        {
        case EDEFAULT_OPTION_SFX_VOLUME:
        case EDEFAULT_OPTION_DIALOG_VOLUME:
        case EDEFAULT_OPTION_MUSIC_VOLUME:
        case EDEFAULT_OPTION_AMBIENCE_VOLUME:
        case EDEFAULT_OPTION_MOVIE_VOLUME:
            m_pConfiguration->SetGenericOptionValue<float>(m_apszDefaultOptions[eOption], static_cast<float>(iValue));
            if (m_pAudioUserOptions)
            {
                m_pAudioUserOptions->SetGroupVolume(
                    s_apszAudioGroups[eOption],
                    static_cast<float>(static_cast<uint8_t>(iValue)) * 0.01f);
            }
            break;
        case EDEFAULT_OPTION_USE_EAX:
            m_pConfiguration->SetGenericOptionValue<int>(m_apszDefaultOptions[eOption], iValue);
            break;
        case EDEFAULT_OPTION_MOUSE_SENSITIVITY:
            m_pConfiguration->SetMouseSpeed(static_cast<float>(iValue) * 0.2f);
            break;
        case EDEFAULT_OPTION_INVERT_VERTICAL:
            m_pConfiguration->SetInvertVertical(iValue != 0, iPlayer);
            break;
        case EDEFAULT_OPTION_INVERT_HORIZONTAL:
            m_pConfiguration->SetInvertHorizontal(iValue != 0, iPlayer);
            break;
        case EDEFAULT_OPTION_SUBTITLES:
            m_pConfiguration->SetSubtitles(iValue != 0);
            break;
        case EDEFAULT_OPTION_SHOW_BLOOD:
            Glacier::g_pSysInterface->m_bWantBlood = iValue != 0;
            m_pConfiguration->SetGenericOption("WantBlood", Glacier::g_pSysInterface->m_bWantBlood);
            break;
        case EDEFAULT_OPTION_VIBRATION:
        {
            const bool bWasEnabled = !m_bLoadingOptions && m_bFeedback
                ? m_pConfiguration->GetGenericBool("VibrationMode", false)
                : false;
            m_pConfiguration->SetGenericOption("VibrationMode", iValue != 0);
            if (!m_bLoadingOptions && m_bFeedback && iValue && !bWasEnabled && Glacier::SysInput::instance)
            {
                Glacier::SysInput::ZDevice* pDevice = Glacier::SysInput::instance->GetNthDevicePtr(
                    Glacier::SysInput::eGAMECONTROL_TYPE,
                    Glacier::SysInput::instance->m_iActiveController);
                if (pDevice)
                    pDevice->StartHaptic(12, 0.0f, 1.0f, true);
            }
            break;
        }
        default:
            ZASSERT(false);
            break;
        }
    }

    void ZDefaultOptions::SaveOptions(int32_t* pValues, int32_t iCount, int32_t iPlayer)
    {
        ZASSERT(iCount > EDEFAULT_OPTION_COUNT);
        for (int32_t i = 0; i < EDEFAULT_OPTION_COUNT; ++i)
            pValues[i] = GetDefaultOptionValue(static_cast<EDEFAULT_OPTION>(i), iPlayer);
    }

    void ZDefaultOptions::LoadOptions(const int32_t* pValues, int32_t iCount, int32_t iPlayer)
    {
        m_bLoadingOptions = true;
        ZASSERT(iCount > EDEFAULT_OPTION_COUNT);
        for (int32_t i = 0; i < EDEFAULT_OPTION_COUNT; ++i)
            SetDefaultOptionValue(static_cast<EDEFAULT_OPTION>(i), pValues[i], iPlayer);
        m_bLoadingOptions = false;
    }

    int32_t ZDefaultOptions::GetSize()
    {
        return EDEFAULT_OPTION_COUNT;
    }

    void ZDefaultOptions::SetFeedback(bool bFeedback)
    {
        m_bFeedback = bFeedback;
    }

    void ZDefaultOptions::ReadGamerDefaults()
    {
        if (m_pConfiguration->GetGenericBool("ReadMainIni", true))
        {
            for (int32_t i = EDEFAULT_OPTION_SFX_VOLUME; i <= EDEFAULT_OPTION_MOVIE_VOLUME; ++i)
            {
                char* pszValue = nullptr;
                if (Glacier::ZSysInterface::GetOption(m_apszDefaultOptions[i], &pszValue))
                    m_pConfiguration->SetGenericOptionValue<float>(m_apszDefaultOptions[i], static_cast<float>(std::atof(pszValue)));
            }
            m_pConfiguration->SetGenericOption("ReadMainIni", false);
        }

        m_pAudioUserOptions = ZUniMemory::New<Glacier::IAudioUserOptions>();
        for (int32_t i = EDEFAULT_OPTION_SFX_VOLUME; i <= EDEFAULT_OPTION_MOVIE_VOLUME; ++i)
        {
            const float fVolume = m_pConfiguration->GetGenericFloat(m_apszDefaultOptions[i], 100.0f);
            m_pConfiguration->SetGenericOptionValue<float>(m_apszDefaultOptions[i], fVolume);
            if (m_pAudioUserOptions)
            {
                m_pAudioUserOptions->SetGroupVolume(
                    s_apszAudioGroups[i],
                    static_cast<float>(static_cast<uint8_t>(fVolume)) * 0.01f);
            }
        }
    }
}
