#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>

namespace Hitman
{
    void ZHitman3::StartActionSedateCIAAgent(ZHM3Actor* actor, Glacier::ZItem* syringe)
    {
        // PC 0x5F2B00.
        if (CurrentLnkActionId()) return;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus) ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanSedateCIAAgent*>(CreateLnkAction(0x1000001D));
        action->m_pAnimation = m_pSedateCIAAgent;
        action->m_pSyringe = syringe;
        action->m_pActor = actor;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionReviveCIAAgent(ZHM3Actor* actor, Glacier::ZItem* syringe)
    {
        // PC 0x5F2C20.
        if (CurrentLnkActionId()) return;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus) ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanReviveCIAAgent*>(CreateLnkAction(0x10000023));
        action->m_pAnimation = m_pReviveCIAAgent;
        action->m_pSyringe = syringe;
        action->m_pActor = actor;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionDropWeigth(Glacier::ZGEOM* target, Glacier::ZItem* weight)
    {
        // PC 0x5F2C80: unlike the syringe entrypoints, no current-action guard.
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus) ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanDropWeight*>(CreateLnkAction(0x10000025));
        action->m_pAnimation = m_pDropWeigth;
        action->m_pItem = weight;
        action->m_pTarget = target;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionOpenGas(Glacier::ZMSGID message, Glacier::ZGEOM* receiver,
        Glacier::ZGEOM* target, Glacier::ZREF sound, bool activateSound)
    {
        // PC 0x601E30.
        ZASSERT(message && receiver && target);
        EmptyRHand(false);
        auto* action = static_cast<ZHitmanOpenGas*>(CreateLnkAction(0x10000035));
        ZASSERT(action);
        action->m_pReceiver = receiver;
        action->m_Message = message;
        action->m_pTarget = target;
        action->m_pAnimation = m_pOpenGasAnim;
        action->m_bActivateSound = activateSound;
        action->m_rSound = sound;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionHMPhoningToDiana(Glacier::ZItem* phone)
    {
        // PC 0x5F6720.
        ZASSERT(phone);
        auto* action = static_cast<ZHitmanPhoning*>(CreateLnkAction(0x10000039));
        ZASSERT(action);
        action->m_pPhone = phone;
        action->m_pAnimation = m_pHMPhoning;
        RunLnkAction(action);
    }
}
