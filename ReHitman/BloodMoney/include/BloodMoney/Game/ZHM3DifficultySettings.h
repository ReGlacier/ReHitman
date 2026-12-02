#pragma once

#include <cstdint>
#include <BloodMoney/Game/SDifficultySettings.h>
#include <Glacier/ZSTL/SimpleXML.h>

namespace Hitman
{
    class ZDifficultySettings
    {
    public:
        ZDifficultySettings();
        void SetDefaultValues();
        SDifficultySettings GetDifficultySettings(int iDifficulty);
        bool LoadDifficultySettings();

        bool m_bSettingsLoaded;
        RE_ADD_PADDING(3);
        SDifficultySettings aSettings[4];
    };
    RE_VERIFY_SIZE(ZDifficultySettings, 0x294);
    RE_VERIFY_OFFSET(ZDifficultySettings, m_bSettingsLoaded, 0x0);
    RE_VERIFY_OFFSET(ZDifficultySettings, aSettings, 0x4);
    using ZHM3DifficultySettings = ZDifficultySettings;

    class ZDifficultySettingsXMLReader : public Glacier::SimpleXML
    {
    public:
        explicit ZDifficultySettingsXMLReader(SDifficultySettings* pSettings);
        void startElement(const char* pszName, const char** ppszAttrs) override;

        void ReadFloat(float SDifficultySettings::* pField, const char** ppszAttrs);
        void ReadInt(int SDifficultySettings::* pField, const char** ppszAttrs);
        void ReadBool(bool SDifficultySettings::* pField, const char** ppszAttrs);

        SDifficultySettings* m_pSettings;
    };
    RE_VERIFY_SIZE(ZDifficultySettingsXMLReader, 0x1B0);
    RE_VERIFY_OFFSET(ZDifficultySettingsXMLReader, m_pSettings, 0x1AC);
}
