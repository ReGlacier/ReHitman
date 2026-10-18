#pragma once

#include <Glacier/Geom/ZProjectMarks.h>

namespace Hitman
{
    struct ZBloodTrails : Glacier::ZProjectMarks
    {
        DECLARE_GEOM_CLASS(ZBloodTrails, 0x200111u);
        static constexpr uint32_t MAX_NR_MARKS = 32;

        ZBloodTrails(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZBloodTrails() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        void ClassInit() override;
        void ClassFrameUpdate() override;

        uint32_t CreateBloodTrail(const Glacier::COLI* collision, float size, float angle);
        bool MakeBloodTrailColiCheck(const Glacier::ZVector3& position, Glacier::COLI& collision) const;
        void RestoreBloodTrails();

        uint32_t m_ProjectMarksIds[MAX_NR_MARKS];       // 0x064
        uint8_t m_ActivePrims[MAX_NR_MARKS];            // 0x0E4
        uint32_t m_RemovePrims[MAX_NR_MARKS];           // 0x104
        int32_t m_StartFrame[MAX_NR_MARKS];             // 0x184
        float m_fRunFrameTime[MAX_NR_MARKS];            // 0x204
        Glacier::ZVector3 m_vTrailMarkPosition[MAX_NR_MARKS]; // 0x284
        float m_fTrailMarkAngle[MAX_NR_MARKS];          // 0x404
        float m_fTrailMarkSize[MAX_NR_MARKS];           // 0x484
        int32_t m_iBloodTrailsProperty;                 // 0x504
        RE_ADD_PADDING(4);                             // 0x508
        bool m_bMarksRestored;                         // 0x50C
        RE_ADD_PADDING(3);
        uint32_t m_PreCalcPrims[MAX_NR_MARKS];          // 0x510

    protected:
        void RemoveMark(uint32_t mark) override;
        void RunMark(int mark) override;
    };

    RE_VERIFY_SIZE(ZBloodTrails, 0x590);
    RE_VERIFY_OFFSET(ZBloodTrails, m_ProjectMarksIds, 0x64);
    RE_VERIFY_OFFSET(ZBloodTrails, m_ActivePrims, 0xE4);
    RE_VERIFY_OFFSET(ZBloodTrails, m_RemovePrims, 0x104);
    RE_VERIFY_OFFSET(ZBloodTrails, m_StartFrame, 0x184);
    RE_VERIFY_OFFSET(ZBloodTrails, m_fRunFrameTime, 0x204);
    RE_VERIFY_OFFSET(ZBloodTrails, m_vTrailMarkPosition, 0x284);
    RE_VERIFY_OFFSET(ZBloodTrails, m_fTrailMarkAngle, 0x404);
    RE_VERIFY_OFFSET(ZBloodTrails, m_fTrailMarkSize, 0x484);
    RE_VERIFY_OFFSET(ZBloodTrails, m_iBloodTrailsProperty, 0x504);
    RE_VERIFY_OFFSET(ZBloodTrails, m_bMarksRestored, 0x50C);
    RE_VERIFY_OFFSET(ZBloodTrails, m_PreCalcPrims, 0x510);
}
