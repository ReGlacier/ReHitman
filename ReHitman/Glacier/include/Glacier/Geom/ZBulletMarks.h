#pragma once

#include <Glacier/Geom/ZProjectMarks.h>

namespace Glacier
{
    class ZBulletMarks : public ZProjectMarks
    {
    public:
        DECLARE_GEOM_CLASS(ZBulletMarks, 0x2000EEu);
        static constexpr uint32_t MAX_NR_MARKS = 64;
        static constexpr uint32_t MAX_NR_MARK_TYPES = 32;
        static constexpr uint32_t MAX_PRECALC_PRIMS = 64;

        ZBulletMarks(const char* name, ZBaseGeom* baseGeom);
        ~ZBulletMarks() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;

        void CreateBulletMark(const COLI* collision, uint32_t sourcePrim, float size, float rotation);

        uint32_t m_ProjectMarksIds[MAX_NR_MARKS];    // +0x064
        uint8_t m_ActivePrims[MAX_NR_MARKS];         // +0x164
        uint32_t m_RemovePrims[MAX_NR_MARKS];        // +0x1A4
        int32_t m_StartFrame[MAX_NR_MARKS];          // +0x2A4
        uint32_t m_PreCalcPrims[MAX_PRECALC_PRIMS];  // +0x3A4
    };

    RE_VERIFY_SIZE(ZBulletMarks, 0x4A4);
    RE_VERIFY_OFFSET(ZBulletMarks, m_ProjectMarksIds, 0x64);
    RE_VERIFY_OFFSET(ZBulletMarks, m_ActivePrims, 0x164);
    RE_VERIFY_OFFSET(ZBulletMarks, m_RemovePrims, 0x1A4);
    RE_VERIFY_OFFSET(ZBulletMarks, m_StartFrame, 0x2A4);
    RE_VERIFY_OFFSET(ZBulletMarks, m_PreCalcPrims, 0x3A4);
}
