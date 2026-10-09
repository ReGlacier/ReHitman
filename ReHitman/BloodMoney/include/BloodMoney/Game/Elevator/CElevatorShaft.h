#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>

namespace Hitman
{
    class CElevatorShaft : public Glacier::CBaseEvent<Glacier::ZROOM>
    {
    public:
        DECLARE_ROUT_CLASS(CElevatorShaft, ZROOM, ElevatorShaft, 32, 0);

        STATIC_CLASS_VAR(CElevatorShaft, Glacier::ZMessageResolver, s_msgGetElevatorHouse);

        CElevatorShaft();
        ~CElevatorShaft() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::ZREF m_rElevatorHouse;
    };

    RE_VERIFY_SIZE(CElevatorShaft, 0x34);
    RE_VERIFY_OFFSET(CElevatorShaft, m_rElevatorHouse, 0x30);
}
