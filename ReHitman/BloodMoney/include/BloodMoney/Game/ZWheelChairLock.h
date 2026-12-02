#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZWheelChairLock : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZWheelChairLock, ZGEOM, WheelChairLock, 48, 0);
        static constexpr Glacier::ZMSGID kDeactivateFrameUpdate = 0x915;

        ZWheelChairLock();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void SetWheelChairOrientation();

        Glacier::ZGEOMREF m_rActor;
        ZHM3Actor* m_pActor;
        uint16_t m_iBoneId;
    };
    RE_VERIFY_SIZE(ZWheelChairLock, 0x3C);
    RE_VERIFY_OFFSET(ZWheelChairLock, m_rActor, 0x30);
    RE_VERIFY_OFFSET(ZWheelChairLock, m_pActor, 0x34);
    RE_VERIFY_OFFSET(ZWheelChairLock, m_iBoneId, 0x38);
}
