#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZSNDOBJ;

    class ZAudio_Set3DMusic : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZAudio_Set3DMusic);

        ZAudio_Set3DMusic();

        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
    };
    RE_VERIFY_SIZE(ZAudio_Set3DMusic, 0x30);
}
