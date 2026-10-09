#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Hitman
{
    class CElevatorTarget : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CElevatorTarget, ZGEOM, ElevatorTarget, 32, 10);

        CElevatorTarget() = default;
        ~CElevatorTarget() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::ZRTString m_szName;
        Glacier::ZMsg m_dwGetNameMsg;
        RE_ADD_PADDING(2);
    };

    RE_VERIFY_SIZE(CElevatorTarget, 0x38);
    RE_VERIFY_OFFSET(CElevatorTarget, m_szName, 0x30);
    RE_VERIFY_OFFSET(CElevatorTarget, m_dwGetNameMsg, 0x34);
}
