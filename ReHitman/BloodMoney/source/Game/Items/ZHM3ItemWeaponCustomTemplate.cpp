#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>


#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmoCustom.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>


namespace Hitman
{
    ZHM3ItemWeaponCustomTemplate::ZHM3ItemWeaponCustomTemplate(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZHM3ItemTemplateWeapon(psName, pBaseGeom)
    {
        // PC 0x64E9C0 initializes only this stored default before ApplyDefaultValues.
        m_DefaultValues.m_WeaponOperations = 0;
        ApplyDefaultValues();
        m_pUpgrades = ZUniMemory::New<Glacier::REFTAB>(4, 0);
        m_pLargeClipParticleControl = nullptr;
        m_pShellParticleControl = nullptr;
    }

    // PC 0x6506D0 forwards to the base destructor; it does not release m_pUpgrades.
    ZHM3ItemWeaponCustomTemplate::~ZHM3ItemWeaponCustomTemplate() = default;

    // PC 0x649BA0 calls the shared no-op PostLoad, not ZHM3ItemTemplateWeapon::PostLoad.
    bool ZHM3ItemWeaponCustomTemplate::PostLoad(Glacier::ISerializerStream& stream)
    {
        Glacier::ZSerializable::PostLoad(stream);
        m_CustomData.m_bHasMagazine = CanHaveMagazines();
        return true;
    }

    // PC 0x64EB10 / 0x64EE40 call ZGEOM directly.
    void ZHM3ItemWeaponCustomTemplate::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        Glacier::ZGEOM::LoadObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            ExchangeSavedGameData(stream);
    }

    void ZHM3ItemWeaponCustomTemplate::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        Glacier::ZGEOM::SaveObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            ExchangeSavedGameData(stream);
    }

    void ZHM3ItemWeaponCustomTemplate::ExchangeSavedGameData(Glacier::ISerializerStream& stream)
    {
        stream.ExchangeRaw(stream.GetToken("m_CustomData"), &m_CustomData, sizeof(m_CustomData));
        stream.ExchangeRaw(stream.GetToken("m_DefaultValues"), &m_DefaultValues, sizeof(m_DefaultValues));
        uint32_t operations = stream.IsLoading() ? 0 : m_WeaponOperations.GetBitfield();
        stream.Exchange("m_WeaponOperations", operations);
        if (stream.IsLoading())
            m_WeaponOperations.SetBitfield(operations);
        uint32_t weaponType = stream.IsLoading() ? operations : static_cast<uint32_t>(m_eWeaponType);
        stream.Exchange("m_eWeaponType", weaponType);
        if (stream.IsLoading())
            m_eWeaponType = static_cast<Glacier::WEAPONTYPE>(weaponType);
        stream.Exchange("m_fTimeBetweenShot", m_fTimeBetweenShots);
        stream.Exchange("m_fImpact", m_fImpact);
        stream.Exchange("m_fFarRange", m_fFarRange);
        stream.Exchange("m_fNearRange", m_fNearRange);
        stream.Exchange("m_fMuzzleVelocity", m_fMuzzleVelocity);
        stream.Exchange("m_fPrecisionDeg", m_fPrecisionDeg);
        stream.Exchange("m_fDamageMultiplier", m_fDamageMultiplier);
        stream.Exchange("m_bCanFireProjectiles", m_bCanFireProjectiles);
        bool canHaveMagazines = m_bCanHaveMagazines != 0;
        stream.Exchange("m_bCanHaveMagazines", canHaveMagazines);
        m_bCanHaveMagazines = canHaveMagazines;
        stream.Exchange("m_bSniperMode", m_bSniperMode);
        stream.Exchange("m_fCartridgeSpeed", m_fCartridgeSpeed);
    }

    // PC 0x64C170: the base engine init precedes the recoil flip and default snapshot.
    void ZHM3ItemWeaponCustomTemplate::ClassInit()
    {
        Glacier::ZItemTemplateWeapon::ClassInit();
        m_fRecoilStrengthY = -m_fRecoilStrengthY;
        SetupDefaultValues();
        if (GetHM3ItemType() == EHM3ItemType::eHM3CustomHardballer)
        {
            Glacier::ZAnimTemplatesNames names;
            if (names.Init())
                names.FindAnimVariationHandle(m_CustomHBAnimHandle, "/FirstPerson/UB_1P_Recoil_CusHardB_Auto");
        }
    }

    // PC 0x64C110, slot 104: only custom runtime data is copied after the parent.
    void ZHM3ItemWeaponCustomTemplate::CopyData(const Glacier::ZGEOM* source)
    {
        ZHM3ItemTemplateWeapon::CopyData(source);
        if ((source->GetObjectId() & m_Mask) == m_Id)
        {
            const auto* pTemplate = static_cast<const ZHM3ItemWeaponCustomTemplate*>(source);
            std::memcpy(&m_CustomData, &pTemplate->m_CustomData, sizeof(m_CustomData));
        }
    }

    // PC 0x64A780, slot 203; the result is the two-byte handle, not an integer ID.
    Glacier::ZAnimVariationHandle ZHM3ItemWeaponCustomTemplate::Get1stPersonRecoilId()
    {
        if (GetHM3ItemType() == EHM3ItemType::eHM3CustomHardballer && HasUpgrade(15) && m_CustomHBAnimHandle.iIndex >= 0)
            return m_CustomHBAnimHandle;
        return m_1stPersonRecoilId;
    }

    // PC 0x64EA90, slot 149.
    uint32_t ZHM3ItemWeaponCustomTemplate::GetItemClassId() const
    {
        return 0x10042Du;
    }

    // PC 0x64A740, slot 172.
    bool ZHM3ItemWeaponCustomTemplate::HasSniperMode()
    {
        return m_CustomData.m_eScopeType != static_cast<EScopeType>(0) || m_CustomData.m_bRedDot;
    }

    // PC slots 175, 177--180 are direct engine thunks.
    float ZHM3ItemWeaponCustomTemplate::GetTimeBetweenShots()
    {
        return Glacier::ZItemTemplateWeapon::GetTimeBetweenShots();
    }

    float ZHM3ItemWeaponCustomTemplate::GetMuzzleVelocity()
    {
        return Glacier::ZItemTemplateWeapon::GetMuzzleVelocity();
    }

    float ZHM3ItemWeaponCustomTemplate::GetNearRange()
    {
        return Glacier::ZItemTemplateWeapon::GetNearRange();
    }

    float ZHM3ItemWeaponCustomTemplate::GetFarRange()
    {
        return Glacier::ZItemTemplateWeapon::GetFarRange();
    }

    float ZHM3ItemWeaponCustomTemplate::GetPrecisionDegrees()
    {
        return Glacier::ZItemTemplateWeapon::GetPrecisionDegrees();
    }

    // PC 0x64A690, slot 181.
    int ZHM3ItemWeaponCustomTemplate::GetDefaultProjectilesPerMagazine()
    {
        return m_CustomData.m_bHasMagazine ? Glacier::ZItemTemplateWeapon::GetDefaultProjectilesPerMagazine() : 1;
    }

    // PC 0x64EAC0 / 0x64EAD0, slots 196 / 197.
    bool ZHM3ItemWeaponCustomTemplate::GetLaserIndicator()
    {
        return m_CustomData.m_bLaserIndicator;
    }

    bool ZHM3ItemWeaponCustomTemplate::GetRedDot()
    {
        return m_CustomData.m_bRedDot;
    }

    // PC 0x64EAB0, slot 200.
    ESilencerType ZHM3ItemWeaponCustomTemplate::GetSilencerType()
    {
        return m_CustomData.m_eSilencerType;
    }

    // PC 0x64C340, slot 204. Preserve the spelling and capitalization of the PC animation names.
    const char* ZHM3ItemWeaponCustomTemplate::GetAnimNameActorReload(int nNumOfReloads)
    {
        switch (GetHM3ItemType())
        {
        case EHM3ItemType::eHM3CustomHardballer:
            if (HasUpgrade(14))
                return "/Reload/Custom_Pistol_LargeClip";
            break;
        case EHM3ItemType::eHM3CustomSniper:
            return HasUpgrade(37) ? "/Reload/Custom_SniperRifle_Bolt" : "/Reload/Custom_SniperRifle";
        case EHM3ItemType::eHM3CustomSMG:
            if (HasUpgrade(16))
                return nNumOfReloads % 2 ? "/Reload/Custom_SMG_Doubleclip" : "/Reload/Custom_SMG";
            break;
        case EHM3ItemType::eHM3CustomMG:
            if (HasUpgrade(17))
                return "/Reload/Custom_AssultRifle_100_Shot";
            if (HasUpgrade(16))
                return nNumOfReloads % 2 ? "/Reload/Custom_AssaultRifle_Doubleclip" : "/Reload/Custom_AssaultRifle";
            break;
        case EHM3ItemType::eHM3CustomSG:
            if (HasUpgrade(8))
                return "/Reload/Custom_Shotgun_Clip";
            break;
        default:
            break;
        }
        return m_pAnimNameActorReload.c_str();
    }

    // PC 0x64C1D0, slot 206.
    void* ZHM3ItemWeaponCustomTemplate::GetClipParticleControl(bool bHasMagazine)
    {
        ZHM3ClipParticleControl* pControl = nullptr;
        const EHM3ItemType type = GetHM3ItemType();
        if (type == EHM3ItemType::eHM3CustomSG && HasUpgrade(8))
        {
            if (!bHasMagazine)
                return m_pClipParticleControl;
            pControl = m_pLargeClipParticleControl;
        }
        else if (type == EHM3ItemType::eHM3CustomSniper && HasUpgrade(14))
            pControl = m_pLargeClipParticleControl;
        else if (type == EHM3ItemType::eHM3CustomSniper && HasUpgrade(37))
            pControl = m_pShellParticleControl;
        else if ((type == EHM3ItemType::eHM3CustomSMG || type == EHM3ItemType::eHM3CustomMG) && HasUpgrade(16))
            pControl = m_pLargeClipParticleControl;
        else if (type == EHM3ItemType::eHM3CustomMG && HasUpgrade(17))
            pControl = m_pShellParticleControl;
        return pControl != nullptr ? pControl : m_pClipParticleControl;
    }

    // PC 0x64A3D0. Capture the sniper flag before forcing sniper mode for the custom sniper.
    void ZHM3ItemWeaponCustomTemplate::SetupDefaultValues()
    {
        m_DefaultValues.m_WeaponOperations = m_WeaponOperations.GetBitfield();
        m_DefaultValues.m_fMuzzleVelocity = m_fMuzzleVelocity;
        m_DefaultValues.m_fPrecisionDeg = m_fPrecisionDeg;
        m_DefaultValues.m_fNearRange = m_fNearRange;
        m_DefaultValues.m_fFarRange = m_fFarRange;
        m_DefaultValues.m_fDamageMultiplier = m_fDamageMultiplier;
        m_DefaultValues.m_fImpact = m_fImpact;
        m_DefaultValues.m_fTimeBetweenShot = m_fTimeBetweenShots;
        m_DefaultValues.m_bCanFireProjectiles = m_bCanFireProjectiles;
        m_DefaultValues.m_bCanHaveMagazines = m_bCanHaveMagazines != 0;
        m_DefaultValues.m_bSniperMode = m_bSniperMode;
        m_DefaultValues.m_eHM3RecoilRandom = static_cast<int32_t>(m_eHM3RecoilRandom);
        m_DefaultValues.m_fRecoilStrengthX = m_fRecoilStrengthX;
        m_DefaultValues.m_fRecoilStrengthY = m_fRecoilStrengthY;
        m_DefaultValues.m_eScope = static_cast<int32_t>(m_eScope);
        m_DefaultValues.m_eSilencerType = static_cast<int32_t>(m_eSilencerType);
        if (GetHM3ItemType() == EHM3ItemType::eHM3CustomSniper)
            m_bSniperMode = true;
    }

    // PC 0x64A6B0.
    void ZHM3ItemWeaponCustomTemplate::SetWeaponOperation(Glacier::WEAPONOPERATION operation)
    {
        m_CustomData.m_eWeaponOperation = operation;
    }

    // PC 0x64A6D0 / 0x64A6F0.
    void ZHM3ItemWeaponCustomTemplate::SetNearRange(float fRange)
    {
        m_fNearRange = fRange * 100.0f;
    }

    void ZHM3ItemWeaponCustomTemplate::SetFarRange(float fRange)
    {
        m_fFarRange = fRange * 100.0f;
    }

    // PC 0x64A710 / 0x64A730.
    void ZHM3ItemWeaponCustomTemplate::SetImpact(float fImpact)
    {
        m_fImpact = fImpact;
    }

    void ZHM3ItemWeaponCustomTemplate::SetTimeBetweenShots(float fTime)
    {
        m_fTimeBetweenShots = fTime;
    }

    // vtbl slot 12 (RTTI)  PC 0x64EA70
    const Glacier::RTP::ZPropertyInfo& ZHM3ItemWeaponCustomTemplate::GetProperties() const
    {
        return ZHM3ItemWeaponCustomTemplate::Info;
    }

    // vtbl slot 13 (RTTI)  PC 0x64EAE0
    uint32_t ZHM3ItemWeaponCustomTemplate::GetObjectId() const
    {
        return ZHM3ItemWeaponCustomTemplate::m_Id;
    }

    // vtbl slot 14 (RTTI)  PC 0x64EAF0
    void ZHM3ItemWeaponCustomTemplate::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZHM3ItemWeaponCustomTemplate::m_Id;
        mask = ZHM3ItemWeaponCustomTemplate::m_Mask;
    }

    // vtbl slot 15 (RTTI)  PC 0x64EA80 -> &ZHM3ItemWeaponCustomTemplate::m_OldClassInfo
    Glacier::ZGEOMCLASSINFO* ZHM3ItemWeaponCustomTemplate::GetOldClassInfo() const
    {
        return ZHM3ItemWeaponCustomTemplate::m_OldClassInfo;
    }

    // PC 0x64EAA0.
    void* ZHM3ItemWeaponCustomTemplate::GetCustomData()
    {
        return &m_CustomData;
    }

    // PC 0x64A6C0. Stores the value into the base ZItemTemplateWeapon muzzle velocity.
    void ZHM3ItemWeaponCustomTemplate::SetMuzzleVelocity(float fVelocity)
    {
        m_fMuzzleVelocity = fVelocity;
    }

    // PC 0x64A5D0.
    bool ZHM3ItemWeaponCustomTemplate::HasUpgrade(int upgrade) const
    {
        if (m_pUpgrades == nullptr)
            return false;
        Glacier::RefRun run;
        m_pUpgrades->RunInitNxtRef(&run);
        for (uint32_t value = m_pUpgrades->RunNxtRef(&run); run; value = m_pUpgrades->RunNxtRef(&run))
        {
            if (value == static_cast<uint32_t>(upgrade))
                return true;
        }
        return false;
    }

    // PC 0x64A720.
    float ZHM3ItemWeaponCustomTemplate::GetImpact() const
    {
        return m_fImpact;
    }

    // PC 0x64C2C0. Clears the applied upgrade table and restores the stored default values.
    void ZHM3ItemWeaponCustomTemplate::ClearUpgrades()
    {
        ZASSERT(m_pUpgrades != nullptr);
        m_pUpgrades->Clear();

        ApplyDefaultValues();

        // PC 0x64C2C0 tail: when the weapon's first ammo template is a ZHM3ItemTemplateAmmoCustom,
        // re-apply the custom ammo template's stored defaults to its live ammo fields.
        Glacier::ZItemTemplateAmmo* pAmmo = GetAmmoTemplate(0);
        if (pAmmo != nullptr &&
            (ZHM3ItemTemplateAmmoCustom::m_Mask & pAmmo->GetObjectId()) == ZHM3ItemTemplateAmmoCustom::m_Id)
        {
            ZHM3ItemTemplateAmmoCustom* pCustomAmmo = static_cast<ZHM3ItemTemplateAmmoCustom*>(pAmmo);
            pCustomAmmo->m_lProjectilesPerMagazine = pCustomAmmo->m_DefaultValues.m_lProjectilesPerMagazine;
            pCustomAmmo->m_lProjectilesPerShot     = pCustomAmmo->m_DefaultValues.m_lProjectilesPerShot;
            pCustomAmmo->m_fNearDamage             = pCustomAmmo->m_DefaultValues.m_fNearDamage;
            pCustomAmmo->m_fFarDamage              = pCustomAmmo->m_DefaultValues.m_fFarDamage;
            pCustomAmmo->m_bCanPenetrate           = pCustomAmmo->m_DefaultValues.m_bCanPenetrate;
        }
    }

    // PC 0x64A4B0. Restores the live weapon/template fields from the stored defaults and resets
    // the custom-weapon flags.
    void ZHM3ItemWeaponCustomTemplate::ApplyDefaultValues()
    {
        // The PC body first resets the runtime custom data (+0x1AC..+0x1BD): silencer/scope/ammo are
        // cleared, the weapon operation is forced to semi-auto, and the flag byte keeps only the
        // flashlight bit and forces the magazine bit.
        m_CustomData.m_eSilencerType = static_cast<ESilencerType>(0);
        m_CustomData.m_eScopeType = static_cast<EScopeType>(0);
        m_CustomData.m_eAmmoType = static_cast<EAmmoType>(0);
        m_CustomData.m_eWeaponOperation = Glacier::EWeaponOperation::WO_SEMIAUTO;

        m_CustomData.m_bNightVision = false;
        m_CustomData.m_bLaserIndicator = false;
        m_CustomData.m_bRedDot = false;
        // m_bFlashLight is preserved.
        m_CustomData.m_bDoubleCapacityAmmo = false;
        m_CustomData.m_bHasMagazine = true;
        m_CustomData.m_bBiPod = false;
        m_CustomData.m_bLightWeightFrame = false;
        m_CustomData.m_bBarrelExtension = false;
        m_CustomData.m_bReloadBoost = false;
        m_CustomData.m_bTrippleAmmo = false;

        // Then every stored default is copied back into the matching live template field.
        m_WeaponOperations.SetBitfield(m_DefaultValues.m_WeaponOperations);
        m_fMuzzleVelocity = m_DefaultValues.m_fMuzzleVelocity;
        m_fPrecisionDeg = m_DefaultValues.m_fPrecisionDeg;
        m_fNearRange = m_DefaultValues.m_fNearRange;
        m_fFarRange = m_DefaultValues.m_fFarRange;
        m_fDamageMultiplier = m_DefaultValues.m_fDamageMultiplier;
        m_fImpact = m_DefaultValues.m_fImpact;
        m_fTimeBetweenShots = m_DefaultValues.m_fTimeBetweenShot;
        m_bCanFireProjectiles = m_DefaultValues.m_bCanFireProjectiles;
        m_bCanHaveMagazines = m_DefaultValues.m_bCanHaveMagazines;
        m_bSniperMode = m_DefaultValues.m_bSniperMode;
        m_eHM3RecoilRandom = static_cast<EHM3RecoilRandom>(m_DefaultValues.m_eHM3RecoilRandom);
        m_fRecoilStrengthX = m_DefaultValues.m_fRecoilStrengthX;
        m_fRecoilStrengthY = m_DefaultValues.m_fRecoilStrengthY;
        m_eScope = static_cast<EHM3WeaponScope>(m_DefaultValues.m_eScope);
        m_eSilencerType = static_cast<ESilencerType>(m_DefaultValues.m_eSilencerType);

        // PC tail: the custom sniper always uses the large scope.
        if (GetHM3ItemType() == EHM3ItemType::eHM3CustomSniper)
            m_CustomData.m_eScopeType = eLargeScope;
    }


    // PC 0x4636F0: these reference properties deliberately have unreadable getters.
    void ZHM3ItemWeaponCustomTemplate::GetLargeClipParticle(Glacier::ZGEOMREF&)
    {
        ZASSERT(false);
    }

    void ZHM3ItemWeaponCustomTemplate::GetShellParticle(Glacier::ZGEOMREF&)
    {
        ZASSERT(false);
    }

    // PC 0x69F780 / 0x69F7A0; runtime property initialization 0x749AD0 / 0x749B00.
    void ZHM3ItemWeaponCustomTemplate::SetLargeClipParticle(const Glacier::ZGEOMREF& value)
    {
        m_pLargeClipParticleControl = static_cast<ZHM3ClipParticleControl*>(Glacier::ZGEOM::RefToPtr(value.GetRef()));
    }

    void ZHM3ItemWeaponCustomTemplate::SetShellParticle(const Glacier::ZGEOMREF& value)
    {
        m_pShellParticleControl = static_cast<ZHM3ClipParticleControl*>(Glacier::ZGEOM::RefToPtr(value.GetRef()));
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC 0x8176B0 / 0x816958 have no recoverable property names.
        static Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF> ShellParticle{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZHM3ItemWeaponCustomTemplate::GetShellParticle,
            .m_Set = &ZHM3ItemWeaponCustomTemplate::SetShellParticle};
        static Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF> LargeClipParticle{
            .m_Node = {.m_Next = ShellParticle, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZHM3ItemWeaponCustomTemplate::GetLargeClipParticle,
            .m_Set = &ZHM3ItemWeaponCustomTemplate::SetLargeClipParticle};
        // PC 0x80FA30: property offsets use the serializable-subobject convention.
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB*> Upgrades{
            .m_Node = {.m_Next = LargeClipParticle, .m_Name = "m_pUpgrades", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeaponCustomTemplate, m_pUpgrades)};
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZHM3ItemWeaponCustomTemplate, // ClassName
        ZHM3ItemTemplateWeapon,       // BaseClass
        0x009B16F8,                   // OldClassInfoAddr
        "ZHM3ItemWeaponCustomTemplate", // FactoryName
        0x0,                          // FactoryNameAddr (documentation only; not bound by the macro)
        cProperties::Upgrades,        // FirstProperty
        0x0080FA44,                   // PropertiesAddr (ZHM3ItemWeaponCustomTemplate::Info)
        0x009B1510,                   // IdAddr (ZHM3ItemWeaponCustomTemplate::m_Id)
        0x009B1514                    // MaskAddr (ZHM3ItemWeaponCustomTemplate::m_Mask)
    );
#   pragma endregion
}
