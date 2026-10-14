#pragma once
#include <Glacier/ZMovementBase.h>
#include <Glacier/GameBase/Movement/ZMovementStand.h>

namespace Hitman
{
    class ZHitman3;

    struct ZHM3MovementGuideToMatPos : Glacier::ZMovementBase
    {
        ZHM3MovementGuideToMatPos(ZHitman3* hitman, uint32_t type);
        ~ZHM3MovementGuideToMatPos() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        bool WantControl(const float*, const float*, const float*) override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        void RemoveControl() override;
        void AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        bool GuideToMatPos(const float* mat, const float* pos, Glacier::Animation::Header* animation, float lastFrame);
        void UseColi(bool enabled) { m_bUseSphereColi = enabled; }
        STATIC_CLASS_VAR(ZHM3MovementGuideToMatPos, Glacier::RTP::ZPropertyInfo, Info);
        bool m_bGuideActive;
        RE_ADD_PADDING(3);
        Glacier::Animation::Header* m_pGuideAnim;
        bool m_bUseSphereColi;
        RE_ADD_PADDING(3);
        Glacier::ZMat3x3 m_mTo;
        Glacier::ZVector3 m_vTo;
        bool m_bPosReached;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHM3MovementGuideToMatPos, 0x94);
    RE_VERIFY_OFFSET(ZHM3MovementGuideToMatPos, m_bGuideActive, 0x54);
    RE_VERIFY_OFFSET(ZHM3MovementGuideToMatPos, m_pGuideAnim, 0x58);
    RE_VERIFY_OFFSET(ZHM3MovementGuideToMatPos, m_bUseSphereColi, 0x5C);
    RE_VERIFY_OFFSET(ZHM3MovementGuideToMatPos, m_mTo, 0x60);
    RE_VERIFY_OFFSET(ZHM3MovementGuideToMatPos, m_vTo, 0x84);
    RE_VERIFY_OFFSET(ZHM3MovementGuideToMatPos, m_bPosReached, 0x90);

    struct ZHM3MovementDead : Glacier::ZMovementBase
    {
        ZHM3MovementDead(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool WantControl(const float*, const float*, const float*) override;
        void GotControl() override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        STATIC_CLASS_VAR(ZHM3MovementDead, Glacier::RTP::ZPropertyInfo, Info);
        float m_RagdollPositions[2][3];
        int32_t m_iRagdollPositions;
        ZHitman3* m_pHitman;
    };
    RE_VERIFY_SIZE(ZHM3MovementDead, 0x74);
    RE_VERIFY_OFFSET(ZHM3MovementDead, m_RagdollPositions, 0x54);
    RE_VERIFY_OFFSET(ZHM3MovementDead, m_iRagdollPositions, 0x6C);
    RE_VERIFY_OFFSET(ZHM3MovementDead, m_pHitman, 0x70);

    struct ZHM3MovementCutsequence : Glacier::ZMovementBase
    {
        ZHM3MovementCutsequence(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool WantControl(const float*, const float*, const float*) override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        STATIC_CLASS_VAR(ZHM3MovementCutsequence, Glacier::RTP::ZPropertyInfo, Info);
        ZHitman3* m_pHitman;
    };
    RE_VERIFY_SIZE(ZHM3MovementCutsequence, 0x58);

    struct ZHM3MovementDialog : Glacier::ZMovementStand
    {
        ZHM3MovementDialog(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool WantControl(const float*, const float*, const float*) override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        STATIC_CLASS_VAR(ZHM3MovementDialog, Glacier::RTP::ZPropertyInfo, Info);
        ZHitman3* m_pHitman;
    };
    RE_VERIFY_SIZE(ZHM3MovementDialog, 0xD8);
}
