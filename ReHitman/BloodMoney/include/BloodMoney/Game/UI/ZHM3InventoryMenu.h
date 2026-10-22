#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>

namespace Glacier { class REFTAB; class ZItem; class ZGROUP; class ZCAMERA; }

namespace Hitman
{
    class ZHM3InventoryMenu : public Glacier::ZNavigator
    {
    public:
        ZHM3InventoryMenu(); // PC 0x6829B0

        // Overrides of existing native slots 2, 3, 8 and 9; no new slots.
        void Update(bool) override;
        void Click(Glacier::eZWUserEvents, int, Glacier::ZXMLGUISystem*) override;
        Glacier::ZGUIElementLink Setup(float*, Glacier::ZResourceManager*, Glacier::ZWINGROUP*) override;
        void ReleaseResources(Glacier::ZResourceManager*) override;

        struct SInventoryEntry
        {
            EHM3ItemType m_eItemType;
            int32_t m_iEntryType; // 0 normal, 1 equipped, 2 holster, 3 container, 4 binoculars
            Glacier::ZItem* m_pItem;
            union
            {
                uint8_t m_Unreversed0C[0x18];
                struct
                {
                    Glacier::ZItem* m_pViewItem; // +0x0C, separately created preview
                    float m_vViewPosition[3];   // +0x10
                    float m_fTargetAngle;       // +0x1C
                    float m_fAngle;             // +0x20
                };
            };
        };
        using InventoryEntries = Glacier::ZStackArrayInsert<192, SInventoryEntry, float>;

        void ToggleHolster();                 // PC 0x6817F0
        void CycleItem(int category);          // PC 0x681910, GUI categories 0..6
        EHM3ItemType GetNextItemInCategory(int category, Glacier::REFTAB* inventory); // PC 0x681150
        static int GetCycleCategory(EHM3ItemType type); // PC 0x649860
        void RestoreNextCoin();               // PC 0x681300
        void AddInventoryItem(Glacier::ZItem* item, float priority); // PC 0x680980

        // Inventory-window API.
        void InitInventoryList();
        void CloseItemView();
        void CloseInventoryMenu();
        void UpdateItemView();
        void UpdateItemInfo();
        void SpinCircle(bool);
        void TurnLeft(uint32_t count = 1);
        void TurnRight(uint32_t count = 1);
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
        uint8_t m_Padding139[3];              // Keep the pointer-bearing union aligned at +0x13C.
        union
        {
            uint8_t m_Unreversed13C[0x58];
            struct
            {
                // Native indices 0/1 of the label array are unused and overlap cycle scratch.
                Glacier::ZWINGROUP* m_apInfoLabels[7]; // +0x13C, rows 2..8
                Glacier::ZWINGROUP* m_apInfoValues[9]; // +0x158, rows 0..8
                Glacier::ZWINGROUP* m_pDescription;    // +0x17C
                Glacier::ZWINGROUP* m_pInventoryParent; // +0x180
                Glacier::ZResourceManager* m_pInventoryResources; // +0x184
                float m_vInfoOrigin[2];               // +0x188
                float m_fOpenTime;                    // +0x190
            };
        };
        EHM3ItemType m_eLastItemType = EHM3ItemType::eHM3CC_FiberWire_01; // +0x194, PC ctor
        uint32_t m_lFocusedInventoryEntry;    // +0x198
        InventoryEntries m_InventoryEntries; // +0x19C
        union
        {
            uint8_t m_Unreversed1FA0[4];
            struct { uint16_t m_msgGetInventoryListPtr; uint8_t m_Padding1FA2[2]; };
        };
        float m_fWeaponPriority = 1000.0f;    // +0x1FA4, PC ctor
        float m_fToolPriority = 0.0f;         // +0x1FA8, PC ctor
        union
        {
            uint8_t m_Unreversed1FAC[0x48];
            struct
            {
                float m_fSpinTime;                    // +0x1FAC
                bool m_bSpinning;                     // +0x1FB0
                bool m_bInventoryActive;              // +0x1FB1
                uint8_t m_Padding1FB2[2];
                int32_t m_iPendingTurns;              // +0x1FB4
                float m_fCircleRadius;                // +0x1FB8
                Glacier::ZGROUP* m_pItemViewGroup;     // +0x1FBC
                Glacier::ZCAMERA* m_pItemViewCamera;   // +0x1FC0
                float m_mItemView[9];                 // +0x1FC4
                bool m_bInitItemView;                 // +0x1FE8
                uint8_t m_Padding1FE9[3];
                float m_fItemRotationTime;            // +0x1FEC
                uint32_t m_lRotatingInventoryEntry;    // +0x1FF0
            };
        };
        bool m_bCloseRequested = false;      // +0x1FF4, PC ctor/frame stores
        uint8_t m_Unreversed1FF5[3];

    private:
        void InitItemView(); // PC 0x680B50 + 0x6807C0
        void PositionViewItem(SInventoryEntry& entry);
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
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::SInventoryEntry, m_pViewItem, 0x0C);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::SInventoryEntry, m_vViewPosition, 0x10);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::SInventoryEntry, m_fTargetAngle, 0x1C);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu::SInventoryEntry, m_fAngle, 0x20);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_Padding139, 0x139);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_Unreversed13C, 0x13C);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_apInfoLabels, 0x13C);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_apInfoValues, 0x158);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_pDescription, 0x17C);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_pInventoryParent, 0x180);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_pInventoryResources, 0x184);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_vInfoOrigin, 0x188);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_fOpenTime, 0x190);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_msgGetInventoryListPtr, 0x1FA0);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_fSpinTime, 0x1FAC);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_bSpinning, 0x1FB0);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_bInventoryActive, 0x1FB1);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_iPendingTurns, 0x1FB4);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_fCircleRadius, 0x1FB8);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_pItemViewGroup, 0x1FBC);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_pItemViewCamera, 0x1FC0);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_mItemView, 0x1FC4);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_bInitItemView, 0x1FE8);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_fItemRotationTime, 0x1FEC);
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_lRotatingInventoryEntry, 0x1FF0);
    RE_VERIFY_SIZE(ZHM3InventoryMenu, 0x1FF8);
}
