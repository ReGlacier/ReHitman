#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Hitman
{
    class CMapGroup : public Glacier::CBaseEvent<Glacier::ZGROUP>
    {
    public:
        DECLARE_ROUT_CLASS(CMapGroup, ZGROUP, MapGroup, 0, 0);

        CMapGroup() = default;
        ~CMapGroup() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void End() override;

        Glacier::ZRTString m_sName;
        Glacier::ZGEOMREF m_rMapGroup;
    };

    RE_VERIFY_SIZE(CMapGroup, 0x38);
    RE_VERIFY_OFFSET(CMapGroup, m_sName, 0x30);
    RE_VERIFY_OFFSET(CMapGroup, m_rMapGroup, 0x34);
}
