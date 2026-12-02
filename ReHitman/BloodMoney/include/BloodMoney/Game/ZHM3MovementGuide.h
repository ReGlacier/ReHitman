#pragma once

#include <Glacier/GameBase/Movement/ZMovementGuide.h>

namespace Hitman
{
    // PC 0x619810, movement type 5. This is the classic spline-guide movement,
    // not the separate HM3 guide-to-matrix movement (type 8).
    struct ZHM3MovementGuide : Glacier::ZMovementGuide
    {
        ZHM3MovementGuide(Glacier::ZPlayer* player, uint32_t type);
        ~ZHM3MovementGuide() override;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool TerminateControl(bool abort) override;
        bool WantControl(const float* matrix, const float* position, const float* speed) override;
        void GotControl() override;
        void Move(const float* matrix, const float* position, float* newMatrix,
            float* newPosition, float* speed) override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* matrix,
            const float* position, const float* newMatrix, const float* newPosition, int& mode) override;
        void CalcNewSpeed(const float* matrix, const float* position, float* speed, float* turn) override;

        void RunGuide(const float* oldPosition, float* matrix, float* position, const float* displacement);

        STATIC_CLASS_VAR(ZHM3MovementGuide, Glacier::RTP::ZPropertyInfo, Info);

        bool m_bWantsControl; // PC +0x530, saved-game byte; last WantControl result
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHM3MovementGuide, 0x534);
    RE_VERIFY_OFFSET(ZHM3MovementGuide, m_bWantsControl, 0x530);
}
