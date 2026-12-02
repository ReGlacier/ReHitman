#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>

namespace Hitman
{
    class ZEnumerateProfiles : public ZLoadSaveStateMachine
    {
    public:
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;

    protected:
        bool ProcessState(int iState, bool bPerformAction) override;
        void OnStart() override;

    private:
        bool HandleStatus(int iStatus);

    public:
        Glacier::zstring m_sMCNotAvailableMenu; // +0xF8
        Glacier::zstring m_sMCUnformattedMenu; // +0x104
        Glacier::zstring m_sNoSaveDataMenu; // +0x110
        Glacier::zstring m_sLoadErrorMenu; // +0x11C
    };

    RE_VERIFY_SIZE(ZEnumerateProfiles, 0x128);
    RE_VERIFY_OFFSET(ZEnumerateProfiles, m_sMCNotAvailableMenu, 0xF8);
    RE_VERIFY_OFFSET(ZEnumerateProfiles, m_sLoadErrorMenu, 0x11C);
}
