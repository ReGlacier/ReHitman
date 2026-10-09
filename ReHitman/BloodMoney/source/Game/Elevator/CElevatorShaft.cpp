#include <BloodMoney/Game/Elevator/CElevatorShaft.h>

#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    CElevatorShaft::CElevatorShaft()
        : m_rElevatorHouse(0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CElevatorShaft::GetProperties() const
    {
        return Info;
    }

    int CElevatorShaft::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZASSERT(s_msgGetElevatorHouse.m_MessageID != 0);
        if (command == s_msgGetElevatorHouse.m_MessageID)
            *static_cast<Glacier::ZREF*>(data) = m_rElevatorHouse;
        return 0;
    }

    DEFINE_ROUT_CLASS(CElevatorShaft, ZROOM, ElevatorShaft, 32, 0,
        0x00808940, nullptr, Glacier::ZEventBase);

    STATIC_CLASS_VAR_IMPL(CElevatorShaft, Glacier::ZMessageResolver, s_msgGetElevatorHouse,
        0x009AEBB0, {"GETELEVATORHOUSE"});
}
