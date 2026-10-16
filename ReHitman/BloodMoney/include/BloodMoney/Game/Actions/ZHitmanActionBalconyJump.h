#pragma once
#include <BloodMoney/Game/Actions/ZHitmanAction.h>

namespace Hitman
{
    class ZHitmanActionBalconyJump : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x1000001Bu;
        explicit ZHitmanActionBalconyJump(uint32_t actionId);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;

        Glacier::Animation::Header* m_pAnimation;
        ZHitman3* m_pActionHitman;
        Glacier::ZGEOM* m_pBalcony;
    };
    RE_VERIFY_SIZE(ZHitmanActionBalconyJump, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionBalconyJump, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionBalconyJump, m_pActionHitman, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionBalconyJump, m_pBalcony, 0x18);
}
