#include <BloodMoney/Background/ZHM3CoverList.h>
#include <BloodMoney/Background/ZHM3CoverFinder.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZUniAssert.h>
#include <cstdint>

namespace Hitman
{
    using namespace Glacier;
    namespace
    {
        int CoverIndex(const PF4::ZMetaNode* node)
        {
            // These nodes carry an integer cover index, including zero, in m_Data.
            return static_cast<int>(reinterpret_cast<std::uintptr_t>(node->m_Data));
        }
        ZREF RefOf(ZGEOM* geom) { return ZGeomBuffer::Instance().GeomPtrToRef(geom); }
    }
    ZHM3CoverList::ZHM3CoverList()
        : m_pCorners(nullptr), m_pCylinders(nullptr), m_pNormalCovers(nullptr), m_pLowCovers(nullptr),
          m_iNrOfPoints(0), m_pMetaNodes(nullptr), m_iOccupiedCovers(0), m_iUpdateCursor(0)
    {
    }
    ZHM3CoverList::~ZHM3CoverList()
    {
        int counts[4] = {};
        for (int i = 0; i < m_iNrOfPoints; ++i)
            ++counts[m_pPoints[i]->GetCoverType()];
        ZUniMemory::DeleteArray(m_pMetaNodes, m_iNrOfPoints);
        m_pMetaNodes = nullptr;
        ZUniMemory::DeleteArray(m_pCorners, counts[3]);
        ZUniMemory::DeleteArray(m_pCylinders, counts[2]);
        ZUniMemory::DeleteArray(m_pNormalCovers, counts[0]);
        ZUniMemory::DeleteArray(m_pLowCovers, counts[1]);
        m_pCorners = nullptr;
        m_pCylinders = nullptr;
        m_pNormalCovers = nullptr;
        m_pLowCovers = nullptr;
        // PC 0x5C9E40 releases the node/pool allocations, but not the pointer table.
    }
    const RTP::ZPropertyInfo& ZHM3CoverList::GetProperties() const { return Info; }
    void ZHM3CoverList::Init()
    {
        ZHM3CoverFinder finder;
        m_iNrOfPoints = finder.FindCovers();
        int counts[4];
        finder.CountCoverTypes(counts);
        m_pPoints = m_iNrOfPoints > 0
            ? static_cast<ZHM3CoverPoint**>(ZUniMemory::Allocate(static_cast<int>(sizeof(ZHM3CoverPoint*) * m_iNrOfPoints))) : nullptr;
        m_pCorners = counts[STempCover::CORNER] ? ZUniMemory::NewArray<ZHM3CoverCorner>(counts[STempCover::CORNER]) : nullptr;
        m_pCylinders = counts[STempCover::CYLINDER] ? ZUniMemory::NewArray<ZHM3CylindricalCover>(counts[STempCover::CYLINDER]) : nullptr;
        m_pNormalCovers = counts[STempCover::NORMAL] ? ZUniMemory::NewArray<ZHM3CoverPoint>(counts[STempCover::NORMAL]) : nullptr;
        m_pLowCovers = counts[STempCover::LOW] ? ZUniMemory::NewArray<ZHM3LowCover>(counts[STempCover::LOW]) : nullptr;
        int next[4] = {};
        for (int i = 0; i < m_iNrOfPoints; ++i)
        {
            const auto& cover = finder.m_Covers[i];
            switch (cover.type)
            {
                case STempCover::CORNER:
                {
                    auto* point = &m_pCorners[next[STempCover::CORNER]++];
                    point->Init(cover.position, cover.directionA, cover.directionB,
                        static_cast<ZHM3CoverCorner::eCornerType>(cover.extra.cornerType));
                    m_pPoints[i] = point;
                    break;
                }
                case STempCover::CYLINDER:
                {
                    auto* point = &m_pCylinders[next[STempCover::CYLINDER]++];
                    point->Init(cover.position, cover.extra.radius);
                    m_pPoints[i] = point;
                    break;
                }
                case STempCover::NORMAL:
                {
                    auto* point = &m_pNormalCovers[next[STempCover::NORMAL]++];
                    point->Init(cover.position, cover.directionA, cover.directionB);
                    m_pPoints[i] = point;
                    break;
                }
                case STempCover::LOW:
                {
                    auto* point = &m_pLowCovers[next[STempCover::LOW]++];
                    point->Init(cover.position, cover.directionA, cover.directionB);
                    m_pPoints[i] = point;
                    break;
                }
                default:
                    ZASSERT(false);
                    break;
            }
        }
        m_pMetaNodes = m_iNrOfPoints ? ZUniMemory::NewArray<PF4::ZMetaNode>(m_iNrOfPoints) : nullptr;
        auto* pathfinder = g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        m_iMetaType = pathfinder->GetMetaId();
        for (int i = 0; i < m_iNrOfPoints; ++i)
        {
            auto& node = m_pMetaNodes[i];
            node.m_Data = reinterpret_cast<void*>(static_cast<std::uintptr_t>(i));
            node.m_Type = m_iMetaType;
            PF4::ZLocation location;
            pathfinder->MapLocation(m_pPoints[i]->m_vPosition, location);
            pathfinder->AddNode(&node, location);
        }
        if (m_iNrOfPoints > 0)
            static_cast<ZHM3GameData*>(g_pGameData)->m_rCoverList = GetRef();
    }
    void ZHM3CoverList::TimeUpdate()
    {
        if (!m_iOccupiedCovers)
        {
            DeactivateTimeUpdate();
            return;
        }
        for (int i = 0; i < 3; ++i)
        {
            m_pPoints[m_aOccupied[m_iUpdateCursor]]->CheckCover();
            if (++m_iUpdateCursor >= m_iOccupiedCovers)
            {
                m_iUpdateCursor = 0;
                return;
            }
        }
    }
    bool ZHM3CoverList::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZBaseConRout::PostLoad(stream);
        if (stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
        {
            stream.Exchange("m_iOccupiedCovers", m_iOccupiedCovers);
            for (int i = 0; i < m_iOccupiedCovers; ++i)
            {
                stream.Exchange("OccupiedCoverIndx", m_aOccupied[i]);
                ZREF reference;
                stream.Exchange("rOwner", reference);
                auto* point = GetCoverPoint(m_aOccupied[i]);
                point->m_pOwner = ZGEOM::RefToPtr(reference);
                stream.Exchange("rThreat", reference);
                point->m_pThreat = ZGEOM::RefToPtr(reference);
            }
        }
        return result;
    }
    void ZHM3CoverList::PostSave(ISerializerStream& stream)
    {
        if (stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
        {
            stream.Exchange("m_iOccupiedCovers", m_iOccupiedCovers);
            for (int i = 0; i < m_iOccupiedCovers; ++i)
            {
                stream.Exchange("OccupiedCoverIndx", m_aOccupied[i]);
                auto* point = GetCoverPoint(m_aOccupied[i]);
                auto reference = RefOf(point->m_pOwner);
                stream.Exchange("rOwner", reference);
                reference = RefOf(point->m_pThreat);
                stream.Exchange("rThreat", reference);
            }
        }
    }
    ZHM3CoverPoint* ZHM3CoverList::GetCoverPoint(int index) { return m_pPoints[index]; }
    int ZHM3CoverList::IsPointInOccupiedList(int index)
    {
        ZASSERT(index >= 0 && index < m_iNrOfPoints);
        for (int i = 0; i < m_iOccupiedCovers; ++i)
            if (m_aOccupied[i] == index)
                return i;
        return -1;
    }
    bool ZHM3CoverList::AddOccupiedCover(int index)
    {
        ZASSERT(index >= 0 && index < m_iNrOfPoints);
        if (IsPointInOccupiedList(index) != -1 || m_iOccupiedCovers >= 49)
            return false;
        if (!m_iOccupiedCovers)
            ActivateTimeUpdate(0.0f);
        m_aOccupied[m_iOccupiedCovers++] = index;
        return true;
    }
    bool ZHM3CoverList::RemoveOccupiedCover(int index)
    {
        ZASSERT(index >= 0 && index < m_iNrOfPoints);
        const int occupied = IsPointInOccupiedList(index);
        if (occupied == -1)
            return false;
        m_aOccupied[occupied] = m_aOccupied[m_iOccupiedCovers - 1];
        --m_iOccupiedCovers;
        return true;
    }
    void ZHM3CoverList::ReleaseCover(int index)
    {
        ZASSERT(index >= 0 && index < m_iNrOfPoints);
        if (auto* point = GetCoverPoint(index))
            if (RemoveOccupiedCover(index))
                point->ReleaseCover();
    }
    void ZHM3CoverList::ReleaseCoversOccupiedBy(ZGEOM* owner)
    {
        // PC increments the cursor even after the occupied list's swap-remove.
        for (int i = 0; i < m_iOccupiedCovers; ++i)
            if (GetCoverPoint(m_aOccupied[i])->m_pOwner == owner)
                ReleaseCover(m_aOccupied[i]);
    }
    void ZHM3CoverList::OccupyCover(int index, ZREF actor, ZREF threat)
    {
        auto* owner = ZGEOM::RefToPtr(actor);
        auto* target = ZGEOM::RefToPtr(threat);
        ZASSERT(owner);
        ZASSERT(index >= 0 && index < m_iNrOfPoints);
        if (auto* point = GetCoverPoint(index))
        {
            ReleaseCoversOccupiedBy(owner);
            if (AddOccupiedCover(index))
                point->OccupyCover(owner, target);
        }
    }
    int ZHM3CoverList::GetPissCoverIndx(ZREF actor, float distance)
    {
        auto* geom = ZGEOM::RefToPtr(actor);
        if (!geom)
            return -1;
        ZVector3 position;
        geom->GetWorldPosition(position);
        PF4::ZLocation location;
        g_pSysInterface->m_pEngineData->m_pPathfinder4Data->MapLocation(position, location);
        PF4::ZInterface::ZResult results[40];
        const int count = g_pSysInterface->m_pEngineData->m_pEntityTracker->GetClosest(location, results, 40, distance, m_iMetaType);
        int best = -1;
        double closestDistance = distance;
        for (int i = 0; i < count; ++i)
        {
            auto* node = results[i].pNode;
            if (node->m_Type == m_iMetaType)
            {
                const int index = CoverIndex(node);
                const int type = GetCoverPoint(index)->GetCoverType();
                if ((type == 3 || type == 2) && closestDistance > results[i].fDistance)
                {
                    best = index;
                    closestDistance = results[i].fDistance;
                }
            }
        }
        return best;
    }
    int ZHM3CoverList::GetBestCoverIndx(ZREF actor, const ZVector3& threat, float distance, eDirection direction, ZGEOM* target)
    {
        auto* geom = ZGEOM::RefToPtr(actor);
        if (!geom)
            return -1;
        ZVector3 position;
        geom->GetWorldPosition(position);
        PF4::ZLocation location;
        g_pSysInterface->m_pEngineData->m_pPathfinder4Data->MapLocation(position, location);
        PF4::ZInterface::ZResult results[40];
        const int count = g_pSysInterface->m_pEngineData->m_pEntityTracker->GetClosest(location, results, 40, distance, m_iMetaType);
        int best = -1;
        float bestQuality = -1.0f;
        for (int i = 0; i < count; ++i)
        {
            auto* node = results[i].pNode;
            if (node->m_Type != m_iMetaType)
                continue;
            auto* point = GetCoverPoint(CoverIndex(node));
            if (!point->IsCoverFree() || !point->IsCover(threat))
                continue;
            bool allowed = true;
            switch (direction)
            {
                case eDirection_TOWARDS: allowed = point->IsCoverBetween(position, threat); break;
                case eDirection_AWAY: allowed = point->IsCoverAwayFromThreat(position, threat); break;
                case eDirection_FLANKING: allowed = point->IsCoverFlankingThreat(position, threat, target); break;
                default: break;
            }
            if (allowed)
            {
                const double quality = point->GetQuality(threat) * (1.0 - static_cast<double>(results[i].fDistance) / distance);
                if (quality > bestQuality && quality > 0.1)
                {
                    bestQuality = static_cast<float>(quality);
                    best = CoverIndex(node);
                }
            }
        }
        return best;
    }
    int ZHM3CoverList::GetBestCoverIndx(ZREF actor, ZREF threat, float distance, eDirection direction)
    {
        auto* target = ZGEOM::RefToPtr(threat);
        if (!actor || !target)
            return -1;
        ZVector3 position;
        target->GetWorldPosition(position);
        const int index = GetBestCoverIndx(actor, position, distance, direction, target);
        if (index != -1)
            OccupyCover(index, actor, threat);
        return index;
    }
    int ZHM3CoverList::getCoversIndexesAroundPos(const ZVector3& position, float distance, int capacity, int* indexes)
    {
        PF4::ZLocation location;
        g_pSysInterface->m_pEngineData->m_pPathfinder4Data->MapLocation(position, location);
        PF4::ZInterface::ZResult results[40];
        const int count = g_pSysInterface->m_pEngineData->m_pEntityTracker->GetClosest(location, results, 40, distance, m_iMetaType);
        int found = 0, lowestIndex = 0;
        float lowestQuality = 10.0f;
        for (int i = 0; i < count; ++i)
        {
            auto* node = results[i].pNode;
            if (node->m_Type != m_iMetaType)
                continue;
            auto* point = GetCoverPoint(CoverIndex(node));
            if (!point->IsCoverFree() || !point->IsCover(position))
                continue;
            if (found < capacity)
            {
                indexes[found++] = CoverIndex(node);
                const float quality = point->GetQuality(position);
                if (quality < lowestQuality)
                {
                    lowestQuality = quality;
                    lowestIndex = found - 1;
                }
            }
            else if (point->GetQuality(position) > lowestQuality)
            {
                indexes[lowestIndex] = CoverIndex(node);
                lowestQuality = 10.0f;
                for (int j = 0; j < capacity; ++j)
                {
                    const float quality = GetCoverPoint(indexes[j])->GetQuality(position);
                    if (quality < lowestQuality)
                    {
                        lowestQuality = quality;
                        lowestIndex = j;
                    }
                }
            }
        }
        return found;
    }

    namespace CoverListProperties
    {
        static RTP::ZDataProperty<int> Cursor{.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int, .m_Offset = CLASS_PROPERTY(ZHM3CoverList, m_iUpdateCursor)};
    }
    DEFINE_ROUT_CLASS_NAMED(ZHM3CoverList, ZGEOM, CoverList, 24, 0, 0x0080A95C,
        CoverListProperties::Cursor, ZBaseConRout, nullptr);
}
