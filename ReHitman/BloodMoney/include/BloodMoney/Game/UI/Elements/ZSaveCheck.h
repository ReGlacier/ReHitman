#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>

namespace Hitman
{
    class ZSaveCheck : public ZLoadSaveStateMachine
    {
    public:
        ZSaveCheck();
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;

    protected:
        bool ProcessState(int iState, bool bPerformAction) override;
        void OnStart() override;

    public:
        Glacier::zstring m_sMCNotAvailableMenu; // +0xF8
        Glacier::zstring m_sWriteSaveDataMenu; // +0x104
        Glacier::zstring m_sOverwriteSaveDataMenu; // +0x110
        Glacier::zstring m_sCreateNewProfileMenu; // +0x11C
        bool m_bEnumerateSaveGames; // +0x128
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZSaveCheck, 0x12C);
    RE_VERIFY_OFFSET(ZSaveCheck, m_sMCNotAvailableMenu, 0xF8);
    RE_VERIFY_OFFSET(ZSaveCheck, m_bEnumerateSaveGames, 0x128);
}
