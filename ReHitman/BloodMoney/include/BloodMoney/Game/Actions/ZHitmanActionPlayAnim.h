#pragma once

#include <Glacier/IK/ZLnkAction.h>

namespace Hitman
{
    class ZHitman3;

    // PC 0x608850; vtable 0x792228. This is not a ZHitmanAction.
    class ZHitmanActionPlayAnim : public Glacier::ZLnkAction
    {
    public:
        explicit ZHitmanActionPlayAnim(ZHitman3* hitman);
        bool Execute() override;
        bool Update() override;
        const char* Name() const override;

        ZHitman3* m_pHitman;
        Glacier::Animation::Header* m_pAnimation;
        RE_ADD_PADDING(4); // PC constructor/Execute/Update do not access +0x10.
        int32_t m_iStartTime;
        int32_t m_iAnimationFlags;
    };
    RE_VERIFY_SIZE(ZHitmanActionPlayAnim, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionPlayAnim, m_pHitman, 0x8);
    RE_VERIFY_OFFSET(ZHitmanActionPlayAnim, m_pAnimation, 0xC);
    RE_VERIFY_OFFSET(ZHitmanActionPlayAnim, m_iStartTime, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionPlayAnim, m_iAnimationFlags, 0x18);
}
