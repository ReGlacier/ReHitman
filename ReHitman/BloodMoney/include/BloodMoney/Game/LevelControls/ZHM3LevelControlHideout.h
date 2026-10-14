#pragma once

#include <Glacier/ReGlacier.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHM3ItemWeapon;
    struct sSuitcaseItem;

    class ZHM3LevelControlHideout : public ZHM3LevelControl
    {
    public:
        ZHM3LevelControlHideout();
        ~ZHM3LevelControlHideout() override;

        // Own overrides retain the inherited 101-entry slot contract.
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void End() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void MusicInit() override;
        void CharacterKilled(Glacier::ZREF actorRef) override;
        void MissionCompleted() override;

        DECLARE_ROUT_CLASS(ZHM3LevelControlHideout, ZBoxPrimitive, LevelControlHideout, 0x130, 1);
        static const Glacier::RTP::ZPropertyInfo& Properties();

        bool CheckItem(Glacier::ZREF itemRef);
        bool CheckCustomWeaponState(Glacier::ZREF itemRef);
        void ReplaceCustomPistolWithDualShit(ZHM3ItemWeapon* weapon, sSuitcaseItem& item);
        void AddAvailableAmmoType(EHM3ItemType type);
        bool IsAmmoTypeAvailable(EHM3ItemType type) const;

        // data
        EHM3ItemType m_eAvailableAmmoType[15]; // +0x5D8
        int m_iNumberOfAmmoTypes; // +0x614
    };
    RE_VERIFY_SIZE(ZHM3LevelControlHideout, 0x618); // PC factory 0x6B32C0
    RE_VERIFY_OFFSET(ZHM3LevelControlHideout, m_eAvailableAmmoType, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlHideout, m_iNumberOfAmmoTypes, 0x614);
}