#include <BloodMoney/Game/Elevator/CElevatorShaft.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace ElevatorShaftProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ElevatorHouse{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorShaft, m_rElevatorHouse))};
    }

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

    DEFINE_ROUT_CLASS_NAMED(CElevatorShaft, ZROOM, ElevatorShaft, 32, 0,
        0x00808940, ElevatorShaftProperties::ElevatorHouse, Glacier::ZEventBase, nullptr);

    STATIC_CLASS_VAR_IMPL(CElevatorShaft, Glacier::ZMessageResolver, s_msgGetElevatorHouse,
        0x009AEBB0, {"GETELEVATORHOUSE"});
}
