#include <Glacier/EventBase/CCutSequence.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace CutSequenceProperties
    {
        static RTP::ZDataProperty<bool> Restore{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(CCutSequence, m_RestoreObjects)};
        static RTP::ZDataProperty<float> End{
            {Restore, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(CCutSequence, m_EndFrame)};
        static RTP::ZDataProperty<float> Start{
            {End, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(CCutSequence, m_StartFrame)};
    }
    DEFINE_ROUT_CLASS_NAMED(CCutSequence, ZLIST, CutSequence, 32, 1,
        0x814648, CutSequenceProperties::Start, ZEventBase, nullptr);

    const RTP::ZPropertyInfo& CCutSequence::GetProperties() const { return Info; }
    ZEventBase::EEventPriority CCutSequence::GetEventPriority() { return PRIORITY_AboveNormal; }

    bool CCutSequence::PostLoad(ISerializerStream& stream)
    {
        const bool result = CBaseEvent<ZLIST>::PostLoad(stream);
        m_Data.m_StartFrame = m_StartFrame;
        m_Data.m_EndFrame = m_EndFrame;
        m_Data.m_RestoreObjects = m_RestoreObjects;
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
            Reset();
        return result;
    }

    void CCutSequence::Init()
    {
        auto* engine = g_pSysInterface->m_pEngineData;
        m_msgRequestData = engine->RegisterZMsg("CutSequenceRequestData", 0, __FILE__, __LINE__);
        m_msgPause = engine->RegisterZMsg("Pause", 0, __FILE__, __LINE__);
        m_msgUnPause = engine->RegisterZMsg("UnPause", 0, __FILE__, __LINE__);
    }

    int CCutSequence::Command(ZMSGID command, ZDATA data)
    {
        if (command == m_msgRequestData)
            *static_cast<SCutSequenceData**>(data) = &m_Data;
        return 0;
    }
}
