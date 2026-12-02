#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/Runtime/Macro.h>


namespace Glacier
{
    class ZAddResourcesFrontend : public CBaseEvent<ZGROUP>
    {
    public:
        // RTTI
        DECLARE_ROUT_CLASS(ZAddResourcesFrontend, ZGROUP, ZAddResourcesFrontend, 0, 1);

        // vtbl
        ~ZAddResourcesFrontend() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;

        // methods
        ZAddResourcesFrontend();
    };
    RE_VERIFY_SIZE(ZAddResourcesFrontend, 0x30);
}
