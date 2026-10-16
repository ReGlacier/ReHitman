#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Hitman
{
    class CInventory : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        static constexpr const char* Name = "Inventory";
        DECLARE_ROUT_CLASS(CInventory, ZGEOM, Inventory, 32, 1);

        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgAddToInventorySelection);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgRemoveFromInventorySelection);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgConnectCUI);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgDisconnectCUI);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgInventorySetActiveLeft);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgInventorySetActiveRight);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgGiveItem);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgAddItemToInventory);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgRemoveItemFromInventory);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgRemoveWeaponsFromInventory);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgRemoveAllFromInventory);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgGetInventoryList);
        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgGetInventoryListPtr);

        STATIC_CLASS_VAR(CInventory, Glacier::ZMessageResolver, m_msgIsItemInInventory);

        CInventory();
        ~CInventory() override;

        // PC inherited slots 12, 13, 16, 28 and 31; no additional vtable entries.
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void PostInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void EditorCommand(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        // PC slots 36..43, in binary order.
        virtual void GiveItem(const char* itemName);
        virtual bool GiveItemInGroup(Glacier::ZGROUP* group, const char* itemName);
        virtual void GiveAllItemsInGroup(Glacier::ZGROUP* group);
        virtual void GiveAllItems();
        virtual void CreateTakeActions();
        virtual Glacier::ZREF GetItemFromItemTemplate(Glacier::ZItemTemplate* itemTemplate, bool compareNames);
        virtual Glacier::REFTAB32* GetInventoryList() const;
        virtual void TransferInventoryTo(Glacier::ZGEOM* target);

        Glacier::ZItem* AddItem(Glacier::ZREF itemRef);
        void RemoveItem(Glacier::ZREF itemRef);
        void AddListToInventory(Glacier::REFTAB* items);
        void RemoveTakeActions();
        void RemoveWeapons();
        void RemoveAll();
        void IsItemInInventory(Glacier::ZREF itemRef, bool* result) const;
        Glacier::ZREF IsItemTypeInInventory(const char* itemName) const;

        Glacier::ZREF m_rCUI;
        Glacier::REFTAB m_StartInventory;
        Glacier::REFTAB32 m_Inventory;
        Glacier::REFTAB32 m_TakeActions;
    };

    RE_VERIFY_SIZE(CInventory, 0x1A8);
    RE_VERIFY_OFFSET(CInventory, m_rCUI, 0x30);
    RE_VERIFY_OFFSET(CInventory, m_StartInventory, 0x34);
    RE_VERIFY_OFFSET(CInventory, m_Inventory, 0x50);
    RE_VERIFY_OFFSET(CInventory, m_TakeActions, 0xFC);
}
