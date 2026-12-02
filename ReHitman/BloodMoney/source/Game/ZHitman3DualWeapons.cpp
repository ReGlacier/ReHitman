#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackSuitcase.h>
#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackRifle.h>
#include <BloodMoney/Game/Actions/ZHitmanItemPickupActions.h>
#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/Actions/ZHitmanActionThrowItem.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementStates.h>
#include <BloodMoney/Engine/ZGui.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x5FFC50; cached ammo is from 0x5FBB40, not the live clone magazines.
    int ZHitman3::DualWeaponsUnfillMasterUpdateAmmo(ZHM3ItemWeapon* pickup,
        ZHM3ItemWeapon* right, int& rightAmmo, ZHM3ItemWeapon* left, int& leftAmmo)
    {
        const bool single = left == nullptr;
        if (single)
            leftAmmo = 0;
        const int pickupAmmo = pickup->GetProjectilesInMagazine();
        const auto storedAmmo = [this](ZHM3ItemWeapon* weapon)
        {
            auto* itemTemplate = weapon->GetItemTemplate();
            ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
            for (uint32_t i = 0; i < m_DualWeaponsTemplateList.Count(); ++i)
            {
                const auto* pair = m_DualWeaponsTemplateList.Get(i);
                ZASSERT(pair);
                if (pair->m_pTemplate != itemTemplate)
                    continue;
                if (pair->m_pRight == weapon)
                    return pair->m_nRightAmmo;
                if (pair->m_pLeft == weapon)
                    return pair->m_nLeftAmmo;
                return 0;
            }
            return 0;
        };
        int rightCount = storedAmmo(right);
        int leftCount = left ? storedAmmo(left) : 0;
        if (!single && leftCount != rightCount)
        {
            const int total = leftCount + rightCount;
            leftCount = total / 2;
            rightCount = total / 2 + (total % 2 ? 1 : 0);
        }
        if (leftCount + rightCount <= pickupAmmo)
        {
            const int remainder = pickupAmmo - (leftCount + rightCount);
            pickup->SetProjectilesInMagazine(0);
            auto* ammo = GetInventoryAmmoFor(pickup);
            if (!ammo)
            {
                if (auto* ammoTemplate = pickup->GetAmmoTemplate())
                {
                    ammo = GetInventoryAmmo(ammoTemplate);
                    if (!ammo)
                    {
                        ammo = static_cast<ZHM3ItemAmmo*>(ammoTemplate->CreateItem(
                            pickup, Glacier::ZItemTemplate::kItemGroupId, false, false));
                        const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                            "MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__);
                        SendCommand(message, reinterpret_cast<void*>(static_cast<uintptr_t>(ammo->GetRef())), nullptr);
                        ammo->Hide(true);
                    }
                }
            }
            ammo->SetNrProjectiles(remainder + ammo->GetNrProjectiles());
            rightAmmo = rightCount;
            leftAmmo = leftCount;
            return 0;
        }
        auto* ammo = GetInventoryAmmoFor(pickup);
        const int available = pickupAmmo + ammo->GetNrProjectiles();
        pickup->SetProjectilesInMagazine(0);
        if (leftCount + rightCount <= available)
        {
            ammo->SetNrProjectiles(available - leftCount - rightCount);
            rightAmmo = rightCount;
            leftAmmo = leftCount;
        }
        else
        {
            ammo->SetNrProjectiles(0);
            if (single)
                rightAmmo = available;
            else
            {
                leftAmmo = available / 2;
                rightAmmo = available / 2 + (available % 2 ? 1 : 0);
            }
        }
        return 0;
    }

    // PC 0x601890.
    bool ZHitman3::DualWeaponsEquipCarryingSuitcase(ZHM3ItemWeapon* pickup, bool immediate)
    {
        auto* itemTemplate = pickup->GetItemTemplate();
        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        auto* pickupTemplate = static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate);
        if (!immediate && !EmptyRHand(false))
            return false;
        if (pickupTemplate->GetHM3ItemType() != EHM3ItemType::eHM3CustomHardballerPickup)
            return false;
        auto* master = GetWeaponTemplateInWeaponsGroup(EHM3ItemType::eHM3CustomHardballer);
        if (!master)
            return false;
        if (m_CurrentStatus & 0x800u)
            ControlDrop(nullptr);
        m_pDualWeaponsPickupItem = pickup;
        ZHM3ItemWeapon* right;
        ZHM3ItemWeapon* left;
        DualWeaponsCreateWeapons(master, &right, &left);
        DualWeaponsDestroyWeapons(master, true);
        AddAction(8, right->GetRef());
        int rightAmmo = 0;
        int leftAmmo = 0;
        DualWeaponsUnfillMasterUpdateAmmo(pickup, right, rightAmmo, nullptr, leftAmmo);
        right->SetProjectilesInMagazine(rightAmmo);
        right->SetBulletInChamber(true);
        return true;
    }

    // PC 0x601A70. The two initial virtual calls are getters, not slip/drop operations.
    bool ZHitman3::DualWeaponsFreeHands()
    {
        GetRHandItem();
        GetLHandItem();
        EmptyRHand(false);
        return EmptyLHand(false, false);
    }

    // PC 0x604AC0 (machine-code audit; Hex-Rays fails on the native function).
    bool ZHitman3::DualWeaponsEquip(uint32_t reference, bool immediate, bool ignoreSuitcase)
    {
        if (!reference || (!ignoreSuitcase && (CurrentLnkActionId() == 8 || CurrentLnkActionId() == 7)))
            return false;
        auto* pickup = Glacier::geom_cast<ZHM3ItemWeapon>(Glacier::ZGEOM::RefToPtr(reference));
        if (!pickup)
            return false;
        auto* pickupTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(pickup);
        if (!pickupTemplate || GetItemType(pickupTemplate) != EHM3ItemType::eHM3CustomHardballerPickup)
            return false;
        if (!ignoreSuitcase && IsCarryingSuitcase(false))
            return DualWeaponsEquipCarryingSuitcase(pickup, immediate);
        if (!immediate)
            DualWeaponsFreeHands();
        auto* master = DualWeaponsGetMasterWeaponTemplate(pickupTemplate);
        if (!master)
            return false;
        if (m_CurrentStatus & 0x800u)
            ControlDrop(nullptr);
        m_pDualWeaponsPickupItem = pickup;
        ZHM3ItemWeapon* right;
        ZHM3ItemWeapon* left;
        DualWeaponsCreateWeapons(master, &right, &left);
        if (ignoreSuitcase)
        {
            ForceRHandItem(right, true);
            ForceLHandItem(left, true);
            right->SetState(Glacier::eIS_NORMAL, nullptr);
            left->SetState(Glacier::eIS_NORMAL, nullptr);
        }
        else
        {
            AddAction(8, right->GetRef());
            AddAction(7, left->GetRef());
        }
        int rightAmmo = 0;
        int leftAmmo = 0;
        DualWeaponsUnfillMasterUpdateAmmo(pickup, right, rightAmmo, left, leftAmmo);
        right->SetProjectilesInMagazine(rightAmmo);
        left->SetProjectilesInMagazine(leftAmmo);
        right->SetBulletInChamber(true);
        left->SetBulletInChamber(true);
        return true;
    }

    // PC 0x602600; shared by UpdatePackUnpackSuitcase and the item-use controls.
    bool ZHitman3::StartActionPackUnpackSuitcase(ZHM3ItemContainer* suitcase, Glacier::ZItem* item, bool pack)
    {
        if (pack)
        {
            if (auto* left = GetLHandItem(); left && left != item)
            {
                if (static_cast<int>(left->GetItemTemplate()->GetItemSize()) != 0)
                    SlipLeftHandItem(false);
                else if (!CheckActionQueueForId(5))
                    EmptyLHand(false, false);
            }
        }
        else if (auto* right = GetRHandItem())
        {
            if (static_cast<int>(right->GetItemTemplate()->GetItemSize()) != 0)
                SlipRightHandItem(false);
            else if (!CheckActionQueueForId(6))
                EmptyRHand(false);
        }
        const bool running = ZHM3InputControl::m_bActive && ZHM3InputControl::m_Movements.m_bCrouchSneak;
        if (ZHM3ItemTool::GetHM3Type(item) == EHM3ItemType::eHM3CustomSniper)
        {
            auto* action = static_cast<ZHitmanActionPackUnpackSuitcase*>(CreateLnkAction(
                ZHitmanActionPackUnpackSuitcase::ActionId));
            action->m_pAnimation = pack ? m_pAnimSuitcasePack : m_pAnimSuitcaseRetrieve;
            action->m_bPack = pack;
            action->m_pRifle = static_cast<ZHM3ItemWeapon*>(item);
            action->m_pSuitcase = suitcase;
            action->m_bRunning = running;
            action->m_pScene = pack ? m_pSuitcasePackSniper : m_pSuitcaseUnpackSniper;
            return RunLnkAction(action);
        }
        auto* action = static_cast<ZHitmanActionPackUnpackRifle*>(CreateLnkAction(
            ZHitmanActionPackUnpackRifle::ActionId));
        action->m_pAnimation = pack ? m_pPackRifle : m_pUnPackRifle;
        action->m_bPack = pack;
        action->m_pRifle = static_cast<ZHM3ItemWeapon*>(item);
        action->m_pSuitcase = suitcase;
        action->m_bRunning = running;
        action->m_pScene = pack ? m_pPackFlightCase : m_pUnPackFlightCase;
        return RunLnkAction(action);
    }

    // PC 0x600220. Return the right clone's ammo before dropping the pickup master.
    bool ZHitman3::DualWeaponsDropCarryingSuitcase()
    {
        auto* right = static_cast<Glacier::ZItemWeapon*>(GetRHandItem());
        auto* pickup = m_pDualWeaponsPickupItem;
        auto* itemTemplate = right->GetItemTemplate();
        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        DualWeaponsStoreAmmoForWeapon(static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate), right);
        pickup->SetProjectilesInMagazine(right->GetProjectilesInMagazine() + pickup->GetProjectilesInMagazine());
        auto* pickupTemplate = pickup->GetItemTemplate();
        ZASSERT(pickupTemplate && pickupTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        auto* master = DualWeaponsGetMasterWeaponTemplate(static_cast<ZHM3ItemTemplateWeapon*>(pickupTemplate));
        DualWeaponsDestroyWeapons(master, false);
        ForceRHandItem(nullptr, true);
        ForceRHandItem(pickup, true);
        AddAction(10, 0);
        m_pDualWeaponsPickupItem = nullptr;
        m_bRightDualWeaponUnequipInProgress = true;
        return true;
    }

    // PC 0x5F2B60. Busy starters return the full current action ID, not a bool.
    uint32_t ZHitman3::StartActionPickupSuitcase(Glacier::ZItem* item)
    {
        const uint32_t current = CurrentLnkActionId();
        if (current)
            return current;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus)
            ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanPickupSuitcase*>(CreateLnkAction(ZHitmanPickupSuitcase::ActionId));
        action->m_pLeftAnimation = m_pPickupSuitcaseLeft;
        action->m_pRightAnimation = m_pPickupSuitcaseRight;
        action->m_pItem = item; // PC setter 0x724130.
        return RunLnkAction(action);
    }

    // PC 0x5F2E00.
    uint32_t ZHitman3::StartActionPickupBox(Glacier::ZItem* item)
    {
        const uint32_t current = CurrentLnkActionId();
        if (current)
            return current;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus)
            ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanPickupBox*>(CreateLnkAction(ZHitmanPickupBox::ActionId));
        Glacier::ZVector3 hitmanPosition(0.0f), itemPosition(0.0f);
        GetRootPoint(hitmanPosition);
        item->GetRootPoint(itemPosition);
        action->m_pAnimation = hitmanPosition.y - itemPosition.y >= -50.0f ? m_pPickUpBox : m_pPickUpBox75;
        action->m_pItem = item; // PC setter 0x60CD80.
        return RunLnkAction(action);
    }

    // PC 0x5F2EE0.
    uint32_t ZHitman3::StartActionPutDownBox()
    {
        const uint32_t current = CurrentLnkActionId();
        if (current)
            return current;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus)
            ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanPutDownBox*>(CreateLnkAction(ZHitmanPutDownBox::ActionId));
        action->m_pAnimation = m_pPutDownBox;
        return RunLnkAction(action);
    }

    // PC 0x5F2F30.
    uint32_t ZHitman3::StartActionPickupBurgers(Glacier::ZItem* item)
    {
        const uint32_t current = CurrentLnkActionId();
        if (current)
            return current;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus)
            ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanPickupBurgers*>(CreateLnkAction(ZHitmanPickupBurgers::ActionId));
        action->m_pAnimation = m_pPickUpBurgers;
        action->m_pItem = item;
        return RunLnkAction(action);
    }

    void ZHitman3::StartActionPoisonBottle(Glacier::ZItem* bottle, Glacier::ZGEOM* target)
    {
        // PC0x6033D0; native callers do not consume the incidental return register.
        const auto current = CurrentLnkActionId();
        if (current) return;
        if (GetLHandItem() != bottle)
        {
            const auto emptied = EmptyRHand(false);
            if (!emptied) return;
            AddAction(8, bottle->GetRef());
        }
        auto* action = static_cast<ZHitmanActionPoisonBottle*>(CreateLnkAction(0x10000046u));
        ZASSERT(action);
        action->m_pAnimation = m_pPoisonBottle;
        action->m_pTarget = target;
        RunLnkAction(action);
        AddAction(6, 0);
    }

    uint32_t ZHitman3::StartActionPutDownBurgers(Glacier::ZGEOM* target)
    {
        // PC 0x5F97F0; use the same result contract as the adjacent action starters.
        const auto current = CurrentLnkActionId();
        if (current) return current;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus) ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanPutDownBurgers*>(ZHitman3::CreateLnkAction(0x10000042u));
        ZASSERT(action);
        action->m_pAnimation = m_pPutDownBurgers;
        action->m_pTarget = target;
        return RunLnkAction(action);
    }

    // PC 0x5F2F90.
    uint32_t ZHitman3::StartActionBoxFromElevator(Glacier::ZItem* item, Glacier::ZGEOM* elevator)
    {
        const uint32_t current = CurrentLnkActionId();
        if (current)
            return current;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus)
            ControlDrop(nullptr);
        auto* action = static_cast<ZHitmanBoxFromElevator*>(CreateLnkAction(ZHitmanBoxFromElevator::ActionId));
        action->m_pAnimation = m_pBoxFromElevator;
        action->m_pItem = item;
        action->m_pElevator = elevator;
        return RunLnkAction(action);
    }

    // PC 0x600360: the item query is GetRHandItem, not GetRHandWeapon.
    bool ZHitman3::DualWeaponsThrowCarryingSuitcase()
    {
        auto* rightItem = GetRHandItem();
        auto* right = static_cast<Glacier::ZItemWeapon*>(rightItem);
        auto* pickup = m_pDualWeaponsPickupItem;
        auto* itemTemplate = right->GetItemTemplate();
        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        DualWeaponsStoreAmmoForWeapon(static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate), right);
        pickup->SetProjectilesInMagazine(right->GetProjectilesInMagazine() + pickup->GetProjectilesInMagazine());
        auto* pickupTemplate = pickup->GetItemTemplate();
        ZASSERT(pickupTemplate && pickupTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        auto* master = DualWeaponsGetMasterWeaponTemplate(static_cast<ZHM3ItemTemplateWeapon*>(pickupTemplate));
        DualWeaponsDestroyWeapons(master, false);
        ForceRHandItem(nullptr, true);
        ForceRHandItem(pickup, true);
        m_pDualWeaponsPickupItem = nullptr;
        m_bRightDualWeaponUnequipInProgress = true;
        StartActionThrowItem(pickup);
        return true;
    }

    // PC 0x5EDA50, with knife-type selector 0x5ED590.
    void ZHitman3::StartActionThrowItem(Glacier::ZItem* item)
    {
        if (!item || CurrentLnkActionId() || IsDoingItemActions())
            return;
        auto* action = static_cast<ZHitmanActionThrowItem*>(CreateLnkAction(ZHitmanActionThrowItem::ActionId));
        const bool left = GetLHandItem() == item;
        const bool large = static_cast<int>(item->GetItemTemplate()->GetItemSize()) == 1;
        if (IsItemSuitcase(item, false))
        {
            action->m_pThrow = action->m_pThrowLow = m_pAnimThrowSuitcase;
            action->m_pTighten = m_pAnimThrowSuitcaseTighten;
            action->m_bLeft = true;
        }
        else if (left)
        {
            action->m_pThrow = large ? m_pAnimThrowSuitcase : m_pAnimThrow;
            action->m_pThrowLow = large ? m_pAnimThrowSuitcase : m_pAnimThrowLow;
            action->m_pTighten = m_pAnimThrowSuitcaseTighten;
            action->m_bLeft = true;
        }
        else
        {
            const bool leftFree = !GetLHandItem() || GetLHandItem() == item;
            action->m_pThrow = large && leftFree ? m_pAnimThrowSuitcase : m_pAnimThrow;
            action->m_pThrowLow = large && leftFree ? m_pAnimThrowSuitcase : m_pAnimThrowLow;
            bool knife = false;
            switch (static_cast<int>(GetItemType(GetRHandWeapon())))
            {
            case 40: case 41: case 42: case 60: case 188: case 200:
                knife = true;
                break;
            default:
                break;
            }
            if (knife)
                action->m_pTighten = m_pAnimKnifeThrowTighten;
            else if (large && (!GetLHandItem() || GetLHandItem() == item))
                action->m_pTighten = m_pAnimThrowTightenBigRightHand;
            else
                action->m_pTighten = m_pAnimThrowTighten;
        }
        RunLnkAction(action);
    }

    // PC 0x5EEEC0. Stack aliases and post-increment direction branches audited from bytes.
    bool ZHitman3::CanPackUnpackSuitcase(bool customSniper, bool worldAligned)
    {
        RE_VERIFY_OFFSET(ZHitman3, m_bHMIsOnTopOfElevator, 0x137C);
        RE_VERIFY_OFFSET(ZHitman3, m_bIsInWater, 0xB8C);
        RE_VERIFY_OFFSET(ZHitman3, m_pAnimTurnRight, 0xEFC);
        RE_VERIFY_OFFSET(ZHitman3, m_pAnimTurnLeft, 0xF00);
        if (IsInCutsequence() || IsInElevator() || m_bHMIsOnTopOfElevator
            || (m_CurrentStatus & 0x70000000u) || m_bIsInWater)
            return false;
        const Glacier::ZVector3 dimensions(40.0f, 50.0f, customSniper ? 55.0f : 60.0f);
        Glacier::ZMat3x3 rootMatrix;
        Glacier::mreset(rootMatrix);
        BaseGeom()->GetRootMat(rootMatrix);
        Glacier::ZVector3 origin(0.0f);
        GetRootPoint(origin);
        const uint32_t control = BaseGeom()->m_lControl & 0x21u;
        BaseGeom()->SetControl(0, control);
        Glacier::COLI ground;
        ground.lp = origin;
        ground.lp.y += 10.0f;
        ground.ln = Glacier::ZVector3(0.0f, -20.0f, 0.0f);
        const bool onGround = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &ground, Glacier::GT_StdObjs, 33, -1, true, false);
        BaseGeom()->SetControl(control, 0);
        if (!onGround)
            return false;

        const Glacier::ZVector3 directions[] = {
            {0.0f, 0.0f, -1.0f}, {1.0f, 0.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 1.0f},
            {0.0f, 0.0f, 1.0f}, {-1.0f, 0.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, -1.0f}};
        char collisionBuffer[102400];
        bool found = false;
        uint32_t directionIndex = 0;
        Glacier::ZMat3x3 matrix;
        for (;;)
        {
            if (directionIndex < 8)
            {
                auto direction = directions[directionIndex];
                if (!worldAligned)
                {
                    GetRootVect(direction);
                    Glacier::vnorm(direction);
                    Glacier::vscalar(direction, -1.0f);
                }
                else
                    Glacier::vnorm(direction);
                Glacier::createmat(matrix, direction, nullptr);
                Glacier::ZVector3 center(0.0f, 0.0f, -dimensions.z);
                Glacier::TransformRootVector(center, matrix);
                center = center + origin;
                auto* collision = Glacier::ZCollisionBase::s_pCollisionBase->LockCollisionBox(
                    collisionBuffer, sizeof(collisionBuffer));
                collision->SetBox(matrix, center, dimensions);
                collision->GetStrips(96);
                const float farZ = dimensions.z * -2.0f;
                Glacier::ZVector3 probes[] = {
                    {0.0f, 7.0f, 0.0f}, {0.0f, 7.0f, farZ},
                    {dimensions.x, 7.0f, 0.0f}, {dimensions.x, 7.0f, farZ},
                    {-dimensions.x, 7.0f, 0.0f}, {-dimensions.x, 7.0f, farZ},
                    {0.0f, 32.0f, farZ}};
                for (auto& probe : probes)
                {
                    Glacier::TransformRootVector(probe, matrix);
                    probe = probe + origin;
                }
                const auto centerDirection = probes[1] - probes[0];
                const auto rightDirection = probes[3] - probes[2];
                const auto leftDirection = probes[5] - probes[4];
                const Glacier::ZVector3 down(0.0f, -50.0f, 0.0f);
                Glacier::SExtendedImpactInfo centerImpact, rightImpact, leftImpact, groundImpact;
                const bool centerHit = collision->CalcLineCollision(&centerImpact, probes[0], centerDirection, true);
                const bool rightHit = collision->CalcLineCollision(&rightImpact, probes[2], rightDirection, true);
                const bool leftHit = collision->CalcLineCollision(&leftImpact, probes[4], leftDirection, true);
                const bool groundHit = collision->CalcLineCollision(&groundImpact, probes[6], down, true);
                if (!centerHit && !rightHit && !leftHit && groundHit)
                    found = true;
                Glacier::ZCollisionBase::s_pCollisionBase->UnlockCollisionBox(collision);
                ++directionIndex;
                if (!found)
                    continue;
            }
            else if (!found)
                return !worldAligned && CanPackUnpackSuitcase(customSniper, true);

            if (directionIndex <= 1 && !worldAligned)
            {
                if (!m_bPackSuitcase)
                {
                    m_pMovementGuideToMatPos->m_bPosReached = false;
                    m_bSuitcasePackUnpackActive = true;
                    m_bSuitcasePackUnpackInitialPosReached = true;
                }
                return found;
            }
            if (!m_bPackSuitcase)
            {
                auto* animation = directionIndex <= 4 ? m_pAnimTurnLeft : m_pAnimTurnRight;
                if (!m_pMovementGuideToMatPos->GuideToMatPos(matrix, origin, animation, 0.0f))
                    continue;
                m_pMovementGuideToMatPos->m_bUseSphereColi = true;
                static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->m_bCameraModeTransition = true;
                DisableControls(false);
                m_bSuitcasePackUnpackInitialPosReached = false;
                m_bUseAction = true;
                m_bSuitcasePackUnpackActive = true;
            }
            else
                SetRootTMParent(matrix, origin);
            return found;
        }
    }
}
