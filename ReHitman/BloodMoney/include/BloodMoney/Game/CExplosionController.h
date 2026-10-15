#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Geom/ZBaseGeom.h> // ZBaseGeom
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>


namespace Hitman
{
    struct ZHM3Damage;

    class CExplosionController : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CExplosionController, ZGEOM, ExplosionController, 48, 0);

        CExplosionController();
        ~CExplosionController() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void Reset() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void Explode();
        void UpdateExplosion();
        void FinishExplosion();
        void ActivateEffect();
        double CalculateDamage(const ZHM3Damage& damage);
        void ApplyDamage(Glacier::COLI& collision);
        void ProjectileHitEvent(float damage, Glacier::COLI& collision);

        // data
        float m_fMaxDamage;
        float m_fMaxDamageRange;
        float m_fMaxRange;
        Glacier::ZGEOMREF m_rEffectGroup;
        Glacier::ZGEOMREF m_rExplodedGeom;
        Glacier::REFTAB m_rAfterEffectGeomsToActivate;
        Glacier::REFTAB m_rAfterEffectGeomsToInactivate;
        float m_fHitPoints;
        Glacier::ZMsg m_msgDirectActivationMessage;
        bool m_bExploded;
        bool m_bExploding;
        uint32_t m_iNumberOfTargets;
        Glacier::ZBaseGeom* m_pTargets[30];
        uint32_t m_iTargetCheck;

    };
    RE_VERIFY_SIZE(CExplosionController, 0x104);
    RE_VERIFY_OFFSET(CExplosionController, m_fMaxDamage, 0x30);
    RE_VERIFY_OFFSET(CExplosionController, m_fMaxDamageRange, 0x34);
    RE_VERIFY_OFFSET(CExplosionController, m_fMaxRange, 0x38);
    RE_VERIFY_OFFSET(CExplosionController, m_rEffectGroup, 0x3C);
    RE_VERIFY_OFFSET(CExplosionController, m_rExplodedGeom, 0x40);
    RE_VERIFY_OFFSET(CExplosionController, m_rAfterEffectGeomsToActivate, 0x44);
    RE_VERIFY_OFFSET(CExplosionController, m_rAfterEffectGeomsToInactivate, 0x60);
    RE_VERIFY_OFFSET(CExplosionController, m_fHitPoints, 0x7C);
    RE_VERIFY_OFFSET(CExplosionController, m_msgDirectActivationMessage, 0x80);
    RE_VERIFY_OFFSET(CExplosionController, m_bExploded, 0x82);
    RE_VERIFY_OFFSET(CExplosionController, m_bExploding, 0x83);
    RE_VERIFY_OFFSET(CExplosionController, m_iNumberOfTargets, 0x84);
    RE_VERIFY_OFFSET(CExplosionController, m_pTargets, 0x88);
    RE_VERIFY_OFFSET(CExplosionController, m_iTargetCheck, 0x100);
}