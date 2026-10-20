#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZBitfield.h>
#include <BloodMoney/Game/LevelControls/ESecurityZone.h>

namespace Hitman
{
    class ZZoneControl : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZZoneControl, ZGEOM, ZoneControl, 0, 0);

        ZZoneControl();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void CopyData(const Glacier::ZEventBase* source) override;

        void GetSecurityZonePatch(int& value);
        void SetSecurityZonePatch(const int& value);

        Glacier::ZBitfield<ESecurityZone> m_eZone;
        Glacier::REFTAB m_Rooms;
    };
    RE_VERIFY_SIZE(ZZoneControl, 0x50);
    RE_VERIFY_OFFSET(ZZoneControl, m_eZone, 0x30);
    RE_VERIFY_OFFSET(ZZoneControl, m_Rooms, 0x34);
}
