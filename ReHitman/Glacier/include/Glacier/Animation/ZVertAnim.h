#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>

namespace Glacier
{
    class ZVertAnim : public CBaseEvent<ZSTDOBJ>
    {
    public:
        enum EPhase : int32_t
        {
            eNeutral = 0,
            eRandom = 1,
            eSiblingSharedRandom = 2,
        };

        DECLARE_ROUT_CLASS(ZVertAnim, ZSTDOBJ, VertAnim, 100, 48);

        ZVertAnim();
        ~ZVertAnim() override = default;

        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void CopyData(const ZEventBase* pSource) override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        ZMsg m_msgActivate;
        RE_ADD_PADDING(2);
        float m_fFrameNr;
        uint32_t m_lFrameStart;
        uint32_t m_lFrameEnd;
        TIMETYPE m_fStartTime;
        float m_fFPS;
        bool m_bRunOffScreen;
        bool m_bForceUpdate;
        bool m_bDelete;
        bool m_bDeleteEmptyParent;
        bool m_bDeactivate;
        bool m_bLoop;
        bool m_bAutoStart;
        RE_ADD_PADDING(1);
        EPhase m_Phase;
    };

    RE_VERIFY_SIZE(ZVertAnim, 0x54);
    RE_VERIFY_OFFSET(ZVertAnim, m_msgActivate, 0x30);
    RE_VERIFY_OFFSET(ZVertAnim, m_fFrameNr, 0x34);
    RE_VERIFY_OFFSET(ZVertAnim, m_lFrameStart, 0x38);
    RE_VERIFY_OFFSET(ZVertAnim, m_lFrameEnd, 0x3C);
    RE_VERIFY_OFFSET(ZVertAnim, m_fStartTime, 0x40);
    RE_VERIFY_OFFSET(ZVertAnim, m_fFPS, 0x44);
    RE_VERIFY_OFFSET(ZVertAnim, m_bRunOffScreen, 0x48);
    RE_VERIFY_OFFSET(ZVertAnim, m_bForceUpdate, 0x49);
    RE_VERIFY_OFFSET(ZVertAnim, m_bDelete, 0x4A);
    RE_VERIFY_OFFSET(ZVertAnim, m_bDeleteEmptyParent, 0x4B);
    RE_VERIFY_OFFSET(ZVertAnim, m_bDeactivate, 0x4C);
    RE_VERIFY_OFFSET(ZVertAnim, m_bLoop, 0x4D);
    RE_VERIFY_OFFSET(ZVertAnim, m_bAutoStart, 0x4E);
    RE_VERIFY_OFFSET(ZVertAnim, m_Phase, 0x50);
}
