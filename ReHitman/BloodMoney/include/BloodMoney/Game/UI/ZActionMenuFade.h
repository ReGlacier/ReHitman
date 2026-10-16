#pragma once

#include <Glacier/GUI/CWinEvent.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier
{
    class ZWINPIC;
    class ZLINEOBJ;
}

namespace Hitman
{
    class ZActionMenuFade : public Glacier::CWinEvent<Glacier::ZWINDOW>
    {
    public:
        void Init() override;
        void FrameUpdate() override;
        virtual void SetVisibility(float visibility) = 0;
        virtual void SetModified(bool modified);

        static void AppendUppercaseText(Glacier::zstring& destination, const char* text);

        void UpdateButtonSymbols();
        void Disable();
        void Enable();

        static int32_t m_lFadeAllInstances;
        static int32_t m_lNumFadingInstances;

        Glacier::ZWINPIC* m_pMoreSymbol;
        Glacier::ZWINPIC* m_pFocusBar;
        Glacier::ZWINPIC* m_pButtonSymbol;
        Glacier::ZWINPIC* m_pBigButtonSymbol_PcOnly;
        Glacier::ZLINEOBJ* m_pButtonSymbolChar_PcOnly;
        Glacier::ZLINEOBJ* m_pButtonSymbolChar_PcOnlyOutline;
        bool m_bUseBigButtonSymbol_PcOnly;
        bool m_bMenuOpen;
        bool m_bInitsDone;
        bool m_bDisabled;
        Glacier::zstring m_sScratchPad;
        float m_fVisibility;
        float m_fCurrentAlpha;
    };
    RE_VERIFY_SIZE(ZActionMenuFade, 0x60);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_pMoreSymbol, 0x30);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_pFocusBar, 0x34);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_pButtonSymbol, 0x38);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_pBigButtonSymbol_PcOnly, 0x3C);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_pButtonSymbolChar_PcOnly, 0x40);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_pButtonSymbolChar_PcOnlyOutline, 0x44);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_bUseBigButtonSymbol_PcOnly, 0x48);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_bMenuOpen, 0x49);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_bInitsDone, 0x4A);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_bDisabled, 0x4B);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_sScratchPad, 0x4C);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_fVisibility, 0x58);
    RE_VERIFY_OFFSET(ZActionMenuFade, m_fCurrentAlpha, 0x5C);
}
