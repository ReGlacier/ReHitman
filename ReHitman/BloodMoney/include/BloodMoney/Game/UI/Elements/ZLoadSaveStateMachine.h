#pragma once

#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    void LoadNextScene(const char* pszType);

    struct SLoadSaveState
    {
        Glacier::zstring m_sMessage;
        bool m_bShowMessage;
        bool m_bPerformAction;
        RE_ADD_PADDING(2);
        int m_iNextState;
    };

    class ZLoadSaveStateMachine : public Glacier::ZTextBlock
    {
    public:
        ZLoadSaveStateMachine();
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Update(bool bForce) override;
        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup) override;
        void ReleaseResources(Glacier::ZResourceManager* pResourceManager) override;

    protected:
        virtual bool ProcessState(int iState, bool bPerformAction) = 0;
        virtual void Complete();
        virtual void OnStart();
        virtual void OnUpdate();

    public:
        SLoadSaveState m_aStates[3]; // +0x80
        int m_iState; // +0xBC
        float m_fStateTime; // +0xC0
        int m_iResult; // +0xC4
        Glacier::zstring m_sWindow; // +0xC8
        Glacier::zstring m_sScene; // +0xD4
        Glacier::zstring m_sReplayScene; // +0xE0
        int m_iActionDelay; // +0xEC
        IHM3SaveInterface* m_pSaveInterface; // +0xF0
        bool m_bPushOnStack; // +0xF4
        bool m_bWaitingForDialog; // +0xF5
        bool m_bStartPending; // +0xF6
        RE_ADD_PADDING(1);
    };

    RE_VERIFY_SIZE(SLoadSaveState, 0x14);
    RE_VERIFY_SIZE(ZLoadSaveStateMachine, 0xF8);
    RE_VERIFY_OFFSET(ZLoadSaveStateMachine, m_aStates, 0x80);
    RE_VERIFY_OFFSET(ZLoadSaveStateMachine, m_iState, 0xBC);
    RE_VERIFY_OFFSET(ZLoadSaveStateMachine, m_sWindow, 0xC8);
    RE_VERIFY_OFFSET(ZLoadSaveStateMachine, m_pSaveInterface, 0xF0);
    RE_VERIFY_OFFSET(ZLoadSaveStateMachine, m_bStartPending, 0xF6);
}
