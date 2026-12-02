#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Glacier
{
    /// <summary>
    /// Event that fades a sound proxy in/out based on the listener's room.
    /// PC RTTI 0x77BC44, 36 inherited vtable slots, no own virtuals.
    /// </summary>
    class ZSoundLimiterFade : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZSoundLimiterFade, ZSNDOBJ, SoundLimiterFade, 16, 0);

        ZSoundLimiterFade();
        ~ZSoundLimiterFade() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        bool PostLoad(ISerializerStream& stream) override;
        void Init() override;
        void PostInit() override;
        void FrameUpdate() override;

        // PC 0x548440: listener is inside the allowed rooms and outside the denied rooms.
        bool IsInRoom();
        // PC 0x547FC0: listener point inside a non-room volume.
        bool CheckPointInside(ZGEOM* pVolume);
        // PC 0x548630: stop the proxy and disable its controllers.
        bool StopSound();
        // PC 0x5485E0: enable controllers and start the proxy.
        bool PlaySound();
        // PC 0x548910: sound-object hook callback.
        bool OnSoundEvent();

        // data (total size is 0x54, ZBaseConRout size is 0x30)
        REFTAB* m_pRooms;      // +0x30: rooms where the sound may play
        REFTAB* m_pRooms2;     // +0x34: rooms where the sound must not play
        float m_fFadeInTime;   // +0x38
        float m_fFadeOutTime;  // +0x3C
        bool m_bFadeFlag;      // +0x40: read by ZSNDOBJ::Play
        float m_fCurrentFade;  // +0x44
        bool m_bInRoom;        // +0x48
        bool m_bPlaying;       // +0x49
        bool m_bRoomCheck;     // +0x4A
        bool m_bFlag4B;        // +0x4B
        ZGEOM* m_pCurrentRoom; // +0x4C
        ZGEOM* m_pLastRoom;    // +0x50
    };
    RE_VERIFY_SIZE(ZSoundLimiterFade, 0x54);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_pRooms, 0x30);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_pRooms2, 0x34);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_fFadeInTime, 0x38);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_fFadeOutTime, 0x3C);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_bFadeFlag, 0x40);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_fCurrentFade, 0x44);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_bInRoom, 0x48);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_bPlaying, 0x49);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_bRoomCheck, 0x4A);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_bFlag4B, 0x4B);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_pCurrentRoom, 0x4C);
    RE_VERIFY_OFFSET(ZSoundLimiterFade, m_pLastRoom, 0x50);
}
