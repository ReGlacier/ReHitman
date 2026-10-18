#pragma once

#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <BloodMoney/Game/Items/EUpgradeType.h>

namespace Hitman {
    class ZHM3ItemWeaponCustom;
    class ZHM3WeaponUpgrade;

    enum class EWeaponType {
        EW_PISTOL          = 1,
        EW_ASSAULT_RIFLE   = 2,
        EW_SUB_MACHINE_GUN = 3,
        EW_SHOTGUN         = 4,
        EW_UNKNOWN         = 0
    };

    class ZHM3WeaponUpgradeControl : public Glacier::ZGROUP
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZHM3WeaponUpgradeControl, 0x100437u);

        // methods
        ZHM3WeaponUpgradeControl(const char* psName, Glacier::ZBaseGeom* pBaseGeom);

        // vtbl (147 slots, no new slots beyond ZGROUP)
        ~ZHM3WeaponUpgradeControl() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void CopyData(const Glacier::ZGEOM* pSource) override;

        // api
        void InitWeaponReferences();
        void ApplyDefaultUpgrades(EWeaponType weaponType, ZHM3ItemWeaponCustom* pCustomGun);
        ZHM3WeaponUpgrade* GetUpgrade(EWeaponType weaponType, EUpgradeType upgradeType);
        // PC 0x653AF0 (misattributed to the custom template in IDA): controller in ECX,
        // followed by weapon type, custom item, upgrade table and apply flag.
        void ApplyUpgrades(EWeaponType weaponType, ZHM3ItemWeaponCustom* pCustomGun, Glacier::REFTAB* pUpgrades, bool bApply);
        // PC 0x653A50. Appends every ZHM3WeaponUpgrade child of the upgrade weapon to pOut.
        void GetUpgradeList(EWeaponType weaponType, Glacier::REFTAB* pOut);
        // PC 0x653920 / 0x653990. Adds / removes the bones listed by the upgrade on the weapon.
        void AddVisibleBonesFromUpgrade(ZHM3ItemWeaponCustom* pCustomGun, ZHM3WeaponUpgrade* pUpgrade);
        void HideVisibleBonesFromUpgrade(ZHM3ItemWeaponCustom* pCustomGun, ZHM3WeaponUpgrade* pUpgrade);
        // PC 0x653660. Fixes the SMG's silencer / laser bones depending on which variants are present.
        void FixCustomSMGBones(EWeaponType weaponType, ZHM3ItemWeaponCustom* pCustomGun, EUpgradeType eUpgradeType);

        // static methods
        static EWeaponType GetWeaponType(const char* psWeaponName);

        // data (total size is 0x60, base size is 0x4C)
        // The five upgrade weapons are stored contiguously and indexed by EWeaponType
        // (PC 0x653A00 indexes (&m_pCustomRifleSniperUpgradeWeapon)[weaponType]).
        Glacier::ZGEOM* m_pCustomRifleSniperUpgradeWeapon; // +0x4C, EWeaponType::EW_UNKNOWN
        Glacier::ZGEOM* m_pCustomGunHardballerUpgradeWeapon;
        Glacier::ZGEOM* m_pCustomRifleAssaultUpgradeWeapon;
        Glacier::ZGEOM* m_pCusomSmgUpgradeWeapon;
        Glacier::ZGEOM* m_pCustomRifleShotgunUpgradeWeapon;
    };
    RE_VERIFY_SIZE(ZHM3WeaponUpgradeControl, 0x60);
    RE_VERIFY_OFFSET(ZHM3WeaponUpgradeControl, m_pCustomRifleSniperUpgradeWeapon, 0x4C);
    RE_VERIFY_OFFSET(ZHM3WeaponUpgradeControl, m_pCustomGunHardballerUpgradeWeapon, 0x50);
    RE_VERIFY_OFFSET(ZHM3WeaponUpgradeControl, m_pCustomRifleAssaultUpgradeWeapon, 0x54);
    RE_VERIFY_OFFSET(ZHM3WeaponUpgradeControl, m_pCusomSmgUpgradeWeapon, 0x58);
    RE_VERIFY_OFFSET(ZHM3WeaponUpgradeControl, m_pCustomRifleShotgunUpgradeWeapon, 0x5C);
}