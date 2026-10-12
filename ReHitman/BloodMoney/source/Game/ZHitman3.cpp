#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>

#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>

#include <cstring>

namespace Hitman
{
    // PC 0x6186E0
    EHM3ItemType ZHM3Inventory::GetItemType(Glacier::ZGEOM* pItem)
    {
        if (pItem == nullptr)
            return EHM3ItemType::eHM3NoType;

        // Templates first, then the runtime items; the order mirrors the PC body.
        if ((ZHM3ItemTemplate::m_Mask & pItem->GetObjectId()) == ZHM3ItemTemplate::m_Id)
            return static_cast<ZHM3ItemTemplate*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemTemplateContainer::m_Mask & pItem->GetObjectId()) == ZHM3ItemTemplateContainer::m_Id)
            return static_cast<ZHM3ItemTemplateContainer*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemTemplateWeapon::m_Mask & pItem->GetObjectId()) == ZHM3ItemTemplateWeapon::m_Id)
            return static_cast<ZHM3ItemTemplateWeapon*>(pItem)->GetHM3ItemType();

        if ((ZHM3Item::m_Mask & pItem->GetObjectId()) == ZHM3Item::m_Id)
            return static_cast<ZHM3Item*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemWeapon::m_Mask & pItem->GetObjectId()) == ZHM3ItemWeapon::m_Id)
            return static_cast<ZHM3ItemWeapon*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemContainer::m_Mask & pItem->GetObjectId()) == ZHM3ItemContainer::m_Id)
            return static_cast<ZHM3ItemContainer*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemAmmo::m_Mask & pItem->GetObjectId()) == ZHM3ItemAmmo::m_Id)
            return static_cast<ZHM3ItemAmmo*>(pItem)->GetHM3ItemType();

        return EHM3ItemType::eHM3NoType;
    }

    // PC 0x5EC270
    bool ZHitman3::CanDropItem(Glacier::ZItem* pItem) const
    {
        // GetItemType is non-const on the PC build; the original const-strips `this` to reach it.
        const EHM3ItemType eType = const_cast<ZHitman3*>(this)->GetItemType(pItem);

        return eType != EHM3ItemType::eHM3CC_FiberWire_01
            && eType != EHM3ItemType::eHM3Binoculars
            && eType != EHM3ItemType::eHM3RemoteControl
            && eType != EHM3ItemType::eHM3NoType;
    }

    // PC 0x5ED450
    bool ZHitman3::IsItemSuitcase(Glacier::ZItem* pItem, bool bSuitcase) const
    {
        // GetItemType is non-const on the PC build; the original const-strips `this` to reach it.
        switch (const_cast<ZHitman3*>(this)->GetItemType(pItem))
        {
        // Only a suitcase while bSuitcase is false.
        case EHM3ItemType::eHM3Suitcase:
        case EHM3ItemType::eHM3M07SuitcaseNegotiator:
        case EHM3ItemType::eHM3ContainerBriefcase:
        case EHM3ItemType::eHM3ContainerBriefcaseAfrikaner:
        case EHM3ItemType::eHM3ContainerBriefcaseDiamonds:
        case EHM3ItemType::eHM3ContainerBriefcaseSheik:
        case EHM3ItemType::eHM3EquipSuitcaseFoilPadded:
        case EHM3ItemType::eHM3ContainerSuitcaseWoman:
            return !bSuitcase;

        // Always a suitcase.
        case EHM3ItemType::eHM3M11FlightcaseRifle:
        case EHM3ItemType::eHM3ContainerRifle:
        case EHM3ItemType::eHM3ContainerSuitcaseSniper01:
            return true;

        default:
            return false;
        }
    }

    // PC 0x6321E0
    Glacier::ZVector3 ZHitman3::GetMovementVector() const
    {
        Glacier::ZVector3 vMovement;
        std::memcpy(&vMovement, reinterpret_cast<const uint8_t*>(this) + 0x132C, sizeof(vMovement));
        return vMovement;
    }

    // PC 0x5EECF0.
    bool ZHitman3::IsHideableWeapon(Glacier::ZItem* item)
    {
        if (static_cast<uint32_t>(item->GetItemTemplate()->GetItemSize()) < 2)
            return true;
        switch (static_cast<int>(ZHM3ItemTool::GetHM3Type(item)))
        {
        case 8: case 38: case 40: case 41: case 42: case 43: case 44: case 45: case 47:
        case 51: case 52: case 53: case 54: case 188: case 199: case 200: case 312:
            return true;
        default:
            return false;
        }
    }

    // PC 0x5F34C0.
    void ZHitman3::DeathSequenceActorHeadShot()
    {
        if (m_bDeathSequenceActive)
            ++m_iDeathSequenceNrKills;
    }

    // PC 0x5F1810
    bool ZHitman3::IsInScopeMode() const
    {
        if (m_pCameraControl == nullptr)
            return false;

        if (m_bFakeScopeMode)
            return true;

        // Camera modes 3 and 9 are the scope / binocular views.
        const int lCameraMode = m_pCameraControl->m_fieldD4;
        return lCameraMode == 3 || lCameraMode == 9;
    }

    // PC 0x5EEC00.
    void ZHitman3::ChangeCurrentWeaponToBloody()
    {
        auto* pOldWeapon = static_cast<Glacier::ZItemWeapon*>(GetRHandItem());
        if (pOldWeapon == nullptr)
            return;
        Glacier::ZItem* pBloodyWeapon = static_cast<ZHM3ItemWeapon*>(pOldWeapon)->GetBloodyVersionOfWeapon();
        if (pBloodyWeapon == nullptr)
            return;

        DetachItemFromRightHand(GetRHandItem());
        pOldWeapon->SetState(Glacier::IS_HIDE, nullptr);
        SendCommand(
            Glacier::g_pEngineData->RegisterZMsg("MSG_REMOVEITEMFROMINVENTORY", 0, __FILE__, __LINE__),
            reinterpret_cast<void*>(static_cast<uintptr_t>(pOldWeapon->GetRef())), nullptr);

        pBloodyWeapon->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), true, true);
        AttachItemToRightHand(pBloodyWeapon);
        pBloodyWeapon->SetState(Glacier::IS_SHOW, nullptr);
        pBloodyWeapon->SetState(Glacier::eIS_NORMAL, nullptr);
    }

    // PC 0x5EC390.
    bool ZHitman3::OnStartInspection(uint32_t rInspector)
    {
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZClothTracker* pTracker = pGameData->m_pClothTracker;
        if (pTracker == nullptr)
        {
            if (pGameData->m_LevelControl == nullptr || pGameData->m_LevelControl->m_pBaseGeom == nullptr)
                return false;
            pTracker = static_cast<ZClothTracker*>(
                pGameData->m_LevelControl->m_pBaseGeom->AddEvent("ZGEOM_ClothTracker"));
            if (pTracker == nullptr)
                return false;
            pGameData->m_pClothTracker = pTracker;
        }

        // PC 0x5EC390 keys the cloth entry by GetRef() of the object stored at the
        // unreversed ZHitman3+0xFD0 pointer; the player's own ref is the same stable
        // per-level key for the tracker lookups below.
        const Glacier::ZREF rHitmanAs = GetRef();
        if (rHitmanAs == 0)
            return false;

        int inspectorIndex = pTracker->GetInspectorIndex(rHitmanAs, rInspector);
        if (inspectorIndex == -1)
        {
            if (!pTracker->AddInspector(rInspector, rHitmanAs))
                return false;
            inspectorIndex = static_cast<int>(pTracker->m_Inspectors.Count()) - 1;
        }
        pTracker->m_Inspectors[inspectorIndex].bInvestigating = true;
        pTracker->m_iCurrInspectCloth = static_cast<int>(pTracker->GetClothInfoIndex(rHitmanAs));
        return true;
    }
}
