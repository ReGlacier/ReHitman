#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    // PC 0x60C960; vtable 0x792FB4.
    class ZHitmanUseComputer : public ZHitmanAction
    {
    public:
        explicit ZHitmanUseComputer(uint32_t actionId);
        bool Execute() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        void CalculatePosition(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);

        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pComputer;
        bool m_bFullAnimation;
    };
    RE_VERIFY_SIZE(ZHitmanUseComputer, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanUseComputer, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanUseComputer, m_pComputer, 0x14);
    RE_VERIFY_OFFSET(ZHitmanUseComputer, m_bFullAnimation, 0x18);
}
