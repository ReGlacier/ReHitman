#pragma once

#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier { class ZFONT; }

namespace Hitman
{
    class ZTextSlider : public Glacier::IGUIElement
    {
    public:
        ZTextSlider();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        void SetText(const char* text);
        bool ScrollDown(bool page);
        bool ScrollUp(bool page);
        Glacier::zstring GetLine(int32_t index) const;
        void UpdateText();

        int32_t m_iLineCount; // +0x68
        int32_t m_iVisibleLineCount; // +0x6C
        int32_t m_iTextLineCount; // +0x70
        int32_t m_iFirstLine; // +0x74
        int32_t m_iLineSpace; // +0x78
        bool m_bReceiveAllInput; // +0x7C
        float m_fWidth; // +0x80
        Glacier::ZFONT* m_pFont; // +0x84
        Glacier::ZWINGROUP* m_apLines[13]; // +0x88
        const char* m_pszText; // +0xBC
        Glacier::zstring m_sWrappedText; // +0xC0
        Glacier::zstring m_sText; // +0xCC

    private:
        void WrapText(const char* text);
    };
    RE_VERIFY_SIZE(ZTextSlider, 0xD8);
    RE_VERIFY_OFFSET(ZTextSlider, m_iLineCount, 0x68);
    RE_VERIFY_OFFSET(ZTextSlider, m_iVisibleLineCount, 0x6C);
    RE_VERIFY_OFFSET(ZTextSlider, m_iTextLineCount, 0x70);
    RE_VERIFY_OFFSET(ZTextSlider, m_iFirstLine, 0x74);
    RE_VERIFY_OFFSET(ZTextSlider, m_iLineSpace, 0x78);
    RE_VERIFY_OFFSET(ZTextSlider, m_bReceiveAllInput, 0x7C);
    RE_VERIFY_OFFSET(ZTextSlider, m_fWidth, 0x80);
    RE_VERIFY_OFFSET(ZTextSlider, m_pFont, 0x84);
    RE_VERIFY_OFFSET(ZTextSlider, m_apLines, 0x88);
    RE_VERIFY_OFFSET(ZTextSlider, m_pszText, 0xBC);
    RE_VERIFY_OFFSET(ZTextSlider, m_sWrappedText, 0xC0);
    RE_VERIFY_OFFSET(ZTextSlider, m_sText, 0xCC);
}
