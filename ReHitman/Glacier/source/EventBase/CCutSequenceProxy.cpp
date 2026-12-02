#include <Glacier/EventBase/CCutSequenceProxy.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace CutSequenceProxyProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> Sequence{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF,
            CLASS_PROPERTY(CCutSequenceProxy, m_CutSequence)};
    }
    DEFINE_ROUT_CLASS_NAMED(CCutSequenceProxy, ZGROUP, CutSequenceProxy, 32, 1,
        0x814968, CutSequenceProxyProperties::Sequence, ZEventBase, nullptr);

    const RTP::ZPropertyInfo& CCutSequenceProxy::GetProperties() const { return Info; }
    ZEventBase::EEventPriority CCutSequenceProxy::GetEventPriority() { return PRIORITY_AboveNormal; }
    bool CCutSequenceProxy::PostLoad(ISerializerStream& stream)
    {
        const bool result = CBaseEvent<ZGROUP>::PostLoad(stream);
        auto* engine = g_pSysInterface->m_pEngineData;
        m_msgStart = engine->RegisterZMsg("CutSequence_Start", 0, __FILE__, __LINE__);
        m_msgSetDestPos = engine->RegisterZMsg("CutSequence_SetDestPos", 0, __FILE__, __LINE__);
        return result;
    }
    int CCutSequenceProxy::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgStart)
        {
            const ZREF ref = GetGeom()->GetRef();
            GetGeom()->SendCommand(m_CutSequence.GetRef(), m_msgSetDestPos,
                reinterpret_cast<ZDATA>(ref));
            GetGeom()->SendCommand(m_CutSequence.GetRef(), m_msgStart, data);
        }
        return 0;
    }
}
