#include <BloodMoney/Game/Elevator/CElevatorTarget.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace ElevatorTargetProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> Name{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_szName", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(CElevatorTarget, m_szName)};
    }

    const Glacier::RTP::ZPropertyInfo& CElevatorTarget::GetProperties() const
    {
        return Info;
    }

    void CElevatorTarget::Init()
    {
        m_dwGetNameMsg.m_Value = Glacier::g_pEngineData->RegisterZMsg("GetName", 0, __FILE__, __LINE__);
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->Hide(true);
    }

    int CElevatorTarget::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        if (command == m_dwGetNameMsg.m_Value)
            *static_cast<const char**>(data) = m_szName.c_str();
        return 0;
    }

    DEFINE_ROUT_CLASS(CElevatorTarget, ZGEOM, ElevatorTarget, 32, 10,
        0x00808920, ElevatorTargetProperties::Name, Glacier::ZEventBase);
}
