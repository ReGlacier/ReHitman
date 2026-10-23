#include <BloodMoney/Game/PF/ZPathFollower.h>
#include <BloodMoney/Game/OnLevel/ZUsePoint.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    // PC 0x654450.
    int ZPathFollower::GetClosestWaypoint()
    {
        Glacier::ZVector3 actorPosition;
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->GetRootPoint(actorPosition);

        auto* list = static_cast<Glacier::ZLIST*>(m_pCurrentWaypointList)->m_pZList;
        if (!list)
            return 0;

        float closestDistance = 100000000.0f;
        int index = -1;
        int closest = 0;
        Glacier::RefRun run;
        list->RunInitNxtRef(&run);
        for (auto reference = list->RunNxtRef(&run); run; reference = list->RunNxtRef(&run))
        {
            ++index;
            auto* waypoint = Glacier::ZGEOM::RefToPtr(reference);
            if (!waypoint)
                continue;

            Glacier::ZVector3 waypointPosition;
            waypoint->GetRootPoint(waypointPosition);
            const auto delta = actorPosition - waypointPosition;
            const double distance = std::sqrt(static_cast<double>(delta.y) * delta.y
                + static_cast<double>(delta.z) * delta.z + static_cast<double>(delta.x) * delta.x);
            if (distance < closestDistance)
            {
                closestDistance = static_cast<float>(distance);
                m_iWaypointIndex = index;
                closest = static_cast<int>(reference);
            }
        }
        return closest;
    }

    // PC 0x654580 uses a process-wide scratch table: weight, REF, stride 8.
    int ZPathFollower::GetRndUsePoint()
    {
        auto* list = static_cast<Glacier::ZLIST*>(m_pCurrentWaypointList)->m_pZList;
        ZASSERT(list->Count() < 64);
        static stlp::pair<float, Glacier::ZREF> selectList[64];
        static_assert(sizeof(selectList[0]) == 8);
        float totalWeight = 0.0f;
        int count = 0;
        for (int i = 0; i < list->Count(); ++i)
        {
            auto* waypoint = Glacier::ZGEOM::RefToPtr(list->GetRefNr(i));
            if (i == m_iWaypointIndex)
                continue;

            float weight = 1.0f;
            if (waypoint->IsDerivedFrom<ZUsePoint>())
            {
                auto* usePoint = static_cast<ZUsePoint*>(waypoint);
                if (usePoint->m_bLocked)
                    continue;
                weight = usePoint->m_fProbability;
            }
            selectList[count].first = weight;
            selectList[count].second = list->GetRefNr(i);
            totalWeight += weight;
            ++count;
        }

        if (!count)
            return 0;
        if (count == 1)
            return static_cast<int>(selectList[0].second);

        const float random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        const float inverseWeight = 1.0f / totalWeight;
        double cumulativeWeight = 0.0;
        for (int i = 0; i < count; ++i)
        {
            cumulativeWeight += static_cast<double>(inverseWeight) * selectList[i].first;
            if (cumulativeWeight > random)
                return static_cast<int>(selectList[i].second);
        }
        return static_cast<int>(selectList[count - 1].second);
    }

    // PC 0x6543F0: an external list does not change the validity flag.
    void ZPathFollower::SetExternalWaypointList(Glacier::ZREF reference)
    {
        if (!reference)
            return;
        auto* geom = Glacier::ZGEOM::RefToPtr(reference);
        if (geom && geom->IsDerivedFrom<Glacier::ZLIST>())
        {
            m_pCurrentWaypointList = geom;
            m_iWaypointCount = static_cast<Glacier::ZLIST*>(geom)->m_pZList->Count();
            m_iWaypointIndex = -1;
            m_iWaypointDirection = 1;
        }
    }

    // PC 0x654270.
    void ZPathFollower::SetWaypointIndex(int index)
    {
        ZASSERT(index >= 0 && index < m_iWaypointCount);
        m_iWaypointIndex = index;
    }

    // PC 0x654380: invalid state stays invalid even after selecting a valid list.
    void ZPathFollower::SetWaypointList(int listIndex)
    {
        if (listIndex >= m_iWaypointListCount)
            return;
        auto* geom = Glacier::ZGEOM::RefToPtr(m_WaypointLists.GetRefNr(listIndex));
        m_pCurrentWaypointList = geom;
        if (geom && geom->IsDerivedFrom<Glacier::ZLIST>())
        {
            m_iWaypointCount = static_cast<Glacier::ZLIST*>(geom)->m_pZList->Count();
            if (m_iWaypointCount < 2)
                m_bValid = false;
            m_iWaypointIndex = -1;
            m_iWaypointDirection = 1;
        }
        else
        {
            m_bValid = false;
        }
    }

    // PC 0x6547A0; script entry 0x6A98D0 resolves the event and tail-calls here.
    Glacier::ZREF ZPathFollower::GetNextWaypoint()
    {
        auto* geom = m_pCurrentWaypointList;
        if (!geom || !geom->IsDerivedFrom<Glacier::ZLIST>())
            return 0;
        if (m_iWaypointIndex == -1 && m_ePathType != ePathType::RANDOM)
        {
            if (m_bUseClosestOnStart)
                return static_cast<Glacier::ZREF>(GetClosestWaypoint());
            m_iWaypointIndex = 0;
            return static_cast<Glacier::ZLIST*>(m_pCurrentWaypointList)->m_pZList->GetRefNr(0);
        }

        switch (m_ePathType)
        {
        case ePathType::LOOPING:
            if (++m_iWaypointIndex >= m_iWaypointCount)
                m_iWaypointIndex = 0;
            break;
        case ePathType::PINGPONG:
            m_iWaypointIndex += m_iWaypointDirection;
            if (m_iWaypointIndex == m_iWaypointCount || m_iWaypointIndex == -1)
            {
                m_iWaypointDirection = -m_iWaypointDirection;
                m_iWaypointIndex += 2 * m_iWaypointDirection;
            }
            break;
        case ePathType::RANDOM:
        {
            const auto reference = static_cast<Glacier::ZREF>(GetRndUsePoint());
            m_iWaypointIndex = static_cast<int>(
                static_cast<Glacier::ZLIST*>(m_pCurrentWaypointList)->m_pZList->GetIndex(reference));
            break;
        }
        case ePathType::ONEWAY:
            if (m_iWaypointIndex >= m_iWaypointCount - 1)
                m_pBaseGeom->SendCommand(2116, nullptr, nullptr);
            else
                ++m_iWaypointIndex;
            break;
        default:
            break;
        }
        return m_iWaypointIndex == -1 ? 0
            : static_cast<Glacier::ZLIST*>(m_pCurrentWaypointList)->m_pZList->GetRefNr(m_iWaypointIndex);
    }
}
