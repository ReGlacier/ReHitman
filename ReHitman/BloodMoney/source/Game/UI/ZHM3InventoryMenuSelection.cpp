#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_pDualWeaponsPickupItem, 0x113C);
    RE_VERIFY_OFFSET(ZHitman3, m_bMountingWallFromBelow, 0x143A);
    RE_VERIFY_OFFSET(ZHitman3, m_lostBodyState, 0x144C);
    RE_VERIFY_OFFSET(ZHitman3, m_lostBodyGeoms, 0x1450);

    int ZHM3InventoryMenu::GetCycleCategory(EHM3ItemType type)
    {
        // PC 0x649860 is a cycling classification, not GetItemCategory (0x649630).
        using Type = EHM3ItemType;
        if ((type >= Type::eHM3Gun_Browning_01 && type <= Type::eHM3Gun_Albino_01) ||
            type == Type::eHM3CustomHardballer || type == Type::eHM3CustomHardballerPickup ||
            type == Type::eHM3GunSnubNosed01)
            return 1;
        if (type == Type::eHM3CustomSMG ||
            (type >= Type::eHM3SMG_FamaeSAF_01 && type <= Type::eHM3SMG_SteyrTMP_01))
            return 2;
        if (type == Type::eHM3CustomMG || type == Type::eHM3CustomSG ||
            (type >= Type::eHM3Rifle_Airrifle_01_unused && type <= Type::eHM3Rifle_SG552_01))
            return 3;
        if (type == Type::eHM3CustomSniper ||
            (type >= Type::eHM3Sniper && type <= Type::eHM3SniperRifle_SakoTRG_01))
            return 4;
        if ((type >= Type::eHM3CC_BaseballBat_01 && type <= Type::eHM3CloseCombatKnife) ||
            type == Type::eHM3CCScythe01 || type == Type::eHM3CCKnifeStiletto01 ||
            (type >= Type::eHM3CCSyringeHeartAttack && type <= Type::eHM3CCShovel) ||
            type == Type::eHM3CCScrewdriver01 || type == Type::eHM3CCSwordCane02 ||
            (type >= Type::eHM3CC_Syringe_Antidote_01 && type <= Type::eHM3CC_Screwdriver_Used_01))
            return 0;
        if (type == Type::eHM3Binoculars || type == Type::eHM3EquipBinocularsNV01 ||
            type == Type::eHM3EquipBinoculars02)
            return 5;
        return type == Type::eHM3ItemCoin ? 6 : 7;
    }

    EHM3ItemType ZHM3InventoryMenu::GetNextItemInCategory(int category, Glacier::REFTAB* inventory)
    {
        // The REFTAB is an explicit argument instead of the PC body's singleton read.
        m_nCycleItems = 0;
        if (inventory)
        {
            Glacier::RefRun cursor{};
            inventory->RunInitNxtRef(&cursor);
            for (auto reference = inventory->RunNxtRef(&cursor); cursor; reference = inventory->RunNxtRef(&cursor))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(reference);
                if (!geom || !geom->IsDerivedFrom<Glacier::ZItem>()) continue;
                const auto type = ZHM3ItemTool::GetHM3Type(static_cast<Glacier::ZItem*>(geom));
                if (GetCycleCategory(type) != category) continue;
                ZASSERT(m_nCycleItems >= 0 && m_nCycleItems < 32);
                m_aCycleItemTypes[m_nCycleItems++] = type;
            }
        }
        if (m_nCycleItems == 0) return EHM3ItemType::eHM3NoType;
        const int historyIndex = static_cast<int8_t>(category);
        ZASSERT(historyIndex >= 0 && historyIndex < 8);
        for (int itemIndex = 0; itemIndex < m_nCycleItems; ++itemIndex)
        {
            if (m_aLastCycleItemTypes[historyIndex] == m_aCycleItemTypes[itemIndex])
                return m_aCycleItemTypes[(itemIndex + 1) % m_nCycleItems];
        }
        return m_aCycleItemTypes[0];
    }

    void ZHM3InventoryMenu::AddInventoryItem(Glacier::ZItem* item, float priority)
    {
        // PC 0x680980 builds the 0x24-byte entry prefix; the sorted insertion is 0x6808C0.
        SInventoryEntry entry{};
        entry.m_pItem = item;
        if (auto* itemTemplate = ZHM3ItemTool::GetHM3ItemTemplate(item))
        {
            entry.m_eItemType = itemTemplate->GetHM3ItemType();
            entry.m_iEntryType = entry.m_eItemType == EHM3ItemType::eHM3Binoculars ? 4 : 0;
        }
        else if (auto* weaponTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(item))
        {
            entry.m_eItemType = weaponTemplate->GetHM3ItemType();
            entry.m_iEntryType = 0;
            if (!(priority > -1.0f))
            {
                priority = m_fWeaponPriority;
                m_fWeaponPriority -= 1.0f;
            }
            m_InventoryEntries.Add(&entry, priority);
            return;
        }
        else
        {
            if (!item->IsDerivedFrom<ZHM3ItemContainer>()) return;
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            if (hitman->IsItemSuitcase(item, false)) return;
            entry.m_eItemType = ZHM3ItemTool::GetHM3Type(item);
            entry.m_iEntryType = (entry.m_eItemType == EHM3ItemType::eHM3ContainerCake ||
                entry.m_eItemType == EHM3ItemType::eHM3ContainerCakeHack01) ? 0 : 3;
        }
        if (!(priority > -1.0f))
        {
            priority = m_fToolPriority;
            m_fToolPriority += 1.0f;
        }
        m_InventoryEntries.Add(&entry, priority);
    }

    void ZHM3InventoryMenu::RestoreNextCoin()
    {
        // PC 0x681300 advances first, including when that slot is empty.
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        hitman->m_lostBodyState = (hitman->m_lostBodyState + 1) % 10;
        auto* geom = hitman->m_lostBodyGeoms[hitman->m_lostBodyState];
        if (geom)
        {
            AddInventoryItem(static_cast<Glacier::ZItem*>(geom), -1.0f);
            // PC re-reads the slot after adding the entry; do not retain a stale selection.
            auto* selected = hitman->m_lostBodyGeoms[hitman->m_lostBodyState];
            static_cast<ZHM3Inventory&>(*static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3)
                .AddItemToInventory(selected->GetRef());
        }
    }

    void ZHM3InventoryMenu::ToggleHolster()
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman->IsInventoryItemUseBlocked() || hitman->m_bMountingWallFromBelow) return;
        if (auto* item = hitman->GetRHandItem())
        {
            auto* selected = hitman->m_pDualWeaponsPickupItem && hitman->IsDualWeapon(item)
                ? hitman->m_pDualWeaponsPickupItem : item;
            m_eLastItemType = ZHM3ItemTool::GetHM3Type(selected);
            if (item->IsDerivedFrom<ZHM3ItemWeapon>()) item->SetState(Glacier::eIS_NORMAL, nullptr);
            hitman->UseItem(nullptr);
            return;
        }
        if (m_eLastItemType == EHM3ItemType::eHM3NoType) return;
        auto& inventory = static_cast<ZHM3Inventory&>(*hitman);
        if (!inventory.IsItemInInventory(ZHM3ItemTool::GetHM3ItemName(m_eLastItemType), true))
        {
            if (m_eLastItemType == EHM3ItemType::eHM3ItemCoin) RestoreNextCoin();
            else m_eLastItemType = EHM3ItemType::eHM3CC_FiberWire_01;
        }
        hitman->UseItem(inventory.GetItemInInventory(m_eLastItemType));
    }

    void ZHM3InventoryMenu::CycleItem(int category)
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman->IsInventoryItemUseBlocked()) return;
        auto& inventory = static_cast<ZHM3Inventory&>(*hitman);
        if (category == 6)
        {
            m_eLastItemType = EHM3ItemType::eHM3ItemCoin;
            if (!inventory.IsItemInInventory(ZHM3ItemTool::GetHM3ItemName(m_eLastItemType), true))
                RestoreNextCoin();
            hitman->UseItem(inventory.GetItemInInventory(m_eLastItemType));
        }
        else if (category == 5)
        {
            hitman->UseItem(inventory.GetItemInInventory(EHM3ItemType::eHM3Binoculars));
        }
        else
        {
            const auto type = GetNextItemInCategory(category, inventory.m_pInventory);
            if (type != EHM3ItemType::eHM3NoType)
            {
                m_eLastItemType = type;
                m_aLastCycleItemTypes[static_cast<int8_t>(category)] = type;
                auto* currentHitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
                currentHitman->UseItem(static_cast<ZHM3Inventory&>(*currentHitman).GetItemInInventory(type));
            }
        }
    }
}
