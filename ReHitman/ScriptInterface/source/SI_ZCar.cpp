#include <SI/SI_ZCar.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Vehicle/ZVehicle.h>
#include <Glacier/Vehicle/PathMover.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <cmath>

namespace Glacier
{
    void Zcar__Moveto(ZREF rCar, v3 target, bool useDirection)
    {
        auto* pCar = static_cast<ZVehicle*>(ZGEOM::RefToPtr(rCar));
        pCar->m_pMover->MoveTo(&target, useDirection);
    }

    void Zcar__Setspeedmultiplier(ZREF rCar, float multiplier)
    {
        auto* pCar = static_cast<ZVehicle*>(ZGEOM::RefToPtr(rCar));
        const float speed = multiplier * 1200.0f;
        const float acceleration = multiplier * 500.0f;
        pCar->m_pMover->SetMoveParams(speed, acceleration, acceleration, speed);
    }

    void Zcar__Settargetspeedmultiplier(ZREF rCar, float minMultiplier, float maxMultiplier)
    {
        auto* pCar = static_cast<ZVehicle*>(ZGEOM::RefToPtr(rCar));
        auto* pMover = static_cast<PathMover*>(pCar->m_pMover);
        pMover->m_fTargetSpd = minMultiplier * pMover->m_fDefaultSpd;
        pMover->m_fAcc = std::fabs(maxMultiplier * pMover->m_fDefaultAcc);
        if (pMover->m_fTargetSpd < pMover->m_fSpd)
            pMover->m_fAcc = -pMover->m_fAcc;
    }

    v3 Zcar__Getpathendpoint(ZREF rCar)
    {
        // TODO: Finish me
        return {};
    }

    v3 Zcar__Getpathstartpoint(ZREF rCar)
    {
        // TODO: Finish me
        return {};
    }

    void Zcar__Setpath(ZREF rCar, ZREF rPath, bool updatePosition)
    {
        // TODO: Finish me
    }

    ZREF Zcar__Getposobj(ZREF rCar, const char* name)
    {
        auto* pCar = ZGEOM::RefToPtr(rCar);
        auto* pGeom = pCar->BaseGeom()->ParentGroup()->FindGeom(name, 0);
        return pGeom ? pGeom->GetRef() : 0;
    }

    void Zcar__Attachactortoseat(ZREF rCar, ZREF rActor, int seatIndex)
    {
        auto* pCar = static_cast<ZVehicle*>(ZGEOM::RefToPtr(rCar));
        auto* pActor = ZGEOM::RefToPtr(rActor);
        pCar->AttachGeomToBone(pActor, pCar->SeatIndices()[seatIndex]);
    }

    void Zcar__Detachactorfromseat(ZREF rCar, ZREF rActor, int seatIndex)
    {
        auto* pCar = static_cast<ZVehicle*>(ZGEOM::RefToPtr(rCar));
        auto* pActor = static_cast<ZActor*>(ZGEOM::RefToPtr(rActor));
        const auto boneNr = pCar->SeatIndices()[seatIndex];
        const auto boneId = pCar->BoneDefs.m_pDataStart[boneNr].Id;
        ZMat3x3 matrix;
        ZVector3 position;
        pCar->GetBoneMatPos(&matrix, &position, boneId);
        pCar->GetRootPoint(position);
        ZVector3 rootPosition;
        pCar->GetRootTM(matrix, rootPosition);
        pActor->m_pkBoid->TeleportPosition(position);
        pCar->DetachGeomFromBone(pActor, boneNr);
        pActor->MoveToMatPos(matrix, position);
    }

    void Zcar__Stop(ZREF rCar, float blendTime)
    {
        auto* pCar = static_cast<ZVehicle*>(ZGEOM::RefToPtr(rCar));
        pCar->m_pMover->Stop(blendTime);
    }

    void Zcar__Tempstop(ZREF rCar, float blendTime)
    {
        // TODO: Finish me
    }

    void Zcar__Continue_(ZREF rCar)
    {
        // TODO: Finish me
    }

    void Zcar__Hithitman(ZREF rCar)
    {
        auto* pCar = static_cast<ZVehicle*>(ZGEOM::RefToPtr(rCar));
        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        pGameData->m_Hitman3->Die(true, false);
        pCar->m_pMover->Stop(0.0f);
    }

    void Zcar__Setcarposdir(ZREF rCar, v3 position, v3 direction)
    {
        // TODO: Finish me
    }
}
