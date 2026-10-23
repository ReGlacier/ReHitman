#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    class ZCheckDistance : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZCheckDistance);

        ZCheckDistance();
        ~ZCheckDistance() override;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void TimeUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::REFTAB m_Objects;
        float m_fRadius;
        float m_fHeight;
        uint32_t m_lInsideMask;
        bool m_bActive;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZCheckDistance, 0x5C);
    RE_VERIFY_OFFSET(ZCheckDistance, m_Objects, 0x30);
    RE_VERIFY_OFFSET(ZCheckDistance, m_fRadius, 0x4C);
    RE_VERIFY_OFFSET(ZCheckDistance, m_fHeight, 0x50);
    RE_VERIFY_OFFSET(ZCheckDistance, m_lInsideMask, 0x54);
    RE_VERIFY_OFFSET(ZCheckDistance, m_bActive, 0x58);
}
