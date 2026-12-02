#pragma once
#include <Glacier/IK/ZLnkAction.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHitman3;
    class ZHM3Actor;
    class ZHM3Item;
    class ZHM3ItemWeapon;

    class ZHitmanActionSyringe : public Glacier::ZLnkAction
    {
    public:
        ZHitmanActionSyringe(ZHitman3* owner, ZHM3ItemWeapon* weapon, ZHM3Actor* actor);
        ZHitmanActionSyringe(ZHitman3* owner, ZHM3ItemWeapon* weapon, ZHM3Item* item, float height);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        void AlignToItem(Glacier::ZVector3& itemPosition);

        int32_t m_iMode;
        ZHitman3* m_pOwner;
        ZHM3ItemWeapon* m_pWeapon;
        Glacier::Animation::Header* m_pAnimation;
        ZHM3Actor* m_pActor;
        Glacier::TIMETYPE m_StartTime;
        ZHM3Item* m_pItem;
        Glacier::ZMat3x3 m_mItem;
        Glacier::ZVector3 m_vItem;
        float m_fHeight;
    };
    RE_VERIFY_SIZE(ZHitmanActionSyringe, 0x58);
    RE_VERIFY_OFFSET(ZHitmanActionSyringe, m_pOwner, 0x0C);
    RE_VERIFY_OFFSET(ZHitmanActionSyringe, m_pActor, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionSyringe, m_pItem, 0x20);
}
