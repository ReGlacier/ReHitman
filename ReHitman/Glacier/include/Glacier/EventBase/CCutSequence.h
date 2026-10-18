#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    struct SCutSequenceData
    {
        float m_StartFrame;
        float m_EndFrame;
        bool m_RestoreObjects;
    };
    RE_VERIFY_SIZE(SCutSequenceData, 0xC);

    class CCutSequence : public CBaseEvent<ZLIST>
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequence);
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        bool PostLoad(ISerializerStream& stream) override;
        void Init() override;
        int Command(ZMSGID command, ZDATA data) override;

        SCutSequenceData m_Data;
        ZMSGID m_msgRequestData;
        ZMSGID m_msgPause;
        ZMSGID m_msgUnPause;
        float m_StartFrame;
        float m_EndFrame;
        bool m_RestoreObjects;
    };
    RE_VERIFY_SIZE(CCutSequence, 0x50);
    RE_VERIFY_OFFSET(CCutSequence, m_Data, 0x30);
    RE_VERIFY_OFFSET(CCutSequence, m_msgRequestData, 0x3C);
    RE_VERIFY_OFFSET(CCutSequence, m_StartFrame, 0x44);
    RE_VERIFY_OFFSET(CCutSequence, m_EndFrame, 0x48);
    RE_VERIFY_OFFSET(CCutSequence, m_RestoreObjects, 0x4C);
}
