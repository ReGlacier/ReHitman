#include <Glacier/EventBase/ZRelayMessage.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    // PC factory 0x53A760 constructs only the base; RTP supplies the own fields.
    ZRelayMessage::ZRelayMessage() = default;
    ZRelayMessage::~ZRelayMessage() = default;

    const RTP::ZPropertyInfo& ZRelayMessage::GetProperties() const
    {
        return Info;
    }

    // PC 0x53A450 intentionally leaves m_bRecursive and the base state untouched.
    void ZRelayMessage::CopyData(const ZEventBase* source)
    {
        const auto* relay = static_cast<const ZRelayMessage*>(source);
        m_MessageID = relay->m_MessageID;
        m_Message = relay->m_Message;
        m_rObject = relay->m_rObject;
    }

    // PC 0x53A570. Both zero IDs select pass-through, except a matching input
    // still follows the normal remapping branch (including command zero).
    int ZRelayMessage::Command(ZMSGID command, ZDATA data)
    {
        ZMSGID output;
        if (command == m_MessageID)
            output = m_Message;
        else if (m_MessageID == 0 && m_Message == 0)
            output = command;
        else
            return 0;

        auto* target = ZGEOM::RefToPtr(m_rObject);
        if (target && m_bRecursive && target->IsDerivedFrom<ZGROUP>())
        {
            target->SendCommandRecursive(output, data, nullptr);
        }
        else
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(m_rObject, output, data);
        }
        return 0;
    }

    namespace RelayMessageProperties
    {
        static RTP::ZDataProperty<bool> Recursive{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZRelayMessage, m_bRecursive)};
        static RTP::ZDataProperty<ZGEOMREF> Object{
            .m_Node = {.m_Next = Recursive, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZRelayMessage, m_rObject))};
        static RTP::ZDataProperty<ZMsg> Message{
            .m_Node = {.m_Next = Object, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZRelayMessage, m_Message))};
        static RTP::ZDataProperty<ZMsg> MessageID{
            .m_Node = {.m_Next = Message, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZRelayMessage, m_MessageID))};
    }

    // PC registrar 0x73EE50: class info 0x9A0800, size 60, priority 0, cases 32.
    DEFINE_ROUT_CLASS_NAMED(ZRelayMessage, ZGEOM, RelayMessage, 32, 0,
        0x811618, RelayMessageProperties::MessageID, ZEventBase, nullptr);
}
