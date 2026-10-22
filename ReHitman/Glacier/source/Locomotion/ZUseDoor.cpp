#include <Glacier/Locomotion/ZUseDoor.h>

#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Locomotion/ZMoveSets.h>
#include <Glacier/Locomotion/ZSet.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>

#include <algorithm>
#include <cmath>

namespace Glacier::Locomotion
{
    bool ZUseDoor::TakeControl(ZActor* actor, bool newControl)
    {
        static const bool isLevelTwelve =
            static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelLinking.GetCurrentLevelNum() == 12;
        auto* hmActor = static_cast<Hitman::ZHM3Actor*>(actor);
        auto& use = hmActor->m_UseDoorInfo;
        if ((hmActor->m_DoorMovementFlags & 1u) != 0)
            return false;
        if (!use.m_CurrentDoorGeom)
        {
            use.m_bOpenDoorAnimStarted = false;
            const int queue = static_cast<int16_t>(actor->m_iQuePos);
            const PF4::ZDataRef ref = actor->m_Path.m_pathIdx[actor->m_ProgramQue[queue + 1].m_StartIndex];
            if (ref.m_Type == 2)
            {
                ZVector3 position, normal;
                PF4::EPathWayActions action;
                unsigned int doorRef;
                static_cast<PF4::ZInterface*>(actor->GetPathFinder4())->MapNodeIdx(
                    ref, position.Get(), normal.Get(), action, doorRef);
                if (doorRef)
                {
                    ZGEOM* door = ZGEOM::RefToPtr(doorRef);
                    if (door && hmActor->FindPathDoor(door))
                    {
                        hmActor->PreparePath();
                        hmActor->m_DoorMovementFlags &= ~1u;
                        use.m_CurrentDoorGeom = door;
                        use.m_LastDoorPing = 0;
                        hmActor->UpdateCurrentDoorInfo();
                    }
                }
            }
        }
        ZGEOM* door = use.m_CurrentDoorGeom;
        const int now = g_pSysInterface->FrameTime.secs;
        bool canOpen = hmActor->m_Flags.m_bCanOpenDoors;
        if (isLevelTwelve && use.m_bDoorIsDouble)
        {
            Hitman::SDoorInfoRequest info{};
            actor->SendCommand(door,
                g_pEngineData->RegisterZMsg("RequestDoorInfo", 0, __FILE__, __LINE__), &info);
            if (info.bLocked)
                canOpen = false;
        }
        ZHumanBoid* boid = actor->m_pkBoid;
        const float remaining = boid->Remaining();
        const float boidRemaining = boid->BoidRemaining();
        const float speed = boid->GetSpeed();
        const float preferredSpeed = actor->m_MoveSetBindings.m_PreferredSpeed;
        const bool running = speed >= 200.0f;
        const bool normalThresholds = running || !use.m_bDoorIsDouble;
        const float animationDistance = (normalThresholds ? 0.6f : 1.0f) * speed;
        const float controlDistance = (normalThresholds ? 0.5f : 0.6f) * speed;
        const float closedDoorDistance = running ? 250.0f : 100.0f;
        if ((hmActor->m_DoorOpenStateFlags & 3u) <= 1u)
            hmActor->m_DoorOpenStateFlags = (hmActor->m_DoorOpenStateFlags & ~3u) | 2u;
        if (!canOpen && door && boidRemaining <= closedDoorDistance && !hmActor->IsCurrentDoorOpen())
        {
            actor->m_bCancelPathWhenPossible = true;
            actor->SendCommand(g_pEngineData->RegisterZMsg("PathClosedDoor", 0, __FILE__, __LINE__), nullptr, nullptr);
            boid->TeleportPosition(boid->m_kPosition);
        }
        if (door && preferredSpeed * 3.0f >= remaining && now - use.m_LastDoorPing >= 1024)
        {
            use.m_LastDoorPing = now;
            Hitman::SDoorUserInfo request{};
            request.pUser = actor;
            request.lDirection = hmActor->m_DoorDirectionFlags & 1u;
            request.lKeepDoorOpen = 0;
            actor->SendCommand(door,
                g_pEngineData->RegisterZMsg("RegisterNearbyUser", 0, __FILE__, __LINE__), &request);
        }
        if (boid->IsMovementPausing())
            use.m_HasPausedSecs += g_pSysInterface->DeltaFrameTime;
        if (door && use.m_LastDoorPing > 0)
        {
            if (!boid->IsMovementPausing() && remaining <= preferredSpeed * 3.0f &&
                (!use.m_bDoorIsDouble || !hmActor->IsCurrentDoorOpen()) && hmActor->ShouldWaitForDoorUser())
                boid->PauseMovementAt(preferredSpeed * 0.3f);
            if (use.m_LastDoorPing > 0 && boid->IsMovementPausing() && use.m_HasPausedSecs >= 1.0f &&
                (!hmActor->ShouldWaitForDoorUser() || (use.m_bDoorIsDouble && hmActor->IsCurrentDoorOpen())))
                boid->UnpauseMovement();
        }
        const float directPathDistance = std::min(speed + speed, 300.0f);
        if (door && remaining <= directPathDistance && remaining >= 20.0f && use.m_bDoorIsDouble &&
            use.m_LastDoorPing > 0 && boid->m_fSpeedMultiplier != 0.0f && hmActor->IsCurrentDoorOpen() &&
            static_cast<float>(now - use.m_LastDirectPathQuery) >= 512.0f)
        {
            use.m_LastDirectPathQuery = now;
            ZVector3 position, target;
            actor->GetActorWorldPosition(position.Get());
            ZASSERT(static_cast<int16_t>(actor->m_iQuePos) >= 0 && actor->m_iQuePos < actor->m_iProgramQueSize);
            actor->m_Path.GetPosition(actor->m_ProgramQue[actor->m_iQuePos].m_EndIndex, target);
            target.y = position.y;
            ZVector3 direction = target - position;
            vnorm(direction);
            if (std::fabs(vdot(direction, use.m_DoorNormal)) >= 0.7f)
            {
                PF4::ZLocation location;
                static_cast<PF4::ZInterface*>(actor->GetPathFinder4())->MapLocation(target, location);
                if (boid->HasDirectPathTo(location))
                {
                    use.m_LastDoorPing = now;
                    Hitman::SDoorUserInfo request{};
                    request.pUser = actor;
                    request.lDirection = hmActor->m_DoorDirectionFlags & 1u;
                    request.lKeepDoorOpen = 1;
                    actor->SendCommand(door,
                        g_pEngineData->RegisterZMsg("RegisterNearbyUser", 0, __FILE__, __LINE__), &request);
                    use.m_LoadSaveMask &= ~3u;
                    if (boid->IsMovementPausing())
                        boid->UnpauseMovement();
                    hmActor->m_DoorMovementFlags |= 1u;
                    return true;
                }
            }
        }
        const auto notifyDoor = [&]
        {
            ZREF actorRef = actor->GetRef();
            door->SendCommand(static_cast<ZMSGID>(2095), &actorRef, nullptr);
        };
        if (canOpen && door)
        {
            bool mirror = false;
            if (!use.m_bOpenDoorAnimStarted && remaining <= animationDistance &&
                !hmActor->HasDoorBlockingAnimation() && !actor->m_pScriptUBAnimToPlay &&
                !actor->GetCurrentUBAnim(actor->GetRHandItem(), actor->GetLHandItem(), mirror) &&
                actor->m_Locomotion.m_MoveSetNr >= 0)
            {
                if (!hmActor->IsCurrentDoorOpen())
                {
                    ZSet* set = ZMoveSets::Get(actor->m_Locomotion.m_MoveSetNr);
                    ZAnimVariationHandle handle;
                    bool mirrored = false;
                    if (running)
                        handle = use.m_bDoorIsDouble ? set->m_RunOpenDoubleDoorAnim : set->m_RunOpenDoorAnim;
                    else
                        handle = use.m_bDoorIsDouble ? set->m_OpenDoubleDoorAnim : set->m_OpenDoorAnim;
                    if (!use.m_bDoorIsDouble)
                        mirrored = hmActor->IsOpeningDoorBackwards();
                    if (handle.IsValid())
                    {
                        auto* animation = actor->GetAnimHeaderFromVariation(handle, actor->m_iAnimVariationFlags,
                            g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
                        hmActor->StartDoorUpperBodyAnimation(animation, mirrored);
                    }
                }
                use.m_bOpenDoorAnimStarted = true;
            }
            if (remaining <= controlDistance)
                notifyDoor();
        }
        if (!newControl && !(remaining <= controlDistance && remaining <= animationDistance))
            return false;
        if (canOpen && door)
            notifyDoor();
        use.m_LoadSaveMask &= ~3u;
        if (boid->IsMovementPausing())
            boid->UnpauseMovement();
        hmActor->m_DoorMovementFlags |= 1u;
        return true;
    }

    bool ZUseDoor::ReleaseControl(ZActor*, bool)
    {
        return true;
    }

    float ZUseDoor::ApproachSpeed(ZActor*)
    {
        return 700.0f;
    }
}
