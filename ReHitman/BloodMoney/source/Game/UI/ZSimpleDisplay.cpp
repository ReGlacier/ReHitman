#include <BloodMoney/Game/UI/ZSimpleDisplay.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/System/ZSysInterface.h>


namespace Hitman
{
    ZSimpleDisplay::ZSimpleDisplay()
        : m_bAutoFadeout(true), m_fTargetVisibility(0.0f), m_fCurrentVisibility(0.0f),
          m_fDisplayTime(0.0f), m_fShowTime(0.0f), m_bShow(false), m_bFadingIn(false),
          m_bFadingOut(false), m_bClearing(false)
    {
    }
    ZSimpleDisplay::~ZSimpleDisplay() = default;
    bool ZSimpleDisplay::AllClear()
    {
        return m_fCurrentVisibility == 0.0f && m_szTargetText.empty();
    }
    void ZSimpleDisplay::SetModified(bool modified)
    {
        m_pCurrentTextFront->SetModified(modified);
        m_pCurrentTextOutline->SetModified(modified);
    }
    void ZSimpleDisplay::ChangeText(Glacier::zstring text, int color, float displayTime)
    {
        m_szTargetText = text;
        m_iTargetColor = color;
        m_fTargetTime = displayTime;
        m_bClearing = true;
        m_fTargetVisibility = 0.0f;
        m_bFadingOut = true;
        m_fShowTime = 0.0f;
        ActivateFrameUpdate(false);
    }
    void ZSimpleDisplay::SetText(const char* text, float displayTime)
    {
        if (m_bShow && (!text || !*text))
        {
            m_fTargetVisibility = 0.0f;
            m_bFadingOut = true;
            m_fShowTime = 0.0f;
            return;
        }
        m_bClearing = false;
        m_pCurrentTextFront->SetText(text);
        m_pCurrentTextOutline->SetText(text);
        m_fDisplayTime = displayTime;
        m_fCurrentVisibility = 0.0f;
        m_bShow = true;
        m_fTargetVisibility = 1.0f;
        m_fShowTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
        m_bFadingIn = true;
        ActivateFrameUpdate(true);
    }
}
