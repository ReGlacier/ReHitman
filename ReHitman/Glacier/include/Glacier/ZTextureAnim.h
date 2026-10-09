#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZSTDOBJ;

    class ZTextureAnim : public CBaseEvent<ZSTDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZTextureAnim, ZSTDOBJ, TextureAnim, 100, 48);

        ZTextureAnim();
        ~ZTextureAnim() override = default;

        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        float m_fFPS;
        float m_fFrameNr;
    };

    RE_VERIFY_SIZE(ZTextureAnim, 0x38);
    RE_VERIFY_OFFSET(ZTextureAnim, m_fFPS, 0x30);
    RE_VERIFY_OFFSET(ZTextureAnim, m_fFrameNr, 0x34);
}
