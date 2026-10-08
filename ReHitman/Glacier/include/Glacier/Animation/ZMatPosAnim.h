#pragma once

#include <Glacier/Animation/ZRunMatPosAnim.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZMatPosAnim : public CBaseEvent<ZGEOM>
    {
    public:
        enum EPhase : int32_t
        {
            eNeutral = 0,
            eRandom = 1,
            eSiblingSharedRandom = 2,
        };

        DECLARE_ROUT_CLASS(ZMatPosAnim, ZGEOM, MatPosAnim, 48, 0);

        STATIC_CLASS_VAR(ZMatPosAnim, ZMessageResolver, s_msgGetFrameNr);
        STATIC_CLASS_VAR(ZMatPosAnim, ZMessageResolver, s_msgStopAnim);
        STATIC_CLASS_VAR(ZMatPosAnim, ZMessageResolver, s_msgForceStopAnim);
        STATIC_CLASS_VAR(ZMatPosAnim, ZMessageResolver, s_msgRunOffScreen);
        STATIC_CLASS_VAR(ZMatPosAnim, ZMessageResolver, s_msgContinueAnim);
        STATIC_CLASS_VAR(ZMatPosAnim, ZMessageResolver, s_msgFrameCurrent);
        STATIC_CLASS_VAR(ZMatPosAnim, ZMessageResolver, s_msgReloadRelativePos);

        ZMatPosAnim();
        ~ZMatPosAnim() override = default;

        void LoadObject(IInputSerializerStream& stream) override;
        void SaveObject(IOutputSerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void CopyData(const ZEventBase* pSource) override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        virtual void SetRotMat(float* pRotMat);

        void SetOffset(const float* pOffset);
        void RunOffscreen(bool bRunOffscreen);
        float SetAnimFrameTime(float fFrameTime);

        ZRunMatPosAnim m_RunMatPosAnim;
        ZMSGID m_msgActivate;
        RE_ADD_PADDING(2);
        ZVector3 m_vOffset;
        ZVector3 m_vRelativeOffset;
        ZMat3x3 m_mOffset;
        bool m_bDelete;
        bool m_bDeactivate;
        bool m_bDeleteEmptyParent;
        bool m_bRunOffScreen;
        bool m_bRotFix;
        bool m_bLoop;
        bool m_bGetMatPos;
        bool m_bRelative;
        bool m_bAutoStart;
        bool m_bActive;
        RE_ADD_PADDING(2);
        ZMat3x3 m_mRotMat;
        TIMETYPE m_fStopTime;
        float m_fElapsedTime;
        float m_fMaxKeyDistOnCam;
        float m_fFPS;
        int32_t m_lFrameStart;
        int32_t m_lFrameEnd;
        EPhase m_Phase;
    };

    RE_VERIFY_SIZE(ZMatPosAnim, 0xD8);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_RunMatPosAnim, 0x30);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_msgActivate, 0x4C);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_vOffset, 0x50);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_vRelativeOffset, 0x5C);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_mOffset, 0x68);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_bDelete, 0x8C);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_bActive, 0x95);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_mRotMat, 0x98);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_fStopTime, 0xBC);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_fElapsedTime, 0xC0);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_fMaxKeyDistOnCam, 0xC4);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_fFPS, 0xC8);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_lFrameStart, 0xCC);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_lFrameEnd, 0xD0);
    RE_VERIFY_OFFSET(ZMatPosAnim, m_Phase, 0xD4);
}
