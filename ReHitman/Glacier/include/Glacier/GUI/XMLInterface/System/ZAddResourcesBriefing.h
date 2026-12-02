#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/Runtime/Macro.h>


namespace Glacier
{
    class ZAddResourcesBriefing : public CBaseEvent<ZGROUP>
    {
    public:
        // RTTI
        DECLARE_ROUT_CLASS(ZAddResourcesBriefing, ZGROUP, ZAddResourcesBriefing, 0, 1);

        // vtbl
        ~ZAddResourcesBriefing() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init2() override;

        // methods
        ZAddResourcesBriefing();
    };
    RE_VERIFY_SIZE(ZAddResourcesBriefing, 0x30);
}
