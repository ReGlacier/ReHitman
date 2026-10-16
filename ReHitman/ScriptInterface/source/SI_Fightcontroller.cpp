#include <SI/SI_Fightcontroller.h>
#include <Glacier/GameBase/ZFightController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/ScriptEngine/ScriptMessages.h>


namespace Glacier
{
    eAttackStyle Fightcontroller__Attackingtarget(ZREF rActor, int target, ZREF rTarget)
    {
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* controller = static_cast<ZFightController*>(ZEventBase::RefToPtr(game->m_rFightController));
        return controller->AttackingTargetNativeResult(rActor, target, rTarget);
    }

    void Fightcontroller__Requestcoverfire(ZREF rActor, ZREF rTarget)
    {
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pFightController = static_cast<ZFightController*>(ZEventBase::RefToPtr(pGameData->m_rFightController));
        pFightController->RequestCoverFire(rActor, rTarget);
    }

    void Fightcontroller__Huntingtarget(ZREF rActor, int target, ZREF rTarget)
    {
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pFightController = static_cast<ZFightController*>(ZEventBase::RefToPtr(pGameData->m_rFightController));
        pFightController->HuntingTarget(rActor, target, rTarget);
    }

    void Fightcontroller__Standby(ZREF rActor, int target, ZREF rTarget)
    {
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pFightController = static_cast<ZFightController*>(ZEventBase::RefToPtr(pGameData->m_rFightController));
        pFightController->Standby(rActor, target, rTarget);
    }

    int Fightcontroller__Updatetargetinfo(ZREF rActor, ZREF rTarget, ZREF rTargetInfo)
    {
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* controller = static_cast<ZFightController*>(ZEventBase::RefToPtr(game->m_rFightController));
        return controller->UpdateTargetInfoNativeResult(rActor, rTarget, rTargetInfo);
    }

    int Fightcontroller__Signoff(ZREF rActor)
    {
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* controller = static_cast<ZFightController*>(ZEventBase::RefToPtr(game->m_rFightController));
        return controller->SignOffNativeResult(rActor);
    }

    ZREF Fightcontroller__Querytarget(ZREF rActor, int target)
    {
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pFightController = static_cast<ZFightController*>(ZEventBase::RefToPtr(pGameData->m_rFightController));
        return pFightController ? pFightController->QueryTarget(rActor, target) : 0;
    }

    ZREF Fightcontroller__Querytargetclose(ZREF rActor)
    {
        return Fightcontroller__Querytarget(rActor, -999);
    }

    bool Fightcontroller__Queryshouldattack(ZREF rActor, ZREF rTarget)
    {
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pFightController = static_cast<ZFightController*>(ZEventBase::RefToPtr(pGameData->m_rFightController));
        return !pFightController || pFightController->QueryShouldAttack(rActor, rTarget);
    }

    bool Fightcontroller__Iscombathappening()
    {
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pFightController = static_cast<ZFightController*>(ZEventBase::RefToPtr(pGameData->m_rFightController));
        return pFightController && pFightController->iNrOfEngagedActors > 0;
    }

    void Fightcontroller__Requestnewposition(ZREF rPosition)
    {
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* controller = static_cast<ZFightController*>(ZEventBase::RefToPtr(game->m_rFightController));
        if (controller)
            controller->RequestNewPosition(rPosition);
    }
}
