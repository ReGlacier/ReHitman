#include <BloodMoney/Game/ZHM3MovementGuideList.h>

#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    ZHM3MovementGuideList::ZHM3MovementGuideList()
        : m_lNrEntries(0)
    {
        // PC 0x56B3D0 initializes only the count, not the entries or guide-list pointer.
    }

    Glacier::ZLIST* ZHM3MovementGuideList::Init()
    {
        // PC 0x5BFED0. The list geom owns registration of guides, not this query cache.
        m_pGuideList = static_cast<Glacier::ZLIST*>(Glacier::ZROOT->FindGeom("MovementGuideList", nullptr));
        return m_pGuideList;
    }

    uint32_t ZHM3MovementGuideList::Insert(const SEntry& entry, float fDistance)
    {
        // PC 0x5BFF00: descending distance, with new equal-distance entries inserted last.
        ZASSERT(m_lNrEntries != 8);
        uint32_t index = 0;
        while (index != m_lNrEntries && m_aSortDistances[index] >= fDistance)
            ++index;
        for (uint32_t i = m_lNrEntries; i > index; --i)
        {
            m_aSortDistances[i] = m_aSortDistances[i - 1];
            m_aEntries[i] = m_aEntries[i - 1];
        }
        m_aSortDistances[index] = fDistance;
        m_aEntries[index] = entry;
        ++m_lNrEntries;
        return index;
    }

    void ZHM3MovementGuideList::Remove(uint32_t lIndex)
    {
        // PC 0x5BFFC0.
        ZASSERT(lIndex < m_lNrEntries);
        for (uint32_t i = lIndex; i + 1 < m_lNrEntries; ++i)
        {
            m_aEntries[i] = m_aEntries[i + 1];
            m_aSortDistances[i] = m_aSortDistances[i + 1];
        }
        --m_lNrEntries;
    }

    void ZHM3MovementGuideList::Update()
    {
        // PC 0x5C0C30.
        m_lNrEntries = 0;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        Glacier::ZVector3 position{};
        hitman->GetRootPoint(position);
        if (!m_pGuideList || !m_pGuideList->m_pZList)
            return;

        Glacier::RefRun run;
        m_pGuideList->m_pZList->RunInitNxtRef(&run);
        for (uint32_t ref = m_pGuideList->m_pZList->RunNxtRef(&run); run;
            ref = m_pGuideList->m_pZList->RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            ZASSERT(geom && geom->IsDerivedFrom<ZHM3HitmanMovementGuide>());
            auto* guide = static_cast<ZHM3HitmanMovementGuide*>(geom);
            Glacier::ZVector3 nearest = position;
            guide->GetLocalPoint(nearest);
            ZHM3MovementBaseMove::ClampPointToGuideBox(*guide, nearest);
            guide->GetRootPoint(nearest);
            const Glacier::ZVector3 displacement = nearest - position;
            Glacier::ZVector3 distanceVector = displacement;
            const auto type = guide->m_eGuideType;
            if (type == ZHM3HitmanMovementGuide::eClimbBox || type == ZHM3HitmanMovementGuide::ePassObstacle)
                distanceVector.y = 0.0f;
            const float distance = distanceVector.Length();
            if (distance > 215.0f)
                continue;

            if (type == ZHM3HitmanMovementGuide::eLedge && hitman->GetActiveMovementType() != Glacier::HM3MC_WALLHUG)
            {
                Glacier::ZVector3 local = position;
                guide->WorldToGuidePos(local);
                if (local.z < 0.0f)
                    continue;
            }
            else if (type == ZHM3HitmanMovementGuide::eClimbBox || type == ZHM3HitmanMovementGuide::ePassObstacle)
            {
                if (position.y + 25.0f > nearest.y)
                    continue;
            }
            else if (type == ZHM3HitmanMovementGuide::eLadder || type == ZHM3HitmanMovementGuide::eDrainPipe)
            {
                Glacier::ZVector3 end{guide->m_vGuideMin.x, guide->m_vGuideMax.y, 0.0f};
                guide->GuideToWorldPos(end);
                const float height = type == ZHM3HitmanMovementGuide::eLadder ? 5.0f : 30.0f;
                if (end.y - height >= position.y)
                {
                    Glacier::ZVector3 local = position;
                    guide->WorldToGuidePos(local);
                    if (local.z < -30.0f)
                        continue;
                }
            }

            // PC 0x4E7970 computes an angle from the hitman's root box center to the point.
            // Update stores its absolute value, so the signed side of the angle is immaterial here.
            Glacier::ZVector3 center = hitman->BaseGeom()->m_vCen;
            hitman->GetRootPoint(center);
            Glacier::ZVector3 direction = nearest - center;
            direction.y = 0.0f;
            Glacier::vnorm(direction);
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 rootPosition;
            hitman->GetRootTM(matrix, rootPosition);
            const float dot = -(matrix.data[0] * direction.x + matrix.data[1] * direction.y
                + matrix.data[2] * direction.z);
            const float angle = dot > 1.0f ? 0.0f : dot < -1.0f ? 3.1415927f * 57.295776f
                : std::acos(dot) * 57.295776f;
            SEntry entry{guide, distance, std::fabs(angle), displacement, nearest};
            if (m_lNrEntries == 8)
            {
                if (!(m_aSortDistances[0] > distance))
                    continue;
                Remove(0);
            }
            Insert(entry, distance);
        }
    }

    ZHM3HitmanMovementGuide* ZHM3MovementGuideList::GetNearestGuide(
        const Glacier::ZVector3& vPosition, uint32_t lType, float fDistance, float,
        Glacier::ZVector3& vNearestPoint, const ZHM3HitmanMovementGuide* pExclude) const
    {
        // PC 0x5C15F0: height is accepted but not consulted by this search.
        ZHM3HitmanMovementGuide* result = nullptr;
        float nearestDistance = 9.9999997e37f;
        for (uint32_t i = 0; i != m_lNrEntries; ++i)
        {
            const SEntry entry = m_aEntries[i];
            auto* guide = entry.m_pGuide;
            if ((pExclude && guide == pExclude) || (lType != ZHM3HitmanMovementGuide::eAnyGuide && lType != guide->m_eGuideType))
                continue;

            float distance = entry.m_fDistance;
            if (guide->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall
                || guide->m_eGuideType == ZHM3HitmanMovementGuide::eLedge
                || guide->m_eGuideType == ZHM3HitmanMovementGuide::eDrainPipe)
            {
                Glacier::ZVector3 point = vPosition;
                guide->GetLocalPoint(point);
                ZHM3MovementBaseMove::ClampPointToGuideBox(*guide, point);
                guide->GetRootPoint(point);
                distance = (point - vPosition).Length();
            }

            // Equal distances replace the previous result, matching the PC scan.
            if (distance <= fDistance && (!result || nearestDistance >= distance))
            {
                nearestDistance = distance;
                vNearestPoint = entry.m_vNearestPoint;
                result = guide;
            }
        }
        return result;
    }
}
