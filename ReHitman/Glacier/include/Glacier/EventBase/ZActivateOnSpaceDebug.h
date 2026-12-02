#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZActivateOnSpaceDebug : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZActivateOnSpaceDebug);

        ZActivateOnSpaceDebug();
        ~ZActivateOnSpaceDebug() override = default;

        const RTP::ZPropertyInfo& GetProperties() const override;
    };
    RE_VERIFY_SIZE(ZActivateOnSpaceDebug, 0x30);
}
