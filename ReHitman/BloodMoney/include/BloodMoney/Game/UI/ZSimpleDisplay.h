#pragma once
#include <Glacier/GUI/CWinEvent.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier { class ZCHAROBJ; }
namespace Hitman
{
    class ZSimpleDisplay : public Glacier::CWinEvent<Glacier::ZWINGROUP>
    {
    public:
        ZSimpleDisplay();
        ~ZSimpleDisplay() override;
        virtual bool AllClear();
        virtual void SetModified(bool modified);
        virtual void ChangeText(Glacier::zstring text, int color, float displayTime);
        void SetText(const char* text, float displayTime);

        Glacier::ZCHAROBJ* m_pCurrentTextFront;
        Glacier::ZCHAROBJ* m_pCurrentTextOutline;
        Glacier::zstring m_szTargetText;
        int32_t m_iTargetColor;
        float m_fTargetTime;
        Glacier::ZREF m_rText;
        Glacier::ZREF m_rTextOutline;
        Glacier::ZREF m_rSymbol;
        bool m_bAutoFadeout;
        RE_ADD_PADDING(3);
        Glacier::zstring m_sTotalString;
        Glacier::ZREF m_rFont;
        float m_fTargetVisibility;
        float m_fCurrentVisibility;
        float m_fDisplayTime;
        float m_fShowTime;
        bool m_bShow;
        bool m_bFadingIn;
        bool m_bFadingOut;
        bool m_bClearing;
    };
    RE_VERIFY_SIZE(ZSimpleDisplay, 0x80);
    RE_VERIFY_OFFSET(ZSimpleDisplay, m_pCurrentTextFront, 0x30);
    RE_VERIFY_OFFSET(ZSimpleDisplay, m_szTargetText, 0x38);
    RE_VERIFY_OFFSET(ZSimpleDisplay, m_fCurrentVisibility, 0x70);
    RE_VERIFY_OFFSET(ZSimpleDisplay, m_bShow, 0x7C);
}
