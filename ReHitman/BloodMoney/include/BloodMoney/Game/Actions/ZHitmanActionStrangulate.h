#pragma once
#include <Glacier/IK/ZLnkAction.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Hitman
{
    class ZHitman3;
    class ZHM3Actor;
    class ZHM3ItemTemplateWeapon;
    class ZHitmanActionStrangulate : public Glacier::ZLnkAction
    {
    public:
        ZHitmanActionStrangulate(ZHitman3* owner, ZHM3ItemTemplateWeapon* weaponTemplate);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool CanStrangle() const;
        bool IsHighTarget() const;
        Glacier::Animation::Header* SelectNormalAnimation(const char*& targetName);
        ZHitman3* m_pOwner;
        ZHM3ItemTemplateWeapon* m_pWeaponTemplate;
        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnimation;
        Glacier::Animation::Header* m_pTighten;
        Glacier::Animation::Header* m_pCrouchTighten;
        Glacier::Animation::Header* m_pMiss;
        const char* m_psTargetAnimation;
        Glacier::TIMETYPE m_StartTime;
        Glacier::TIMETYPE m_ReleaseTime;
        int32_t m_iState;
        int32_t m_iLastFrame;
        bool m_bFlag;
        RE_ADD_PADDING(15);
    };
    RE_VERIFY_SIZE(ZHitmanActionStrangulate, 0x48);
    RE_VERIFY_OFFSET(ZHitmanActionStrangulate, m_pOwner, 0x08);
    RE_VERIFY_OFFSET(ZHitmanActionStrangulate, m_iState, 0x30);
}
