#include <SI/SI_Pathfinder.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/PF4/ZInterface.h>
#include <cmath>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    bool Pathfinder__Isvectinside(v3 position)
    {
        return g_pSysInterface->m_pEngineData->m_pPathfinder4Data->PositionInside(position);
    }

    bool Pathfinder__Isposinside(float x, float y, float z)
    {
        return Pathfinder__Isvectinside(v3(x, y, z));
    }

    namespace
    {
        v3 GetPositionAround(v3 position, float radius, float angle)
        {
            auto* pathfinder = g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
            PF4::ZLocation source;
            pathfinder->MapLocation(position, source);
            v3 offset(std::cos(angle) * radius, 0.0f, std::sin(angle) * radius);
            const float endpoint[2] = {position.x + offset.x, position.z + offset.z};
            float wall[2][3];
            float selectedPoint[3];
            bool hitWall = false;
            const float distance = pathfinder->FindWallIntersection(source, endpoint, radius,
                wall, selectedPoint, hitWall, nullptr, false, false);
            if (hitWall)
                vsetlen(&offset.x, distance * 0.9f);
            return v3(position.x + offset.x, position.y + offset.y, position.z + offset.z);
        }
    }

    v3 Pathfinder__Getsearchposaroundpos(v3 position, float radius, int divisions, int index)
    {
        const float angle = static_cast<float>((6.2831855 / divisions + 3.1415927) * index);
        return GetPositionAround(position, radius, angle);
    }

    v3 Pathfinder__Getposaroundpos(v3 position, float radius)
    {
        const float angle = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 6.2831855f;
        return GetPositionAround(position, radius, angle);
    }

    v3 Pathfinder__Getentitypos(ZREF entity)
    {
        auto* pActor = static_cast<ZActor*>(ZGEOM::RefToPtr(entity));
        return pActor->m_Entity.GetPosition();
    }

    v3 Pathfinder__Getclosestwallpos(ZREF actor, v3 position)
    {
        auto* pActor = static_cast<ZActor*>(ZGEOM::RefToPtr(actor));
        if (!pActor)
            return {};
        v3 origin;
        vreset(origin);
        pActor->GetRootPoint(origin);
        const float endpoint[2] = {position.x, position.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        const float distance = g_pSysInterface->m_pEngineData->m_pPathfinder4Data->FindWallIntersection(
            pActor->m_Entity.GetLocation(), endpoint, vdist(&position.x, &origin.x),
            wall, selectedPoint, hitWall, nullptr, false, false);
        if (hitWall)
        {
            v3 direction;
            vsub(direction, position, origin);
            vsetlen(&direction.x, distance);
            vadd(position, origin, direction);
        }
        return position;
    }

    void Pathfinder__Teleportboid(ZREF boid, v3 position)
    {
        auto* pActor = static_cast<ZActor*>(ZGEOM::RefToPtr(boid));
        if (pActor)
            pActor->m_pkBoid->TeleportPosition(position);
    }

    bool Pathfinder__Iswallbetweenpoints(v3 first, v3 second)
    {
        auto* pathfinder = g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        PF4::ZLocation source;
        pathfinder->MapLocation(first, source);
        const float endpoint[2] = {second.x, second.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        pathfinder->FindWallIntersection(source, endpoint, vdist(&first.x, &second.x),
            wall, selectedPoint, hitWall, nullptr, true, false);
        return hitWall;
    }
}
