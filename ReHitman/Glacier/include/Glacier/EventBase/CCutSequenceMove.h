#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>

namespace Glacier
{
    class CCutSequenceMove : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceMove);
        CCutSequenceMove();
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void PostInit() override;
        int Command(ZMSGID command, ZDATA data) override;

        ZGEOMREF m_CutSequence;
        ZREF m_Player;
        ZMSGID m_msgStartScene;
        ZMSGID m_msgEnd;
    };
    RE_VERIFY_SIZE(CCutSequenceMove, 0x3C);
    RE_VERIFY_OFFSET(CCutSequenceMove, m_CutSequence, 0x30);
    RE_VERIFY_OFFSET(CCutSequenceMove, m_Player, 0x34);
    RE_VERIFY_OFFSET(CCutSequenceMove, m_msgStartScene, 0x38);
    RE_VERIFY_OFFSET(CCutSequenceMove, m_msgEnd, 0x3A);
}
