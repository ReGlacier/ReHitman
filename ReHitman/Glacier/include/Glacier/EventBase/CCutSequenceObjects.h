#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class CCutSequenceObjects : public CBaseEvent<ZLIST>
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceObjects);
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        virtual void RegisterObjects();
    };
    RE_VERIFY_SIZE(CCutSequenceObjects, 0x30);
}
