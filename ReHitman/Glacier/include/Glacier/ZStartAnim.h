#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Glacier
{
    class ZLNKOBJ;

    class ZStartAnim : public CBaseEvent<ZLNKOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZStartAnim, ZLNKOBJ, StartAnim, 0, 0);

        ZStartAnim();
        ~ZStartAnim() override;

        static const RTP::ZPropertyInfo& Properties();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;

        ZGEOMREF m_rStartPos;
        ZRTString m_pszName;
        bool m_bUseAnimHandle;
        RE_ADD_PADDING(3);
        float m_fSpeed;
    };

    RE_VERIFY_SIZE(ZStartAnim, 0x40);
    RE_VERIFY_OFFSET(ZStartAnim, m_rStartPos, 0x30);
    RE_VERIFY_OFFSET(ZStartAnim, m_pszName, 0x34);
    RE_VERIFY_OFFSET(ZStartAnim, m_bUseAnimHandle, 0x38);
    RE_VERIFY_OFFSET(ZStartAnim, m_fSpeed, 0x3C);
}
