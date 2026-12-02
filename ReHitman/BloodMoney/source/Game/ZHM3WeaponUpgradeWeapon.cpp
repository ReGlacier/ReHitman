#include <BloodMoney/Game/ZHM3WeaponUpgradeWeapon.h>

#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/ZHM3WeaponUpgrade.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>


namespace Hitman
{
    using Glacier::ZGROUP;
    // vtbl slot 0 (deleting destructor)  PC 0x653200
    ZHM3WeaponUpgradeWeapon::~ZHM3WeaponUpgradeWeapon()
    {
        // PC 0x652850 (misnamed strstreambuf destructor in IDA).
        ZUniMemory::Delete(m_pDefaultBones);
    }

    // PC 0x653020
    ZHM3WeaponUpgradeWeapon::ZHM3WeaponUpgradeWeapon(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZGROUP(psName, pBaseGeom)
        , m_pDefaultBones(nullptr)
    {
    }

    // vtbl slot 12 (RTTI)  PC 0x652830
    const Glacier::RTP::ZPropertyInfo& ZHM3WeaponUpgradeWeapon::GetProperties() const
    {
        return ZHM3WeaponUpgradeWeapon::Info;
    }

    // vtbl slot 13 (RTTI)  PC 0x653170
    uint32_t ZHM3WeaponUpgradeWeapon::GetObjectId() const
    {
        return ZHM3WeaponUpgradeWeapon::m_Id;
    }

    // vtbl slot 14 (RTTI)  PC 0x653180
    void ZHM3WeaponUpgradeWeapon::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZHM3WeaponUpgradeWeapon::m_Id;
        mask = ZHM3WeaponUpgradeWeapon::m_Mask;
    }

    // vtbl slot 15 (RTTI)  PC 0x652840 -> &ZHM3WeaponUpgradeWeapon::m_OldClassInfo
    Glacier::ZGEOMCLASSINFO* ZHM3WeaponUpgradeWeapon::GetOldClassInfo() const
    {
        return ZHM3WeaponUpgradeWeapon::m_OldClassInfo;
    }

    // vtbl slot 104  PC 0x653220
    void ZHM3WeaponUpgradeWeapon::CopyData(const Glacier::ZGEOM* Source)
    {
        ZASSERT(Source != nullptr);
        ZASSERT((Source->GetObjectId() & ZHM3WeaponUpgradeWeapon::m_Mask) == ZHM3WeaponUpgradeWeapon::m_Id);
    }

    // PC 0x653350: the lookup belongs to the upgrade-weapon group, not the controller.
    ZHM3WeaponUpgrade* ZHM3WeaponUpgradeWeapon::GetUpgrade(EUpgradeType type)
    {
        for (auto* base = m_pGroupFirst; base; base = base->Next())
        {
            auto* geom = base->GetGeom();
            const bool matches = geom
                ? (geom->GetObjectId() & ZHM3WeaponUpgrade::m_Mask) == ZHM3WeaponUpgrade::m_Id
                : base->IsDerivedFromStdObj(ZHM3WeaponUpgrade::m_Id);
            if (matches)
            {
                auto* upgrade = static_cast<ZHM3WeaponUpgrade*>(base->GetGeom());
                if (upgrade->m_eType == type)
                    return upgrade;
            }
        }
        return nullptr;
    }

    // PC 0x653240
    void ZHM3WeaponUpgradeWeapon::ApplyDefaultBones(ZHM3ItemWeaponCustom* pCustomGun)
    {
        if (m_pDefaultBones == nullptr)
            return;

        Glacier::RefRun cRun;
        m_pDefaultBones->RunInitNxtRef(&cRun);
        for (uint32_t ref = m_pDefaultBones->RunNxtRef(&cRun); cRun;
             ref = m_pDefaultBones->RunNxtRef(&cRun))
        {
            Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(ref);
            const char* psBoneName = pGeom->BaseGeom()->m_Name;
            if (psBoneName == nullptr)
                psBoneName = "<NONAME>";

            pCustomGun->AddVisibleBone(psBoneName);
        }
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC 0x808C6C: anonymous REFTAB* property, offset 0x48 from ZSerializableBase.
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB*> DefaultBones{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3WeaponUpgradeWeapon, m_pDefaultBones)};
    }

    STATIC_CLASS_VAR_IMPL(ZHM3WeaponUpgradeWeapon, const char*, FactoryName, 0, "ZHM3WeaponUpgradeWeapon");
    STATIC_CLASS_VAR_IMPL(ZHM3WeaponUpgradeWeapon, Glacier::RTP::ZPropertyInfo, Info, 0x808C80,
        (Glacier::RTP::ZPropertyInfo{cProperties::DefaultBones, &ZGROUP::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZHM3WeaponUpgradeWeapon, 0x9B1C60, 0x9B1C64);
    REGISTER_GLACIER_GEOM_CLASS(ZHM3WeaponUpgradeWeapon, ZGROUP, ZHM3WeaponUpgradeWeapon::m_TypeId, 0x9B1CC0);
#   pragma endregion
}
