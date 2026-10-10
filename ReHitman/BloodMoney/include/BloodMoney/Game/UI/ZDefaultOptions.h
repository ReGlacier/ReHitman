#pragma once

#include <Glacier/GUI/XMLInterface/System/IOptionsInterface.h>
#include <Glacier/ReGlacier.h>
#include <cstdint>


namespace Glacier
{
    class CConfiguration;
    class IAudioUserOptions;
}

namespace Hitman
{
    class ZDefaultOptions : public Glacier::IOptionsInterface
    {
    public:
        ZDefaultOptions();
        ~ZDefaultOptions();

        void SaveOptions(int32_t* pValues, int32_t iCount, int32_t iPlayer) override;
        void LoadOptions(const int32_t* pValues, int32_t iCount, int32_t iPlayer) override;
        int32_t GetSize() override;
        void SetFeedback(bool bFeedback) override;
        void ReadGamerDefaults() override;

    protected:
        enum EDEFAULT_OPTION : int32_t
        {
            EDEFAULT_OPTION_SFX_VOLUME = 0,
            EDEFAULT_OPTION_DIALOG_VOLUME,
            EDEFAULT_OPTION_MUSIC_VOLUME,
            EDEFAULT_OPTION_AMBIENCE_VOLUME,
            EDEFAULT_OPTION_MOVIE_VOLUME,
            EDEFAULT_OPTION_USE_EAX,
            EDEFAULT_OPTION_MOUSE_SENSITIVITY,
            EDEFAULT_OPTION_INVERT_VERTICAL,
            EDEFAULT_OPTION_INVERT_HORIZONTAL,
            EDEFAULT_OPTION_SUBTITLES,
            EDEFAULT_OPTION_SHOW_BLOOD,
            EDEFAULT_OPTION_VIBRATION,
            EDEFAULT_OPTION_COUNT
        };

        int32_t GetDefaultEnum(const char* pszName) const;
        int32_t GetDefaultOptionValue(EDEFAULT_OPTION eOption, int32_t iPlayer) const;
        void SetDefaultOptionValue(EDEFAULT_OPTION eOption, int32_t iValue, int32_t iPlayer);

    public:
        Glacier::CConfiguration* m_pConfiguration; // +0x04
        const char* m_apszDefaultOptions[EDEFAULT_OPTION_COUNT]; // +0x08
        Glacier::IAudioUserOptions* m_pAudioUserOptions; // +0x38
        bool m_bLoadingOptions; // +0x3C
        bool m_bFeedback; // +0x3D
        RE_ADD_PADDING(2); // +0x3E
    };

    RE_VERIFY_SIZE(ZDefaultOptions, 0x40);
    RE_VERIFY_OFFSET(ZDefaultOptions, m_pConfiguration, 0x04);
    RE_VERIFY_OFFSET(ZDefaultOptions, m_apszDefaultOptions, 0x08);
    RE_VERIFY_OFFSET(ZDefaultOptions, m_pAudioUserOptions, 0x38);
    RE_VERIFY_OFFSET(ZDefaultOptions, m_bLoadingOptions, 0x3C);
    RE_VERIFY_OFFSET(ZDefaultOptions, m_bFeedback, 0x3D);
}
