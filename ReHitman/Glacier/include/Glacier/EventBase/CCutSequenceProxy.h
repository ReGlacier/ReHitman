#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>

namespace Glacier
{
    class CCutSequenceProxy : public CBaseEvent<ZGROUP>
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceProxy);
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        bool PostLoad(ISerializerStream& stream) override;
        int Command(ZMSGID command, ZDATA data) override;

        ZGEOMREF m_CutSequence;
        ZMSGID m_msgStart;
        ZMSGID m_msgSetDestPos;
    };
    RE_VERIFY_SIZE(CCutSequenceProxy, 0x38);
    RE_VERIFY_OFFSET(CCutSequenceProxy, m_CutSequence, 0x30);
    RE_VERIFY_OFFSET(CCutSequenceProxy, m_msgStart, 0x34);
    RE_VERIFY_OFFSET(CCutSequenceProxy, m_msgSetDestPos, 0x36);
}
