#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>

namespace Hitman
{
    class ZHM3InventoryMenu : public Glacier::ZNavigator
    {
    public:
        //vftable (no changes)
        //api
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
        int m_field98;
        int m_field9C;
        int m_field100;
        uint8_t m_UnreversedA4[0xF0];
                EHM3ItemType m_eLastItemType; // PC ctor 0x6829B0 and OSD 0x6621C0: +0x194
                uint8_t m_Unreversed198[0x1E60];
    };
    RE_VERIFY_OFFSET(ZHM3InventoryMenu, m_eLastItemType, 0x194);
    RE_VERIFY_SIZE(ZHM3InventoryMenu, 0x1FF8);
}
