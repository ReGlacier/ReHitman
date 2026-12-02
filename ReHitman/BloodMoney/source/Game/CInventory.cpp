#include <BloodMoney/Game/CInventory.h>

#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/UI/CUIAction.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniAssert.h>

#include <cstddef>
#include <string.h>

namespace Hitman
{
    namespace
    {
        // Group-giving searches do not prune stale entries, unlike the public lookup.
        bool HasTemplate(Glacier::REFTAB32& inventory, Glacier::ZItemTemplate* itemTemplate, bool ammoOnly)
        {
            Glacier::RefRun run;
            inventory.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = inventory.RunNxtRef(&run); run; ref = inventory.RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom && (ammoOnly ? geom->IsDerivedFrom<Glacier::ZItemAmmo>() : geom->IsDerivedFrom<Glacier::ZItem>()) &&
                    static_cast<Glacier::ZItem*>(geom)->GetItemTemplate() == itemTemplate)
                {
                    return true;
                }
            }
            return false;
        }
    }

    namespace cInventoryProperties
    {
        Glacier::RTP::ZDataProperty<Glacier::REFTAB32> TakeActions{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_TakeActions", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(CInventory, m_TakeActions)};

        Glacier::RTP::ZDataProperty<Glacier::REFTAB32> Inventory{
            .m_Node = {.m_Next = TakeActions, .m_Name = "m_Inventory", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(CInventory, m_Inventory)};

        Glacier::RTP::ZDataProperty<Glacier::REFTAB> StartInventory{
            .m_Node = {.m_Next = Inventory, .m_Name = "m_StartInventory", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CInventory, m_StartInventory)};

        Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> CUI{
            .m_Node = {.m_Next = StartInventory, .m_Name = "m_rCUI", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CInventory, m_rCUI))};
    }

    // PC class-info 0x9AEBC0, producers 0x743810/0x743830, factory 0x5C5E40
    // (via 0x5C6780); the common event factory allocates from ZEventBuffer.
    DEFINE_ROUT_CLASS(CInventory, ZGEOM, Inventory, 32, 1, 0x0080A7BC,
        cInventoryProperties::CUI, Glacier::ZEventBase);

    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgAddToInventorySelection, 0x009AEC78,
        Glacier::ZMessageResolver{"MSG_ADDTOINVENTORYSELECTION"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgRemoveFromInventorySelection, 0x009AEC84,
        Glacier::ZMessageResolver{"MSG_REMOVEFROMINVENTORYSELECTION"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgConnectCUI, 0x009AEC90,
        Glacier::ZMessageResolver{"MSG_CONNECTCUI"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgDisconnectCUI, 0x009AEC9C,
        Glacier::ZMessageResolver{"MSG_DISCONNECTCUI"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgInventorySetActiveLeft, 0x009AECA8,
        Glacier::ZMessageResolver{"MSG_INVENTORYSETACTIVELEFT"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgInventorySetActiveRight, 0x009AECB4,
        Glacier::ZMessageResolver{"MSG_INVENTORYSETACTIVERIGHT"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgGiveItem, 0x009AECC0,
        Glacier::ZMessageResolver{"MSG_GIVEITEM"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgAddItemToInventory, 0x009AECCC,
        Glacier::ZMessageResolver{"MSG_ADDITEMTOINVENTORY"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgRemoveItemFromInventory, 0x009AECD8,
        Glacier::ZMessageResolver{"MSG_REMOVEITEMFROMINVENTORY"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgRemoveWeaponsFromInventory, 0x009AECE4,
        Glacier::ZMessageResolver{"MSG_REMOVEWEAPONSFROMINVENTORY"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgRemoveAllFromInventory, 0x009AECF0,
        Glacier::ZMessageResolver{"MSG_REMOVEALLFROMINVENTORY"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgGetInventoryList, 0x009AECFC,
        Glacier::ZMessageResolver{"MSG_GETINVENTORYLIST"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgGetInventoryListPtr, 0x009AED08,
        Glacier::ZMessageResolver{"MSG_GETINVENTORYLISTPTR"});
    STATIC_CLASS_VAR_IMPL(CInventory, Glacier::ZMessageResolver, m_msgIsItemInInventory, 0x009AED14,
        Glacier::ZMessageResolver{"IsItemInInventory"});


    // PC 0x5C4F90
    CInventory::CInventory() : m_rCUI(0), m_StartInventory(1, 0)
    {
    }

    // PC 0x5C5EF0; slot 0x5C5EC0 is the scalar-deleting wrapper.
    CInventory::~CInventory() = default;

    // PC 0x5C5010
    const Glacier::RTP::ZPropertyInfo& CInventory::GetProperties() const
    {
        return Info;
    }

    // PC slot 13 -> 0x6EFF20 (return 1), not ZEventBase's project default (0).
    Glacier::ZEventBase::EEventPriority CInventory::GetEventPriority()
    {
        return PRIORITY_AboveNormal;
    }

    // PC slot 31 -> 0x463710.
    void CInventory::EditorCommand(Glacier::ZMSGID, Glacier::ZDATA)
    {
        ZASSERT(false);
    }

    // PC 0x5C5020
    Glacier::REFTAB32* CInventory::GetInventoryList() const
    {
        return const_cast<Glacier::REFTAB32*>(&m_Inventory);
    }

    // PC 0x5C5030
    void CInventory::GiveItem(const char* itemName)
    {
        const bool refsLocked = Glacier::g_pSysInterface->m_bRefsLocked;
        Glacier::g_pSysInterface->UnlockRefs();
        const char* groups[] = {"WeaponsGroup", "ItemsGroup", "EquipmentsGroup"};
        for (const char* groupName : groups)
        {
            int groupRef = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal(groupName, &groupRef);
            auto* group = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(groupRef));
            if (!group)
                continue;

            GiveItemInGroup(group, itemName);
            Glacier::RefRun run;
            m_Inventory.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = m_Inventory.RunNxtRef(&run); run; ref = m_Inventory.RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom && geom->IsDerivedFrom<Glacier::ZItemAmmo>())
                {
                    const char* name = geom->Name();
                    const bool throwable = _stricmp(name, "Molotov") == 0 || _stricmp(name, "FragGrenade") == 0;
                    static_cast<Glacier::ZItemAmmo*>(geom)->SetNrProjectiles(throwable ? 6 : 200);
                }
            }
        }
        if (refsLocked)
            Glacier::g_pSysInterface->LockRefs();
    }

    // PC 0x5C5F60
    bool CInventory::GiveItemInGroup(Glacier::ZGROUP* group, const char* itemName)
    {
        for (auto* child = group->FirstChild(); Glacier::ForGroupsCheck(child); child = child->Next())
        {
            auto* geom = child->GetGeom();
            if (geom->IsDerivedFrom<Glacier::ZItemTemplate>())
            {
                auto* itemTemplate = static_cast<Glacier::ZItemTemplate*>(geom);
                if (_stricmp(itemTemplate->Name(), itemName) != 0)
                    continue;
                if (!HasTemplate(m_Inventory, itemTemplate, false))
                    AddItem(itemTemplate->GetRef());
                if (itemTemplate->IsDerivedFrom<Glacier::ZItemTemplateWeapon>())
                {
                    auto* ammo = static_cast<Glacier::ZItemTemplateWeapon*>(itemTemplate)->GetAmmoTemplate(0);
                    if (!HasTemplate(m_Inventory, ammo, true))
                        AddItem(ammo->GetRef());
                }
                return true;
            }
            if (geom->IsDerivedFrom<Glacier::ZGROUP>())
                GiveItemInGroup(static_cast<Glacier::ZGROUP*>(geom), itemName);
        }
        return false;
    }

    // PC 0x5C61C0
    void CInventory::GiveAllItemsInGroup(Glacier::ZGROUP* group)
    {
        for (auto* child = group->FirstChild(); Glacier::ForGroupsCheck(child); child = child->Next())
        {
            auto* geom = child->GetGeom();
            if (geom->IsDerivedFrom<Glacier::ZItemTemplate>())
            {
                auto* itemTemplate = static_cast<Glacier::ZItemTemplate*>(geom);
                if (!HasTemplate(m_Inventory, itemTemplate, false))
                    AddItem(itemTemplate->GetRef());
                if (itemTemplate->IsDerivedFrom<Glacier::ZItemTemplateWeapon>())
                {
                    auto* ammo = static_cast<Glacier::ZItemTemplateWeapon*>(itemTemplate)->GetAmmoTemplate(0);
                    if (!HasTemplate(m_Inventory, ammo, true))
                        AddItem(ammo->GetRef());
                }
            }
            else if (geom->IsDerivedFrom<Glacier::ZGROUP>())
            {
                GiveAllItemsInGroup(static_cast<Glacier::ZGROUP*>(geom));
            }
        }
    }

    // PC 0x5C51E0
    void CInventory::GiveAllItems()
    {
        const bool refsLocked = Glacier::g_pSysInterface->m_bRefsLocked;
        Glacier::g_pSysInterface->UnlockRefs();
        const char* groups[] = {"ItemsGroup", "WeaponsGroup"};
        for (const char* groupName : groups)
        {
            int groupRef = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal(groupName, &groupRef);
            auto* group = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(groupRef));
            if (!group)
                continue;

            GiveAllItemsInGroup(group);
            Glacier::RefRun run;
            m_Inventory.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = m_Inventory.RunNxtRef(&run); run; ref = m_Inventory.RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom && geom->IsDerivedFrom<Glacier::ZItemAmmo>())
                    static_cast<Glacier::ZItemAmmo*>(geom)->SetNrProjectiles(999);
            }
        }
        if (refsLocked)
            Glacier::g_pSysInterface->LockRefs();
    }

    // PC 0x5C5320
    Glacier::ZREF CInventory::GetItemFromItemTemplate(Glacier::ZItemTemplate* itemTemplate, bool compareNames)
    {
        Glacier::RefRun run;
        m_Inventory.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Inventory.RunNxtRef(&run); run; ref = m_Inventory.RunNxtRef(&run))
        {
            auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(ref));
            auto* candidate = item ? item->GetItemTemplate() : nullptr;
            if (!candidate)
            {
                m_Inventory.RunDelRef(&run);
                continue;
            }
            if (candidate == itemTemplate || (compareNames && _stricmp(candidate->Name(), itemTemplate->Name()) == 0))
                return ref;
        }
        return 0;
    }

    // PC 0x5C5400
    Glacier::ZItem* CInventory::AddItem(Glacier::ZREF itemRef)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(itemRef);
        if (!geom || (!geom->IsDerivedFrom<Glacier::ZItem>() && !geom->IsDerivedFrom<Glacier::ZItemTemplate>()))
            return nullptr;

        Glacier::ZItem* item = nullptr;
        Glacier::ZItemTemplate* itemTemplate;
        if (geom->IsDerivedFrom<Glacier::ZItem>())
        {
            item = static_cast<Glacier::ZItem*>(geom);
            itemTemplate = item->GetItemTemplate();
            if (!itemTemplate)
                return nullptr;
            item->SetItemOwner(GetGeom()->GetRef(), GetGeom()->BaseGeom()->ParentGroup(), false, true);
        }
        else
        {
            itemTemplate = static_cast<Glacier::ZItemTemplate*>(geom);
        }

        if (GetGeom()->IsDerivedFrom<Glacier::ZPlayer>() && _stricmp(itemTemplate->Name(), "KevlarVest") == 0)
        {
            const auto message = Glacier::g_pEngineData->RegisterZMsg("MSG_SETARMORPOINTS", 0, __FILE__, __LINE__);
            GetGeom()->SendCommand(message, reinterpret_cast<void*>(50u), nullptr);
            int armorRef = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal("rArmorDisplay", &armorRef);
            if (auto* armor = Glacier::ZGEOM::RefToPtr(armorRef))
                armor->Hide(false);
            if (item)
                item->Delete();
            return nullptr;
        }

        if (geom->IsDerivedFrom<Glacier::ZItemTemplate>())
        {
            item = itemTemplate->CreateItem(Glacier::g_pEngineData->m_pRoot, Glacier::ZItemTemplate::kItemGroupId, false, false);
            itemRef = item->GetRef();
            item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(itemRef));
            item->SetState(Glacier::IS_HIDE, nullptr);
            if (itemTemplate->IsDerivedFrom<Glacier::ZItemTemplateAmmo>())
            {
                static_cast<Glacier::ZItemAmmo*>(item)->AddNrProjectiles(
                    static_cast<Glacier::ZItemTemplateAmmo*>(itemTemplate)->GetDefaultProjectilesPerMagazine());
            }
            else
            {
                item->SetItemOwner(GetGeom()->GetRef(), GetGeom()->BaseGeom()->ParentGroup(), false, true);
            }
        }

        if (item->IsDerivedFrom<Glacier::ZItemAmmo>())
        {
            auto* existing = static_cast<Glacier::ZItemAmmo*>(Glacier::ZGEOM::RefToPtr(
                GetItemFromItemTemplate(item->GetItemTemplate(), false)));
            if (existing)
            {
                existing->AddNrProjectiles(static_cast<Glacier::ZItemAmmo*>(item)->GetNrProjectiles());
                item->Delete();
                return existing;
            }
            m_Inventory.Add(itemRef);
            item->SetItemOwner(GetGeom()->GetRef(), nullptr, false, true);
            return item;
        }

        m_Inventory.Add(itemRef);
        if (m_rCUI)
        {
            Glacier::ZGEOM::RefToPtr(m_rCUI)->SendCommand(
                m_msgAddToInventorySelection, reinterpret_cast<void*>(itemRef), nullptr);
        }
        return item;
    }

    // PC 0x5C5780
    void CInventory::RemoveItem(Glacier::ZREF itemRef)
    {
        if (!Glacier::ZGEOM::RefToPtr(itemRef) || !m_Inventory.Exists(itemRef))
            return;
        m_Inventory.Remove(itemRef);
        if (m_rCUI)
        {
            Glacier::ZGEOM::RefToPtr(m_rCUI)->SendCommand(m_msgRemoveFromInventorySelection,
                reinterpret_cast<void*>(static_cast<uint32_t>(static_cast<uint16_t>(itemRef))), nullptr);
        }
        Glacier::RefRun run;
        m_TakeActions.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_TakeActions.RunNxtRef(&run); run; ref = m_TakeActions.RunNxtRef(&run))
        {
            auto* action = static_cast<Glacier::ZAction*>(Glacier::ZEventBase::RefToPtr(ref));
            if (!action)
            {
                m_TakeActions.RunDelRef(&run);
            }
            else if (action->UserData == itemRef)
            {
                action->SafeDelete();
                m_TakeActions.RunDelRef(&run);
            }
        }
    }

    // PC 0x5C5880
    void CInventory::CreateTakeActions()
    {
        int priority = 100;
        Glacier::RefRun run;
        m_Inventory.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Inventory.RunNxtRef(&run); run; ref = m_Inventory.RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (!geom || !geom->IsDerivedFrom<Glacier::ZItem>())
                continue;
            bool pickable = true;
            if (geom->IsDerivedFrom<ZHM3Item>())
                pickable = !static_cast<ZHM3Item*>(geom)->m_bForceUnpickable;
            else if (geom->IsDerivedFrom<ZHM3ItemContainer>())
                pickable = !static_cast<ZHM3ItemContainer*>(geom)->m_bForceUnpickable;
            auto* itemTemplate = static_cast<Glacier::ZItem*>(geom)->GetItemTemplate();
            if (itemTemplate->GetItemHands() == Glacier::IH_NONE || !pickable)
                continue;

            char text[128];
            auto* resources = Glacier::g_pEngineData->m_pLocaleResources;
            const char* format = resources->GetResourceText("AllLevels/Actions", "Pickup");
            const char* itemName = resources->GetResourceText("Items/ShortNames", itemTemplate->Name());
            Glacier::g_pSysInterface->BeforeFormat()->SPrintF(text, format, itemName);
            const auto actionRef = AddCUIAction(GetGeom(), text, text, 0, 0, 0, priority, 0);
            priority -= 10;
            auto* action = static_cast<Glacier::ZAction*>(Glacier::ZEventBase::RefToPtr(actionRef));
            if (action)
            {
                action->UserData = geom->GetRef();
                m_TakeActions.Add(actionRef);
            }
        }
    }

    // PC 0x5C5A70
    void CInventory::RemoveTakeActions()
    {
        Glacier::RefRun run;
        m_TakeActions.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_TakeActions.RunNxtRef(&run); run; ref = m_TakeActions.RunNxtRef(&run))
        {
            auto* action = static_cast<Glacier::ZAction*>(Glacier::ZEventBase::RefToPtr(ref));
            if (!action || !action->UserData)
                continue;
            auto* geom = Glacier::ZGEOM::RefToPtr(action->UserData);
            if (geom && geom->IsDerivedFrom<Glacier::ZItem>())
            {
                RemoveCUIAction(GetGeom(), action->m_szOriginalString.c_str());
                static_cast<Glacier::ZItem*>(geom)->SetItemOwner(GetGeom()->GetRef(), nullptr, true, true);
            }
        }
        m_TakeActions.Clear();
    }

    // PC 0x5C5B70
    void CInventory::RemoveWeapons()
    {
        while (m_Inventory.Count())
        {
            Glacier::RefRun run;
            m_Inventory.RunInitNxtRef(&run);
            Glacier::ZREF ref = m_Inventory.RunNxtRef(&run);
            for (; run; ref = m_Inventory.RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom && geom->IsDerivedFrom<Glacier::ZItemWeapon>())
                    break;
            }
            if (!run)
                return;
            RemoveItem(ref);
        }
    }

    // PC 0x5C5C00
    void CInventory::RemoveAll()
    {
        while (m_Inventory.Count())
        {
            const auto ref = m_Inventory.GetRefNr(0);
            auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(ref));
            if (item)
            {
                RemoveItem(ref);
                item->Delete();
            }
        }
    }

    // PC 0x5C5C60
    void CInventory::TransferInventoryTo(Glacier::ZGEOM* target)
    {
        auto* inventory = target->FindEvent("Inventory");
        if (!inventory)
            inventory = target->AddEvent("ZGEOM_Inventory");
        if (!inventory)
            return;
        while (m_Inventory.Count())
        {
            Glacier::RefRun run;
            m_Inventory.RunInitNxtRef(&run);
            Glacier::ZREF ref = m_Inventory.RunNxtRef(&run);
            for (; run; ref = m_Inventory.RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom && geom->IsDerivedFrom<Glacier::ZItem>())
                    break;
                m_Inventory.RunDelRef(&run);
            }
            if (ref)
            {
                RemoveItem(ref);
                auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(ref));
                item->SetItemOwner(target->GetRef(), nullptr, true, true);
            }
        }
    }

    // PC 0x5C4F20
    void CInventory::IsItemInInventory(Glacier::ZREF itemRef, bool* result) const
    {
        Glacier::RefRun run;
        m_Inventory.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Inventory.RunNxtRef(&run); run; ref = m_Inventory.RunNxtRef(&run))
        {
            if (ref == itemRef)
            {
                *result = true;
                return;
            }
        }
        *result = false;
    }

    // PC 0x5C5DA0
    Glacier::ZREF CInventory::IsItemTypeInInventory(const char* itemName) const
    {
        Glacier::RefRun run;
        m_Inventory.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Inventory.RunNxtRef(&run); run; ref = m_Inventory.RunNxtRef(&run))
        {
            auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(ref));
            if (_stricmp(item->GetItemTemplate()->Name(), itemName) == 0)
                return ref;
        }
        return 0;
    }

    // PC 0x5C63E0
    void CInventory::AddListToInventory(Glacier::REFTAB* items)
    {
        if (!items || !items->Count())
            return;
        Glacier::RefRun run;
        items->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = items->RunNxtRef(&run); run; ref = items->RunNxtRef(&run))
        {
            auto* item = AddItem(ref);
            if (!item)
                continue;
            if ((item->BaseGeom()->Control() & 0x400u) == 0)
            {
                item->DoInit();
                item->SetItemOwner(GetGeom()->GetRef(), nullptr, false, true);
                item->SetState(Glacier::IS_HIDE, nullptr);
            }
            auto* itemTemplate = item->GetItemTemplate();
            if (itemTemplate && itemTemplate->GetItemHands() == Glacier::IH_TWOHANDED)
                static_cast<Glacier::ZLNKWHANDS*>(GetGeom())->ForceLHandItem(item, false);
        }
    }

    // PC 0x5C6790
    void CInventory::PostInit()
    {
        if (m_StartInventory.Count())
        {
            if (!Glacier::g_pEngineData->m_LoadingGame)
                AddListToInventory(&m_StartInventory);
            m_StartInventory.Clear();
        }
    }

    // PC 0x5C64E0
    int CInventory::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        switch (command)
        {
        case 0x807:
            GiveAllItems();
            return 0;
        case 0x865:
        case 0x867:
            CreateTakeActions();
            return 0;
        case 0x866:
            RemoveTakeActions();
            return 0;
        default:
            break;
        }

        if (m_msgInventorySetActiveLeft == command || m_msgInventorySetActiveRight == command)
        {
            if (auto* cui = Glacier::ZGEOM::RefToPtr(m_rCUI))
                cui->SendCommand(command, data, nullptr);
        }
        else if (m_msgConnectCUI == command)
        {
            m_rCUI = reinterpret_cast<uint32_t>(data);
        }
        else if (m_msgDisconnectCUI == command)
        {
            m_rCUI = 0;
        }
        else if (m_msgAddItemToInventory == command)
        {
            AddItem(reinterpret_cast<uint32_t>(data));
        }
        else if (m_msgRemoveItemFromInventory == command)
        {
            RemoveItem(reinterpret_cast<uint32_t>(data));
        }
        else if (m_msgGetInventoryList == command)
        {
            if (auto* destination = static_cast<Glacier::REFTAB*>(data))
            {
                Glacier::RefRun run;
                m_Inventory.RunInitNxtRef(&run);
                for (Glacier::ZREF ref = m_Inventory.RunNxtRef(&run); run; ref = m_Inventory.RunNxtRef(&run))
                    destination->Add(ref);
            }
        }

        else if (m_msgGetInventoryListPtr == command)
        {
            *static_cast<Glacier::REFTAB32**>(data) = &m_Inventory;
        }
        else if (m_msgGiveItem == command)
        {
            GiveItem(static_cast<const char*>(data));
        }
        else if (m_msgRemoveWeaponsFromInventory == command)
        {
            RemoveWeapons();
        }
        if (m_msgRemoveAllFromInventory == command)
            RemoveAll();
        if (m_msgIsItemInInventory == command)
        {
            // PC 0x5C66F1: ZREF at +0 and the output byte at +4.
            struct Query
            {
                Glacier::ZREF itemRef;
                bool result;
            };
            static_assert(offsetof(Query, result) == 4);
            auto* query = static_cast<Query*>(data);
            IsItemInInventory(query->itemRef, &query->result);
        }
        return 0;
    }
}
