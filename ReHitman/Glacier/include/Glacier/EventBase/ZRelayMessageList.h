#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>


namespace Glacier
{
    class ZRelayMessageList : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZRelayMessageList);

        ZRelayMessageList();
        ~ZRelayMessageList() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void CopyData(const ZEventBase* source) override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        void RelayMessage(ZDATA data);

        ZMSGID m_MessageID; // +0x30
        ZMSGID m_Message;   // +0x32
        REFTAB m_Objects;   // +0x34
        float m_fDelay;     // +0x50
        float m_fStartTime; // +0x54
    };
    RE_VERIFY_SIZE(ZRelayMessageList, 0x58);
    RE_VERIFY_OFFSET(ZRelayMessageList, m_MessageID, 0x30);
    RE_VERIFY_OFFSET(ZRelayMessageList, m_Message, 0x32);
    RE_VERIFY_OFFSET(ZRelayMessageList, m_Objects, 0x34);
    RE_VERIFY_OFFSET(ZRelayMessageList, m_fDelay, 0x50);
    RE_VERIFY_OFFSET(ZRelayMessageList, m_fStartTime, 0x54);
}
