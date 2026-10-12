#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/ZArray.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>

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
        unsigned char iClothIdx;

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

    struct ZClothTracker : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
        // methods
        // PC 0x5BD270. Index of the cloth-info entry matching rHitmanAs, -1 when absent.
        uint32_t GetClothInfoIndex(Glacier::ZREF rHitmanAs);

        // PC 0x5BD2D0. Index of the inspector entry for (rHitmanAs, rInspector), -1 when absent.
        int GetInspectorIndex(Glacier::ZREF rHitmanAs, uint32_t rInspector);

        // PC 0x5BD6C0. Appends the inspector entry for seer actor rSeerActor.
        bool AddInspector(uint32_t rSeerActor, Glacier::ZREF rHitmanAs);

        // PC 0x5BD600 (unnamed in the binary). Appends a cloth-info entry whose disguise
        // quality depends on the current difficulty level.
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
    RE_VERIFY_SIZE(ZClothTracker, 0x88);
}