#pragma once

#include <Glacier/Geom/ZProjectMarks.h>
#include <Glacier/ZREF.h>
#include <Glacier/ReGlacier.h>
#include <cstdint>


namespace Glacier
{
    // fwds
    struct COLI;

    /**
     * @brief Projected blood-stain decals (Hitman Blood Money, zprojectmarks.cpp).
     *
     * Layout taken from the PC binary. ZBloodStains::CreateBloodStain (PC 0x4F65D0)
     * writes a 28-byte per-mark record at this+0x284 with a stride of 28 bytes for
     * up to m_lMaxNrMarks (32) marks, so the PC class owns an SBloodStainData array
     * at +0x284 and is 0x604 bytes long. The inherited ZProjectMarks offsets are the
     * PC ones (base 0x64); the earlier PS2-derived model (base 0x68, trailing
     * m_fRunMarkMultiplier/m_PreCalcPrims at 0x288/0x28C, total 0x30C) does not match
     * the PC code, which indexes m_fRunFrameTime at +0x204.
     */
    class ZBloodStains : public ZProjectMarks
    {
    public:
        // constants
        static constexpr uint32_t MAX_NR_MARKS = 32;

        // types
        /**
         * @brief Per-mark record written by CreateBloodStain (PC 0x4F65D0, the 0x1C-byte
         *        qmemcpy source): stain position, prim, requested size, per-prim run
         *        time and the suppress-seeable flag in bit 0.
         */
        struct SBloodStainData
        {
            ZVector3 lp;            // +0x00
            uint32_t lPrim;         // +0x0C
            float fSize;            // +0x10
            float fRunTime;         // +0x14
            uint32_t lFlags;        // +0x18 (bit 0: bSuppressSeeable)
        };
        static_assert(sizeof(SBloodStainData) == 0x1C);

        // static
        static const uint32_t Default_PreCalcPrims[MAX_NR_MARKS];

        // vtbl
        ~ZBloodStains() override;

        // RTP::cBase
        const RTP::ZPropertyInfo& GetProperties() const override;

        // ZGEOM
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassFrameUpdate() override;
        void CallBack(ZDecalCallBack* pDecal, uint32_t lValue) override;

        // methods
        ZBloodStains(const char* psName, ZBaseGeom* pBaseGeom);

        /**
         * @brief Tests the given position against the world collision and returns the
         *        ZREF of the geom hit by a line cast straight down (-200).
         *
         * PC 0x4F5D00; cross-checked against XBOX_KL2 0x823F5028,
         * XBOX_MiniNinjas 0x821C75C8 and iOS 0x1003652EC. All three PC call sites
         * (ZActor::ShootIntoGround 0x507A70, ZProjectileBase::ShotImpact 0x54012D,
         * ZHM3Actor::CreateBloodPoolAndCheckRetry 0x63C476) feed the result to
         * ZGEOM::RefToPtr() / ZEngineDataBase::GeomRefToPtr(), so the hit geom ref
         * is returned (0 on a miss).
         */
        ZREF MakeBloodStainColiCheck(const float* pPos, COLI& rColi) const;

        uint32_t CreateBloodStain(const COLI* pColi, uint32_t lPrim, float fMarkSize, bool bSuppressSeeable = false);

    protected:
        void RunMark(int lMark) override;

    public:
        // members
        uint32_t m_ProjectMarksIds[MAX_NR_MARKS];   // +0x64
        uint8_t m_ActivePrims[MAX_NR_MARKS];        // +0xE4
        uint32_t m_RemovePrims[MAX_NR_MARKS];       // +0x104
        int32_t m_StartFrame[MAX_NR_MARKS];         // +0x184
        float m_fRunFrameTime[MAX_NR_MARKS];        // +0x204
        SBloodStainData m_MarkData[MAX_NR_MARKS];   // +0x284
    };
    RE_VERIFY_SIZE(ZBloodStains, 0x604);
    RE_VERIFY_OFFSET(ZBloodStains, m_ProjectMarksIds, 0x64);
    RE_VERIFY_OFFSET(ZBloodStains, m_ActivePrims, 0xE4);
    RE_VERIFY_OFFSET(ZBloodStains, m_RemovePrims, 0x104);
    RE_VERIFY_OFFSET(ZBloodStains, m_StartFrame, 0x184);
    RE_VERIFY_OFFSET(ZBloodStains, m_fRunFrameTime, 0x204);
    RE_VERIFY_OFFSET(ZBloodStains, m_MarkData, 0x284);
}
