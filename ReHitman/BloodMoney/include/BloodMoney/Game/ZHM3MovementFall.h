#pragma once
#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementFall : ZHM3MovementBaseMove
    {
        ZHM3MovementFall(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        bool WantControl(const float* mat, const float* pos, const float* speed) override;
        void GotControl() override;
        bool TerminateControl(bool abort) override;
        void CalcNewSpeed(const float* mat, const float* speed, float* wanted, float* turn) override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        float GetFallStartTime() const;
        STATIC_CLASS_VAR(ZHM3MovementFall, Glacier::RTP::ZPropertyInfo, Info);
        Glacier::Animation::Header* m_pFallAnim;
        Glacier::Animation::Header* m_pLandAnim;
        Glacier::Animation::Header* m_pLandSoftAnim;
        float m_fDamagePerMeter;
        bool m_bHasControl;
        bool m_bFalling;
        bool m_bLanding;
        RE_ADD_PADDING(1);
        float m_fHeight;
        Glacier::TIMETYPE m_fFallingTime;
        Glacier::TIMETYPE m_fLandingTime;
        int32_t m_eLanding;
        float m_vInitialMomentum[3];
        float m_fDamage;
        bool m_bHMisGoingToDie;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHM3MovementFall, 0x50C);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_fDamagePerMeter, 0x4E0);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_bHasControl, 0x4E4);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_fHeight, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_fFallingTime, 0x4EC);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_fLandingTime, 0x4F0);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_eLanding, 0x4F4);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_vInitialMomentum, 0x4F8);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_fDamage, 0x504);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_bHMisGoingToDie, 0x508);
}
