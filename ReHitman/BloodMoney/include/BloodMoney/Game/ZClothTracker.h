#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/ZArray.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman 
{
    struct SClothInfo 
    {
        Glacier::ZREF rHitmanAs;
        float fDisguiseQuality;
        bool bDisguiseBlown;
        bool m_bPad[3];
    };

    struct SInspector 
    {
        Glacier::ZREF rSeerActor;
        float fQuality;
        struct ZHM3ActorProperties* rt_pActorProperty;
        int8_t iClothIdx; // PC accesses sign-extend this byte

        union {
            unsigned char mask;
            struct {
                unsigned char bInvestigating : 1;
                unsigned char bKnownCloth : 1;
                unsigned char bNotorietyBlowCover : 1;
            };
        };
        RE_ADD_PADDING(2);
    };

    // PC 0x5BCFE0: ScriptSend_Perception's synchronous 0x28-byte packet.
    struct SClothPerception
    {
        int32_t iEvent;
        float fDistance;
        Glacier::ZVector3 vPosition;
        Glacier::ZREF rPlayer;
        int32_t iState;
        Glacier::ZREF rSuit;
        float fTime;
        int32_t iExtra;
    };
    RE_VERIFY_SIZE(SClothPerception, 0x28);
    RE_VERIFY_OFFSET(SClothPerception, fDistance, 0x4);
    RE_VERIFY_OFFSET(SClothPerception, vPosition, 0x8);
    RE_VERIFY_OFFSET(SClothPerception, rPlayer, 0x14);
    RE_VERIFY_OFFSET(SClothPerception, iState, 0x18);
    RE_VERIFY_OFFSET(SClothPerception, rSuit, 0x1C);
    RE_VERIFY_OFFSET(SClothPerception, fTime, 0x20);
    RE_VERIFY_OFFSET(SClothPerception, iExtra, 0x24);

    struct ZClothTracker : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
        DECLARE_ROUT_CLASS(ZClothTracker, ZGEOM, ClothTracker, 48, 0);

        ZClothTracker();
        ~ZClothTracker() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void FrameUpdate() override;
        void CalculateNotorietyModifiers();
        STATIC_CLASS_VAR(ZClothTracker, uint32_t, s_debugInspectors);

        // methods
        // PC 0x5BD270. Index of the cloth-info entry matching rHitmanAs, -1 when absent.
        uint32_t GetClothInfoIndex(Glacier::ZREF rHitmanAs);

        // PC 0x5BD2D0. Index of the inspector entry for (rHitmanAs, rInspector), -1 when absent.
        int GetInspectorIndex(Glacier::ZREF rHitmanAs, uint32_t rInspector);

        // PC 0x5BD6C0. Appends the inspector entry for seer actor rSeerActor.
        bool AddInspector(uint32_t rSeerActor, Glacier::ZREF rHitmanAs);

        // PC 0x5BD600. Initial disguise quality comes from the current suit's EDressQuality.
        void AddClothInfo(Glacier::ZREF rHitmanAs);

        Glacier::ZArray<SClothInfo> m_Clothes;
        Glacier::ZArray<SInspector> m_Inspectors;

        float m_fInspectTime;
        float m_fDiffSpeedMult;
        float m_fDiffForgetMult;
        float m_fDiffSeeThroughDisguiseDistance;

        int m_iNotoriety;
        float m_fNotorietySpeedMult;
        float m_fNotorietyDistMult;
        int m_iCurrInspectCloth;
    };
    RE_VERIFY_SIZE(SClothInfo, 0xC);
    RE_VERIFY_SIZE(SInspector, 0x10);
    RE_VERIFY_OFFSET(SInspector, iClothIdx, 0xC);
    RE_VERIFY_OFFSET(SInspector, mask, 0xD);
    RE_VERIFY_SIZE(ZClothTracker, 0x88);
    RE_VERIFY_OFFSET(ZClothTracker, m_Clothes, 0x30);
    RE_VERIFY_OFFSET(ZClothTracker, m_Inspectors, 0x4C);
    RE_VERIFY_OFFSET(ZClothTracker, m_fInspectTime, 0x68);
    RE_VERIFY_OFFSET(ZClothTracker, m_fDiffSpeedMult, 0x6C);
    RE_VERIFY_OFFSET(ZClothTracker, m_fDiffForgetMult, 0x70);
    RE_VERIFY_OFFSET(ZClothTracker, m_fDiffSeeThroughDisguiseDistance, 0x74);
    RE_VERIFY_OFFSET(ZClothTracker, m_iNotoriety, 0x78);
    RE_VERIFY_OFFSET(ZClothTracker, m_fNotorietySpeedMult, 0x7C);
    RE_VERIFY_OFFSET(ZClothTracker, m_fNotorietyDistMult, 0x80);
    RE_VERIFY_OFFSET(ZClothTracker, m_iCurrInspectCloth, 0x84);
}