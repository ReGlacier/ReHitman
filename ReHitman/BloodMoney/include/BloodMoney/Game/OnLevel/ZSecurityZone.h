#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZSTL/ZBitfield.h>
#include <BloodMoney/Game/LevelControls/ESecurityZone.h>

namespace Hitman
{
    class ZSecurityZone : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZSecurityZone, ZGEOM, SecurityZone, 48, 0);

        ZSecurityZone();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID message, Glacier::ZDATA data) override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void GetSecurityZonePatch(int& value);
        void SetSecurityZonePatch(const int& value);

        uint32_t m_Reserved30;
        bool m_bHitmanInside;
        uint8_t m_Reserved35;
        Glacier::ZMSGID m_msgActivate;
        Glacier::ZMSGID m_msgDeactivate;
        uint16_t m_Reserved3A;
        Glacier::ZBitfield<ESecurityZone> m_eZone;
        bool m_bClearOnExit;
        uint8_t m_Reserved41[3];
    };
    RE_VERIFY_SIZE(ZSecurityZone, 0x44);
    RE_VERIFY_OFFSET(ZSecurityZone, m_bHitmanInside, 0x34);
    RE_VERIFY_OFFSET(ZSecurityZone, m_msgActivate, 0x36);
    RE_VERIFY_OFFSET(ZSecurityZone, m_msgDeactivate, 0x38);
    RE_VERIFY_OFFSET(ZSecurityZone, m_eZone, 0x3C);
    RE_VERIFY_OFFSET(ZSecurityZone, m_bClearOnExit, 0x40);
}
