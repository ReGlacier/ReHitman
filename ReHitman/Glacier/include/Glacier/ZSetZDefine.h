#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZRTStringObject.h>


namespace Glacier
{
    class ZSetZDefine : public CBaseEvent<ZGEOM>
    {
    public:
        // RTTI
        DECLARE_ROUT_CLASS(ZSetZDefine, ZGEOM, ZSetZDefine, 0x200, 0);

        // vtbl
        ~ZSetZDefine() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void CopyData(const ZEventBase* pSource) override;

        // methods
        ZSetZDefine();
        static const RTP::ZPropertyInfo& Properties();

        // data (total size is 0x38, base size is 0x30)
        bool m_bUseParent;             // +0x30
        ZRTString m_pszOptionalName;   // +0x34
    };
    RE_VERIFY_SIZE(ZSetZDefine, 0x38);
    RE_VERIFY_OFFSET(ZSetZDefine, m_bUseParent, 0x30);
    RE_VERIFY_OFFSET(ZSetZDefine, m_pszOptionalName, 0x34);
}
