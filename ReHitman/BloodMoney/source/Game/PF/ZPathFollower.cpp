#include <BloodMoney/Game/PF/ZPathFollower.h>
#include <BloodMoney/Game/OnLevel/ZUsePoint.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/STLport.h>
#include <cmath>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/ZUniAssert.h>


namespace Hitman
{
    int ZPathFollower::GetClosestWaypoint()
    {
        Glacier::ZVector3 vActorPosition;
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->GetRootPoint(vActorPosition);

        auto* pList = reinterpret_cast<Glacier::ZLIST*>(m_currentWaypointList)->m_pZList;
        if (!pList)
            return 0;

        float fClosestDistance = 100000000.0f;
        int iIndex = -1;
        int rClosest = 0;
        Glacier::RefRun run;
        pList->RunInitNxtRef(&run);
        for (auto rWaypoint = pList->RunNxtRef(&run); run; rWaypoint = pList->RunNxtRef(&run))
        {
            ++iIndex;
            auto* pWaypoint = Glacier::ZGEOM::RefToPtr(rWaypoint);
            if (!pWaypoint)
                continue;

            Glacier::ZVector3 vWaypointPosition;
            pWaypoint->GetRootPoint(vWaypointPosition);
            const auto vDelta = vActorPosition - vWaypointPosition;
            const double fDistance = std::sqrt(static_cast<double>(vDelta.y) * vDelta.y
                + static_cast<double>(vDelta.z) * vDelta.z + static_cast<double>(vDelta.x) * vDelta.x);
            if (fDistance < fClosestDistance)
            {
                fClosestDistance = static_cast<float>(fDistance);
                m_waypointIndex = iIndex;
                rClosest = static_cast<int>(rWaypoint);
            }
        }
        return rClosest;
    }

    int ZPathFollower::GetRndUsePoint()
    {
        auto* pList = reinterpret_cast<Glacier::ZLIST*>(m_currentWaypointList)->m_pZList;
        ZASSERT(pList->Count() < 64);

        // PC 0x654580 uses a shared scratch table: weight at +0, REF at +4, stride 8.
        static stlp::pair<float, Glacier::ZREF> aSelectList[64];
        static_assert(sizeof(aSelectList[0]) == 8);
        float fTotalWeight = 0.0f;
        int iCount = 0;
        for (int i = 0; i < pList->Count(); ++i)
        {
            auto* pWaypoint = Glacier::ZGEOM::RefToPtr(pList->GetRefNr(i));
            if (i == m_waypointIndex)
                continue;

            float fWeight = 1.0f;
            if ((pWaypoint->GetObjectId() & ZUsePoint::m_Mask) == ZUsePoint::m_Id)
            {
                auto* pUsePoint = static_cast<ZUsePoint*>(pWaypoint);
                if (pUsePoint->m_bLocked)
                    continue;
                fWeight = pUsePoint->m_fProbability;
            }

            aSelectList[iCount].first = fWeight;
            aSelectList[iCount].second = pList->GetRefNr(i);
            fTotalWeight += fWeight;
            ++iCount;
        }

        if (!iCount)
            return 0;
        if (iCount == 1)
            return static_cast<int>(aSelectList[0].second);

        const float fRandom = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        const float fInverseWeight = 1.0f / fTotalWeight;
        double fCumulativeWeight = 0.0;
        for (int i = 0; i < iCount; ++i)
        {
            fCumulativeWeight += static_cast<double>(fInverseWeight) * aSelectList[i].first;
            if (fCumulativeWeight > fRandom)
                return static_cast<int>(aSelectList[i].second);
        }
        return static_cast<int>(aSelectList[iCount - 1].second);
    }

    void ZPathFollower::SetExternalWaypointList(Glacier::ZREF REF)
    {
        if (!REF)
            return;

        auto* pList = Glacier::ZGEOM::RefToPtr(REF);
        if (pList && (pList->GetObjectId() & Glacier::ZLIST::m_Mask) == Glacier::ZLIST::m_Id)
        {
            auto* pWaypointList = static_cast<Glacier::ZLIST*>(pList);
            m_currentWaypointList = reinterpret_cast<int>(pWaypointList);
            m_totalWaypoints = pWaypointList->m_pZList->Count();
            m_waypointIndex = -1;
            field_60 = 1;
        }
    }

    void ZPathFollower::SetWaypointIndex(int index)
    {
        ZASSERT(index >= 0 && index < m_totalWaypoints);
        m_waypointIndex = index;
    }

    void ZPathFollower::SetWaypointList(int listIndex)
    {
        if (listIndex >= m_countOfWaypoints)
            return;

        auto* pList = Glacier::ZGEOM::RefToPtr(m_listsOfWaypoints.GetRefNr(listIndex));
        m_currentWaypointList = reinterpret_cast<int>(pList);
        if (pList && (pList->GetObjectId() & Glacier::ZLIST::m_Mask) == Glacier::ZLIST::m_Id)
        {
            m_totalWaypoints = static_cast<Glacier::ZLIST*>(pList)->m_pZList->Count();
            if (m_totalWaypoints < 2)
                m_isPathFollowerValid = false;
            m_waypointIndex = -1;
            field_60 = 1;
        }
        else
        {
            m_isPathFollowerValid = false;
        }
    }
}