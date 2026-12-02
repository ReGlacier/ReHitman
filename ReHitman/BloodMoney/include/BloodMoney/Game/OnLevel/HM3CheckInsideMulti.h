#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    class HM3CheckInsideMulti : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(HM3CheckInsideMulti);

        HM3CheckInsideMulti();
        ~HM3CheckInsideMulti() override;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void TimeUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::REFTAB m_Objects;
        Glacier::ZREF m_rListener;
        Glacier::ZMSGID m_MsgEnter;
        Glacier::ZMSGID m_MsgLeave;
        // Serialized and copied by PC, but not consumed by its update routine.
        bool m_bSerializedState;
        bool m_bNotifyObjects;
        RE_ADD_PADDING(2);
        uint32_t m_lInsideMask;
        bool m_bActive;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(HM3CheckInsideMulti, 0x60);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_Objects, 0x30);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_rListener, 0x4C);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_MsgEnter, 0x50);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_MsgLeave, 0x52);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_bSerializedState, 0x54);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_bNotifyObjects, 0x55);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_lInsideMask, 0x58);
    RE_VERIFY_OFFSET(HM3CheckInsideMulti, m_bActive, 0x5C);
}
