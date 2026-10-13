#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>

#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmoCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeControl.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/RTP/VirtualTables.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>


namespace Hitman
{
    namespace
    {
        ZHM3ItemTemplateAmmoCustom* GetCustomAmmo(ZHM3ItemWeaponCustom* pWeapon)
        {
            Glacier::ZItemTemplateAmmo* pAmmo = pWeapon->GetAmmoTemplate();
            ZASSERT(pAmmo != nullptr);
            ZASSERT((pAmmo->GetObjectId() & ZHM3ItemTemplateAmmoCustom::m_Mask) == ZHM3ItemTemplateAmmoCustom::m_Id);
            return static_cast<ZHM3ItemTemplateAmmoCustom*>(pWeapon->GetAmmoTemplate());
        }
    }

    // PC constructor wrapper 0x650E70: only the visible-bone count and reload counter are cleared.
    ZHM3ItemWeaponCustom::ZHM3ItemWeaponCustom(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZHM3ItemWeapon(psName, pBaseGeom)
        , m_nNumOfReloads(0)
    {
    }

    // PC 0x650440 (scalar deleting wrapper 0x650420): no derived cleanup.
    ZHM3ItemWeaponCustom::~ZHM3ItemWeaponCustom() = default;

    // PC 0x6503D0 / 0x6503F0 / 0x650400 / 0x6503E0, slots 12--15.
    const Glacier::RTP::ZPropertyInfo& ZHM3ItemWeaponCustom::GetProperties() const
    {
        return Info;
    }

    uint32_t ZHM3ItemWeaponCustom::GetObjectId() const
    {
        return m_Id;
    }

    void ZHM3ItemWeaponCustom::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZHM3ItemWeaponCustom::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    // PC 0x6511D0, slot 83.
    void ZHM3ItemWeaponCustom::ClassInit2()
    {
        ZHM3ItemWeapon::ClassInit2();
        GetAnims();
        auto* pTemplate = static_cast<ZHM3ItemWeaponCustomTemplate*>(GetItemTemplate());
        m_eWeaponOperation = pTemplate->m_CustomData.m_eWeaponOperation;
        m_VisibleBones.Clear();
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_pWeaponUgradeControl != nullptr)
        {
            const EWeaponType type = ZHM3WeaponUpgradeControl::GetWeaponType(pTemplate->Name());
            pGameData->m_pWeaponUgradeControl->ApplyDefaultUpgrades(type, this);
        }
        UpdateWeaponPartDrawStatus();
    }

    // PC 0x64C460, slot 104; no additional custom fields are copied.
    void ZHM3ItemWeaponCustom::CopyData(const Glacier::ZGEOM* source)
    {
        ZHM3ItemWeapon::CopyData(source);
        source->GetObjectId();
    }

    // PC 0x64F280, slot 196. The final qualified call performs the shared activation/callback work.
    void ZHM3ItemWeaponCustom::ReloadStartActivateAnimation()
    {
        switch (GetHM3ItemType())
        {
        case EHM3ItemType::eHM3CustomHardballer:
        {
            auto* pHitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            if (HasUpgrade(14))
            {
                m_iClipBoneNr = m_pGround->GetBoneNrFromName("W_Bone_Clip_Large");
                const bool leftDual = pHitman->GetLHandWeapon() == this && pHitman->IsDualWeapon(this);
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName(
                    leftDual ? "/Movement/Reload_LargeClip_Left" : "/Movement/Reload_Large_Clip");
            }
            else if (pHitman->GetLHandWeapon() == this && pHitman->IsDualWeapon(this))
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName("/Movement/Reload_Left");
            break;
        }
        case EHM3ItemType::eHM3CustomSniper:
            if (HasUpgrade(37))
            {
                m_iClipBoneNr = m_pGround->GetBoneNrFromName("W_Bone_Shell");
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName("/Movement/Reload_Bolt");
            }
            else
            {
                m_iClipBoneNr = m_pGround->GetBoneNrFromName(HasUpgrade(14) ? "W_Bone_Clip_02" : "W_Bone_Clip_01");
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName("/Movement/Reload");
            }
            break;
        case EHM3ItemType::eHM3CustomSMG:
            if (HasUpgrade(16))
            {
                m_iClipBoneNr = m_pGround->GetBoneNrFromName("W_Bone_Clip_Dobble");
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName(
                    m_nNumOfReloads % 2 ? "/Movement/Reload_DoubleCLip" : "/Movement/Reload");
            }
            break;
        case EHM3ItemType::eHM3CustomMG:
            if (HasUpgrade(16))
            {
                m_iClipBoneNr = m_pGround->GetBoneNrFromName("W_Bone_Clip_Double");
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName(
                    m_nNumOfReloads % 2 ? "/Movement/Reload_DoubleClip" : "/Movement/Reload");
            }
            else if (HasUpgrade(17))
            {
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName("/Movement/Reload_100Shot");
                m_iClipBoneNr = m_pGround->GetBoneNrFromName("W_Bone_Clip_100Rounds");
            }
            break;
        case EHM3ItemType::eHM3CustomSG:
            if (HasUpgrade(8))
            {
                m_iClipBoneNr = m_pGround->GetBoneNrFromName("w_bone_clip_large");
                m_pAnimReload = m_pGround->GetAnimHeaderFromHandleName("/Movement/Reload_Clip");
            }
            break;
        default:
            break;
        }
        ZHM3ItemWeapon::ReloadStartActivateAnimation();
    }

    // PC shared body 0x64E8C0, slot 7: resolve the saved running-animation ID after ZGEOM load.
    void ZHM3ItemWeaponCustom::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        Glacier::ZGEOM::LoadObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
        {
            int32_t id;
            stream.Exchange("m_pBoneAnimId", id);
            if (m_pGround != nullptr)
                m_pBoneAnim = m_pGround->IsAnimationRunning(id);
        }
    }

    // PC shared body 0x64E940, slot 8.
    void ZHM3ItemWeaponCustom::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        Glacier::ZGEOM::SaveObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
        {
            int32_t id = m_pBoneAnim != nullptr ? m_pBoneAnim->sequenceId : -1;
            stream.Exchange("m_pBoneAnimId", id);
        }
    }

    // PC slot 53, shared return-true body 0x580400.
    bool ZHM3ItemWeaponCustom::WantDrawBufferControl() const
    {
        return true;
    }

    // PC 0x64A820, slot 179.
    Glacier::WEAPONOPERATION ZHM3ItemWeaponCustom::GetWeaponOperation()
    {
        ZASSERT(GetItemTemplate() != nullptr);
        return static_cast<ZHM3ItemWeaponCustomTemplate*>(GetItemTemplate())->m_CustomData.m_eWeaponOperation;
    }

    // PC 0x64CB10, slot 193.
    int ZHM3ItemWeaponCustom::GetNumOfBulletsPerReloadCycle()
    {
        return GetHM3ItemType() == EHM3ItemType::eHM3CustomSG && HasUpgrade(16) ? 2 : 1;
    }

    // PC 0x64A880.
    void ZHM3ItemWeaponCustom::GetAnims()
    {
        if (m_pGround == nullptr)
            return;

        m_pAnimReloadBoltAction = m_pGround->GetAnimHeaderFromHandleName("Reload_Bolt");
        m_pAnimReloadDoubleCapMag = m_pGround->GetAnimHeaderFromHandleName("Reload_DoubleClip");
        m_pAnimReloadBeltFeeding = m_pGround->GetAnimHeaderFromHandleName("Reload_100shot");
    }

    // PC 0x64C770, slot 219: forwards the velocity in engine units.
    void ZHM3ItemWeaponCustom::SetMuzzleVelocity(float fVelocity)
    {
        ZHM3ItemWeaponCustomTemplate* pTemplate = GetHM3WeaponTemplate();
        ZASSERT(pTemplate != nullptr);

        pTemplate->SetMuzzleVelocity(fVelocity * 100.0f);
    }

    // PC 0x64C820.
    void ZHM3ItemWeaponCustom::SetSilencerType(ESilencerType type)
    {
        ZHM3ItemWeaponCustomTemplate* pTemplate = GetHM3WeaponTemplate();
        ZASSERT(pTemplate != nullptr);

        pTemplate->m_CustomData.m_eSilencerType = type;
    }

    // PC 0x64F190.
    void ZHM3ItemWeaponCustom::HideBone(uint32_t lBoneId, bool bHide)
    {
        const uint8_t lBoneNr = static_cast<uint8_t>(m_pGround->GetBoneNrFromId(static_cast<uint8_t>(lBoneId)));
        m_pGround->HideBone(lBoneNr, bHide);

        // For the custom hardballer pickup the bone is also toggled on the Ground01/Ground02 sub-geoms.
        if (ZHM3ItemTool::GetHM3Type(this) == EHM3ItemType::eHM3CustomHardballerPickup)
        {
            Glacier::ZLNKOBJ* pGround = static_cast<Glacier::ZLNKOBJ*>(FindGeom("Ground02", nullptr));
            if (pGround == nullptr || pGround == m_pGround)
                pGround = static_cast<Glacier::ZLNKOBJ*>(FindGeom("Ground01", nullptr));
            if (pGround != nullptr)
                pGround->HideBone(lBoneNr, bHide);
        }
    }

    // PC 0x64C480. Removes the bone id from the visible list (last entry back-fills the hole).
    void ZHM3ItemWeaponCustom::RemoveVisibleBone(uint32_t lBoneId)
    {
        const int32_t lIndex = m_VisibleBones.Find(&lBoneId);
        if (lIndex != -1)
            m_VisibleBones.Remove(static_cast<uint32_t>(lIndex));
    }

    // PC 0x64F260.
    void ZHM3ItemWeaponCustom::RemoveVisibleBone(const char* psBoneName)
    {
        RemoveVisibleBone(static_cast<uint32_t>(GetBoneIdFromBoneName(psBoneName)));
    }

    // PC 0x650450.
    void ZHM3ItemWeaponCustom::UpdateWeaponPartDrawStatus()
    {
        if (m_pGround == nullptr)
            return;

        ZASSERT((m_pGround->GetObjectId() & Glacier::ZLNKOBJ::m_Mask) == Glacier::ZLNKOBJ::m_Id);

        const Glacier::SBoneDefinition* pDefinitions = m_pGround->GetBoneDefinitions();
        ZASSERT(pDefinitions != nullptr);
        ZASSERT(m_pGround->m_pBoneModify != nullptr);

        const uint32_t lActiveBones = m_pGround->NumActiveBones();
        for (uint32_t i = 1; i < lActiveBones; ++i)
        {
            const uint32_t lBoneId = pDefinitions[i].Id;
            HideBone(lBoneId, m_VisibleBones.Find(&lBoneId) == -1);
        }
    }

    // PC 0x64A7C0; called by level linking and custom-pistol replacement.
    void ZHM3ItemWeaponCustom::AddUpgrade(EUpgradeType upgrade)
    {
        ZASSERT(GetItemTemplate() != nullptr);
        auto* pTemplate = static_cast<ZHM3ItemWeaponCustomTemplate*>(GetItemTemplate());
        ZASSERT(pTemplate->m_pUpgrades != nullptr);
        const uint32_t type = static_cast<uint32_t>(upgrade);
        if (!pTemplate->m_pUpgrades->Exists(type))
            pTemplate->m_pUpgrades->Add(type);
    }

    // PC 0x6505E0.
    void ZHM3ItemWeaponCustom::ApplyUpgrades(bool bApply)
    {
        ZHM3ItemWeaponCustomTemplate* pTemplate = GetHM3WeaponTemplate();
        ZASSERT(pTemplate != nullptr);

        m_VisibleBones.Clear();

        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_pWeaponUgradeControl != nullptr)
        {
            const EWeaponType eWeaponType = ZHM3WeaponUpgradeControl::GetWeaponType(pTemplate->Name());
            pGameData->m_pWeaponUgradeControl->ApplyDefaultUpgrades(eWeaponType, this);
        }

        pTemplate = static_cast<ZHM3ItemWeaponCustomTemplate*>(GetItemTemplate());
        pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_pWeaponUgradeControl != nullptr)
        {
            const EWeaponType eWeaponType = ZHM3WeaponUpgradeControl::GetWeaponType(pTemplate->Name());
            pGameData->m_pWeaponUgradeControl->ApplyUpgrades(eWeaponType, this, pTemplate->m_pUpgrades, bApply);
        }

        UpdateWeaponPartDrawStatus();
    }

    // PC 0x650520.
    void ZHM3ItemWeaponCustom::ClearUpgrades()
    {
        ZHM3ItemWeaponCustomTemplate* pTemplate = GetHM3WeaponTemplate();
        ZASSERT(pTemplate != nullptr);

        m_VisibleBones.Clear();

        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_pWeaponUgradeControl != nullptr)
        {
            const EWeaponType eWeaponType = ZHM3WeaponUpgradeControl::GetWeaponType(pTemplate->Name());
            pGameData->m_pWeaponUgradeControl->ApplyDefaultUpgrades(eWeaponType, this);
        }

        pTemplate->ClearUpgrades();

        // PC 0x650520 / iOS 0x1000C4A54. The item template virtual at vtable +0x2DC is
        // ZItemTemplateWeapon::SelectNextWeaponOperation (PC slot 183, 0x511F00); its result is fed to
        // the item's SetWeaponOperation override (PC slot 180, 0x64A850), after which the magazine is
        // refilled to the restored capacity:
        //   SelectNextWeaponOperation(WO_MANUAL) -> SetWeaponOperation(...)
        //   SetProjectilesInMagazine(GetProjectilesPerMagazine())
        SetWeaponOperation(pTemplate->SelectNextWeaponOperation(Glacier::EWeaponOperation::WO_MANUAL));
        SetProjectilesInMagazine(GetProjectilesPerMagazine());

        UpdateWeaponPartDrawStatus();
    }

    // PC 0x64C9D0.
    float ZHM3ItemWeaponCustom::GetPrecisionDegrees()
    {
        return GetHM3WeaponTemplate()->GetPrecisionDegrees();
    }

    // PC 0x64CA20. The custom weapon's near damage comes from its (custom) ammo template.
    float ZHM3ItemWeaponCustom::GetNearDamage()
    {
        return GetCustomAmmo(this)->GetNearDamage();
    }

    // PC 0x64CA70.
    float ZHM3ItemWeaponCustom::GetFarDamage()
    {
        return GetCustomAmmo(this)->GetFarDamage();
    }

    // vtbl slot 180  PC 0x64A850. Overrides ZItemWeapon::SetWeaponOperation so the custom template's
    // m_CustomData.m_eWeaponOperation stays in sync with the item's own operation.
    void ZHM3ItemWeaponCustom::SetWeaponOperation(Glacier::WEAPONOPERATION weaponOperation)
    {
        ZHM3ItemWeaponCustomTemplate* pTemplate = GetHM3WeaponTemplate();
        ZASSERT(pTemplate != nullptr);

        pTemplate->m_CustomData.m_eWeaponOperation = weaponOperation;
        m_eWeaponOperation = weaponOperation;
    }

    // Checked downcast shared by the PC custom-template accessors.
    ZHM3ItemWeaponCustomTemplate* ZHM3ItemWeaponCustom::GetHM3WeaponTemplate()
    {
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        ZASSERT(pTemplate != nullptr);
        ZASSERT((pTemplate->GetObjectId() & ZHM3ItemWeaponCustomTemplate::m_Mask) == ZHM3ItemWeaponCustomTemplate::m_Id);
        return static_cast<ZHM3ItemWeaponCustomTemplate*>(GetItemTemplate());
    }

    // PC 0x64C590.
    void ZHM3ItemWeaponCustom::SetProjectilesPerMagazine(int32_t lCount)
    {
        GetCustomAmmo(this)->m_lProjectilesPerMagazine = lCount;
    }

    // PC 0x64C5E0.
    void ZHM3ItemWeaponCustom::SetNearDamage(float fDamage)
    {
        GetCustomAmmo(this)->m_fNearDamage = fDamage;
    }

    // PC 0x64C630.
    void ZHM3ItemWeaponCustom::SetFarDamage(float fDamage)
    {
        GetCustomAmmo(this)->m_fFarDamage = fDamage;
    }

    // PC 0x64C680.
    void ZHM3ItemWeaponCustom::SetRecoilStrengthX(float fStrength)
    {
        GetHM3WeaponTemplate()->m_fRecoilStrengthX = fStrength;
    }

    // PC 0x64C6D0.
    void ZHM3ItemWeaponCustom::SetRecoilStrengthY(float fStrength)
    {
        GetHM3WeaponTemplate()->m_fRecoilStrengthY = fStrength;
    }

    // PC 0x64C720.
    float ZHM3ItemWeaponCustom::GetRecoilStrengthY()
    {
        return GetHM3WeaponTemplate()->GetRecoilStrengthY();
    }

    // PC 0x64C7D0.
    void ZHM3ItemWeaponCustom::SetPrecisionDegrees(float fDegrees)
    {
        GetHM3WeaponTemplate()->m_fPrecisionDeg = fDegrees;
    }

    // PC 0x64C870.
    void ZHM3ItemWeaponCustom::SetScopeType(EScopeType type)
    {
        GetHM3WeaponTemplate()->m_CustomData.m_eScopeType = type;
    }

    // PC 0x64C8C0. Use the virtual custom-data accessor, as in PC.
    void ZHM3ItemWeaponCustom::SetBiPod(bool bEnabled)
    {
        auto* pData = static_cast<ZHM3ItemWeaponCustomTemplate::SCustomWeaponData*>(GetHM3WeaponTemplate()->GetCustomData());
        pData->m_bBiPod = bEnabled;
    }

    // PC 0x64C920.
    void ZHM3ItemWeaponCustom::SetLightWeightFrame(bool bEnabled)
    {
        auto* pData = static_cast<ZHM3ItemWeaponCustomTemplate::SCustomWeaponData*>(GetHM3WeaponTemplate()->GetCustomData());
        pData->m_bLightWeightFrame = bEnabled;
    }

    // PC 0x64C980.
    void ZHM3ItemWeaponCustom::SetCanPenetrate(bool bCanPenetrate)
    {
        GetCustomAmmo(this)->m_bCanPenetrate = bCanPenetrate;
    }

    // PC 0x64CAC0.
    bool ZHM3ItemWeaponCustom::HasUpgrade(int upgrade) const
    {
        Glacier::ZItemTemplate* pTemplate = const_cast<ZHM3ItemWeaponCustom*>(this)->GetItemTemplate();
        ZASSERT(pTemplate != nullptr);
        ZASSERT((pTemplate->GetObjectId() & ZHM3ItemWeaponCustomTemplate::m_Mask) == ZHM3ItemWeaponCustomTemplate::m_Id);
        return static_cast<ZHM3ItemWeaponCustomTemplate*>(const_cast<ZHM3ItemWeaponCustom*>(this)->GetItemTemplate())->HasUpgrade(upgrade);
    }

    // PC 0x64C500. Skips the first bone definition and compares names case-insensitively.
    int32_t ZHM3ItemWeaponCustom::GetBoneIdFromBoneName(const char* psBoneName) const
    {
        if (m_pGround == nullptr)
            return 0;

        ZASSERT((m_pGround->GetObjectId() & Glacier::ZLNKOBJ::m_Mask) == Glacier::ZLNKOBJ::m_Id);

        const Glacier::SBoneDefinition* pDefinitions = m_pGround->GetBoneDefinitions();
        const uint32_t lActiveBones = m_pGround->NumActiveBones();
        if (lActiveBones <= 1)
            return 0;

        for (uint32_t i = 1; i < lActiveBones; ++i)
        {
            if (Glacier::striwcmp(pDefinitions[i].Name, psBoneName) == 0)
                return pDefinitions[i].Id;
        }

        return 0;
    }

    // PC 0x64F210. The bone is only appended when not already present in the visible list.
    void ZHM3ItemWeaponCustom::AddVisibleBone(const char* psBoneName)
    {
        const uint32_t lBoneId = static_cast<uint32_t>(GetBoneIdFromBoneName(psBoneName));
        if (m_VisibleBones.Find(&lBoneId) == -1)
            m_VisibleBones.Push(lBoneId);
    }

    namespace cProperties
    {
        using VisibleBonesProperty = Glacier::RTP::ZDataProperty<ZStackArrayVisibleBones>;

        // PC 0x6A3340 -> 0x6A2670: the container count is anonymous, followed by anonymous uint32 values.
        static void LoadVisibleBones(VisibleBonesProperty*, Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& bones = static_cast<ZHM3ItemWeaponCustom&>(object).m_VisibleBones;
            uint32_t count;
            stream.ExchangeContainer(Glacier::ZToken::Void, &count);
            ZASSERT(count <= bones.TotalNrEntries());
            bones.m_lNrEntries = count;
            for (uint32_t i = 0; i < count; ++i)
                stream.Exchange(stream.GetToken(static_cast<const char*>(nullptr)), *bones.Get(i));
        }

        // PC 0x6A3320 -> 0x6A26F0; the Save entry is the second pointer, not the next adapter's Load entry.
        static void SaveVisibleBones(VisibleBonesProperty*, Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& bones = static_cast<ZHM3ItemWeaponCustom&>(object).m_VisibleBones;
            uint32_t count = bones.Count();
            stream.ExchangeContainer(Glacier::ZToken::Void, &count);
            for (uint32_t i = 0; i < count; ++i)
                stream.Exchange(stream.GetToken(static_cast<const char*>(nullptr)), *bones.Get(i));
        }

        static Glacier::RTP::tVirtualTable<VisibleBonesProperty> VisibleBonesAdapter{
            .Load = LoadVisibleBones,
            .Save = SaveVisibleBones};

        // PC 0x80FA50; its name is not recoverable. CLASS_PROPERTY accounts for the subobject convention.
        static Glacier::RTP::ZDataProperty<int32_t> NumOfReloads{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeaponCustom, m_nNumOfReloads)};
        // PC 0x80FA64; m_VisibleBones is also confirmed by the PS2 type/property name.
        static VisibleBonesProperty VisibleBones{
            .m_Node = {.m_Next = NumOfReloads, .m_Name = "m_VisibleBones", .m_Filter = 2},
            .m_VirtualTable = &VisibleBonesAdapter,
            .m_Offset = CLASS_PROPERTY(ZHM3ItemWeaponCustom, m_VisibleBones)};
    }

    // PC producer 0x7466E0, allocation 0x651840, old-info pointer initialization 0x746740.
    DECLARE_GEOM_CLASS_IMPL(
        ZHM3ItemWeaponCustom,
        ZHM3ItemWeapon,
        0x009B1748,
        "ZHM3ItemWeaponCustom",
        0x0,
        cProperties::VisibleBones,
        0x0080FA78,
        0x009B1518,
        0x009B151C);
}
