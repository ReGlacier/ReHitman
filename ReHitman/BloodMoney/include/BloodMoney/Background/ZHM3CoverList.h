#pragma once

#include <BloodMoney/Background/ZHM3CoverPoint.h>
#include <Glacier/EventBase/ZBaseConRout.h>
#include <Glacier/PF4/ZMetaNode.h>

namespace Hitman
{
    class ZHM3CoverList : public Glacier::ZBaseConRout
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3CoverList);
        ZHM3CoverList();
        ~ZHM3CoverList() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void TimeUpdate() override;
        void PostSave(Glacier::ISerializerStream& stream) override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;

        ZHM3CoverPoint* GetCoverPoint(int index);
        int IsPointInOccupiedList(int index);
        bool AddOccupiedCover(int index);
        bool RemoveOccupiedCover(int index);
        void OccupyCover(int index, Glacier::ZREF actor, Glacier::ZREF threat);
        void ReleaseCover(int index);
        void ReleaseCoversOccupiedBy(Glacier::ZGEOM* owner);
        int GetPissCoverIndx(Glacier::ZREF actor, float distance);
        int GetBestCoverIndx(Glacier::ZREF actor, const Glacier::ZVector3& threat, float distance, Glacier::eDirection direction, Glacier::ZGEOM* target);
        int GetBestCoverIndx(Glacier::ZREF actor, Glacier::ZREF threat, float distance, Glacier::eDirection direction);
        int getCoversIndexesAroundPos(const Glacier::ZVector3& position, float distance, int capacity, int* indexes);

        ZHM3CoverPoint** m_pPoints;                  // 0x30
        ZHM3CoverCorner* m_pCorners;                 // 0x34
        ZHM3CylindricalCover* m_pCylinders;           // 0x38
        ZHM3CoverPoint* m_pNormalCovers;             // 0x3C
        ZHM3LowCover* m_pLowCovers;                  // 0x40
        int32_t m_iNrOfPoints;                       // 0x44
        Glacier::PF4::ZMetaNode* m_pMetaNodes;        // 0x48
        int32_t m_iMetaType;                         // 0x4C
        int32_t m_aOccupied[50];                     // 0x50
        int32_t m_iOccupiedCovers;                   // 0x118
        int32_t m_iUpdateCursor;                     // 0x11C
    };
    RE_VERIFY_SIZE(ZHM3CoverList, 0x120);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_pPoints, 0x30);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_pCorners, 0x34);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_pCylinders, 0x38);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_pNormalCovers, 0x3C);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_pLowCovers, 0x40);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_iNrOfPoints, 0x44);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_pMetaNodes, 0x48);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_iMetaType, 0x4C);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_aOccupied, 0x50);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_iOccupiedCovers, 0x118);
    RE_VERIFY_OFFSET(ZHM3CoverList, m_iUpdateCursor, 0x11C);
}
