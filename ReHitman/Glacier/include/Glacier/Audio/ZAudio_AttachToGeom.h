#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZAudio_AttachToGeom : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZAudio_AttachToGeom);

        ZAudio_AttachToGeom();
        ~ZAudio_AttachToGeom() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void CopyData(const ZEventBase* source) override;

        uint32_t m_lSoundIndex;
    };
    RE_VERIFY_SIZE(ZAudio_AttachToGeom, 0x34);
    RE_VERIFY_OFFSET(ZAudio_AttachToGeom, m_lSoundIndex, 0x30);
}
