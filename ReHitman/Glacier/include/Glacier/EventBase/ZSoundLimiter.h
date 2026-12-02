#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Glacier
{
    /// <summary>
    /// Event that limits a sound proxy to a set of rooms.
    /// PC RTTI 0x77BBAC, 36 inherited vtable slots, no own virtuals.
    /// </summary>
    class ZSoundLimiter : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZSoundLimiter, ZSNDOBJ, SoundLimiter, 0, 0);

        ZSoundLimiter();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit() override;

        // data (total size is 0x3C, ZBaseConRout size is 0x30)
        REFTAB* m_pRooms;   // +0x30: rooms where the sound may play
        REFTAB* m_pRooms2;  // +0x34: rooms where the sound must not play
        bool m_bFlag;       // +0x38
    };
    RE_VERIFY_SIZE(ZSoundLimiter, 0x3C);
    RE_VERIFY_OFFSET(ZSoundLimiter, m_pRooms, 0x30);
    RE_VERIFY_OFFSET(ZSoundLimiter, m_pRooms2, 0x34);
    RE_VERIFY_OFFSET(ZSoundLimiter, m_bFlag, 0x38);
}
