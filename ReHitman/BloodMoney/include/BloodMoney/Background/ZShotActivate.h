#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Glacier
{
    class ZShotActivate : public CBaseEvent<ZSTDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZShotActivate, ZSTDOBJ, ShotActivate, 0, 0);

        STATIC_CLASS_VAR(ZShotActivate, ZMessageResolver, s_msgProjectileHit);
        STATIC_CLASS_VAR(ZShotActivate, ZMessageResolver, s_msgCanPenetrate);
        STATIC_CLASS_VAR(ZShotActivate, ZMessageResolver, s_msgAdjustSoundGraph);
        STATIC_CLASS_VAR(ZShotActivate, ZMessageResolver, s_msgNotifyDuplicateGeom);
        STATIC_CLASS_VAR(ZShotActivate, ZMessageResolver, s_msgActivate);
        STATIC_CLASS_VAR(ZShotActivate, ZMessageResolver, s_msgExplosionSplash);
        STATIC_CLASS_VAR(ZShotActivate, ZMessageResolver, s_msgExplosionSplashDelayed);

        ZShotActivate();
        ~ZShotActivate() override = default;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void PostInit() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        void End() override;

        virtual void OnActivate();

        void RegisterObjectWithRoom(bool remove);
        void GetrtActivate(REFTAB32& refs);
        void SetrtActivate(const REFTAB32& refs);
        void GetrtDelete(REFTAB32& refs);
        void SetrtDelete(const REFTAB32& refs);

        ZREF* m_pActivate;
        ZREF* m_pDelete;
        int32_t m_iNumActivate;
        int32_t m_iNumDelete;
        bool m_bDoneOnce;
        RE_ADD_PADDING(3);
        ZREF m_rNotifyDuplicateGeom;
        uint8_t m_iExplosionSplashDelayed;
        RE_ADD_PADDING(3);
        float m_fHitpoints;
        float m_fDamageThreshold;
    };

    RE_VERIFY_SIZE(ZShotActivate, 0x54);
    RE_VERIFY_OFFSET(ZShotActivate, m_pActivate, 0x30);
    RE_VERIFY_OFFSET(ZShotActivate, m_pDelete, 0x34);
    RE_VERIFY_OFFSET(ZShotActivate, m_iNumActivate, 0x38);
    RE_VERIFY_OFFSET(ZShotActivate, m_iNumDelete, 0x3C);
    RE_VERIFY_OFFSET(ZShotActivate, m_bDoneOnce, 0x40);
    RE_VERIFY_OFFSET(ZShotActivate, m_rNotifyDuplicateGeom, 0x44);
    RE_VERIFY_OFFSET(ZShotActivate, m_iExplosionSplashDelayed, 0x48);
    RE_VERIFY_OFFSET(ZShotActivate, m_fHitpoints, 0x4C);
    RE_VERIFY_OFFSET(ZShotActivate, m_fDamageThreshold, 0x50);
}
