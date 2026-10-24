#pragma once

#include <BloodMoney/Game/UI/EHM3_OPTIONS.h>
#include <BloodMoney/Game/UI/ZDefaultOptions.h>
#include <Glacier/ReGlacier.h>
#include <cstdint>


namespace Glacier
{
    class CGlobalCom;
}

namespace Hitman
{
    class ZHM3Options : public ZDefaultOptions
    {
    public:
        ZHM3Options();
        ~ZHM3Options();

        int32_t GetOptionValue(const char* pszName, int32_t iDefault) override;
        void SetOptionValue(const char* pszName, int32_t iValue, int32_t iPlayer) override;
        void GetOptionTextValue(const char* pszName, Glacier::zstring& rText) override;
        void ApplyOptions() override;
        EOPTION_TYPE GetOptionType(const char* pszName) override;
        bool IsOptionEnabled(const char* pszName, int32_t iDefault) override;
        bool UseDynamicBounds(const char* pszName, int32_t& rLower, int32_t& rUpper) override;
        void SaveOptions(int32_t* pValues, int32_t iCount, int32_t iPlayer) override;
        void LoadOptions(const int32_t* pValues, int32_t iCount, int32_t iPlayer) override;
        int32_t GetSize() override;
        void ResetRenderDefaults(); // PC 0x695440

    private:
        struct SQualityPreset
        {
            int32_t m_iOption;
            int32_t m_aiValues[4];
        };

        int32_t GetEnum(const char* pszName) const;
        int32_t GetHM3OptionValue(EHM3_OPTIONS eOption, int32_t iPlayer);
        void SetHM3OptionValue(EHM3_OPTIONS eOption, int32_t iValue, int32_t iPlayer);
        void InitializeQualityPresets(int32_t iPlayer);
        void NotifyOptionsChanged();

    public:
        bool m_bSettingPreset; // +0x40
        RE_ADD_PADDING(3); // +0x41
        const char* m_apszHM3Options[EHM3_OPTION_COUNT]; // +0x44
        int32_t m_iAnisotropyCaps; // +0x7C
        int32_t m_iAntialiasCaps; // +0x80
        int32_t m_iShadowDetail; // +0x84
        int32_t m_iQualityPreset; // +0x88
        int32_t m_iResolution; // +0x8C
        int32_t m_iVSync; // +0x90
        int32_t m_iAntialias; // +0x94
        Glacier::CGlobalCom* m_pGlobalCom; // +0x98
        bool m_bInitializeQualityPresets; // +0x9C
        RE_ADD_PADDING(3); // +0x9D
        SQualityPreset m_aQualityPresets[8]; // +0xA0
    };

    RE_VERIFY_SIZE(ZHM3Options, 0x140);
    RE_VERIFY_OFFSET(ZHM3Options, m_bSettingPreset, 0x40);
    RE_VERIFY_OFFSET(ZHM3Options, m_apszHM3Options, 0x44);
    RE_VERIFY_OFFSET(ZHM3Options, m_iAnisotropyCaps, 0x7C);
    RE_VERIFY_OFFSET(ZHM3Options, m_iAntialiasCaps, 0x80);
    RE_VERIFY_OFFSET(ZHM3Options, m_iShadowDetail, 0x84);
    RE_VERIFY_OFFSET(ZHM3Options, m_iQualityPreset, 0x88);
    RE_VERIFY_OFFSET(ZHM3Options, m_iResolution, 0x8C);
    RE_VERIFY_OFFSET(ZHM3Options, m_iVSync, 0x90);
    RE_VERIFY_OFFSET(ZHM3Options, m_iAntialias, 0x94);
    RE_VERIFY_OFFSET(ZHM3Options, m_pGlobalCom, 0x98);
    RE_VERIFY_OFFSET(ZHM3Options, m_bInitializeQualityPresets, 0x9C);
    RE_VERIFY_OFFSET(ZHM3Options, m_aQualityPresets, 0xA0);
}
