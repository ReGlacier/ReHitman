#include <SI/SI_Poscontroller.h>
#include <BloodMoney/Game/OnLevel/ZM13PosController.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    void Poscontroller__Addactor(ZREF rPosController, ZREF rActor)
    {
        auto* pController = static_cast<Hitman::ZM13PosController*>(ZEventBase::RefToPtr(rPosController));
        if (pController)
        {
            auto* pActor = ZGEOM::RefToPtr(rActor);
            if (pActor)
                pController->AddActor(pActor);
        }
    }

    void Poscontroller__Removeactor(ZREF rPosController, ZREF rActor)
    {
        auto* pController = static_cast<Hitman::ZM13PosController*>(ZEventBase::RefToPtr(rPosController));
        if (pController)
        {
            auto* pActor = ZGEOM::RefToPtr(rActor);
            if (pActor)
                pController->RemoveActor(pActor);
        }
    }

    v3 Poscontroller__Getposition(ZREF rPosController, ZREF rActor)
    {
        auto* controller = static_cast<Hitman::ZM13PosController*>(ZEventBase::RefToPtr(rPosController));
        auto* actor = ZGEOM::RefToPtr(rActor);
        if (!controller || !actor)
            return {};

        // PC 005D7020 / 005D6F10; the controller's nonvirtual methods are
        // not yet exposed, so keep their native operation in this SI entry.
        v3 offset(0.0f, 0.0f, 0.0f);
        for (int i = 0; i < controller->m_iNrOfActors; ++i)
        {
            if (controller->m_aActors[i] == actor)
            {
                offset.z = -300.0f;
                const v3 rotation(0.0f,
                    static_cast<float>(static_cast<double>(i) / controller->m_iNrOfActors * 6.2831855), 0.0f);
                vrot(&offset.x, &rotation.x);
                break;
            }
        }
        v3 origin;
        vreset(origin);
        controller->GetGeom()->GetRootPoint(origin);
        v3 position;
        vadd(position, origin, offset);

        auto* pathfinder = g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        PF4::ZLocation source;
        pathfinder->MapLocation(origin, source);
        const float endpoint[2] = {position.x, position.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        const float distance = pathfinder->FindWallIntersection(source, endpoint,
            vdist(&position.x, &origin.x), wall, selectedPoint, hitWall, nullptr, false, false);
        if (distance > 100.0f && hitWall)
        {
            vsub(offset, position, origin);
            vsetlen(&offset.x, distance * 0.9f);
            vadd(position, origin, offset);
        }
        return position;
    }
}
