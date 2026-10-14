#pragma once
#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementJumpBalcony : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        ZHM3MovementJumpBalcony(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool WantControl(const float*, const float*, const float* speed) override;
        void GotControl() override;
        bool TerminateControl(bool) override;
        void RemoveControl() override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        void GetAnims() override;
        void CalcBalconyMatPos(const Glacier::ZVector3& nearest);
        void AllignCameraColi();
        void InitializeCamera();
        STATIC_CLASS_VAR(ZHM3MovementJumpBalcony, Glacier::RTP::ZPropertyInfo, Info);
        float m_mBalcony[9];
        float m_vBalcony[3];
        float m_vCameraPos1[3];
        float m_vCameraPos2[3];
        bool m_bForward;
        bool m_bInitial1stPerson;
        RE_ADD_PADDING(2);
        int32_t m_iCameraCount;
        float m_fContactFrame;
        float m_fContactFramePrc;
        float m_fNoReturnFramePrc;
        Glacier::Animation::Header* m_pAnim;
    };
    RE_VERIFY_SIZE(ZHM3MovementJumpBalcony, 0x548);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_mBalcony, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_vBalcony, 0x50C);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_vCameraPos1, 0x518);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_vCameraPos2, 0x524);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_bForward, 0x530);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_iCameraCount, 0x534);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_fContactFrame, 0x538);
    RE_VERIFY_OFFSET(ZHM3MovementJumpBalcony, m_pAnim, 0x544);
}
