#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZAudio_PlaySound : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZAudio_PlaySound);

        ZAudio_PlaySound();
        ~ZAudio_PlaySound() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void CopyData(const ZEventBase* source) override;
        int Command(ZMSGID command, ZDATA data) override;

        void PlaySound();
        void StopSound();

        uint32_t m_lSoundIndex;
        ZMSGID m_msgActivate;
        ZMSGID m_msgDeactivate;
        SREF m_rSound;
    };
    RE_VERIFY_SIZE(ZAudio_PlaySound, 0x3C);
    RE_VERIFY_OFFSET(ZAudio_PlaySound, m_lSoundIndex, 0x30);
    RE_VERIFY_OFFSET(ZAudio_PlaySound, m_msgActivate, 0x34);
    RE_VERIFY_OFFSET(ZAudio_PlaySound, m_msgDeactivate, 0x36);
    RE_VERIFY_OFFSET(ZAudio_PlaySound, m_rSound, 0x38);
}
