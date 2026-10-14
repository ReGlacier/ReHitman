#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZLIST;
}

namespace Hitman
{
    class ZHM3HitmanMovementGuide;

    struct ZHM3MovementGuideList
    {
        struct SEntry
        {
            ZHM3HitmanMovementGuide* m_pGuide;
            float m_fDistance;
            float m_fAngle;
            Glacier::ZVector3 m_vDirection;
            Glacier::ZVector3 m_vNearestPoint;
        };

        ZHM3MovementGuideList();
        ~ZHM3MovementGuideList() = default;
        Glacier::ZLIST* Init();
        void Init2() { Init(); }
        void Update();
        uint32_t Insert(const SEntry& entry, float fDistance);
        void Remove(uint32_t lIndex);
        ZHM3HitmanMovementGuide* GetNearestGuide(const Glacier::ZVector3& vPosition,
            uint32_t lType, float fDistance, float fHeight, Glacier::ZVector3& vNearestPoint,
            const ZHM3HitmanMovementGuide* pExclude) const;

        ZHM3HitmanMovementGuide* GetNearbyGuide(Glacier::ZVector3& position, uint32_t type,
            float distance, float angle, Glacier::ZVector3& nearest, ZHM3HitmanMovementGuide* exclude) const
        {
            return GetNearestGuide(position, type, distance, angle, nearest, exclude);
        }

        uint32_t m_lNrEntries;
        SEntry m_aEntries[8];
        float m_aSortDistances[8];
        Glacier::ZLIST* m_pGuideList;
    };
    RE_VERIFY_SIZE(ZHM3MovementGuideList::SEntry, 0x24);
    RE_VERIFY_OFFSET(ZHM3MovementGuideList::SEntry, m_vNearestPoint, 0x18);
    RE_VERIFY_SIZE(ZHM3MovementGuideList, 0x148);
    RE_VERIFY_OFFSET(ZHM3MovementGuideList, m_aEntries, 0x04);
    RE_VERIFY_OFFSET(ZHM3MovementGuideList, m_aSortDistances, 0x124);
    RE_VERIFY_OFFSET(ZHM3MovementGuideList, m_pGuideList, 0x144);
}
