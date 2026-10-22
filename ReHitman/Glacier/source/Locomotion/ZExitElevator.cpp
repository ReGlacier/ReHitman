#include <Glacier/Locomotion/ZExitElevator.h>

#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier::Locomotion
{
    void ZExitElevator::UpdatePosition(ZActor* actor, float deltaTime)
    {
        auto* hmActor = static_cast<Hitman::ZHM3Actor*>(actor);
        hmActor->m_sActorElevatorInfo.bMoving = false;
        if (hmActor->m_sActorElevatorInfo.eAEState == Hitman::AE_MOVE_OUTSIDEELEVATOR)
            hmActor->UpdateExitingElevator(deltaTime);
        else
            hmActor->UpdateWaitingForElevator(deltaTime);
    }

    bool ZExitElevator::TakeControl(ZActor* actor, bool)
    {
        if (g_pEngineData->m_LoadingGame)
            return false;
        auto* hmActor = static_cast<Hitman::ZHM3Actor*>(actor);
        ZREF elevator = hmActor->m_sActorElevatorInfo.rElevator;
        const int queue = static_cast<int16_t>(actor->m_iQuePos);
        ZMat3x3 matrix;
        ZVector3 position, linkEnd;
        if (hmActor->m_sActorElevatorInfo.eAEState == Hitman::AE_MOVE_OUTSIDEELEVATOR)
        {
            ZASSERT(elevator != 0);
            actor->m_pkBoid->SetMode(eControlled);
            actor->m_Path.GetPosition(actor->m_ProgramQue[queue + 1].m_EndIndex, linkEnd);
            actor->GetRootTM(matrix, position);
            Hitman::sElevatorInfo elevatorInfo{};
            elevatorInfo.eState = Hitman::ES_NOTINIT;
            actor->SendCommand(elevator,
                g_pEngineData->RegisterZMsg("RequestElevatorInfo", 0, __FILE__, __LINE__), &elevatorInfo);
            Hitman::sFloorDefRequest from{position, 0};
            actor->SendCommand(elevator,
                g_pEngineData->RegisterZMsg("RequestFloorDef", 0, __FILE__, __LINE__), &from);
            Hitman::sFloorDefRequest to{linkEnd, 0};
            actor->SendCommand(elevator,
                g_pEngineData->RegisterZMsg("RequestFloorDef", 0, __FILE__, __LINE__), &to);
            Hitman::sUseElevatorInfo info{};
            info.rFrom = from.rTarget;
            info.rTo = to.rTarget;
            info.rElevator = elevator;
            info.vLinkEndPos = linkEnd;
            const bool arrived = elevatorInfo.eState == Hitman::ES_ARRIVED ||
                elevatorInfo.eState == Hitman::ES_STOPPED || elevatorInfo.eState == Hitman::ES_WAITING;
            if (arrived && !elevatorInfo.bDoorsClosed && from.rTarget == to.rTarget)
            {
                info.eAEState = Hitman::AE_MOVE_OUTSIDEELEVATOR;
                hmActor->SetUseElevatorInfo(info);
                actor->m_fCurrentBaseMoveFramePrc = 0.0f;
                return true;
            }
            info.eAEState = Hitman::AE_INSIDE_ELEVATOR;
            hmActor->SetUseElevatorInfo(info);
            ZREF request[2] = {to.rTarget, actor->GetRef()};
            actor->SendCommand(elevator,
                g_pEngineData->RegisterZMsg("ActorRequestElevator", 0, __FILE__, __LINE__), request);
            actor->m_fCurrentBaseMoveFramePrc = 0.0f;
            return true;
        }
        if (!elevator)
            elevator = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->FindClosestElevator(actor->GetRef(), 1.0e38f);
        actor->GetRootTM(matrix, position);
        actor->m_pkBoid->SetMode(eControlled);
        actor->m_Path.GetPosition(actor->m_ProgramQue[queue + 1].m_EndIndex, linkEnd);
        Hitman::sFloorDefRequest floor{linkEnd, 0};
        actor->SendCommand(elevator,
            g_pEngineData->RegisterZMsg("RequestFloorDef", 0, __FILE__, __LINE__), &floor);
        Hitman::sUseElevatorInfo info{};
        info.rFrom = floor.rTarget;
        info.rTo = floor.rTarget;
        info.rElevator = elevator;
        info.eAEState = Hitman::AE_INSIDE_ELEVATOR;
        info.vLinkEndPos = linkEnd;
        hmActor->SetUseElevatorInfo(info);
        ZREF request[2] = {floor.rTarget, actor->GetRef()};
        actor->SendCommand(elevator,
            g_pEngineData->RegisterZMsg("ActorRequestElevator", 0, __FILE__, __LINE__), request);
        return true;
    }

    bool ZExitElevator::ReleaseControl(ZActor* actor, bool newControl)
    {
        return newControl || static_cast<Hitman::ZHM3Actor*>(actor)->m_sActorElevatorInfo.eAEState == Hitman::AE_NONE;
    }

    bool ZExitElevator::Interruptable(ZActor* actor)
    {
        if (static_cast<Hitman::ZHM3Actor*>(actor)->m_sActorElevatorInfo.eAEState != Hitman::AE_MOVE_OUTSIDEELEVATOR)
            return true;
        const uint32_t action = actor->CurrentLnkActionId();
        return action == 0x2000000A || action == 0x2000000C;
    }

    bool ZExitElevator::Breakable(ZActor* actor)
    {
        return Interruptable(actor);
    }
}
