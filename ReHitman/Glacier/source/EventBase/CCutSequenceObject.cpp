#include <Glacier/EventBase/CCutSequenceObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace CutSequenceObjectProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> Root{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF,
            CLASS_PROPERTY(CCutSequenceObject, m_RootGeom)};
        static RTP::ZDataProperty<ZGEOMREF> Object{
            {Root, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF,
            CLASS_PROPERTY(CCutSequenceObject, m_Object)};
    }
    DEFINE_ROUT_CLASS_NAMED(CCutSequenceObject, ZLIST, CutSequenceObject, 32, 0,
        0x81483C, CutSequenceObjectProperties::Object, ZEventBase, nullptr);

    const RTP::ZPropertyInfo& CCutSequenceObject::GetProperties() const { return Info; }
    int CCutSequenceObject::Command(ZMSGID command, ZDATA data)
    {
        const auto rootMessage = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "CutSequence_RootGeom", 0, __FILE__, __LINE__);
        if (command == rootMessage)
        {
            auto& ref = *static_cast<ZREF*>(data);
            if (ref == m_Object.GetRef())
                ref = m_RootGeom.GetRef();
        }
        return 0;
    }
}
