#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>

namespace Hitman
{
    class ZSaveProfile : public ZLoadSaveStateMachine
    {
    public:
        ZSaveProfile();
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;

    protected:
        bool ProcessState(int iState, bool bPerformAction) override;

    public:
        Glacier::zstring m_sSaveErrorMenu; // +0xF8
        bool m_bNewProfile; // +0x104
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZSaveProfile, 0x108);
    RE_VERIFY_OFFSET(ZSaveProfile, m_sSaveErrorMenu, 0xF8);
    RE_VERIFY_OFFSET(ZSaveProfile, m_bNewProfile, 0x104);
}
