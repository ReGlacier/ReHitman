#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>

namespace Hitman
{
    class ZLoadProfile : public ZLoadSaveStateMachine
    {
    public:
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;

    protected:
        bool ProcessState(int iState, bool bPerformAction) override;
        void Complete() override;

    public:
        Glacier::zstring m_sLoadErrorMenu; // +0xF8
        Glacier::zstring m_sCorruptDataMenu; // +0x104
    };

    RE_VERIFY_SIZE(ZLoadProfile, 0x110);
    RE_VERIFY_OFFSET(ZLoadProfile, m_sLoadErrorMenu, 0xF8);
    RE_VERIFY_OFFSET(ZLoadProfile, m_sCorruptDataMenu, 0x104);
}
