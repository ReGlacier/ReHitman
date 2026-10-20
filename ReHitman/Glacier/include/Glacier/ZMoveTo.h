#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    /// <summary>
    /// Event that reparents its host geometry into a target group.
    /// PC RTTI 0x77B3DC, 36 inherited vtable slots, no own virtuals.
    /// </summary>
    class ZMoveTo : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZMoveTo, ZGEOM, MoveTo, 0, 0);

        ZMoveTo();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;

        // data (total size is 0x34, ZBaseConRout size is 0x30)
        ZREF m_rTarget;
    };
    RE_VERIFY_SIZE(ZMoveTo, 0x34);
    RE_VERIFY_OFFSET(ZMoveTo, m_rTarget, 0x30);
}
