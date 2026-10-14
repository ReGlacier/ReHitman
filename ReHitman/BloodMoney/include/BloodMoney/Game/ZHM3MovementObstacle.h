#pragma once
#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementPassObstacle : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        ZHM3MovementPassObstacle(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool WantControl(const float*, const float*, const float* speed) override;
        void GotControl() override;
        bool TerminateControl(bool) override;
        void RemoveControl() override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        void AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        void GetAnims() override;
        void SetupAnimAndDest(ZHM3HitmanMovementGuide* guide, const Glacier::ZVector3& nearest);
        bool IsPassingOnRightSide(const Glacier::ZVector3& position) const;
        STATIC_CLASS_VAR(ZHM3MovementPassObstacle, Glacier::RTP::ZPropertyInfo, Info);
        bool m_bActive;
        RE_ADD_PADDING(3);
        Glacier::Animation::Header* m_pAnim;
        Glacier::Animation::Header* m_pAnimPassRightRun;
        Glacier::Animation::Header* m_pAnimPassRightWalk;
        Glacier::Animation::Header* m_pAnimPassLeftRun;
        Glacier::Animation::Header* m_pAnimPassLeftWalk;
        Glacier::Animation::Header* m_pAnimPassRight40cm;
        int32_t m_iActiveAnimSequenceId;
    };
    RE_VERIFY_SIZE(ZHM3MovementPassObstacle, 0x508);
    RE_VERIFY_OFFSET(ZHM3MovementPassObstacle, m_bActive, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementPassObstacle, m_pAnim, 0x4EC);
    RE_VERIFY_OFFSET(ZHM3MovementPassObstacle, m_iActiveAnimSequenceId, 0x504);

    struct ZHM3MovementScaleWall : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        ZHM3MovementScaleWall(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        bool WantControl(const float*, const float*, const float* speed) override;
        void GotControl() override;
        bool TerminateControl(bool) override;
        void RemoveControl() override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        void AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        void GetAnims() override;
        void CalcStartPos(const Glacier::ZVector3& localPosition);
        STATIC_CLASS_VAR(ZHM3MovementScaleWall, Glacier::RTP::ZPropertyInfo, Info);
        float m_fGuideTriggerHeight;
        int32_t m_eStatus;
        float m_vAnimDest[3];
        float m_mAnimDest[9];
        float m_fAnimDestFrame;
        Glacier::Animation::Header* m_pAnim;
        Glacier::Animation::Header* m_pAnimPullUpWall230;
        Glacier::Animation::Header* m_pAnimPullUpWall180;
        Glacier::Animation::Header* m_pAnimPullUpWall100;
        Glacier::Animation::Header* m_pAnimJumpDownWall230;
        Glacier::Animation::Header* m_pAnimJumpDownWall180;
    };
    RE_VERIFY_SIZE(ZHM3MovementScaleWall, 0x53C);
    RE_VERIFY_OFFSET(ZHM3MovementScaleWall, m_fGuideTriggerHeight, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementScaleWall, m_eStatus, 0x4EC);
    RE_VERIFY_OFFSET(ZHM3MovementScaleWall, m_vAnimDest, 0x4F0);
    RE_VERIFY_OFFSET(ZHM3MovementScaleWall, m_mAnimDest, 0x4FC);
    RE_VERIFY_OFFSET(ZHM3MovementScaleWall, m_pAnim, 0x524);
}
