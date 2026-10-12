#include <BloodMoney/Game/UI/ZOSD.h>

namespace Hitman
{
    void ZActionMenuFade::Disable()
    {
        // PC 0x6692F0.
        ActivateFrameUpdate(false);
        m_bEnabled = false;
    }

    void ZActionMenuFade::Enable()
    {
        // PC 0x669300.
        DeactivateFrameUpdate();
        m_bEnabled = true;
    }
    void ZOSD::AddInfo(const char* message, bool shouldPlayNotificationSound) 
    {
        // TODO: Finish me
    }

    void ZOSD::AddWarning(const char* message, bool shouldPlayNotificationSound)
    {
        // TODO: Finish me
    }

    void ZOSD::AddHint(const char* message, bool a2, bool shouldPlayNotificationSound, int osdElement, bool a6, const char* tutorialId)
    {
        // TODO: Finish me
    }

    void ZOSD::ClearSubtitle()
    {
        // PC 0x660A90.
        m_fSubtitleFade = 0.99000001f;
        m_field68 = 0;
        m_field60 = 0;
        m_field64 = 0;
    }
}