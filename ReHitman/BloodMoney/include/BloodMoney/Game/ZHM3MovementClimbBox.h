#pragma once

#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementClimbBox : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        ZHM3MovementClimbBox(Glacier::ZPlayer* player, uint32_t type);
        ~ZHM3MovementClimbBox() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool TerminateControl(bool abort) override;
        bool WantControl(const float* mat, const float* pos, const float* speed) override;
        void GotControl() override;
        void RemoveControl() override;
        void AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        void GetAnims() override;

        void CalculateDestination(const Glacier::ZVector3& nearestPoint);

        STATIC_CLASS_VAR(ZHM3MovementClimbBox, Glacier::RTP::ZPropertyInfo, Info);

        bool m_bActive;                                     // 0x4E8
        RE_ADD_PADDING(3);
        Glacier::ZMat3x3 m_mDestination;                     // 0x4EC
        Glacier::ZVector3 m_vDestination;                    // 0x510
        float m_fDestinationFrame;                          // 0x51C
        Glacier::Animation::Header* m_pSelectedHeader;       // 0x520
        Glacier::Animation::Header* m_pTableOn;              // 0x524
        int32_t m_lSequenceId;                               // 0x528
    };
    RE_VERIFY_SIZE(ZHM3MovementClimbBox, 0x52C);
        RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_pHitman, 0x4D8);
        RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_vHitmanLastSpeed, 0x4DC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_bActive, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_mDestination, 0x4EC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_vDestination, 0x510);
    RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_fDestinationFrame, 0x51C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_pSelectedHeader, 0x520);
    RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_pTableOn, 0x524);
    RE_VERIFY_OFFSET(ZHM3MovementClimbBox, m_lSequenceId, 0x528);
}
