#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZRelayMessage : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZRelayMessage);

        ZRelayMessage();
        ~ZRelayMessage() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void CopyData(const ZEventBase* source) override;
        int Command(ZMSGID command, ZDATA data) override;

        ZMSGID m_MessageID;
        ZMSGID m_Message;
        ZREF m_rObject;
        bool m_bRecursive;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZRelayMessage, 0x3C);
    RE_VERIFY_OFFSET(ZRelayMessage, m_MessageID, 0x30);
    RE_VERIFY_OFFSET(ZRelayMessage, m_Message, 0x32);
    RE_VERIFY_OFFSET(ZRelayMessage, m_rObject, 0x34);
    RE_VERIFY_OFFSET(ZRelayMessage, m_bRecursive, 0x38);
}
