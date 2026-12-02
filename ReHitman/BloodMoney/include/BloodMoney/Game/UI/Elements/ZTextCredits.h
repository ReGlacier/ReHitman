#pragma once

#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier
{
    class ZGEOM;
    class ZTTFONT;
}

namespace Hitman
{
    class ZTextCredits : public Glacier::IGUIElement
    {
    public:
        static constexpr int32_t MAX_TEXT_LINES = 500;
        static constexpr int32_t MAX_VISIBLE_LINES = 13;

        ZTextCredits();

        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Update(bool bForce) override;
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;
        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager,
            Glacier::ZWINGROUP* pGroup) override;
        void ReleaseResources(Glacier::ZResourceManager* pResourceManager) override;

    private:
        void BuildLineTable();
        void WrapText(const char* pszText);

    public:
        float m_fScrollPosition; // +0x68
        int32_t m_iLineDistance; // +0x6C
        float m_fBaseX; // +0x70
        float m_fBaseY; // +0x74
        bool m_bScrollDown; // +0x78
        RE_ADD_PADDING(3);
        float m_fInitialFade; // +0x7C
        int32_t m_iTextLineCount; // +0x80
        const char* m_apszTextLines[MAX_TEXT_LINES]; // +0x84
        int32_t m_aiTextLineLengths[MAX_TEXT_LINES]; // +0x854
        bool m_bCreditsEndSent; // +0x1024
        bool m_bEndCreditsM13; // +0x1025
        bool m_bStartCreditsM13; // +0x1026
        bool m_bFrontEndCredits; // +0x1027
        Glacier::ZGEOM* m_pCreditsEndTarget; // +0x1028
        Glacier::ZREF m_rCreditsEndTarget; // +0x102C
        int32_t m_iConfiguredLineCount; // +0x1030
        int32_t m_iWrappedLineCount; // +0x1034
        int32_t m_iCurrentLine; // +0x1038
        int32_t m_iConfiguredLineSpace; // +0x103C
        bool m_bReceiveAllInput; // +0x1040
        RE_ADD_PADDING(3);
        float m_fWidth; // +0x1044
        Glacier::ZTTFONT* m_pFont; // +0x1048
        Glacier::ZWINGROUP* m_apTextGroups[MAX_VISIBLE_LINES]; // +0x104C
        const char* m_pszLocalizedText; // +0x1080
        Glacier::zstring m_sWrappedText; // +0x1084
        float m_fEndFadeTime; // +0x1090
        Glacier::zstring m_sText; // +0x1094
    };

    RE_VERIFY_SIZE(ZTextCredits, 0x10A0);
    RE_VERIFY_OFFSET(ZTextCredits, m_fScrollPosition, 0x68);
    RE_VERIFY_OFFSET(ZTextCredits, m_apszTextLines, 0x84);
    RE_VERIFY_OFFSET(ZTextCredits, m_bCreditsEndSent, 0x1024);
    RE_VERIFY_OFFSET(ZTextCredits, m_iConfiguredLineCount, 0x1030);
    RE_VERIFY_OFFSET(ZTextCredits, m_pFont, 0x1048);
    RE_VERIFY_OFFSET(ZTextCredits, m_apTextGroups, 0x104C);
    RE_VERIFY_OFFSET(ZTextCredits, m_sWrappedText, 0x1084);
    RE_VERIFY_OFFSET(ZTextCredits, m_sText, 0x1094);
}
