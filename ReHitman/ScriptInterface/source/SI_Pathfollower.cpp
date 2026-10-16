#include <SI/SI_Pathfollower.h>
#include <BloodMoney/Game/PF/ZPathFollower.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZLIST.h>

namespace Glacier
{
    bool Pathfollower__Ispathfollowervalid(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower && pPathFollower->m_isPathFollowerValid;
    }

    int Pathfollower__Numwaypointlists(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower ? pPathFollower->m_listsOfWaypoints.Count() : 0;
    }

    void Pathfollower__Setwaypointindex(ZREF rPathFollower, int index)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        if (pPathFollower)
            pPathFollower->SetWaypointIndex(index);
    }

    void Pathfollower__Useclosestonstart(ZREF rPathFollower, bool useClosest)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        if (pPathFollower)
            pPathFollower->m_useClosestOnStart = useClosest;
    }

    ZREF Pathfollower__Getnextwaypoint(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        if (!pPathFollower)
            return 0;

        auto* pList = reinterpret_cast<ZLIST*>(pPathFollower->m_currentWaypointList);
        if (!pList || (pList->GetObjectId() & ZLIST::m_Mask) != ZLIST::m_Id)
            return 0;

        const auto pathType = static_cast<eScriptPathType>(pPathFollower->m_pathType);
        if (pPathFollower->m_waypointIndex == -1 && pathType != eScriptPathType_RANDOM)
        {
            if (pPathFollower->m_useClosestOnStart)
                return pPathFollower->GetClosestWaypoint();
            pPathFollower->m_waypointIndex = 0;
            return pList->m_pZList->GetRefNr(0);
        }

        switch (pathType)
        {
            case eScriptPathType_LOOPING:
                if (++pPathFollower->m_waypointIndex >= pPathFollower->m_totalWaypoints)
                    pPathFollower->m_waypointIndex = 0;
                break;
            case eScriptPathType_PINGPONG:
                pPathFollower->m_waypointIndex += pPathFollower->field_60;
                if (pPathFollower->m_waypointIndex == pPathFollower->m_totalWaypoints || pPathFollower->m_waypointIndex == -1)
                {
                    pPathFollower->field_60 = -pPathFollower->field_60;
                    pPathFollower->m_waypointIndex += 2 * pPathFollower->field_60;
                }
                break;
            case eScriptPathType_RANDOM:
            {
                const auto rWaypoint = pPathFollower->GetRndUsePoint();
                pList = reinterpret_cast<ZLIST*>(pPathFollower->m_currentWaypointList);
                pPathFollower->m_waypointIndex = static_cast<int>(pList->m_pZList->GetIndex(rWaypoint));
                break;
            }
            case eScriptPathType_ONEWAY:
                if (pPathFollower->m_waypointIndex >= pPathFollower->m_totalWaypoints - 1)
                {
                    // PC 0x654180: Send_Pathonewaypathended.
                    constexpr ZMSGID kPathOneWayPathEnded = 0x0844;
                    pPathFollower->m_pBaseGeom->SendCommand(kPathOneWayPathEnded, nullptr, nullptr);
                }
                else
                {
                    ++pPathFollower->m_waypointIndex;
                }
                break;
            default:
                break;
        }
        pList = reinterpret_cast<ZLIST*>(pPathFollower->m_currentWaypointList);
        return pPathFollower->m_waypointIndex == -1 ? 0 : pList->m_pZList->GetRefNr(pPathFollower->m_waypointIndex);
    }

    void Pathfollower__Setwaypointlist(ZREF rPathFollower, int listIndex)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        if (pPathFollower)
            pPathFollower->SetWaypointList(listIndex);
    }

    ZREF Pathfollower__Getcurrentwaypointlist(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower ? reinterpret_cast<ZGEOM*>(pPathFollower->m_currentWaypointList)->GetRef() : 0;
    }

    void Pathfollower__Setexternalwaypointlist(ZREF rPathFollower, ZREF rWaypointList)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        if (pPathFollower)
            pPathFollower->SetExternalWaypointList(rWaypointList);
    }

    void Pathfollower__Setpathtype(ZREF rPathFollower, eScriptPathType pathType)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        if (pPathFollower)
            pPathFollower->m_pathType = static_cast<Hitman::EScriptPathType>(pathType);
    }

    eScriptPathType Pathfollower__Getpathtype(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower ? static_cast<eScriptPathType>(pPathFollower->m_pathType) : eScriptPathType_ERROR;
    }

    bool Pathfollower__Getusewalk(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return !pPathFollower || pPathFollower->m_useWalk;
    }

    bool Pathfollower__Getplayanimswhilewalking(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return !pPathFollower || pPathFollower->m_playAnimsWhileWalking;
    }
}
