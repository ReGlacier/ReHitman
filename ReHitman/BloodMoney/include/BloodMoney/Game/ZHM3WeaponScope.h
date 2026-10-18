#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>

namespace Hitman
{
    // PC vtable 0x7997A4: 36 inherited event slots, no additional virtuals.
    class ZHM3WeaponScope : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3WeaponScope, ZGEOM, ZHM3WeaponScope, 32, 0);

        ZHM3WeaponScope();
        ~ZHM3WeaponScope() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

        // PC reference properties are write-only (shared getter 0x4636F0).
        void GetOverlayReference(Glacier::ZGEOMREF& value);
        void SetScopeOverlay(const Glacier::ZGEOMREF& value);
        void SetUpgradeScopeOverlay1(const Glacier::ZGEOMREF& value);
        void SetUpgradeScopeOverlay2(const Glacier::ZGEOMREF& value);
        void SetRedDotSightScopeOverlay(const Glacier::ZGEOMREF& value);

        Glacier::ZGROUP* m_pScopeOverlay;
        Glacier::ZGROUP* m_pUpgradeScopeOverlay1;
        Glacier::ZGROUP* m_pUpgradeScopeOverlay2;
        Glacier::ZGROUP* m_pRedDotSightScopeOverlay;
    };
    RE_VERIFY_SIZE(ZHM3WeaponScope, 0x40);
    RE_VERIFY_OFFSET(ZHM3WeaponScope, m_pScopeOverlay, 0x30);
    RE_VERIFY_OFFSET(ZHM3WeaponScope, m_pUpgradeScopeOverlay1, 0x34);
    RE_VERIFY_OFFSET(ZHM3WeaponScope, m_pUpgradeScopeOverlay2, 0x38);
    RE_VERIFY_OFFSET(ZHM3WeaponScope, m_pRedDotSightScopeOverlay, 0x3C);
}
