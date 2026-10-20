#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>

namespace Hitman
{
    class ZHitmanActionStealTape : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x1000003Fu;

        explicit ZHitmanActionStealTape(uint32_t actionId);
        bool Execute() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;

        Glacier::ZGEOM* m_pTarget;
        Glacier::Animation::Header* m_pAnimation;
    };
    RE_VERIFY_SIZE(ZHitmanActionStealTape, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionStealTape, m_pTarget, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionStealTape, m_pAnimation, 0x14);
}
