#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChargeHit.h>
#include <BloodMoney/Game/Actions/ZHitmanWeaponReloadActions.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBundle.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBody.h>
#include <BloodMoney/Game/Actions/ZHitmanActionBalconyJump.h>
#include <BloodMoney/Game/Actions/ZHitmanActionDestroyDualWeapons.h>
#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackSuitcase.h>
#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackRifle.h>
#include <BloodMoney/Game/Actions/ZHitmanItemPickupActions.h>
#include <BloodMoney/Game/Actions/ZHitmanActionThrowItem.h>
#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/Actions/ZHitmanNativeItemActions.h>
#include <BloodMoney/Game/Actions/ZHitmanActionPutItem.h>
#include <BloodMoney/Game/Actions/ZHitmanActionUseKeyCard.h>
#include <BloodMoney/Game/Actions/ZHitmanActionStealTape.h>
#include <BloodMoney/Game/Actions/ZHitmanUseComputer.h>
#include <BloodMoney/Game/Actions/ZHM3ActionControlActions.h>
#include <Glacier/System/ZSysInterface.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemWatch.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    bool ZHitman3::RunLnkAction(Glacier::ZLnkAction* action)
    {
        // PC 0x5EC330 permits enqueuing while another action is current.
        ZASSERT(action);
        return m_pActionDispatcher->Execute(action);
    }

    Glacier::ZLnkAction* ZHitman3::CreateLnkAction(uint32_t actionId)
    {
        const auto resolveNative = [this](Glacier::ZAnimVariationHandle handle)
        {
            return GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(m_iAnimVariationFlags),
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        };
        switch (actionId)
        {
        case ZHitmanActionChangeClothesFromBundle::ActionId:
            return ZUniMemory::New<ZHitmanActionChangeClothesFromBundle>(this);
        case ZHitmanActionChangeClothesFromBody::ActionId:
            return ZUniMemory::New<ZHitmanActionChangeClothesFromBody>(this);
        case ZHitmanActionBalconyJump::ActionId:
            return ZUniMemory::New<ZHitmanActionBalconyJump>(actionId);
        case 0x10000003u: return ZUniMemory::New<ZHitmanActionPushActor>(this);
        case ZHitmanActionThrowItem::ActionId: return ZUniMemory::New<ZHitmanActionThrowItem>(this);
        case 0x10000005u: return ZUniMemory::New<ZHitmanActionPickLock>(this);
        case 0x10000007u: case 0x1000000Cu: case 0x1000000Eu: return nullptr;
        case 0x10000009u: return ZUniMemory::New<ZHitmanActionDropDeadBody>(this);
        case 0x10000010u: case 0x10000011u: case 0x10000015u: case 0x10000016u:
        case 0x10000017u: case 0x10000018u: case 0x10000029u: case 0x1000002Bu:
        case 0x1000002Fu: case 0x10000040u: case 0x10000045u:
            return ZUniMemory::New<ZHitmanActionChargeHit>(actionId);
        case 0x1000000Au: return ZUniMemory::New<ZHitmanActionHumanShield>(this);
        case 0x1000000Du: return ZUniMemory::New<ZHitmanActionHideWeapon>(this);
        case 0x1000000Fu: return ZUniMemory::New<ZHitmanActionUseKeyCard>(actionId, this);
        case 0x10000012u: return ZUniMemory::New<ZHitmanActionHumanShieldRelease>(this);
        case ZHitmanActionPackUnpackSuitcase::ActionId:
            return ZUniMemory::New<ZHitmanActionPackUnpackSuitcase>(actionId);
        case ZHitmanActionPackUnpackRifle::ActionId:
            return ZUniMemory::New<ZHitmanActionPackUnpackRifle>(actionId);
        case 0x1000001Cu: return ZUniMemory::New<ZHitmanActionPlaceBomb>(actionId);
        case 0x1000001Du: return ZUniMemory::New<ZHitmanSedateCIAAgent>(actionId);
        case 0x10000022u: return ZUniMemory::New<ZHitmanPutDownSuitcase>(actionId);
        case 0x10000023u: return ZUniMemory::New<ZHitmanReviveCIAAgent>(actionId);
        case 0x10000025u: return ZUniMemory::New<ZHitmanDropWeight>(actionId);
        case 0x1000002Eu: return ZUniMemory::New<ZHitmanActionPourFluidOverDevice>(actionId);
        case 0x10000024u: return ZUniMemory::New<ZHitmanActionUseSwitch>(actionId, this);
        case 0x10000026u: return ZUniMemory::New<ZHitmanActionPlaceItemToPos>(actionId);
        case 0x10000027u: return ZUniMemory::New<ZHitmanBreakUtilBox>(actionId);
        case 0x1000002Au: return ZUniMemory::New<ZHitmanUnlockDoor>(actionId);
        case 0x10000030u: return ZUniMemory::New<ZHitmanActionCloseCombatStunTarget>(this);
        case 0x10000031u: return ZUniMemory::New<ZHitmanActionCloseCombatDisarmTarget>(this);
        case 0x10000032u: return ZUniMemory::New<ZHitmanStartStrangleInElev>(actionId);
        case 0x10000033u: return ZUniMemory::New<ZHitmanActionStartDragBody>(this);
        case 0x10000034u: return ZUniMemory::New<ZHitmanUsePhone>(this);
        case 0x10000035u: return ZUniMemory::New<ZHitmanOpenGas>(actionId);
        case 0x10000036u: return ZUniMemory::New<ZHitmanUseComputer>(actionId);
        case 0x10000039u: return ZUniMemory::New<ZHitmanPhoning>(actionId);
        case 0x10000037u: return ZUniMemory::New<ZHitmanActionDestroyDualWeapons>(this);
        case ZHitmanPickupSuitcase::ActionId: return ZUniMemory::New<ZHitmanPickupSuitcase>(actionId);
        case ZHitmanPickupBox::ActionId: return ZUniMemory::New<ZHitmanPickupBox>(actionId);
        case ZHitmanPutDownBox::ActionId: return ZUniMemory::New<ZHitmanPutDownBox>(actionId);
        case ZHitmanBoxFromElevator::ActionId: return ZUniMemory::New<ZHitmanBoxFromElevator>(actionId);
        case ZHitmanPickupBurgers::ActionId: return ZUniMemory::New<ZHitmanPickupBurgers>(actionId);
        case 0x1000003Du: return ZUniMemory::New<ZHitmanBoxToElevator>(actionId);
        case 0x1000003Eu: return CreateHitmanDeathAction(this);
        case ZHitmanActionStealTape::ActionId: return ZUniMemory::New<ZHitmanActionStealTape>(actionId);
        case 0x10000042u: return ZUniMemory::New<ZHitmanPutDownBurgers>(actionId);
        case 0x10000043u: return ZUniMemory::New<ZHitmanActionKnockOnDoor>(actionId);
        case 0x10000046u: return ZUniMemory::New<ZHitmanActionPoisonBottle>(actionId);
        case 3: case 4:
            return ZUniMemory::New<ZHitmanActionPickupItem>(actionId, this, actionId == 3 ? GetLHand() : GetRHand(),
                resolveNative(actionId == 3 ? m_pPickupItemLeft : m_pPickupItemRight));
        case 7:
            return ZUniMemory::New<ZHitmanActionGetItem>(7, this, GetLHand(), m_pPullItemRight, m_pPullItemRight, true);
        case 8:
            if (IsItemSuitcase(GetLHandItem(), false) || GetLHandWeapon() || (m_CurrentStatus & 0x800u))
                return ZUniMemory::New<ZHitmanActionGetItem>(8, this, GetRHand(), m_pAnimPullItemRightSuitcase, m_pAnimPullItemRightSuitcase, false);
            return ZUniMemory::New<ZHitmanActionGetItem>(8, this, GetRHand(), m_pPullItemRight, m_pPullItemRight, true);
        case 9: case 10:
            return ZUniMemory::New<ZHitmanActionDropItem>(actionId, this, actionId == 9 ? GetLHand() : GetRHand(),
                resolveNative(actionId == 9 ? Glacier::ZLNKWHANDS::m_pDropItemLeft : Glacier::ZLNKWHANDS::m_pDropItemRight));
        case 11:
        {
            Glacier::Animation::Header* animation = nullptr;
            if (GetLHandItem() && !GetRHandItem()) animation = resolveNative(m_pSwapItems);
            return ZUniMemory::New<ZHitmanActionSwapItems>(11, this, GetRHand(), GetLHand(), animation);
        }
        default: break;
        }
        if (actionId == 12)
        {
            bool mirror = false;
            if (GetLHandWeapon()) mirror = IsDualWeapon(GetLHandWeapon());
            return ZUniMemory::New<ZHitmanActionReloadItem>(12,this,GetLHand(),m_LHandWeaponInfo.m_pAnimReloadWeapon,mirror);
        }
        if (actionId == 13)
            return ZUniMemory::New<ZHitmanActionReloadItem>(13,this,GetRHand(),GetCurrentReloadAnimation(),false);
        if (actionId == 14 || actionId == 15)
            return ZUniMemory::New<ZHitmanActionChamberItem>(actionId,this,actionId==14?GetRHand():GetLHand());
        if (actionId == 5)
        {
            if (GetLHandWeapon() && IsDualWeapon(GetLHandWeapon()))
                m_DontAnimateAttachers = 1;
            return ZUniMemory::New<ZHitmanActionPutItem>(5, this, GetLHand(),
                m_pPullItemRight, m_pPullItemRight, true);
        }
        if (actionId == 6)
        {
            if (IsItemSuitcase(GetLHandItem(), false) || GetLHandWeapon() || (m_CurrentStatus & 0x800u))
                return ZUniMemory::New<ZHitmanActionPutItem>(6, this, GetRHand(),
                    m_pAnimHolsterGunSuitcase, m_pAnimHolsterGunSuitcase, true);
            const auto resolve = [this](Glacier::ZAnimVariationHandle handle)
            {
                return GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(m_iAnimVariationFlags),
                    Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
            };
            auto* itemAnim = resolve(Glacier::ZLNKWHANDS::m_pPutItemRight);
            auto* weaponAnim = resolve(Glacier::ZLNKWHANDS::m_pPutGunRight);
            return ZUniMemory::New<ZHitmanActionPutItem>(6, this, GetRHand(), itemAnim, weaponAnim, true);
        }
        return Glacier::ZLNKWHANDS::CreateLnkAction(actionId);
    }

    // PC 0x602810: there are no explicit register-only arguments.
    void ZHitman3::PrepareHandsForGuideMovement()
    {
        if (IsDualWeaponInBothHands())
        {
            m_DontAnimateAttachers = 1;
            return;
        }
        if (GetLHandWeapon()
            && GetItemType(GetLHandWeapon()) != EHM3ItemType::eHM3CustomHardballer
            && !GetRHandItem() && !m_pDualWeaponsPickupItem && !IsDoingItemActions())
        {
            auto* item = GetLHandItem();
            DetachItemFromLeftHand(item);
            AttachItemToRightHand(item);
            if (auto* itemTemplate = item->GetItemTemplate())
                static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->ActionGetItem(
                    ZHM3ItemTool::GetHM3Type(itemTemplate->Name()));
            return;
        }
        if (GetLHandItem() && !GetLHandWeapon()
            && GetLHandItem()->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED
            && !IsDoingItemActions())
            SlipLeftHandItem(false);
        if (GetRHandItem() && !GetRHandWeapon()
            && GetRHandItem()->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED
            && !IsDoingItemActions())
            SlipRightHandItem(false);
    }

    // PC 0x5EC1E0. The only explicit argument is the PerformDrop silent flag.
    void ZHitman3::SlipLeftHandItem(bool silent)
    {
        if (m_bLeftDualWeaponUnequipInProgress)
            return;
        auto* item = GetLHandItem();
        if (!item)
            return;
        AttachLHandItem(0);
        PerformDrop(item, true, silent);
        auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD;
        if (osd && !GetRHandItem())
            osd->ActionDropItem(item);
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(item->FindEvent("ItemWatch")))
            watch->OnPutdown();
    }

    // PC 0x601270.
    void ZHitman3::SlipRightHandItem(bool silent)
    {
        if (m_bRightDualWeaponUnequipInProgress)
            return;
        auto* item = GetRHandItem();
        if (!item)
            return;
        if (m_pDualWeaponsPickupItem)
        {
            item = m_pDualWeaponsPickupItem;
            DualWeaponsUnEquip(true);
            AttachRHandItem(item->GetRef());
            item->SetState(Glacier::eIS_NORMAL, nullptr);
        }
        AttachRHandItem(0);
        PerformDrop(item, true, silent);
        if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
            osd->ActionDropItem(item);
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(item->FindEvent("ItemWatch")))
            watch->OnPutdown();
    }

    // PC 0x5FBAC0 preserves the early exit if a matching template has neither weapon.
    void ZHitman3::DualWeaponsStoreAmmoForWeapon(ZHM3ItemTemplateWeapon* weaponTemplate,
        Glacier::ZItemWeapon* weapon)
    {
        for (uint32_t i = 0; i < m_DualWeaponsTemplateList.Count(); ++i)
        {
            auto* pair = m_DualWeaponsTemplateList.Get(i);
            if (pair->m_pTemplate != weaponTemplate)
                continue;
            if (weapon == pair->m_pRight)
                pair->m_nRightAmmo = weapon->GetProjectilesInMagazine();
            else if (weapon == pair->m_pLeft)
                pair->m_nLeftAmmo = weapon->GetProjectilesInMagazine();
            else
                return;
        }
    }

    bool ZHitman3::DualWeaponsUnEquipRight(Glacier::ZItem* item, bool immediate)
    {
        // PC 0x5FFF20.
        ZASSERT(item->IsDerivedFrom<ZHM3ItemWeapon>());
        ZASSERT(GetItemType(GetLHandItem()) != EHM3ItemType::eHM3CustomHardballer);
        auto* weapon = static_cast<ZHM3ItemWeapon*>(item);
        auto* weaponTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon);
        ZASSERT(weaponTemplate);
        DualWeaponsStoreAmmoForWeapon(weaponTemplate, weapon);
        m_pDualWeaponsPickupItem->SetProjectilesInMagazine(
            weapon->GetProjectilesInMagazine() + m_pDualWeaponsPickupItem->GetProjectilesInMagazine());
        auto* pickupTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(m_pDualWeaponsPickupItem);
        ZASSERT(pickupTemplate);
        auto* master = DualWeaponsGetMasterWeaponTemplate(pickupTemplate);
        if (immediate)
        {
            ForceRHandItem(nullptr, true);
            DualWeaponsDestroyWeapons(master, false);
        }
        else
        {
            AddAction(6, 0);
            auto* action = static_cast<ZHitmanActionDestroyDualWeapons*>(CreateLnkAction(0x10000037u));
            action->SetWeaponTemplate(master);
            RunLnkAction(action);
        }
        m_pDualWeaponsPickupItem = nullptr;
        m_bRightDualWeaponUnequipInProgress = true;
        return true;
    }

    bool ZHitman3::DualWeaponsUnEquip(bool immediate)
    {
        // PC 0x600990: suitcase special case deliberately passes false, even for immediate.
        if (!m_pDualWeaponsPickupItem || CurrentLnkActionId())
            return false;
        auto* right = GetRHandWeapon();
        auto* left = GetLHandWeapon();
        auto* leftItem = GetLHandItem();
        if (leftItem && IsItemSuitcase(leftItem, false) && right && !left)
            return DualWeaponsUnEquipRight(right, false);
        ZASSERT(right->IsDerivedFrom<ZHM3ItemWeapon>());
        DualWeaponsStoreAmmoForWeapon(ZHM3ItemTool::GetHM3ItemTemplateWeapon(right), right);
        if (left)
            DualWeaponsStoreAmmoForWeapon(ZHM3ItemTool::GetHM3ItemTemplateWeapon(left), left);
        int ammo = right->GetProjectilesInMagazine();
        if (left)
            ammo += left->GetProjectilesInMagazine();
        m_pDualWeaponsPickupItem->SetProjectilesInMagazine(ammo);
        if (immediate)
            ForceRHandItem(nullptr, true);
        else
            AddAction(6, 0);
        m_bRightDualWeaponUnequipInProgress = true;
        if (left)
        {
            if (immediate)
                ForceLHandItem(nullptr, true);
            else
                AddAction(5, 0);
            m_bLeftDualWeaponUnequipInProgress = true;
        }
        auto* master = DualWeaponsGetMasterWeaponTemplate(
            ZHM3ItemTool::GetHM3ItemTemplateWeapon(m_pDualWeaponsPickupItem));
        if (immediate)
        {
            DualWeaponsDestroyWeapons(master, false);
            ForceRHandItem(nullptr, true);
            m_bRightDualWeaponUnequipInProgress = true;
            if (left)
            {
                ForceLHandItem(nullptr, true);
                m_bLeftDualWeaponUnequipInProgress = true;
            }
        }
        else
        {
            auto* action = static_cast<ZHitmanActionDestroyDualWeapons*>(CreateLnkAction(0x10000037u));
            action->SetWeaponTemplate(master);
            RunLnkAction(action);
        }
        m_pDualWeaponsPickupItem = nullptr;
        return true;
    }

    void ZHitman3::ArmBomb(Glacier::ZItem* item)
    {
        if (item && item->IsDerivedFrom<ZHM3ItemBomb>() && m_PlantedBombs.Count() < 3)
        {
            auto* bomb = static_cast<ZHM3ItemBomb*>(item);
            m_PlantedBombs.Add(&bomb);
        }
    }

    void ZHitman3::OnReleaseItemFromHands(Glacier::ZItem* item)
    {
        if (!item)
            return;
        if (item->IsDerivedFrom<ZHM3ItemBomb>())
            ArmBomb(item);
        if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
            level->HitmanDropItem(item);
        m_bRequestZoneValidate = true;
    }

    void ZHitman3::DetachItemFromRightHand(Glacier::ZItem* item)
    {
        AttachRHandItem(0);
        DetachItemFromHitman(item);
    }

    void ZHitman3::DetachItemFromLeftHand(Glacier::ZItem* item)
    {
        AttachLHandItem(0);
        DetachItemFromHitman(item);
    }

    void ZHitman3::DetachItemFromHitman(Glacier::ZItem* item)
    {
        OnReleaseItemFromHands(item);
        item->SetItemOwner(0, GetOwner(false), true, true);
        item->SetState(Glacier::eIS_NORMAL, nullptr);
        if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
        {
            ZASSERT(item->IsDerivedFrom<Glacier::ZItem>());
            osd->ActionDropItem(item);
        }
    }

    void ZHitman3::AttachItemToRightHand(Glacier::ZItem* item)
    {
        AttachItemToHand(GetRHand(), item->GetRef());
        AttachItemToHitman(item);
    }

    void ZHitman3::AttachItemToLeftHand(Glacier::ZItem* item)
    {
        AttachItemToHand(GetLHand(), item->GetRef());
        AttachItemToHitman(item);
    }

    void ZHitman3::AttachItemToHitman(Glacier::ZItem* item)
    {
        item->SetState(Glacier::IS_SHOW, nullptr);
        item->SetState(Glacier::eIS_NORMAL, nullptr);
    }
}
