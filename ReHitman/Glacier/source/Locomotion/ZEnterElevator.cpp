#include <Glacier/Locomotion/ZEnterElevator.h>

#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier::Locomotion
{
    void ZEnterElevator::UpdatePosition(ZActor* actor, float deltaTime)
    {
        auto* hmActor = static_cast<Hitman::ZHM3Actor*>(actor);
        auto& info = hmActor->m_sActorElevatorInfo;
        info.bMoving = false;
        if (info.eAEState == Hitman::AE_WAITING_FORELEVATOR)
        {
            if (info.tEndPosReqTime.secs &&
                info.tEndPosReqTime.secs + 10240 < g_pSysInterface->FrameTime.secs)
            {
                info.tEndPosReqTime.secs = 0;
                TakeControl(actor, true);
            }
            hmActor->UpdateWaitingForElevator(deltaTime);
            return;
        }
        if (info.nCellIdx == -1)
        {
            if (!info.tEndPosReqTime.secs)
            {
                Hitman::sElevCellRequest request;
                hmActor->SendCommand(info.rElevator,
                    g_pEngineData->RegisterZMsg("REQCELL", 0, __FILE__, __LINE__), &request);
                info.tEndPosReqTime.secs = g_pSysInterface->FrameTime.secs;
                info.nCellIdx = request.nCellIdx;
                info.vLinkEndPos = request.vPos;
            }
            if (info.nCellIdx == -1)
            {
                info.eAEState = Hitman::AE_WAITING_FORELEVATOR;
                return;
            }
        }
        hmActor->UpdateEnteringElevator(deltaTime);
    }

    bool ZEnterElevator::TakeControl(ZActor* actor, bool newControl)
    {
        if (g_pEngineData->m_LoadingGame)
            return false;
        const float remaining = actor->m_pkBoid->Remaining();
        if (!newControl && remaining >= 40.0f)
            return false;
        const ZREF elevator = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->FindClosestElevator(
            actor->GetRef(), 1.0e38f);
        if (!elevator)
            return false;
        auto* hmActor = static_cast<Hitman::ZHM3Actor*>(actor);
        const int queue = static_cast<int16_t>(actor->m_iQuePos);
        ZVector3 linkStart, linkEnd;
        actor->m_Path.GetPosition(actor->m_ProgramQue[queue].m_EndIndex, linkStart);
        actor->m_Path.GetPosition(actor->m_ProgramQue[queue + 1].m_EndIndex, linkEnd);
        ZREF hatch = 0;
        actor->SendCommand(elevator, g_pEngineData->RegisterZMsg("GetHatchGeom", 0, __FILE__, __LINE__), &hatch);
        if (hatch)
        {
            ZVector3 hatchPosition{};
            ZGEOM::RefToPtr(hatch)->GetRootPoint(hatchPosition);
            linkEnd.x = hatchPosition.x;
            linkEnd.z = hatchPosition.z;
        }
        else
        {
            // PC 0x6482FF extrapolates beyond the next endpoint, not a midpoint.
            ZVector3 extension = linkEnd - linkStart;
            vscalar(extension, 0.5f);
            linkEnd += extension;
        }
        ZMat3x3 matrix;
        ZVector3 position;
        actor->GetRootTM(matrix, position);
        Hitman::sFloorDefRequest floor{position, 0};
        actor->SendCommand(elevator, g_pEngineData->RegisterZMsg("RequestFloorDef", 0, __FILE__, __LINE__), &floor);
        Hitman::sUseElevatorInfo info{};
        info.rFrom = floor.rTarget;
        info.rTo = floor.rTarget;
        info.rElevator = elevator;
        info.eAEState = Hitman::AE_WAITING_FORELEVATOR;
        info.vLinkEndPos = linkEnd;
        info.nCellIdx = -1;
        hmActor->SetUseElevatorInfo(info);
        // PC 0x6483C7/0x6483F0: target floor at +0, requester at +4.
        ZREF request[2] = {floor.rTarget, actor->GetRef()};
        actor->SendCommand(elevator, g_pEngineData->RegisterZMsg("ActorRequestElevator", 0, __FILE__, __LINE__), request);
        actor->m_fCurrentBaseMoveFramePrc = 0.0f;
        return true;
    }

    bool ZEnterElevator::ReleaseControl(ZActor* actor, bool newControl)
    {
        auto* hmActor = static_cast<Hitman::ZHM3Actor*>(actor);
        auto& info = hmActor->m_sActorElevatorInfo;
        if (newControl)
        {
            if (info.nCellIdx != -1 && info.rElevator)
                hmActor->UnreserveElevatorCell(info.rElevator);
            info.bMoving = false;
            return true;
        }
        if (info.eAEState != Hitman::AE_INSIDE_ELEVATOR)
            return false;
        if (info.nCellIdx != -1 && info.rElevator)
        {
            hmActor->UnreserveElevatorCell(info.rElevator);
            info.bMoving = false;
        }
        return true;
    }

    bool ZEnterElevator::Interruptable(ZActor* actor)
    {
        const auto state = static_cast<Hitman::ZHM3Actor*>(actor)->m_sActorElevatorInfo.eAEState;
        if (state == Hitman::AE_WAITING_FORELEVATOR || state == Hitman::AE_INSIDE_ELEVATOR)
            return true;
        const uint32_t action = actor->CurrentLnkActionId();
        return action == 0x2000000A || action == 0x2000000C;
    }

    bool ZEnterElevator::Breakable(ZActor* actor)
    {
        return Interruptable(actor);
    }
}
