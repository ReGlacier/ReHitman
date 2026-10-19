#pragma once

#include <Glacier/Geom/ZProjectMarks.h>

namespace Glacier
{
    class ZBloodStains : public ZProjectMarks
    {
    public:
        DECLARE_GEOM_CLASS(ZBloodStains, 0x2000EFu);
        static constexpr uint32_t MAX_NR_MARKS = 32;

        struct SBloodStainData
        {
            ZVector3 lp;
            uint32_t lPrim;
            float fSize;
            float fRunTime;
            uint32_t lFlags; // Bit 0: override visibility.

            void Clear();
        };

        ZBloodStains(const char* name, ZBaseGeom* baseGeom);
        ~ZBloodStains() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void LoadSave(ISerializerStream& stream, bool saving) override;
        void ClassInit() override;
        void ClassFrameUpdate() override;
        void CallBack(ZDecalCallBack* decal, uint32_t mark) override;

        static bool MakeBloodStainColiCheck(const float* position, COLI& collision);
        uint32_t CreateBloodStain(const COLI* collision, uint32_t sourcePrim,
            float size, bool overrideVisibility = false);
        void RestoreBloodStains();

        uint32_t m_ProjectMarksIds[MAX_NR_MARKS];  // 0x064
        uint8_t m_ActivePrims[MAX_NR_MARKS];       // 0x0E4
        uint32_t m_RemovePrims[MAX_NR_MARKS];      // 0x104
        int32_t m_StartFrame[MAX_NR_MARKS];        // 0x184
        float m_fRunFrameTime[MAX_NR_MARKS];       // 0x204
        SBloodStainData m_MarkData[MAX_NR_MARKS];  // 0x284
        bool m_bMarksRestored;                    // 0x604
        RE_ADD_PADDING(7);                       // 0x605..0x60B: reserved, unused storage.
        uint32_t m_PreCalcPrims[MAX_NR_MARKS];     // 0x60C

    protected:
        void RemoveMark(uint32_t mark) override;
        void RunMark(int mark) override;
    };

    RE_VERIFY_SIZE(ZBloodStains::SBloodStainData, 0x1C);
    RE_VERIFY_OFFSET(ZBloodStains::SBloodStainData, lp, 0x00);
    RE_VERIFY_OFFSET(ZBloodStains::SBloodStainData, lPrim, 0x0C);
    RE_VERIFY_OFFSET(ZBloodStains::SBloodStainData, fSize, 0x10);
    RE_VERIFY_OFFSET(ZBloodStains::SBloodStainData, fRunTime, 0x14);
    RE_VERIFY_OFFSET(ZBloodStains::SBloodStainData, lFlags, 0x18);
    RE_VERIFY_SIZE(ZBloodStains, 0x68C);
    RE_VERIFY_OFFSET(ZBloodStains, m_ProjectMarksIds, 0x64);
    RE_VERIFY_OFFSET(ZBloodStains, m_ActivePrims, 0xE4);
    RE_VERIFY_OFFSET(ZBloodStains, m_RemovePrims, 0x104);
    RE_VERIFY_OFFSET(ZBloodStains, m_StartFrame, 0x184);
    RE_VERIFY_OFFSET(ZBloodStains, m_fRunFrameTime, 0x204);
    RE_VERIFY_OFFSET(ZBloodStains, m_MarkData, 0x284);
    RE_VERIFY_OFFSET(ZBloodStains, m_bMarksRestored, 0x604);

    RE_VERIFY_OFFSET(ZBloodStains, m_PreCalcPrims, 0x60C);
}
