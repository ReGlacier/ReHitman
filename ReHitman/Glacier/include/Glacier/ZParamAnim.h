#pragma once

#include <Glacier/Animation/ZRunParamAnim.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZParamAnim : public CBaseEvent<ZGEOM>
    {
    public:
        enum EPhase : int32_t
        {
            eNeutral = 0,
            eRandom = 1,
            eSiblingSharedRandom = 2,
        };

        DECLARE_ROUT_CLASS(ZParamAnim, ZGEOM, ParamAnim, 100, 16);

        ZParamAnim();
        ~ZParamAnim() override = default;

        static const RTP::ZPropertyInfo& Properties();
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        bool PostLoad(ISerializerStream& stream) override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        void CopyData(const ZEventBase* source) override;

    protected:
        void RegisterMessages();

    private:
        float PhasedFrameTime();

    public:
        bool m_bDelete;             // +0x030
        RE_ADD_PADDING(3);
        TIMETYPE m_dPauseTime;      // +0x034
        TIMETYPE m_dStartTime;      // +0x038
        float m_fStartFrameTime;    // +0x03C
        float m_fEndFrameTime;      // +0x040
        ZRunParamAnim m_RunParamAnim; // +0x044
        ZMsg m_msgPause;            // +0x108
        ZMsg m_msgUnPause;          // +0x10A
        ZMsg m_msgActivate;         // +0x10C
        bool m_bRunOffScreen;       // +0x10E
        bool m_bLoop;               // +0x10F
        float m_fFPS;               // +0x110
        EPhase m_Phase;             // +0x114
    };

    RE_VERIFY_SIZE(ZParamAnim, 0x118);
    RE_VERIFY_OFFSET(ZParamAnim, m_bDelete, 0x030);
    RE_VERIFY_OFFSET(ZParamAnim, m_dPauseTime, 0x034);
    RE_VERIFY_OFFSET(ZParamAnim, m_dStartTime, 0x038);
    RE_VERIFY_OFFSET(ZParamAnim, m_RunParamAnim, 0x044);
    RE_VERIFY_OFFSET(ZParamAnim, m_msgPause, 0x108);
    RE_VERIFY_OFFSET(ZParamAnim, m_fFPS, 0x110);
    RE_VERIFY_OFFSET(ZParamAnim, m_Phase, 0x114);
}
