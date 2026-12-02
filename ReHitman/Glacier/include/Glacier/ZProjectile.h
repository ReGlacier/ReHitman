#pragma once

#include <Glacier/EventBase/ZBaseConRout.h>
#include <Glacier/ZProjectileBase.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/CProjectileActivate.h>


namespace Glacier
{
    class ZProjectile : public ZProjectileBase
    {
    public:
        // PC 0x7FD3FC / 0x7FD400: under-fire warning tuning.
        STATIC_CLASS_VAR(ZProjectile, float, m_fWarningStartRadius);
        STATIC_CLASS_VAR(ZProjectile, float, m_fWarningAngle);

        DECLARE_ROUT_CLASS(ZProjectile, ZGEOM, Projectile, 48, 0);

        ZProjectile();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void SetProjectileInfo(CProjectileActivate const* pInfo) override;
        void ShotImpact(COLI* pColi) override;
        void FrameUpdate() override;
        void Reset() override;

        // RTP virtual can-penetrate accessors (PC 0x816BF0, bool).
        void GetCanPenetrate(bool& value);
        void SetCanPenetrate(const bool& value);

        // PC 0x53EDC0: nearest door group owning SingleDoor/MultiDoor.
        ZGEOM* GetDoorGeom(ZGEOM* pRoot);
        // PC 0x53F580: warn actors inside the projectile's cone.
        void SendUnderFireWarning(float fStartRadius, float fAngle);

        // size is 0x84 (base size is 0x58)
        uint32_t m_rFlyBySound;
        float m_fMetersPerSecond;
        float m_fTravelDistance;
        float m_fMaxTravelDistance;
        uint32_t m_rLastRefHit;
        float m_fRemFrameTime;
        ZVector3 m_vOrigin;
        int32_t m_nHitCount;
        uint16_t m_msgUnderFire;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(ZProjectile, 0x84);
}
