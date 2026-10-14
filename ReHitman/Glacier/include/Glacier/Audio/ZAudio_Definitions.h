#pragma once

#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZAudio_Definitions : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZAudio_Definitions, ZGEOM, Audio_Definitions, 32, 0);

        ZAudio_Definitions();
        ~ZAudio_Definitions() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;

        ZSDOwner m_Effects;
        ZSDOwner m_OSD;
    };
    RE_VERIFY_SIZE(ZAudio_Definitions, 0x50);
    RE_VERIFY_OFFSET(ZAudio_Definitions, m_Effects, 0x30);
    RE_VERIFY_OFFSET(ZAudio_Definitions, m_OSD, 0x40);
}
