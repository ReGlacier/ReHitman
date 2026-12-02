#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>

namespace Hitman
{
    class ZNewProfileCheck : public ZLoadSaveStateMachine
    {
    public:
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;

    protected:
        bool ProcessState(int iState, bool bPerformAction) override;
        void OnStart() override;

    private:
        bool HandleStatus(int iStatus);

    public:
        Glacier::zstring m_sMCUnformattedMenu; // +0xF8
        Glacier::zstring m_sMCNotAvailableMenu; // +0x104
        Glacier::zstring m_sMCInsufficientSpaceMenu; // +0x110
        Glacier::zstring m_sProfileExistsMenu; // +0x11C
        Glacier::zstring m_sSaveErrorMenu; // +0x128
        Glacier::zstring m_sNoAvailableProfilesMenu; // +0x134
    };

    RE_VERIFY_SIZE(ZNewProfileCheck, 0x140);
    RE_VERIFY_OFFSET(ZNewProfileCheck, m_sMCUnformattedMenu, 0xF8);
    RE_VERIFY_OFFSET(ZNewProfileCheck, m_sNoAvailableProfilesMenu, 0x134);
}
