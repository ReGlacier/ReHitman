#pragma once
#include <Glacier/GameBase/Action/ZActionReloadItem.h>

namespace Hitman
{
    class ZHitman3;
    class ZHM3ItemWeapon;
    class ZHitmanActionReloadItem : public Glacier::ZActionReloadItem
    {
    public:
        using ZActionReloadItem::ZActionReloadItem;
        void Terminate() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream&, bool) override;
    };
    RE_VERIFY_SIZE(ZHitmanActionReloadItem,0x44);

    class ZHitmanActionChamberItem : public Glacier::ZLnkAction
    {
    public:
        ZHitmanActionChamberItem(uint32_t,Glacier::ZLNKWHANDS*,Glacier::ZIKHAND*);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream&,bool) override;
        virtual void ChamberWeapon(ZHM3ItemWeapon* weapon);
        Glacier::ZLNKWHANDS* m_pActor;
        Glacier::ZIKHAND* m_pHand;
        ZHM3ItemWeapon* m_pItem;
        Glacier::Animation::ActiveAnimation* m_pAnimation;
    };
    RE_VERIFY_SIZE(ZHitmanActionChamberItem,0x18);
}
