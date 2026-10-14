#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>

namespace Hitman
{

    void ZOSD::AddInfo(const char* message, bool shouldPlayNotificationSound)
    {
        m_pInfoDisplay->AddInfo(message, 10.0f, shouldPlayNotificationSound);
    }

    void ZOSD::AddWarning(const char* message, bool shouldPlayNotificationSound)
    {
        // TODO: Finish me
    }

    void ZOSD::AddHint(const char* message, bool a2, bool shouldPlayNotificationSound, int osdElement, bool a6, const char* tutorialId)
    {
        // TODO: Finish me
    }

    void ZOSD::DrawOSD(bool draw, bool lockDrawing, bool force)
    {
        if (!draw || !field_21 || force)
        {
            field_12 = draw;
            field_21 = lockDrawing;
        }
    }

    void ZOSD::AddTickoffMark()
    {
        m_pInfoDisplay->ShowTickoffMark(true, 10.0f);
    }

    ZWeaponDisplay* ZOSD::GetWeaponDisplay()
    {
        return m_pWeaponDisplay;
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