#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZMsgForward : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZMsgForward);

        ZMsgForward();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        int Command(ZMSGID command, ZDATA data) override;

        ZREF m_rTarget;
        ZMSGID m_msgFilter;
    };
    RE_VERIFY_SIZE(ZMsgForward, 0x38);
    RE_VERIFY_OFFSET(ZMsgForward, m_rTarget, 0x30);
    RE_VERIFY_OFFSET(ZMsgForward, m_msgFilter, 0x34);
}
