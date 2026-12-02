#include <Glacier/EventBase/ZMsgForward.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Glacier
{
    namespace MsgForwardProperties
    {
        static RTP::ZDataProperty<ZMsg> Filter{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZMsgForward, m_msgFilter))};
        static RTP::ZDataProperty<ZGEOMREF> Target{
            .m_Node = {.m_Next = Filter, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZMsgForward, m_rTarget))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZMsgForward, ZGEOM, MsgForward, 0x220, 0,
        0x811DDC, MsgForwardProperties::Target, ZEventBase, nullptr);

    ZMsgForward::ZMsgForward() : m_rTarget(0), m_msgFilter(0) {}

    const RTP::ZPropertyInfo& ZMsgForward::GetProperties() const
    {
        return Info;
    }

    void ZMsgForward::Init()
    {
        if (!m_rTarget)
        {
            ZASSERT(m_pBaseGeom);
            auto* parent = m_pBaseGeom->BaseGeom()->ParentGroup();
            m_rTarget = parent ? parent->GetRef() : 0;
        }
    }

    int ZMsgForward::Command(ZMSGID command, ZDATA data)
    {
        if (m_Status <= STATUS_OK)
        {
            if (auto* target = ZGEOM::RefToPtr(m_rTarget))
            {
                ZASSERT(m_pBaseGeom);
                if (m_pBaseGeom != target && (!m_msgFilter || m_msgFilter == command))
                    m_pBaseGeom->SendCommand(target, command, data);
            }
        }
        return 0;
    }
}
