#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZPICOBJ;

    class CCameraFog : public CBaseEvent<ZPICOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(CCameraFog);

        CCameraFog();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void FrameUpdate() override;

        ZREF m_rSamplePosition;
    };
    RE_VERIFY_SIZE(CCameraFog, 0x34);
    RE_VERIFY_OFFSET(CCameraFog, m_rSamplePosition, 0x30);
}
