#pragma once

#include <Glacier/Geom/ZProjectMarks.h>

namespace Glacier
{
    class ZBloodSplatters : public ZProjectMarks
    {
    public:
        DECLARE_GEOM_CLASS(ZBloodSplatters, 0x2000F1u);
        static constexpr uint32_t MAX_NR_MARKS = 32;

        struct SBloodSplatterData
        {
            ZVector3 m_vStartPos;
            ZVector3 m_vDirAndLength;
            uint32_t m_lSourcePrim;
            float m_fSize;
            float m_fSlideCount;
            uint8_t m_bFadeDown : 1;
            uint8_t m_bSlide : 1;
            uint8_t m_bOverrideVisibility : 1;
            uint8_t m_ReservedFlags : 5;
            RE_ADD_PADDING(3);

            void Clear();
        };

        ZBloodSplatters(const char* name, ZBaseGeom* baseGeom);
        ~ZBloodSplatters() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void LoadSave(ISerializerStream& stream, bool saving) override;
        void ClassInit() override;
        void ClassFrameUpdate() override;
        void CallBack(ZDecalCallBack* decal, uint32_t mark) override;

        uint32_t CreateBloodSplatter(const COLI* collision, uint32_t sourcePrim, float size,
            bool fadeDown, bool slide, bool overrideVisibility);
        static bool MakeBloodSplatterColiCheck(const ZVector3& position,
            const ZVector3& direction, COLI& collision);
        void RestoreBloodSplatters();

        float m_fFadeDownSize[MAX_NR_MARKS];          // 0x064
        float m_fSlideCount[MAX_NR_MARKS];            // 0x0E4
        uint32_t m_ProjectMarksIds[MAX_NR_MARKS];     // 0x164
        uint8_t m_ActivePrims[MAX_NR_MARKS];          // 0x1E4
        uint32_t m_RemovePrims[MAX_NR_MARKS];         // 0x204
        int32_t m_StartFrame[MAX_NR_MARKS];           // 0x284
        SBloodSplatterData m_MarkData[MAX_NR_MARKS];  // 0x304
        bool m_bMarksRestored;                       // 0x804
        RE_ADD_PADDING(3);
        float m_fSlideFactor;                        // 0x808
        uint32_t m_PreCalcPrims[MAX_NR_MARKS];        // 0x80C

    protected:
        void FadeMark(uint32_t mark, float fade) override;
        void RemoveMark(uint32_t mark) override;
        void RunMark(int mark) override;
    };

    RE_VERIFY_SIZE(ZBloodSplatters::SBloodSplatterData, 0x28);
    RE_VERIFY_OFFSET(ZBloodSplatters::SBloodSplatterData, m_vStartPos, 0x00);
    RE_VERIFY_OFFSET(ZBloodSplatters::SBloodSplatterData, m_vDirAndLength, 0x0C);
    RE_VERIFY_OFFSET(ZBloodSplatters::SBloodSplatterData, m_lSourcePrim, 0x18);
    RE_VERIFY_OFFSET(ZBloodSplatters::SBloodSplatterData, m_fSize, 0x1C);
    RE_VERIFY_OFFSET(ZBloodSplatters::SBloodSplatterData, m_fSlideCount, 0x20);
    RE_VERIFY_SIZE(ZBloodSplatters, 0x88C);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_fFadeDownSize, 0x64);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_fSlideCount, 0xE4);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_ProjectMarksIds, 0x164);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_ActivePrims, 0x1E4);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_RemovePrims, 0x204);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_StartFrame, 0x284);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_MarkData, 0x304);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_bMarksRestored, 0x804);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_fSlideFactor, 0x808);
    RE_VERIFY_OFFSET(ZBloodSplatters, m_PreCalcPrims, 0x80C);
}
