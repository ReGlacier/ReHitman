#include <BloodMoney/Game/ZHM3WeaponUpgradeControl.h>

#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3WeaponUpgrade.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeWeapon.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>


namespace Hitman
{
    using Glacier::ZGROUP;
    namespace
    {
        Glacier::ZGEOM* GetUpgradeWeapon(const ZHM3WeaponUpgradeControl& control, EWeaponType type)
        {
            switch (type)
            {
            case EWeaponType::EW_UNKNOWN: return control.m_pCustomRifleSniperUpgradeWeapon;
            case EWeaponType::EW_PISTOL: return control.m_pCustomGunHardballerUpgradeWeapon;
            case EWeaponType::EW_ASSAULT_RIFLE: return control.m_pCustomRifleAssaultUpgradeWeapon;
            case EWeaponType::EW_SUB_MACHINE_GUN: return control.m_pCusomSmgUpgradeWeapon;
            case EWeaponType::EW_SHOTGUN: return control.m_pCustomRifleShotgunUpgradeWeapon;
            }
            ZASSERT(false);
            return nullptr;
        }

        // PC 0x64CAC0 -> 0x64A5D0. True when the weapon's custom template lists eUpgradeType.
        bool HasUpgrade(ZHM3ItemWeaponCustom* pWeapon, EUpgradeType eUpgradeType)
        {
            return pWeapon->HasUpgrade(static_cast<int>(eUpgradeType));
        }
    }

    // PC 0x653770.
    ZHM3WeaponUpgradeControl::ZHM3WeaponUpgradeControl(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZGROUP(psName, pBaseGeom)
    {
        if (Glacier::g_pGameData != nullptr)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pWeaponUgradeControl = this;
    }

    ZHM3WeaponUpgradeControl::~ZHM3WeaponUpgradeControl() = default;

    // PC 0x6535C0.
    const Glacier::RTP::ZPropertyInfo& ZHM3WeaponUpgradeControl::GetProperties() const
    {
        return ZHM3WeaponUpgradeControl::Info;
    }

    uint32_t ZHM3WeaponUpgradeControl::GetObjectId() const
    {
        return ZHM3WeaponUpgradeControl::m_Id;
    }

    void ZHM3WeaponUpgradeControl::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZHM3WeaponUpgradeControl::m_Id;
        mask = ZHM3WeaponUpgradeControl::m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZHM3WeaponUpgradeControl::GetOldClassInfo() const
    {
        return ZHM3WeaponUpgradeControl::m_OldClassInfo;
    }

    // PC 0x653A40.
    void ZHM3WeaponUpgradeControl::ClassInit()
    {
        InitWeaponReferences();
    }

    // PC vtable slot 104 targets the same base-call thunk as ZWINGROUP::CopyData.
    void ZHM3WeaponUpgradeControl::CopyData(const Glacier::ZGEOM* pSource)
    {
        Glacier::ZGROUP::CopyData(pSource);
    }

    // PC 0x653820. The five upgrade weapons live contiguously and are indexed by EWeaponType.
    void ZHM3WeaponUpgradeControl::InitWeaponReferences()
    {
        const auto resolve = [this](Glacier::ZGEOM*& field, const char* name)
        {
            field = FindGeom(name, nullptr);
            ZASSERT(field && (field->GetObjectId() & ZHM3WeaponUpgradeWeapon::m_Mask) == ZHM3WeaponUpgradeWeapon::m_Id);
        };
        resolve(m_pCustomRifleSniperUpgradeWeapon, "CustomRifleSniper");
        resolve(m_pCustomGunHardballerUpgradeWeapon, "CustomGunHardballer");
        resolve(m_pCustomRifleAssaultUpgradeWeapon, "CustomRifleAssault");
        resolve(m_pCusomSmgUpgradeWeapon, "CustomSmg");
        resolve(m_pCustomRifleShotgunUpgradeWeapon, "CustomRifleShotgun");
    }

    // PC 0x653350.
    ZHM3WeaponUpgrade* ZHM3WeaponUpgradeControl::GetUpgrade(EWeaponType weaponType, EUpgradeType upgradeType)
    {
        auto* pWeapon = static_cast<ZHM3WeaponUpgradeWeapon*>(GetUpgradeWeapon(*this, weaponType));
        return pWeapon->GetUpgrade(upgradeType);
    }

    // PC 0x653A00.
    void ZHM3WeaponUpgradeControl::ApplyDefaultUpgrades(EWeaponType weaponType, ZHM3ItemWeaponCustom *pCustomGun)
    {
        Glacier::ZGEOM* pWeapon = GetUpgradeWeapon(*this, weaponType);

        ZASSERT(pWeapon != nullptr);
        ZASSERT((pWeapon->GetObjectId() & ZHM3WeaponUpgradeWeapon::m_Mask) == ZHM3WeaponUpgradeWeapon::m_Id);

        static_cast<ZHM3WeaponUpgradeWeapon*>(pWeapon)->ApplyDefaultBones(pCustomGun);
    }

    // PC 0x653AF0 is a controller method, despite its misattributed IDA template symbol.
    // Caller 0x650694 supplies this controller in ECX and all four arguments.
    void ZHM3WeaponUpgradeControl::ApplyUpgrades(EWeaponType weaponType, ZHM3ItemWeaponCustom *pCustomGun, Glacier::REFTAB *pUpgrades, bool bApply)
    {
        if (pUpgrades == nullptr)
            return;

        Glacier::RefRun run;
        pUpgrades->RunInitNxtRef(&run);
        for (uint32_t lUpgradeType = pUpgrades->RunNxtRef(&run); run; lUpgradeType = pUpgrades->RunNxtRef(&run))
        {
            ZHM3WeaponUpgrade* pUpgrade = GetUpgrade(weaponType, static_cast<EUpgradeType>(lUpgradeType));

            if (pUpgrade != nullptr)
            {
                pUpgrade->ApplyUpgrade(pCustomGun, bApply);
                AddVisibleBonesFromUpgrade(pCustomGun, pUpgrade);
                HideVisibleBonesFromUpgrade(pCustomGun, pUpgrade);

                if (weaponType == EWeaponType::EW_SUB_MACHINE_GUN)
                    FixCustomSMGBones(weaponType, pCustomGun, static_cast<EUpgradeType>(lUpgradeType));

            }
            else
                pUpgrades->RunDelRef(&run);
        }
    }

    // PC 0x653920. Every ZGEOM referenced by "m_BoneIncludes" contributes its base-geom name to
    // the weapon's visible-bone list.
    void ZHM3WeaponUpgradeControl::AddVisibleBonesFromUpgrade(ZHM3ItemWeaponCustom* pCustomGun, ZHM3WeaponUpgrade* pUpgrade)
    {
        if (pUpgrade->m_BoneIncludes == nullptr)
            return;

        Glacier::RefRun cRun;
        pUpgrade->m_BoneIncludes->RunInitNxtRef(&cRun);
        for (uint32_t ref = pUpgrade->m_BoneIncludes->RunNxtRef(&cRun); cRun;
             ref = pUpgrade->m_BoneIncludes->RunNxtRef(&cRun))
        {
            Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(ref);

            const char* psBoneName = pGeom->BaseGeom()->m_Name;
            if (psBoneName == nullptr)
                psBoneName = "<NONAME>";

            pCustomGun->AddVisibleBone(psBoneName);
        }
    }

    // PC 0x653990. Mirror of AddVisibleBonesFromUpgrade using "m_BoneExcludes".
    void ZHM3WeaponUpgradeControl::HideVisibleBonesFromUpgrade(ZHM3ItemWeaponCustom* pCustomGun, ZHM3WeaponUpgrade* pUpgrade)
    {
        if (pUpgrade->m_BoneExcludes == nullptr)
            return;

        Glacier::RefRun cRun;
        pUpgrade->m_BoneExcludes->RunInitNxtRef(&cRun);
        for (uint32_t ref = pUpgrade->m_BoneExcludes->RunNxtRef(&cRun); cRun;
             ref = pUpgrade->m_BoneExcludes->RunNxtRef(&cRun))
        {
            Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(ref);

            const char* psBoneName = pGeom->BaseGeom()->m_Name;
            if (psBoneName == nullptr)
                psBoneName = "<NONAME>";

            pCustomGun->RemoveVisibleBone(psBoneName);
        }
    }

    // PC 0x653660. The SMG reuses the same silencer/laser geoms for the short-barrel variants, so
    // when both a short barrel and a silencer/laser are present the long bones must be removed
    // (and vice versa).
    void ZHM3WeaponUpgradeControl::FixCustomSMGBones(EWeaponType /*weaponType*/, ZHM3ItemWeaponCustom* pCustomGun, EUpgradeType eUpgradeType)
    {
        switch (eUpgradeType)
        {
        case UT_ShortBarrel:
            if (HasUpgrade(pCustomGun, UT_Silencer1))
                pCustomGun->RemoveVisibleBone("W_Bone_Silencer_Type1");
            else if (HasUpgrade(pCustomGun, UT_Silencer2))
                pCustomGun->RemoveVisibleBone("W_Bone_Silencer_Type2");

            if (HasUpgrade(pCustomGun, UT_LaserSight))
                pCustomGun->RemoveVisibleBone("W_Bone_LaserSight");
            break;

        case UT_Silencer1:
            pCustomGun->RemoveVisibleBone(HasUpgrade(pCustomGun, UT_ShortBarrel)
                ? "W_Bone_Silencer_Type1"
                : "W_Bone_Silencer_Type01_Short");
            break;

        case UT_Silencer2:
            pCustomGun->RemoveVisibleBone(HasUpgrade(pCustomGun, UT_ShortBarrel)
                ? "W_Bone_Silencer_Type2"
                : "W_Bone_Silencer_Type02_Short");
            break;

        case UT_LaserSight:
            pCustomGun->RemoveVisibleBone(HasUpgrade(pCustomGun, UT_ShortBarrel)
                ? "W_Bone_LaserSight"
                : "W_Bone_LaserSight01_ShortBarrel");
            break;

        default:
            break;
        }
    }

    // PC 0x653A50. Appends the ZGEOM of every ZHM3WeaponUpgrade child of the upgrade pool weapon.
    void ZHM3WeaponUpgradeControl::GetUpgradeList(EWeaponType weaponType, Glacier::REFTAB* pOut)
    {
        Glacier::ZGEOM* pUpgradeWeapon = GetUpgradeWeapon(*this, weaponType);
        Glacier::ZGROUP* pGroup = static_cast<Glacier::ZGROUP*>(pUpgradeWeapon);

        for (Glacier::ZBaseGeom* pBaseGeom = pGroup->m_pGroupFirst; pBaseGeom != nullptr; pBaseGeom = pBaseGeom->Next())
        {
            Glacier::ZGEOM* pGeom = pBaseGeom->GetGeom();
            const bool matches = pGeom
                ? (pGeom->GetObjectId() & ZHM3WeaponUpgrade::m_Mask) == ZHM3WeaponUpgrade::m_Id
                : pBaseGeom->IsDerivedFromStdObj(ZHM3WeaponUpgrade::m_Id);
            if (matches)
                pOut->Add(reinterpret_cast<uint32_t>(pBaseGeom->GetGeom()));
        }
    }

    EWeaponType ZHM3WeaponUpgradeControl::GetWeaponType(const char *psWeaponName)
    {
        // PC 0x6535E0.
        if (!Glacier::strcasecmp("Custom_AssaultRifle", psWeaponName))
            return EWeaponType::EW_ASSAULT_RIFLE;
        if (!Glacier::strcasecmp("Custom_Pistol", psWeaponName) || !Glacier::strcasecmp("Custom_Pistol_PICKUP", psWeaponName))
            return EWeaponType::EW_PISTOL;
        if (!Glacier::strcasecmp("Custom_ShotGun", psWeaponName))
            return EWeaponType::EW_SHOTGUN;
        return Glacier::strcasecmp("Custom_SubMachineGun", psWeaponName) != 0 ? EWeaponType::EW_UNKNOWN : EWeaponType::EW_SUB_MACHINE_GUN;
    }

#   pragma region " --- RTTI --- "
    STATIC_CLASS_VAR_IMPL(ZHM3WeaponUpgradeControl, const char*, FactoryName, 0, "ZHM3WeaponUpgradeControl");
    STATIC_CLASS_VAR_IMPL(ZHM3WeaponUpgradeControl, Glacier::RTP::ZPropertyInfo, Info, 0x80FF1C,
        (Glacier::RTP::ZPropertyInfo{nullptr, &ZGROUP::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZHM3WeaponUpgradeControl, 0x9B1E30, 0x9B1E34);
    REGISTER_GLACIER_GEOM_CLASS(ZHM3WeaponUpgradeControl, ZGROUP, ZHM3WeaponUpgradeControl::m_TypeId, 0x9B1E80);
#   pragma endregion
}
