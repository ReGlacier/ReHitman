#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>

namespace Glacier
{
    class CCutSequenceObject : public CBaseEvent<ZLIST>
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceObject);
        const RTP::ZPropertyInfo& GetProperties() const override;
        int Command(ZMSGID command, ZDATA data) override;

        ZGEOMREF m_Object;
        ZGEOMREF m_RootGeom;
    };
    RE_VERIFY_SIZE(CCutSequenceObject, 0x38);
    RE_VERIFY_OFFSET(CCutSequenceObject, m_Object, 0x30);
    RE_VERIFY_OFFSET(CCutSequenceObject, m_RootGeom, 0x34);
}
