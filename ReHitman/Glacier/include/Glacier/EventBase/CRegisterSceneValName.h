#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Glacier
{
    class CRegisterSceneValName : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CRegisterSceneValName);

        CRegisterSceneValName();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;

        void GetSceneValName(ZRTString& name);
        void SetSceneValName(const ZRTString& name);
    };
    RE_VERIFY_SIZE(CRegisterSceneValName, 0x30);
}
