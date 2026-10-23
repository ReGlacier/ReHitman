#include <SI/SI_Pathfollower.h>
#include <BloodMoney/Game/PF/ZPathFollower.h>
#include <Glacier/Geom/ZGEOM.h>

namespace Glacier
{
    bool Pathfollower__Ispathfollowervalid(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower && pPathFollower->m_bValid;
    }

    int Pathfollower__Numwaypointlists(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower ? pPathFollower->m_WaypointLists.Count() : 0;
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
            pPathFollower->m_bUseClosestOnStart = useClosest;
    }

    ZREF Pathfollower__Getnextwaypoint(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower ? pPathFollower->GetNextWaypoint() : 0;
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
        return pPathFollower ? pPathFollower->m_pCurrentWaypointList->GetRef() : 0;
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
            pPathFollower->m_ePathType = static_cast<Hitman::EScriptPathType>(pathType);
    }

    eScriptPathType Pathfollower__Getpathtype(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return pPathFollower ? static_cast<eScriptPathType>(pPathFollower->m_ePathType) : eScriptPathType_ERROR;
    }

    bool Pathfollower__Getusewalk(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return !pPathFollower || pPathFollower->m_bUseWalk;
    }

    bool Pathfollower__Getplayanimswhilewalking(ZREF rPathFollower)
    {
        auto* pPathFollower = static_cast<Hitman::ZPathFollower*>(ZEventBase::RefToPtr(rPathFollower));
        return !pPathFollower || pPathFollower->m_bPlayAnimsWhileWalking;
    }
}
