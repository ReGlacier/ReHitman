#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class ZHM3ScopeDescriptor : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3ScopeDescriptor, ZGEOM, ZHM3ScopeDescriptor, 32, 0);

        ZHM3ScopeDescriptor();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void GetViewRect(float* rectangle) const;

        float m_fViewX;
        float m_fViewY;
        float m_fViewWidth;
        float m_fViewHeight;
        bool m_bUseCenter;
        int32_t m_iNumZoomLevels;
    };
    RE_VERIFY_SIZE(ZHM3ScopeDescriptor, 0x48);
    RE_VERIFY_OFFSET(ZHM3ScopeDescriptor, m_fViewX, 0x30);
    RE_VERIFY_OFFSET(ZHM3ScopeDescriptor, m_fViewY, 0x34);
    RE_VERIFY_OFFSET(ZHM3ScopeDescriptor, m_fViewWidth, 0x38);
    RE_VERIFY_OFFSET(ZHM3ScopeDescriptor, m_fViewHeight, 0x3C);
    RE_VERIFY_OFFSET(ZHM3ScopeDescriptor, m_bUseCenter, 0x40);
    RE_VERIFY_OFFSET(ZHM3ScopeDescriptor, m_iNumZoomLevels, 0x44);
}
