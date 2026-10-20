#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>

#include <cstdint>


namespace Glacier
{
    class ZSelectNotify : public CBaseEvent<ZLIST>
    {
    public:
        DECLARE_ROUT_CLASS(ZSelectNotify);

        ZSelectNotify();
        ~ZSelectNotify() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        ZREF m_rCameraControlList; // +0x30
        ZREF m_rCameraControl;     // +0x34
        ZMSGID m_msgCamFollowGeom; // +0x38
        int32_t m_iSelectedIndex;  // +0x3C
        ZMSGID m_msgChoiceMade;    // +0x40
        ZGEOMREF m_rLastSelected;  // +0x44
    };
    RE_VERIFY_SIZE(ZSelectNotify, 0x48);
    RE_VERIFY_OFFSET(ZSelectNotify, m_rCameraControlList, 0x30);
    RE_VERIFY_OFFSET(ZSelectNotify, m_rCameraControl, 0x34);
    RE_VERIFY_OFFSET(ZSelectNotify, m_msgCamFollowGeom, 0x38);
    RE_VERIFY_OFFSET(ZSelectNotify, m_iSelectedIndex, 0x3C);
    RE_VERIFY_OFFSET(ZSelectNotify, m_msgChoiceMade, 0x40);
    RE_VERIFY_OFFSET(ZSelectNotify, m_rLastSelected, 0x44);
}
