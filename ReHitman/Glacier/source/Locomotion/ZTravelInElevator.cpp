#include <Glacier/Locomotion/ZTravelInElevator.h>

#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier::Locomotion
{
    void ZTravelInElevator::UpdatePosition(ZActor* actor, float deltaTime)
    {
        static_cast<Hitman::ZHM3Actor*>(actor)->m_sActorElevatorInfo.bMoving = false;
        ZMat3x3 matrix;
        ZVector3 position;
        actor->GetRootTM(matrix, position);
        ZVector3 direction(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
        actor->m_MoveSetBindings.m_MoveSpeed = actor->m_MoveSetBindings.m_PreferredSpeed;
        actor->LocoFromMotion(position.Get(), direction.Get(), position.Get(), direction.Get(), true, deltaTime);
    }

    bool ZTravelInElevator::TakeControl(ZActor* actor, bool)
    {
        if (g_pEngineData->m_LoadingGame)
            return false;
        auto* hmActor = static_cast<Hitman::ZHM3Actor*>(actor);
        if (hmActor->m_sActorElevatorInfo.eAEState != Hitman::AE_INSIDE_ELEVATOR)
            return false;
        const ZREF elevator = hmActor->m_sActorElevatorInfo.rElevator;
        ZASSERT(elevator != 0);
        actor->m_pkBoid->SetMode(eControlled);
        const int queue = static_cast<int16_t>(actor->m_iQuePos);
        int offset = 0;
        while (actor->m_ProgramQue[queue + offset].m_PathAction != 9 &&
            queue + offset < static_cast<int16_t>(actor->m_iProgramQueSize))
            ++offset;
        if (actor->m_ProgramQue[queue + offset].m_PathAction != 9)
            offset = 0;
        ZVector3 linkEnd;
        actor->m_Path.GetPosition(actor->m_ProgramQue[queue + offset].m_EndIndex, linkEnd);
        ZMat3x3 matrix;
        ZVector3 position;
        actor->GetRootTM(matrix, position);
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
        actor->m_fCurrentBaseMoveFramePrc = 0.0f;
        return true;
    }

    bool ZTravelInElevator::ReleaseControl(ZActor* actor, bool newControl)
    {
        if (newControl)
            return true;
        if (static_cast<Hitman::ZHM3Actor*>(actor)->m_sActorElevatorInfo.eAEState != Hitman::AE_MOVE_OUTSIDEELEVATOR)
            return false;
        const int queue = static_cast<int16_t>(actor->m_iQuePos);
        int offset = 0;
        while (actor->m_ProgramQue[queue + offset].m_PathAction != 9 &&
            queue + offset < static_cast<int16_t>(actor->m_iProgramQueSize))
            ++offset;
        const int previous = queue + offset - 1;
        if (previous < static_cast<int16_t>(actor->m_iProgramQueSize))
            actor->m_iQuePos = static_cast<uint16_t>(previous);
        return true;
    }

    bool ZTravelInElevator::Interruptable(ZActor*)
    {
        return false;
    }
}
