#include <SI/SI_ZActor.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Locomotion/ZMoveSets.h>
#include <Glacier/Locomotion/ZSet.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3CameraClass.h>
#include <BloodMoney/Engine/ZHM3Camera.h>

namespace Glacier
{
    void Zactor__Setscriptpaused(ZREF rActor, bool paused)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bScriptPaused = paused;
    }

    void Zactor__Setmoveset(ZREF rActor, int moveSet, int moveSetType)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SyncMoveSet(static_cast<int8_t>(moveSet), static_cast<int8_t>(moveSetType), false);
    }

    void Zactor__Stopmovementatdistance(ZREF rActor, float distance)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
        {
            pActor->m_bStopMovement = true;
            if (pActor->m_pkBoid->m_fPauseMovementAtDistanc < 0.0f)
                pActor->m_pkBoid->m_fPauseMovementAtDistanc = distance;
        }
    }

    void Zactor__Setmovespeedmultiplier(ZREF rActor, float speedMultiplier)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetMoveSpeedMultiplier(speedMultiplier);
    }

    float Zactor__Getactorspeed(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = static_cast<ZActor*>(ZGEOM::RefToPtr(rTarget));
        return pActor ? pActor->m_pkBoid->GetSpeed() : 0.0f;
    }

    void Zactor__Dontstop(ZREF rActor, bool dontStop)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bDontStop = dontStop;
    }

    int Zactor__Movetoposq(ZREF rActor, v3 position, float distance, int moveSet, int moveSetType)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        if (!pActor)
            return 1;
        const int result = pActor->MoveToPosition(&position, nullptr);
        if (result == 2)
        {
            if (moveSetType == 2 && pActor->m_pkBoid->TotalRemaining() < 65.0f)
                moveSetType = 1;
            pActor->SetMoveSpeedMultiplier(distance);
            pActor->SyncMoveSet(static_cast<int8_t>(moveSet), static_cast<int8_t>(moveSetType), false);
        }
        return result;
    }

    int Zactor__Movetolocationq(ZREF rActor, ZREF rLocation, float distance, int moveSet, int moveSetType)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        if (!pActor)
            return 1;
        auto* pLocation = ZGEOM::RefToPtr(rLocation);
        if (!pLocation)
            return 1;
        ZMat3x3 matrix;
        ZVector3 position;
        pLocation->GetRootTM(matrix, position);
        if (pLocation->IsDerivedFrom<ZBoxPrimitive>())
            static_cast<ZBoxPrimitive*>(ZGEOM::RefToPtr(rLocation))->CalcPositionInBox(position);
        ZVector3 direction(matrix.data);
        vneg(direction);
        const int result = pActor->MoveToPosition(&position, &direction);
        if (result == 2)
        {
            if (moveSetType == 2 && pActor->m_pkBoid->TotalRemaining() < 65.0f)
                moveSetType = 1;
            pActor->SetMoveSpeedMultiplier(distance);
            pActor->SyncMoveSet(static_cast<int8_t>(moveSet), static_cast<int8_t>(moveSetType), false);
        }
        return result;
    }

    void Zactor__Stoppath(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->RemovePath(2, ZActor::eREQUEST, false);
    }

    void Zactor__Setstopdistance(ZREF rActor, float stopDistance)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetStopDistance(stopDistance);
    }

    void Zactor__Setpathnotify(ZREF rActor, float notifyDistance)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetPathNotify(notifyDistance);
    }

    void Zactor__Setupdateposition(ZREF rActor, bool updatePosition)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bUpdatePosition = updatePosition;
    }

    void Zactor__Lockmovement(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bPositionLock = true;
    }

    void Zactor__Unlockmovement(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bPositionLock = false;
    }

    void Zactor__Clearreservation(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            g_pSysInterface->m_pEngineData->m_pPathfinder4Data->RemoveNode(&pActor->m_Reservation);
    }

    void Zactor__Ignorereservations(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bIgnoreReservations = true;
    }

    void Zactor__Usereservations(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bIgnoreReservations = false;
    }

    bool Zactor__Isragdollactive(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = ref_cast<ZActor>(rTarget);
        return pActor && pActor->GetBoneModifier()->IsRagdollActive();
    }

    bool Zactor__Isdead(ZREF rActor)
    {
        auto* pGeom = ZGEOM::RefToPtr(rActor);
        if (!pGeom)
            return false;
        if (!pGeom->IsDerivedFrom<ZCTRLIKLNKOBJ>())
            ZERROR("ERROR: %s isn't derived from ZCTRLIKLNKOBJ", pGeom->Name());
        return static_cast<ZCTRLIKLNKOBJ*>(pGeom)->IsDead();
    }

    bool Zactor__Isunconscious(ZREF rActor)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        return pActor && pActor->GetActorState() == ZActor::ACTORSTATE_UNCONSCIOUS;
    }

    bool Zactor__Isawake(ZREF rActor)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        return pActor && pActor->GetActorState() == ZActor::ACTORSTATE_AWAKE;
    }

    int Zactor__Getactorstate(ZREF rActor)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        return pActor ? pActor->GetActorState() : 0;
    }

    void Zactor__Setawake(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetActorState(ZActor::ACTORSTATE_AWAKE);
    }

    void Zactor__Setunconscious(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetActorState(ZActor::ACTORSTATE_UNCONSCIOUS);
    }

    void Zactor__Setsleeping(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetActorState(ZActor::ACTORSTATE_SLEEPING);
    }

    void Zactor__Setdead(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetActorState(ZActor::ACTORSTATE_DEAD);
    }

    void Zactor__Lookat(ZREF rActor, ZREF rTarget)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->LookAt(rTarget);
    }

    ZREF Zactor__Getlookat(ZREF rActor)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        return pActor ? pActor->m_rHeadTarget : 0;
    }

    void Zactor__Enablelookat(ZREF rActor, bool enabled)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_bEnableLookAt = enabled;
    }

    bool Zactor__Islookatenabled(ZREF rActor)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        return !pActor || pActor->m_bEnableLookAt;
    }

    void Zactor__Setactorposdir(ZREF rActor, v3 position, v3 direction)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetActorPosDir(position, direction);
    }

    void Zactor__Copytoref(ZREF rActor, ZREF rReference)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        if (auto* pReference = ZGEOM::RefToPtr(rReference))
        {
            ZMat3x3 matrix;
            ZVector3 position;
            pReference->GetRootTM(matrix, position);
            pActor->MoveToMatPos(matrix, position);
        }
    }

    void Zactor__Setvisfov(ZREF rActor, float fov)
    {
        ZCheckVisible::Instance().SetFOV(ref_cast<ZActor>(rActor), fov);
    }

    bool Zactor__Isonstairs(ZREF rActor)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        return pActor && pActor->IsOnStairs();
    }

    void Zactor__Setshootintoground(ZREF rActor, bool enabled)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetShootIntoGround(enabled);
    }

    void Zactor__Setshootintogroundinfullbody(ZREF rActor, bool enabled)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetShootIntoGroundInFullbody(enabled);
    }

    float Zactor__Getboidspeed(ZREF rActor)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        return pActor ? pActor->m_pkBoid->GetSpeed() : 0.0f;
    }

    void Zactor__Inactivateboid(ZREF rActor)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_pkBoid->SetMode(eInActive);
    }

    void Zactor__Placeactorinmovinggroup(ZREF rActor, ZREF rGroup, ZREF rReference)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        if (!pActor)
            return;
        auto* pGroup = ref_cast<ZGROUP>(rGroup);
        if (!pGroup)
            return;
        ZMat3x3 matrix;
        ZVector3 position;
        ZGEOM::RefToPtr(rReference)->GetMatPos(matrix, position);
        auto* pActorGroup = pActor->m_baseGeom->ParentGroup();
        pActorGroup->SetMatPos(matrix, position);
        pActorGroup->MakeDynamic(false);
        pGroup->AttachGeom(pActorGroup, true);
        pActor->SetShootIntoGround(false);
    }

    void Zactor__Removeactorfrommovinggroup(ZREF rActor, ZREF rGroup)
    {
        auto* pActor = ref_cast<ZActor>(rActor);
        if (!pActor)
            return;
        auto* pGroup = ref_cast<ZGROUP>(rGroup);
        if (!pGroup)
            return;
        ZMat3x3 matrix;
        ZVector3 position;
        pActor->GetRootTM(matrix, position);
        auto* pActorGroup = pActor->m_baseGeom->ParentGroup();
        pGroup->m_baseGeom->ParentGroup()->AttachGeom(pActorGroup, true);
        pActorGroup->MakeDynamic(true);
        pActorGroup->SetAutoRoomAssign(true);
        pActorGroup->SetRootTM(matrix, position);
        pActor->SetShootIntoGround(true);
    }

    int Zactor__Getnumoftransitions(ZREF rActor, eMoveSet moveSet)
    {
        if (!ref_cast<ZActor>(rActor))
            return -1;
        return Locomotion::ZMoveSets::Get(moveSet)->m_iTransitions;
    }

    void Zactor__Setnumoftransitions(ZREF rActor, eMoveSet moveSet, int numTransitions)
    {
        if (ref_cast<ZActor>(rActor))
            Locomotion::ZMoveSets::Get(moveSet)->m_iTransitions = numTransitions;
    }

    void Zactor__Setfootwearmaterial(ZREF rActor, int material)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->m_rMaterial = material;
    }

    void Zactor__Setmovepoolweight(ZREF rActor, float weight)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
            pActor->SetMovePoolWeigh(weight);
    }

    void Zactor__Sethandtarget(ZREF rActor, int hand, ZREF rTarget, float weight)
    {
        auto* pActor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor));
        if (!pActor)
            return;
        if (auto* pTarget = ZGEOM::RefToPtr(rTarget))
        {
            ZVector3 position;
            pTarget->GetWorldPosition(position);
            pActor->SetHandTarget(hand, position, weight);
        }
    }

    int Zactor__Getvariant(ZREF rActor)
    {
        auto* pGeom = ZGEOM::RefToPtr(rActor);
        if (!pGeom)
            return -1;
        if (!pGeom->IsDerivedFrom<ZLNKOBJ>())
            ZERROR("ERROR(GetVariant): %s isn't derived from ZLNKOBJ", pGeom->Name());
        return static_cast<ZLNKOBJ*>(pGeom)->m_lVariantId;
    }

    void Zactor__Setvariant(ZREF rActor, int variant)
    {
        if (auto* pGeom = ZGEOM::RefToPtr(rActor))
        {
            if (!pGeom->IsDerivedFrom<ZLNKOBJ>())
                ZERROR("ERROR(SetVariant): %s isn't derived from ZLNKOBJ", pGeom->Name());
            static_cast<ZLNKOBJ*>(pGeom)->m_lVariantId = variant;
        }
    }

    void Zactor__Addtoforcedrawoffscreenlist(ZREF rActor)
    {
        auto* pActor = ref_cast<ZLNKOBJ>(rActor);
        ZASSERT(pActor);
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pCamera = static_cast<ZCAMERA*>(pGameData->m_pMainCamera->m_pCameraControl->GetGeom());
        ZASSERT(pCamera);
        pCamera->AddAlwaysDrawGeom(pActor->m_baseGeom);
    }

    void Zactor__Removefromforcedrawoffscreenlist(ZREF rActor)
    {
        auto* pActor = ref_cast<ZLNKOBJ>(rActor);
        ZASSERT(pActor);
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pCamera = static_cast<ZCAMERA*>(pGameData->m_pMainCamera->m_pCameraControl->GetGeom());
        ZASSERT(pCamera);
        pCamera->RemoveAlwaysDrawGeom(pActor->m_baseGeom);
    }

    void Zactor__Turnactor(ZREF rActor, float angle)
    {
        if (auto* pActor = ref_cast<ZActor>(rActor))
        {
            ZMat3x3 matrix;
            ZVector3 position;
            pActor->GetActorRootTM(matrix, position);
            ZMat3x3 rotation;
            mrotaxis(rotation, angle, 0.0f, 1.0f, 0.0f);
            mmmul(matrix, rotation);
            pActor->MoveToMatPos(matrix, position);
        }
    }

    void Zactor__Setcanopendoors(ZREF rActor, bool canOpenDoors)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_Flags.m_bCanOpenDoors = canOpenDoors;
    }
}
