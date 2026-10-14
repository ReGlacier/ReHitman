#pragma once

#include <Glacier/IK/ZLnkAction.h>

namespace Hitman
{
    class ZHitman3;

    class ZHitmanAction : public Glacier::ZLnkAction
    {
    public:
        ZHitmanAction(uint32_t actionId);
        const char* Name() const override;

        // PC own slots 14..17.
        virtual void AddCallBack(float, int); //Animation::ActiveAnimation::ECallType
        virtual void AddCallBack(int, int); //ZHitmanAction::AddCallBack(MetaKey::Value,Animation::ActiveAnimation::ECallType)
        virtual void AddCallBack(const char*, int); // ZHitmanAction::AddCallBack(char const*,Animation::ActiveAnimation::ECallType)
        virtual void PlayAnim(Glacier::Animation::Header* anim, float, float);

        // data
        Glacier::Animation::ActiveAnimation* m_pBoneAnim; // PC +0x08
        ZHitman3* m_pHitman;                            // PC +0x0C
    };
    RE_VERIFY_SIZE(ZHitmanAction, 0x10);
    RE_VERIFY_OFFSET(ZHitmanAction, m_pBoneAnim, 0x08);
    RE_VERIFY_OFFSET(ZHitmanAction, m_pHitman, 0x0C);
}
