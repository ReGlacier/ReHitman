#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>

namespace Glacier { class REFTAB; class ZItem; }

namespace Hitman
{
    class ZHM3InventoryMenu : public Glacier::ZNavigator
    {
    public:
        // Existing vtable is unchanged.
        struct SInventoryEntry
        {
            EHM3ItemType m_eItemType;
            int32_t m_iEntryType; // 0 normal, 1 equipped, 2 holster, 3 container, 4 binoculars
            Glacier::ZItem* m_pItem;
            uint8_t m_Unreversed0C[0x18];
        };
        using InventoryEntries = Glacier::ZStackArrayInsert<192, SInventoryEntry, float>;

        void ToggleHolster();                 // PC 0x6817F0
        void CycleItem(int category);          // PC 0x681910, GUI categories 0..6
        EHM3ItemType GetNextItemInCategory(int category, Glacier::REFTAB* inventory); // PC 0x681150
        static int GetCycleCategory(EHM3ItemType type); // PC 0x649860
        void RestoreNextCoin();               // PC 0x681300
        void AddInventoryItem(Glacier::ZItem* item, float priority); // PC 0x680980

        // Existing partial inventory-window API.
        void InitInventoryList();
        void CloseItemView();
        void CloseInventoryMenu();
        void UpdateItemView();
        void UpdateItemInfo();
        void SpinCircle(bool);
        void TurnLeft();
        void TurnRight();
        EHM3ItemType GetLastItemType() const { return m_eLastItemType; }
        void SetLastItemType(EHM3ItemType type) { m_eLastItemType = type; }

        //data (total size is 0x1FF8, base size is 0x98)
        union
        {
            struct { int m_field98; int m_field9C; int m_field100; };
            EHM3ItemType m_aCycleItemTypes[32]; // +0x98, scratch for 0x681150
        };
        EHM3ItemType m_aLastCycleItemTypes[8]; // +0x118
        int8_t m_nCycleItems;                 // +0x138, signed byte in PC
        uint8_t m_Unreversed139[0x5B];
        EHM3ItemType m_eLastItemType = EHM3ItemType::eHM3CC_FiberWire_01; // +0x194, PC ctor
        uint32_t m_lFocusedInventoryEntry;    // +0x198
        InventoryEntries m_InventoryEntries; // +0x19C
        uint8_t m_Unreversed1FA0[4];
        float m_fWeaponPriority = 1000.0f;    // +0x1FA4, PC ctor
        float m_fToolPriority = 0.0f;         // +0x1FA8, PC ctor
        uint8_t m_Unreversed1FAC[0x48];
        bool m_bCloseRequested = false;      // +0x1FF4, PC ctor/frame stores
        uint8_t m_Unreversed1FF5[3];
    };
    RE_VERIFY_SIZE(ZHM3InventoryMenu::SInventoryEntry, 0x24);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::SInventoryEntry, m_eItemType, 0x00);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::SInventoryEntry, m_iEntryType, 0x04);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::SInventoryEntry, m_pItem, 0x08);
    RE_VERIFY_SIZE(ZHM3InventoryMenu::InventoryEntries, 0x1E04);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::InventoryEntries, m_Array, 0x04);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::InventoryEntries, m_SortValues, 0x1B04);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_aCycleItemTypes, 0x98);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_aLastCycleItemTypes, 0x118);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_nCycleItems, 0x138);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_eLastItemType, 0x194);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_lFocusedInventoryEntry, 0x198);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_InventoryEntries, 0x19C);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_fWeaponPriority, 0x1FA4);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_fToolPriority, 0x1FA8);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_bCloseRequested, 0x1FF4);
    RE_VERIFY_SIZE(ZHM3InventoryMenu, 0x1FF8);
}
