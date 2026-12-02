#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Glacier
{
    /// <summary>
    /// Event that deactivates or deletes its host geometry after a timeout.
    /// PC RTTI 0x770164, 36 inherited vtable slots, no own virtuals.
    /// </summary>
    class CTimeOutDelete : public CBaseEvent<ZGEOM>
    {
    public:
        enum EOperation : uint32_t
        {
            TO_DEACTIVATE = 0,
            TO_DELETE = 1,
        };

        DECLARE_ROUT_CLASS(CTimeOutDelete);

        CTimeOutDelete();
        const RTP::ZPropertyInfo& GetProperties() const override;
        bool PostLoad(ISerializerStream& stream) override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        // data (total size is 0x40, ZBaseConRout size is 0x30)
        float m_fTimeOut;
        ZMsg m_msgTimeOut;
        bool m_bActive;
        EOperation m_eOperation;
        TIMETYPE m_fTimeOutEnd;
    };
    RE_VERIFY_SIZE(CTimeOutDelete, 0x40);
    RE_VERIFY_OFFSET(CTimeOutDelete, m_fTimeOut, 0x30);
    RE_VERIFY_OFFSET(CTimeOutDelete, m_msgTimeOut, 0x34);
    RE_VERIFY_OFFSET(CTimeOutDelete, m_bActive, 0x36);
    RE_VERIFY_OFFSET(CTimeOutDelete, m_eOperation, 0x38);
    RE_VERIFY_OFFSET(CTimeOutDelete, m_fTimeOutEnd, 0x3C);
}
