#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace ItemControl
    {
        // PC 0x5EC4E0: these inventory entries are not usable on their own.
        bool CanUseAlone(EHM3ItemType type)
        {
            switch (static_cast<int>(type))
            {
            case 52: case 62: case 88: case 90: case 91: case 98: case 100: case 102:
            case 144: case 145: case 146: case 147: case 148: case 149: case 150:
            case 151: case 152: case 153: case 154: case 155: case 156: case 157:
            case 158: case 159: case 161: case 163: case 164: case 185: case 208:
            case 213: case 224: case 227: case 236: case 247: case 249: case 250:
            case 251: case 252: case 253: case 293: case 302: case 310: case 312:
                return false;
            default:
                return true;
            }
        }
    }

    namespace
    {
        bool IsDualPickup(ZHitman3& hitman, Glacier::ZItem* item)
        {
            return item && hitman.GetItemType(item) == EHM3ItemType::eHM3CustomHardballerPickup;
        }

        bool IsBox(Glacier::ZItem* item)
        {
            if (!item || !item->IsDerivedFrom<Glacier::ZItemContainer>())
                return false;
            const auto type = static_cast<ZHM3ItemContainer*>(item)->GetHM3ItemType();
            return type == EHM3ItemType::eHM3M11KitchenCrate
                || type == EHM3ItemType::eHM3ContainerCrateCatering
                || static_cast<int>(type) == 264;
        }

        // PC 0x69E1A0. Membership is checked by iteration, as in the original.
        Glacier::ZREF ContainingElevator(ZHM3GameData& game, Glacier::ZItem* item)
        {
            if (!item)
                return 0;
            ZASSERT(item->IsDerivedFrom<Glacier::ZItem>());
            auto* parent = item->BaseGeom()->ParentGroup();
            if (!parent || !parent->IsDerivedFrom<Glacier::ZGROUP>()
                || !(parent->BaseGeom()->m_lControl & 0x40000u))
                return 0;
            const auto parentRef = parent->GetRef();
            Glacier::RefRun run;
            game.m_Elevators.RunInitNxtRef(&run);
            for (auto ref = game.m_Elevators.RunNxtRef(&run); run;
                ref = game.m_Elevators.RunNxtRef(&run))
                if (ref == parentRef)
                    return ref;
            return 0;
        }

        // PC 0x6019B0. The native result 7 is absent from the inherited enum.
        Glacier::HANDSPICKUP ControlDualPickup(ZHitman3& hitman, Glacier::ZItem* item)
        {
            if (!item || hitman.CurrentLnkActionId() || !item->IsDerivedFrom<ZHM3ItemWeapon>())
                return Glacier::BP_NONE;
            auto* itemTemplate = static_cast<ZHM3ItemWeapon*>(item)->GetWeaponTemplate();
            if (!itemTemplate || hitman.GetItemType(itemTemplate) != EHM3ItemType::eHM3CustomHardballerPickup)
                return Glacier::BP_NONE;
            auto* right = hitman.GetRHandItem();
            auto* left = hitman.GetLHandItem();
            if (!right)
                return Glacier::BP_RIGHT_HIDE;
            if (left)
            {
                if (hitman.EmptyRHand(true))
                    return static_cast<Glacier::HANDSPICKUP>(7);
                if (!hitman.EmptyLHand(false, false))
                    return Glacier::BP_NONE;
            }
            hitman.m_DontAnimateAttachers = 1;
            return Glacier::BP_LEFT_HIDE;
        }

        void EquipDualPickup(ZHitman3& hitman, Glacier::ZREF ref)
        {
            if (!ref || hitman.CurrentLnkActionId() == 8 || hitman.CurrentLnkActionId() == 7)
                return;
            auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(Glacier::ZGEOM::RefToPtr(ref));
            if (!weapon)
                return;
            auto* itemTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon);
            if (!itemTemplate || hitman.GetItemType(itemTemplate) != EHM3ItemType::eHM3CustomHardballerPickup)
                return;
            if (hitman.IsCarryingSuitcase(false))
            {
                hitman.DualWeaponsEquipCarryingSuitcase(weapon, false);
                return;
            }
            hitman.DualWeaponsFreeHands();
            auto* master = hitman.DualWeaponsGetMasterWeaponTemplate(itemTemplate);
            if (!master)
                return;
            if (hitman.m_CurrentStatus & 0x800u)
                hitman.ControlDrop(nullptr);
            hitman.m_pDualWeaponsPickupItem = weapon;
            ZHM3ItemWeapon* right;
            ZHM3ItemWeapon* left;
            hitman.DualWeaponsCreateWeapons(master, &right, &left);
            hitman.AddAction(8, right->GetRef());
            hitman.AddAction(7, left->GetRef());
            int32_t rightAmmo = 0;
            int32_t leftAmmo = 0;
            hitman.DualWeaponsUnfillMasterUpdateAmmo(weapon, right, rightAmmo, left, leftAmmo);
            right->SetProjectilesInMagazine(rightAmmo);
            left->SetProjectilesInMagazine(leftAmmo);
            right->SetBulletInChamber(true);
            left->SetBulletInChamber(true);
        }
    }

    // PC slot 266, 0x603EF0.
    Glacier::HANDSPICKUP ZHitman3::ControlPickup(Glacier::ZItem* item)
    {
        if (IsDoingItemActions())
            return Glacier::BP_NONE;
        ZASSERT(item);
        ZASSERT(m_pActionDispatcher);
        auto* queue = static_cast<Glacier::ZLnkActionQueue*>(m_pActionDispatcher);
        if (queue->CheckActionQueueForId(4) || queue->CheckActionQueueForId(3))
            return Glacier::BP_NONE;
        auto* itemTemplate = item->GetItemTemplate();
        auto* right = GetRHandItem();
        auto* left = GetLHandItem();
        auto* rightTemplate = right ? right->GetItemTemplate() : nullptr;
        auto* leftTemplate = left ? left->GetItemTemplate() : nullptr;
        Glacier::Animation::Header* headers[2] = {nullptr, nullptr};
        uint32_t mode = 0;
        float blend = 0.0f;
        if (right)
            GetItemAssignedUBAnim(right, headers, &mode, &blend);
        headers[0] = headers[1] = nullptr;
        bool leftHasAnimation = false;
        if (left)
        {
            GetItemAssignedUBAnim(left, headers, &mode, &blend);
            leftHasAnimation = headers[0] || headers[1];
        }
        headers[0] = headers[1] = nullptr;
        GetItemAssignedUBAnim(item, headers, &mode, &blend);
        const bool pickupHasAnimation = headers[0] || headers[1];
        if (itemTemplate->IsDerivedFrom<ZHM3ItemTemplateAmmo>())
        {
            auto* ammoTemplate = static_cast<ZHM3ItemTemplateAmmo*>(itemTemplate);
            if (auto* existing = GetItemInInventory(ammoTemplate->GetHM3ItemType()))
            {
                ZASSERT(existing->IsDerivedFrom<Glacier::ZItemAmmo>());
                static_cast<Glacier::ZItemAmmo*>(existing)->AddNrProjectiles(
                    static_cast<Glacier::ZItemAmmo*>(item)->GetNrProjectiles());
                item->MakeInactive();
            }
            else
            {
                item->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), true, true);
                item->SetState(Glacier::IS_HIDE, nullptr);
            }
            return Glacier::BP_NONE;
        }
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>())
        {
            if (game->m_LevelControl)
                game->m_LevelControl->OnHitmanPickupWeapon(item);
            if (IsDualPickup(*this, item))
                return ControlDualPickup(*this, item);
            if (!itemTemplate->IsDerivedFrom<ZHM3ItemTemplateBomb>())
            {
                auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate);
                if (auto* existing = GetItemInInventory(weaponTemplate->GetHM3ItemType()))
                {
                    if (weaponTemplate->CanFireProjectiles())
                    {
                        MergeWeaponAmmo(static_cast<ZHM3ItemWeapon*>(item), static_cast<ZHM3ItemWeapon*>(existing));
                        auto* owner = item->GetItemOwner();
                        if (auto* actor = Glacier::geom_cast<Glacier::ZActor>(owner))
                        {
                            const auto state = actor->GetActorState();
                            if (state == Glacier::ZActor::ACTORSTATE_DEAD
                                || state == Glacier::ZActor::ACTORSTATE_UNCONSCIOUS
                                || state == Glacier::ZActor::ACTORSTATE_SLEEPING)
                                item->SetItemOwner(0, nullptr, true, true);
                        }
                        Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableItem(item);
                        item->EnablePickup(false);
                        item->MakeInactive();
                        item->Hide(true);
                    }
                    return Glacier::BP_NONE;
                }
            }
            if (itemTemplate->GetItemHands() == Glacier::IH_TWOHANDED)
            {
                if (!IsCarryingSuitcase(false) && !IsCarryingCrate())
                {
                    if (!EmptyRHand(false) || !EmptyLHand(false, false))
                        return Glacier::BP_NONE;
                    return Glacier::BP_RIGHT;
                }
                return EmptyRHand(false) ? Glacier::BP_RIGHT : Glacier::BP_NONE;
            }
            return EmptyRHand(true) ? Glacier::BP_RIGHT : Glacier::BP_NONE;
        }
        if (!itemTemplate->IsDerivedFrom<Glacier::ZItemTemplate>())
        {
            if (item->IsDerivedFrom<Glacier::ZItemWeapon>())
                return EmptyRHand(true) ? Glacier::BP_RIGHT : Glacier::BP_NONE;
            return Glacier::BP_LEFT_HIDE;
        }
        if (game->m_LevelControl)
            game->m_LevelControl->OnHitmanPickupItem(item);
        if (itemTemplate->GetItemHands() == Glacier::IH_TWOHANDED)
        {
            if (!EmptyRHand(false) || !EmptyLHand(false, false))
                return Glacier::BP_NONE;
            if (IsBox(item))
            {
                auto* elevator = Glacier::ZGEOM::RefToPtr(ContainingElevator(*game, item));
                if (elevator && Glacier::cstrcmp(elevator->BaseGeom()->ParentGroup()->Name(), "M11_Bas_FoodElevator_101"))
                    StartActionBoxFromElevator(item, elevator);
                else
                    StartActionPickupBox(item);
                return Glacier::BP_NONE;
            }
            if ((item->IsDerivedFrom<Glacier::ZItemContainer>()
                    && static_cast<ZHM3ItemContainer*>(item)->GetHM3ItemType() == static_cast<EHM3ItemType>(216))
                || static_cast<ZHM3ItemContainer*>(item)->GetHM3ItemType() == EHM3ItemType::eHM3ContainerCake)
            {
                Glacier::ZVector3 itemPosition(0.0f), playerPosition(0.0f);
                item->GetRootPoint(itemPosition);
                GetRootPoint(playerPosition);
                const double height = static_cast<double>(itemPosition.y) - playerPosition.y;
                if (height > 70.0 && height < 80.0)
                {
                    StartActionPickupBurgers(item);
                    return Glacier::BP_NONE;
                }
                return Glacier::BP_LEFT;
            }
            return Glacier::BP_RIGHT;
        }
        if (IsItemSuitcase(item, true)
            && ((right && right->IsDerivedFrom<Glacier::ZItemWeapon>())
                || (left && left->IsDerivedFrom<Glacier::ZItemWeapon>())))
        {
            auto* container = Glacier::geom_cast<Glacier::ZItemContainer>(item);
            const bool packRight = right && right->IsDerivedFrom<Glacier::ZItemWeapon>()
                && !container->IsContainerFull() && container->CanContainItem(right);
            const bool packLeft = left && left->IsDerivedFrom<Glacier::ZItemWeapon>()
                && !container->IsContainerFull() && container->CanContainItem(left);
            if (packRight || packLeft)
            {
                m_bPackSuitcase = true;
                auto* weapon = packRight ? right : left;
                if (CanPackUnpackSuitcase(weapon->IsDerivedFrom<ZHM3ItemWeaponCustom>(), false))
                {
                    if (!packRight)
                    {
                        if (right)
                        {
                            if (right->GetItemTemplate()->GetItemSize() != Glacier::eITEMSIZE_SMALL)
                                SlipRHandItem();
                            else
                                HideRHandItem();
                        }
                        AddAction(11, 0);
                    }
                    StartActionPackUnpackSuitcase(static_cast<ZHM3ItemContainer*>(container), weapon, true);
                    return Glacier::BP_NONE;
                }
                if (packRight && GetLHandItem())
                    EmptyLHand(false, false);
                AddPlaceAction(packRight ? 0x1000001Eu : 0x1000001Fu, weapon, container);
                AddAction(3, container->GetRef());
                return Glacier::BP_NONE;
            }
            if (m_pDualWeaponsPickupItem && IsDualWeaponInBothHands())
            {
                DualWeaponsUnEquipLeft(GetLHandWeapon(), false);
                return Glacier::BP_LEFT;
            }
            return EmptyLHand(false, false) ? Glacier::BP_LEFT : Glacier::BP_NONE;
        }
        const auto type = GetItemType(item);
        if (IsItemSuitcase(item, false) || type == EHM3ItemType::eHM3M03ToolBoxCarpenter
            || type == EHM3ItemType::eHM3M07ToolboxMechanic)
        {
            if (m_pDualWeaponsPickupItem && IsDualWeaponInBothHands())
                DualWeaponsUnEquipLeft(GetLHandWeapon(), false);
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 playerPosition, itemPosition;
            GetRootTM(matrix, playerPosition);
            Glacier::ZVector3 leftDiagonal(-1.0f, 0.0f, -1.0f);
            Glacier::ZVector3 rightDiagonal(1.0f, 0.0f, -1.0f);
            Glacier::TransformRootVector(leftDiagonal, matrix);
            Glacier::TransformRootVector(rightDiagonal, matrix);
            item->GetPos(itemPosition);
            auto direction = playerPosition - itemPosition;
            Glacier::vnorm(direction.Get());
            const double leftDot = static_cast<double>(leftDiagonal.x) * direction.x
                + static_cast<double>(leftDiagonal.z) * direction.z
                + static_cast<double>(leftDiagonal.y) * direction.y;
            const float rightDot = static_cast<float>(static_cast<double>(rightDiagonal.x) * direction.x
                + static_cast<double>(rightDiagonal.z) * direction.z
                + static_cast<double>(rightDiagonal.y) * direction.y);
            const bool sidePickup = (leftDot < 0.0 && rightDot > 0.0f) || (leftDot > 0.0 && rightDot < 0.0f);
            if (sidePickup)
            {
                if ((!right || right->GetItemTemplate()->GetItemHands() != Glacier::IH_TWOHANDED
                        || right->IsDerivedFrom<Glacier::ZItemWeapon>() || EmptyRHand(false))
                    && (!left || EmptyLHand(true, false)))
                    StartActionPickupSuitcase(item);
                return Glacier::BP_NONE;
            }
            if (!right || right->GetItemTemplate()->GetItemHands() != Glacier::IH_TWOHANDED
                || right->IsDerivedFrom<Glacier::ZItemWeapon>() || EmptyRHand(false))
                return EmptyLHand(true, false) ? Glacier::BP_LEFT : Glacier::BP_NONE;
            return Glacier::BP_NONE;
        }
        if (itemTemplate->GetItemSize() == Glacier::eITEMSIZE_SMALL && IsCarryingSuitcase(false))
        {
            if (!right)
                return Glacier::BP_RIGHT_HIDE;
            item->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), true, true);
            item->SetState(Glacier::IS_HIDE, nullptr);
            ArmBomb(item);
            return Glacier::BP_NONE;
        }
        if (itemTemplate->GetItemSize() == Glacier::eITEMSIZE_SMALL && left && !right)
            return Glacier::BP_RIGHT_HIDE;
        if (itemTemplate->GetItemSize() == Glacier::eITEMSIZE_SMALL && left && right)
        {
            if (right->GetItemTemplate()->GetItemSize() == Glacier::eITEMSIZE_SMALL)
                return Glacier::BP_RIGHT_HIDE;
            if (left->GetItemTemplate()->GetItemSize() != Glacier::eITEMSIZE_SMALL)
            {
                item->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), true, true);
                item->SetState(Glacier::IS_HIDE, nullptr);
                ArmBomb(item);
                return Glacier::BP_NONE;
            }
            AddAction(5, left->GetRef());
        }
        else if (itemTemplate->GetItemSize() == Glacier::ITEMSIZE_LARGE)
        {
            if (rightTemplate && rightTemplate->GetItemHands() == Glacier::IH_TWOHANDED)
            {
                if (!EmptyRHand(false))
                    return Glacier::BP_NONE;
                if (!GetLHandItem())
                    return Glacier::BP_LEFT;
                return EmptyLHand(false, false) ? Glacier::BP_LEFT : Glacier::BP_NONE;
            }
            if (m_pDualWeaponsPickupItem && !EmptyRHand(false))
                return Glacier::BP_NONE;
            if (left && leftTemplate->GetItemSize() == Glacier::ITEMSIZE_LARGE
                && leftHasAnimation && pickupHasAnimation)
                return EmptyLHand(false, false) ? Glacier::BP_LEFT : Glacier::BP_NONE;
            return EmptyLHand(true, false) ? Glacier::BP_LEFT : Glacier::BP_NONE;
        }
        return Glacier::BP_LEFT_HIDE;
    }

    // PC slot 268, 0x605600. Native AL is incidental; the inherited contract is void.
    void ZHitman3::ControlUseOneAlone(Glacier::ZREF ref)
    {
        if (m_bControlUseOneAloneDisabled || IsDoingItemActions())
            return;
        auto* item = Glacier::geom_cast<Glacier::ZItem>(Glacier::ZGEOM::RefToPtr(ref));
        auto* right = GetRHandItem();
        auto* left = GetLHandItem();
        ZASSERT(m_pActionDispatcher);
        if (static_cast<Glacier::ZLnkActionQueue*>(m_pActionDispatcher)->CheckActionQueueForId(0x10000004u))
            right = nullptr;
        if (auto* hmItem = Glacier::geom_cast<ZHM3Item>(item))
        {
            auto* hmTemplate = hmItem->GetItemTemplate();
            ZASSERT(hmTemplate && hmTemplate->IsDerivedFrom<ZHM3ItemTemplate>());
            if (hmTemplate)
            {
                const auto type = static_cast<ZHM3ItemTemplate*>(hmTemplate)->GetHM3ItemType();
                if (static_cast<int>(type) == 266)
                {
                    if (GetActiveMovementType() == 3)
                    {
                        if (m_CurrentStatus & 0x800u)
                            DragBody(0);
                        m_pCameraControl->PushCameraMode(eCameraMode_Binocular);
                    }
                    return;
                }
                if (static_cast<int>(type) == 265 || static_cast<int>(type) == 267)
                {
                    const bool adrenaline = static_cast<int>(type) == 267;
                    GiveHealth(m_fHitpointsMax * (adrenaline ? 0.25f : 0.5f), adrenaline);
                    ZASSERT(CInventory::m_msgRemoveItemFromInventory);
                    SendCommand(CInventory::m_msgRemoveItemFromInventory,
                        reinterpret_cast<void*>(static_cast<uintptr_t>(hmItem->GetRef())), nullptr);
                    return;
                }
            }
        }
        ZASSERT(m_pCameraControl->m_eActiveMode != eCameraMode_Binocular);
        auto* itemTemplate = item ? item->GetItemTemplate() : nullptr;
        if (item && !ItemControl::CanUseAlone(GetItemType(item)))
            return;
        if (m_AimTarget.IsEnabled())
            RemoveAimTarget(0.0f, Glacier::ZIKCALLBACK{});
        const bool unequipped = DualWeaponsUnEquip(false);
        if (item)
        {
            if (!std::strcmp(itemTemplate->Name(), "GuidanceSystem"))
                return;
            if (left && IsItemSuitcase(left, false))
            {
                if (item == left)
                {
                    if (!IsItemSuitcase(item, true))
                        return;
                    ZASSERT(item->IsDerivedFrom<Glacier::ZItemContainer>());
                    auto* container = static_cast<ZHM3ItemContainer*>(item);
                    auto* contained = Glacier::ZGEOM::RefToPtr(container->GetContainedItems()->GetRefNr(0));
                    if (!contained)
                        return;
                    auto* weapon = static_cast<ZHM3ItemWeapon*>(contained);
                    const bool customSniper = ZHM3ItemTool::GetHM3Type(weapon) == EHM3ItemType::eHM3CustomSniper;
                    m_bPackSuitcase = false;
                    if (CanPackUnpackSuitcase(customSniper, false))
                    {
                        m_pSuitcasePackUnpackItemSniper = weapon;
                        m_pSuitcasePackUnpackItemSuitcase = container;
                        return;
                    }
                    if (GetRHandItem() && !unequipped)
                    {
                        if (GetRHandItem()->GetItemTemplate()->GetItemSize() != Glacier::eITEMSIZE_SMALL)
                            SlipRightHandItem(false);
                        else
                            HideRHandItem();
                    }
                    EmptyLHand(true, false);
                    AddRetrieveAction(0x10000020u, weapon, container);
                    if (m_bIsInWater)
                        AddAction(3, container->GetRef());
                    return;
                }
                if (IsDualPickup(*this, item))
                {
                    EquipDualPickup(*this, item->GetRef());
                    return;
                }
                if (itemTemplate->GetItemHands() == Glacier::IH_TWOHANDED)
                {
                    if (EmptyLHand(false, false) && !CheckActionQueueForId(8) && EmptyRHand(false))
                        AddAction(8, ref);
                }
                else if (EmptyRHand(false) && !CheckActionQueueForId(8))
                    AddAction(8, ref);
                return;
            }
            if ((m_CurrentStatus & 0x800u) && itemTemplate->GetItemHands() == Glacier::IH_TWOHANDED)
                ControlDrop(nullptr);
            if (item == right)
                return;
            if (item == left)
            {
                if (item->IsDerivedFrom<Glacier::ZItemWeapon>() && EmptyRHand(true) && !CheckActionQueueForId(11))
                    AddAction(11, 0);
                return;
            }
        }
        else if (!right)
        {
            if (left && !IsItemSuitcase(left, false))
            {
                if (!CheckActionQueueForId(11))
                    AddAction(11, 0);
                return;
            }
        }
        if (right && !unequipped)
        {
            auto* rightTemplate = right->GetItemTemplate();
            uint32_t action = 10;
            if (rightTemplate->GetItemSize() == Glacier::eITEMSIZE_SMALL)
                action = 6;
            else if (rightTemplate->GetItemHands() == Glacier::IH_TWOHANDED && !IsDualPickup(*this, item)
                && !left && right->IsDerivedFrom<Glacier::ZItemWeapon>()
                && (!item || item->GetItemTemplate()->GetItemHands() != Glacier::IH_TWOHANDED))
            {
                action = 11;
            }
            if (CheckActionQueueForId(action))
                return;
            if (action == 11 && (m_CurrentStatus & 0x800u))
                DragBody(0);
            AddAction(action, 0);
            if (item && itemTemplate->GetItemHands() == Glacier::IH_TWOHANDED && left)
            {
                auto* leftTemplate = left->GetItemTemplate();
                const uint32_t leftAction = leftTemplate->GetItemSize() == Glacier::eITEMSIZE_SMALL ? 5u : 9u;
                if (leftAction == 9)
                    leftTemplate->GetItemHands();
                if (CheckActionQueueForId(leftAction))
                    return;
                AddAction(leftAction, 0);
            }
        }
        if (!ref)
            return;
        if (IsDualPickup(*this, item))
        {
            EquipDualPickup(*this, ref);
            return;
        }
        if (!item->IsDerivedFrom<Glacier::ZItemWeapon>())
            GetItemType(item);
        if (!CheckActionQueueForId(8))
        {
            if (itemTemplate->GetItemHands() == Glacier::IH_TWOHANDED && left
                && !CheckActionQueueForId(9) && !EmptyLHand(false, false))
                return;
            AddAction(8, ref);
        }
        else
        {
            if (CheckActionQueueForId(7))
                return;
            if (m_CurrentStatus & 0x800u)
                DragBody(0);
            AddAction(7, ref);
        }
    }

    // PC slot 270, 0x6016A0.
    void ZHitman3::ControlDrop(Glacier::ZItem* item)
    {
        if (IsDoingItemActions() || !IsDropThrowItemAllowed(item))
            return;
        OnReleaseItemFromHands(item);
        if (m_CurrentStatus & 0x800u)
        {
            DragBody(0);
            return;
        }
        if (!item)
            return;
        if (m_pDualWeaponsPickupItem)
        {
            if (IsCarryingSuitcase(false))
            {
                DualWeaponsDropCarryingSuitcase();
                return;
            }
            item = m_pDualWeaponsPickupItem;
            DualWeaponsUnEquip(true);
            AttachRHandItem(item->GetRef());
            item->SetState(Glacier::eIS_NORMAL, nullptr);
        }
        item->GetRef();
        auto* left = GetLHandItem();
        auto* right = GetRHandItem();
        if (left == item)
        {
            if (IsItemSuitcase(left, false) && !IsRunning() && !(m_CurrentStatusExtended & 0x400u))
            {
                StartActionPutDownSuitcase();
                return;
            }
            if (CheckActionQueueForId(9) || CheckActionQueueForId(5))
                return;
            AddAction(9, 0);
        }
        else if (right == item)
        {
            if (IsBox(right) && !(m_CurrentStatusExtended & 0x400u))
            {
                StartActionPutDownBox();
                return;
            }
            if (CheckActionQueueForId(10) || CheckActionQueueForId(6))
                return;
            AddAction(10, 0);
        }
        else
            return;
        if (m_pLastPlaceBombGeom && item->IsDerivedFrom<Glacier::ZItemWeapon>()
            && static_cast<ZHM3ItemWeapon*>(item)->GetHM3ItemType() == EHM3ItemType::eHM3RemoteBomb)
            static_cast<ZHM3ItemBomb*>(item)->SetPlaceBombActionGeom(m_pLastPlaceBombGeom);
    }

    // PC slot 274, 0x5EE9F0. EAX is the hold header; only recoil/flags are out parameters.
    Glacier::Animation::Header* ZHitman3::GetAimAnim(Glacier::Animation::Header** recoil, uint32_t& extraFlags) const
    {
        *recoil = nullptr;
        extraFlags = 0;
        if (m_pHumanShieldTarget)
        {
            *recoil = m_pAnimAimAnimHumanShieldRecoil;
            extraFlags = 0x800000u;
            return m_pAnimAimAnimHumanShield;
        }
        if (const_cast<ZHitman3*>(this)->IsDualWeaponInBothHands())
        {
            auto* weapon = static_cast<ZHM3ItemWeaponCustom*>(GetRHandWeapon());
            *recoil = weapon->HasUpgrade(UT_FullAuto) ? m_pAnim1StCHBDualRecoilAuto : m_pDualWeaponRecoilAnim;
            return m_pDualWeaponAimAnim;
        }
        auto* weapon = GetRHandWeapon();
        if (!weapon)
            return nullptr;
        if (ZHM3ItemTool::GetHM3Type(weapon) == EHM3ItemType::eHM3CustomSMG
            && !static_cast<ZHM3ItemWeaponCustom*>(weapon)->HasUpgrade(UT_ShortBarrel))
        {
            *recoil = m_pAnim1StRecoilCustomSMGNoUpgrade;
            return m_pAnim1StHoldCustomSMGNoUpgrade;
        }
        if (ZHM3ItemTool::GetHM3Type(weapon) == EHM3ItemType::eHM3CustomMG
            && static_cast<ZHM3ItemWeaponCustom*>(weapon)->HasUpgrade(UT_PistolGrip))
        {
            *recoil = m_pAnim1StRecoilCustomAssaultUpgrade;
            return m_pAnim1StHoldCustomAssaultUpgrade;
        }
        auto* itemTemplate = static_cast<ZHM3ItemTemplateWeapon*>(weapon->GetWeaponTemplate());
        const auto recoilHandle = itemTemplate->Get1stPersonRecoilId();
        if (recoilHandle.iIndex >= 0)
            *recoil = GetAnimHeaderFromVariation(recoilHandle, static_cast<uint8_t>(m_iAnimVariationFlags),
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        const auto aimHandle = itemTemplate->Get1stPersonAimId();
        if (aimHandle.iIndex < 0)
            return Glacier::ZLNKWHANDS::GetAimAnim(recoil, extraFlags);
        return GetAnimHeaderFromVariation(aimHandle, static_cast<uint8_t>(m_iAnimVariationFlags),
            Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
    }

    // PC slot 277, 0x600E80: sign-extend the stored byte, do not normalize it to bool.
    int ZHitman3::DontAnimateAttachers()
    {
        return m_DontAnimateAttachers;
    }

    // PC slot 327, 0x601680: the left hand is processed even if the right fails.
    void ZHitman3::EmptyHands()
    {
        EmptyRHand(false);
        EmptyLHand(false, false);
    }
}
