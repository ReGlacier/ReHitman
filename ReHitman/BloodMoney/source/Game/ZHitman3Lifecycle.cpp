#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZTie.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/OnLevel/ZSecurityZone.h>
#include <BloodMoney/Game/OnLevel/ZZoneControl.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>


namespace Hitman
{
    // PC 0x6008B0, inherited primary slot 84. No base PostClassInit call.
    void ZHitman3::PostClassInit()
    {
        if (!Glacier::g_pSysInterface->m_pEngineData->m_LoadingGame)
            InitializeLevelLinking();
        if ((m_CurrentStatusExtended & 0x40000u) == 0)
            Glacier::ZCheckVisible::m_pCheckVisible->AddSeeableActor(this, 8);
        if (Glacier::ZSysInterface::GetOption("DisableAutoCrouch", 0))
            m_bAutoCrouchWhenTighteningFiberWire = false;
        if (auto* group = BaseGeom()->ParentGroup())
        {
            auto* child = group->BaseGeom();
            while (child)
            {
                if (child->IsDerivedFrom<ZTie>())
                    m_pTie = static_cast<ZTie*>(child->GetGeom());
                group->RecurGetNext(&child);
            }
        }
        BaseGeom()->SetControl(0x3000000u, 0);
    }

    // PC 0x5F1630. A present controller with no matching event retains the old zone.
    void ZHitman3::OnRoomChange(Glacier::ZROOM* room)
    {
        if (auto* security = static_cast<ZSecurityZone*>(room->FindEvent("SecurityZone")))
            m_eRoomZone = static_cast<ESecurityZone>(security->m_eZone.GetBitfield());
        else if (m_pZoneControl)
        {
            if (reinterpret_cast<intptr_t>(m_pZoneControl->m_pExData) != -2)
            {
                auto& events = m_pZoneControl->m_pExData->_Events;
                Glacier::ZGeomEventListBuffers::ValueRun run;
                events.InitValueRun(run);
                for (auto ref = events.GetValueFromValueRun(run); !run.m_bFin;
                    events.NextValueRun(run), ref = events.GetValueFromValueRun(run))
                {
                    auto* event = Glacier::ZEventBase::RefToPtr(ref);
                    if (event && _stricmp(event->EventName(), "ZoneControl") == 0)
                    {
                        auto* control = static_cast<ZZoneControl*>(event);
                        if (control->m_Rooms.Exists(room->GetRef()))
                        {
                            m_eRoomZone = static_cast<ESecurityZone>(control->m_eZone.GetBitfield());
                            break;
                        }
                    }
                }
            }
        }
        else
            m_eRoomZone = eZoneUNDEFINED;
        m_bIsInOutsideLocation = BaseGeom()->GetOwnerRoom()->m_eLocationState == Glacier::ZROOM::eOUTSIDE;
    }

    // PC 0x5FA440: append, including duplicate and null-group entries.
    void ZHitman3::RegisterCombineItemInstance(EHM3ItemType first, EHM3ItemType second,
        Glacier::ZGROUP* group)
    {
        m_CombineItems.Push(SCombineItems{first, second, group});
    }

    // PC 0x5EB880: snapshot before dispatch so callbacks may change visibility safely.
    void ZHitman3::SendCommandToSpectators(Glacier::ZMSGID message, void* data)
    {
        auto* visibility = Glacier::ZCheckVisible::m_pCheckVisible;
        // PC 0x52DA50 rejects an unregistered seeable before indexing seer objects.
        if (visibility->FindSeeableID(this) == uint8_t{255})
            return;
        Glacier::ZGEOM* spectators[64];
        const auto count = visibility->GetCurrentSpectators(this, spectators, 64);
        for (uint32_t i = 0; i < count; ++i)
            spectators[i]->SendCommand(message, data, this);
    }

    // PC 0x600FB0, inherited primary slot 89. Native always returns zero.
    int32_t ZHitman3::ClassCommand(Glacier::ZMSGID message, void* data)
    {
        ZASSERT(Glacier::ZLNKWHANDS::m_msgDropItem);
        const bool drop = Glacier::ZLNKWHANDS::m_msgDropItem == message;
        if (!drop)
            ZASSERT(Glacier::ZLNKWHANDS::m_msgPickupItem);
        if (drop || Glacier::ZLNKWHANDS::m_msgPickupItem == message)
        {
            if (m_AimTarget.IsEnabled())
            {
                RemoveAimTarget(0.0f, Glacier::ZIKCALLBACK{});
                m_pAimLastTarget = nullptr;
            }
            ZASSERT(Glacier::ZLNKWHANDS::m_msgPickupItem);
            if (Glacier::ZLNKWHANDS::m_msgPickupItem == message)
            {
                auto* com = static_cast<Glacier::CSharedCom*>(data);
                int ref = 0;
                com->GetVal("rItem", &ref);
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom && geom->IsDerivedFrom<ZHM3ItemAmmo>())
                {
                    auto* ammo = static_cast<ZHM3ItemAmmo*>(geom);
                    auto* itemTemplate = static_cast<Glacier::ZItemTemplateAmmo*>(ammo->GetItemTemplate());
                    if (auto* inventoryAmmo = GetInventoryAmmo(itemTemplate))
                        inventoryAmmo->AddNrProjectiles(ammo->GetNrProjectiles());
                    else
                        AddItemToInventory(static_cast<Glacier::ZREF>(ref));
                    static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->ActionGetItem(ammo);
                    ammo->Hide(true);
                    com->SetVal("rItem", 0);
                    return 0;
                }
            }
        }
        if (message == m_msgCanOperateObject)
        {
            auto* action = static_cast<Glacier::ZAction*>(Glacier::ZEventBase::RefToPtr(
                static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data))));
            // The native call passes null optional outputs; the typed API does not use them.
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            if (action && CanOperateObject(action, matrix, position, false))
                action->Run(m_rThis);
        }
        else if (message == m_msgDoorLocked)
        {
            if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
                osd->AddInfo(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                    "AllLevels/Info", "Locked"), true);
        }
        else if (message == m_msgProjectileHit)
        {
            auto* damage = static_cast<ZHM3Damage*>(data);
            if (damage->HitInfo.rWeapon && damage->HitInfo.rWeaponOwner)
                OnProjectileHit(damage);
            else
                TakeDamageBase(damage->m_fBaseDamage);
        }
        else if (message == m_msgBite)
        {
            auto* damage = static_cast<ZHM3Damage*>(data);
            TakeDamage(damage->m_fBaseDamage, &damage->HitInfo.pColi->cp,
                &damage->HitInfo.pColi->ln, 0, true);
        }
        else if (message == m_msgForceDie)
        {
            Die(true, false);
            return 0;
        }
        Glacier::ZPlayer::ClassCommand(message, data);
        return 0;
    }

    // PC 0x5FF2A0; stack copies verified against the instructions, not Hex-Rays aliases.
    void ZHitman3::InitializeLevelLinking()
    {
        ZHM3GameData::GiveDefaultWeapons();
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto& linking = game->m_LevelLinking;
        const auto removeItem = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_REMOVEITEMFROMINVENTORY", 0, __FILE__, __LINE__);
        const auto addItem = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__);
        ZWeaponUpgradeUtils upgrades;
        bool first = true;
        bool attachedRight = false;
        sSuitcaseItem selected;
        while ((first && linking.GetFirstSuitcaseItem(selected, true, false))
            || linking.GetNextSuitcaseItem(selected, false))
        {
            if (selected.m_eItemType == static_cast<int>(EHM3ItemType::eHM3ItemVestKevlar))
                continue;
            const auto type = static_cast<EHM3ItemType>(selected.m_eItemType);
            AddItemToInventory(type, false);
            auto* inventoryItem = GetItemInInventory(type);
            first = false;
            if (type == EHM3ItemType::eHM3RemoteBomb)
            {
                if (game->m_LevelControl)
                    game->m_LevelControl->BombAddedToHitman(inventoryItem);
                if (selected.m_lUpgradeMask & (uint64_t{1} << 6))
                {
                    auto* extra = AddItemToInventory(type, true);
                    if (game->m_LevelControl)
                        game->m_LevelControl->BombAddedToHitman(extra);
                }
            }
            struct ItemRecord
            {
                sSuitcaseItem Selection;
                Glacier::ZItem* Item;
            };
            ItemRecord records[3];
            unsigned count = 0;
            bool dual = false;
            bool packed = false;
            ZHM3ItemWeapon* right = nullptr;
            ZHM3ItemWeapon* left = nullptr;
            if (inventoryItem)
            {
                records[count++] = ItemRecord{selected, inventoryItem};
                if (GetItemType(inventoryItem) == EHM3ItemType::eHM3CustomHardballerPickup)
                {
                    auto* itemTemplate = static_cast<ZHM3ItemTemplateWeapon*>(inventoryItem->GetItemTemplate());
                    auto* master = itemTemplate->GetHM3ItemType() == EHM3ItemType::eHM3CustomHardballerPickup
                        ? GetWeaponTemplateInWeaponsGroup(EHM3ItemType::eHM3CustomHardballer) : nullptr;
                    DualWeaponsCreateWeapons(master, &right, &left);
                    records[count++] = ItemRecord{selected, right};
                    records[count++] = ItemRecord{selected, left};
                    dual = true;
                }
            }
            for (unsigned i = 0; i < count; ++i)
            {
                const bool leftDual = dual && i == 2;
                packed = false;
                selected = records[i].Selection;
                auto* item = records[i].Item;
                if (!item)
                    continue;
                if (item->IsDerivedFrom<ZHM3ItemWeaponCustom>())
                {
                    auto* weapon = static_cast<ZHM3ItemWeaponCustom*>(item);
                    EUpgradeType upgrade = UT_Dummy;
                    if (selected.m_lUpgradeMask
                        && upgrades.GetNextEnabledUpgrade(static_cast<EHM3ItemType>(selected.m_eItemType), upgrade, true))
                    {
                        do
                            weapon->AddUpgrade(upgrade);
                        while (upgrades.GetNextEnabledUpgrade(static_cast<EHM3ItemType>(selected.m_eItemType), upgrade, false));
                    }
                    weapon->ApplyUpgrades(GetItemType(item) != EHM3ItemType::eHM3CustomHardballerPickup && !leftDual);
                    auto* parent = item->BaseGeom()->ParentGroup();
                    parent->DetachGeom(item->BaseGeom(), false);
                    parent->AttachGeom(item->BaseGeom(), true);
                    const auto itemType = static_cast<EHM3ItemType>(selected.m_eItemType);
                    if (itemType == EHM3ItemType::eHM3CustomSniper
                        || itemType == EHM3ItemType::eHM3SniperRifle_Browning_01
                        || itemType == EHM3ItemType::eHM3SniperRifle_Dragunov_01
                        || itemType == EHM3ItemType::eHM3SniperRifle_SakoTRG_01)
                    {
                        const auto suitcaseType = EHM3ItemType::eHM3ContainerSuitcaseSniper01;
                        AddItemToInventory(suitcaseType, false);
                        auto* suitcase = GetItemInInventory(suitcaseType);
                        if (suitcase && suitcase->IsDerivedFrom<ZHM3ItemContainer>())
                        {
                            item->SetItemOwner(0, nullptr, true, true);
                            static_cast<ZHM3ItemContainer*>(suitcase)->InsertItem(item->GetRef(), true);
                            ForceLHandItem(suitcase, true);
                            packed = true;
                        }
                    }
                }
                if (item->IsDerivedFrom<Glacier::ZItemWeapon>()
                    && GetItemType(item) != EHM3ItemType::eHM3CustomHardballerPickup)
                {
                    auto* weapon = static_cast<Glacier::ZItemWeapon*>(item);
                    auto* ammoTemplate = weapon->GetAmmoTemplate();
                    if (ammoTemplate)
                    {
                        auto* ammo = GetInventoryAmmo(ammoTemplate);
                        if (!ammo)
                        {
                            ammo = static_cast<ZHM3ItemAmmo*>(ammoTemplate->CreateItem(
                                item, 0x4954454Du, false, false));
                            SendCommand(addItem, reinterpret_cast<void*>(static_cast<uintptr_t>(ammo->GetRef())), nullptr);
                            ammo->Hide(true);
                        }
                        if (item->IsDerivedFrom<ZHM3ItemWeaponCustom>())
                        {
                            int clips = selected.m_eItemType == 2 || dual ? 4 : selected.m_eItemType == 7 ? 2 : 1;
                            if (selected.m_lUpgradeMask & (uint64_t{1} << UT_ClipX4)) clips += 3;
                            if (selected.m_lUpgradeMask & (uint64_t{1} << UT_ClipX3)) clips += 2;
                            if (selected.m_lUpgradeMask & (uint64_t{1} << UT_ClipX2)) ++clips;
                            if (selected.m_eItemType == 4 && (selected.m_lUpgradeMask & (uint64_t{1} << UT_BoltAction)))
                                ammo->SetNrProjectiles(6 * clips + 5);
                            else if (leftDual)
                            {
                                ammo->SetNrProjectiles(ammo->GetNrProjectiles() + clips * right->GetProjectilesPerMagazine());
                                left->SetProjectilesInMagazine(right->GetProjectilesInMagazine());
                            }
                            else
                                ammo->SetNrProjectiles(clips * weapon->GetProjectilesPerMagazine());
                        }
                        else
                            ammo->SetNrProjectiles(2 * ammoTemplate->GetDefaultProjectilesPerMagazine());
                    }
                }
                else if (GetItemType(item) != EHM3ItemType::eHM3CustomHardballerPickup)
                {
                    for (int n = 1; n < selected.m_lNumAmmo; ++n)
                        AddItemToInventory(static_cast<EHM3ItemType>(selected.m_eItemType), true);
                }
            }
            if (dual)
            {
                auto* itemTemplate = static_cast<ZHM3ItemTemplateWeapon*>(inventoryItem->GetItemTemplate());
                auto* master = itemTemplate->GetHM3ItemType() == EHM3ItemType::eHM3CustomHardballerPickup
                    ? GetWeaponTemplateInWeaponsGroup(EHM3ItemType::eHM3CustomHardballer) : nullptr;
                DualWeaponsStoreAmmoForWeapon(master, right);
                DualWeaponsStoreAmmoForWeapon(master, left);
                auto* ammoTemplate = master->GetAmmoTemplate(0);
                if (m_pInventoryEvent)
                {
                    const auto ref = m_pInventoryEvent->GetItemFromItemTemplate(ammoTemplate, false);
                    if (auto* ammo = Glacier::ZGEOM::RefToPtr(ref))
                        ammo->GetObjectId();
                }
                auto* pickup = static_cast<Glacier::ZItemWeapon*>(inventoryItem);
                pickup->SetProjectilesInMagazine(right->GetProjectilesInMagazine() + left->GetProjectilesInMagazine());
                right->SetProjectilesInMagazine(0);
                left->SetProjectilesInMagazine(0);
                DualWeaponsDestroyWeapons(master, false);
            }
            if (inventoryItem && inventoryItem->IsDerivedFrom<ZHM3ItemWeapon>() && !packed
                && inventoryItem->GetItemTemplate()->GetItemSize() == Glacier::ITEMSIZE_LARGE)
            {
                if (game->m_LevelControl->HitmanWeaponStorageExists(true))
                {
                    SendCommand(removeItem, reinterpret_cast<void*>(static_cast<uintptr_t>(inventoryItem->GetRef())), nullptr);
                    inventoryItem->SetItemOwner(0, nullptr, true, true);
                    inventoryItem->SetState(Glacier::eIS_NORMAL, nullptr);
                    game->m_LevelControl->AddWeaponToHitmanWeaponStorage(static_cast<ZHM3ItemWeapon*>(inventoryItem), true);
                }
                else if (!attachedRight)
                {
                    AttachRHandItem(inventoryItem->GetRef());
                    m_pAttachedRHandItem = inventoryItem;
                    attachedRight = true;
                }
            }
        }
        linking.ResetControlBindings(false);
    }
}
