#include <BloodMoney/Debug/InventoryCommands.h>

#include <BloodMoney/Game/CInventory.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/System/ZSysInterface.h>

#include <cstdio>
#include <cstring>

namespace Hitman
{
    namespace
    {
        using namespace Glacier;

        // RefToPtr asserts for base-only slots and unchecked direct-offset references.
        ZGEOM* Resolve(ZREF ref)
        {
            auto* buffer = ZGeomBuffer::m_Instance;
            if (!ref || !buffer || !buffer->m_BaseGeomMemoryManager)
                return nullptr;
            auto* memory = buffer->m_BaseGeomMemoryManager;
            if (!memory->GetCapacity())
                return nullptr;
            if (ref & 0x40000000u)
            {
                const uint32_t offset = ref & 0x3FFFFFFFu;
                if (offset % sizeof(ZBaseGeom) || offset / sizeof(ZBaseGeom) >= memory->GetCapacity())
                    return nullptr;
            }
            auto* base = buffer->GeomRefToBasePtr(ref);
            return base && memory->IsAllocated(base) ? base->GetGeom() : nullptr;
        }

        CInventory* Inventory()
        {
            if (!g_pSysInterface || !g_pEngineData || !g_pGameData ||
                !g_pEngineData->m_pScene || !g_pEngineData->m_pRoot ||
                !g_pEngineData->m_pGeomBuffer ||
                g_pEngineData->m_pGeomBuffer != ZGeomBuffer::m_Instance)
                return nullptr;
            auto* player = g_pGameData->GetPlayer(0);
            if (!player || !player->BaseGeom() || Resolve(player->GetRef()) != player)
                return nullptr;
            auto* event = player->FindEvent(CInventory::Name);
            if (!event || event->m_pBaseGeom != player || &event->GetProperties() != &CInventory::Info)
                return nullptr;
            return static_cast<CInventory*>(event);
        }

        class UnlockedRefs
        {
        public:
            UnlockedRefs() : m_Interface(g_pSysInterface), m_WasLocked(m_Interface->m_bRefsLocked)
            {
                m_Interface->UnlockRefs();
            }
            ~UnlockedRefs()
            {
                if (m_WasLocked)
                    m_Interface->LockRefs();
                else
                    m_Interface->UnlockRefs();
            }
        private:
            ZSysInterface* m_Interface;
            bool m_WasLocked;
        };

        void Snapshot(const REFTAB& source, REFTAB& destination)
        {
            RefRun run;
            source.RunInitNxtRef(&run);
            for (ZREF ref = source.RunNxtRef(&run); run; ref = source.RunNxtRef(&run))
                destination.Add(ref);
        }

        ZItem* FindTemplate(CInventory& inventory, ZREF templateRef, ZREF excludedItem = 0)
        {
            auto* target = geom_cast<ZItemTemplate>(Resolve(templateRef));
            if (!target)
                return nullptr;
            REFTAB refs(16, 0);
            Snapshot(inventory.m_Inventory, refs);
            for (int i = 0; i < refs.Count(); ++i)
            {
                auto* item = geom_cast<ZItem>(Resolve(refs.GetRefNr(i)));
                if (item && (!excludedItem || item != Resolve(excludedItem)) && Resolve(item->m_rItemTemplate) == target)
                    return item;
            }
            return nullptr;
        }

        bool Contains(const char* name, const char* substring)
        {
            const size_t length = std::strlen(substring);
            for (; *name; ++name)
                if (_strnicmp(name, substring, length) == 0)
                    return true;
            return length == 0;
        }

        void Collect(ZGROUP* group, const char* substring, bool all, REFTAB& templates, REFTAB& visited)
        {
            if (!group)
                return;
            REFTAB groups(16, 0);
            groups.Add(group->GetRef());
            for (int i = 0; i < groups.Count(); ++i)
            {
                const ZREF ref = groups.GetRefNr(i);
                if (visited.Exists(ref))
                    continue;
                visited.Add(ref);
                auto* current = geom_cast<ZGROUP>(Resolve(ref));
                if (!current)
                    continue;
                REFTAB children(16, 0);
                for (auto* child = current->FirstChild(); child; child = child->Next())
                {
                    // Bound malformed sibling cycles without retaining pointers across item creation.
                    const ZREF childRef = child->GetRef();
                    if (children.Exists(childRef))
                        break;
                    children.Add(childRef);
                    auto* geom = Resolve(childRef);
                    auto* itemTemplate = geom_cast<ZItemTemplate>(geom);
                    if (itemTemplate && (all || Contains(itemTemplate->Name(), substring)))
                    {
                        templates.AddUnique(childRef);
                        if (all)
                        {
                            if (auto* weapon = geom_cast<ZItemTemplateWeapon>(geom))
                            {
                                // GetAmmoTemplate(0) uses an unchecked ref cast; validate its source first.
                                if (weapon->m_AmmoTemplate.Count())
                                {
                                    const ZREF ammoRef = weapon->m_AmmoTemplate.GetRefNr(0);
                                    if (geom_cast<ZItemTemplateAmmo>(Resolve(ammoRef)))
                                        templates.AddUnique(ammoRef);
                                }
                            }
                        }
                    }
                    // Give's PS2 RecurGetNext also descends templates; GiveAll's inventory walk does not.
                    if (geom_cast<ZGROUP>(geom) && (!all || !itemTemplate))
                        groups.Add(childRef);
                }
            }
        }

        void CollectScene(const char* const* names, uint32_t count, const char* substring,
            bool all, REFTAB& templates)
        {
            auto* sceneCom = g_pEngineData->GetSceneCom();
            if (!sceneCom)
                return;
            REFTAB visited(16, 0);
            for (uint32_t i = 0; i < count; ++i)
            {
                int ref = 0;
                sceneCom->GetVal(names[i], &ref);
                Collect(geom_cast<ZGROUP>(Resolve(ref)), substring, all, templates, visited);
            }
        }

        ZREF LiveItemRef(const ZItem* result)
        {
            if (!result || !ZGeomBuffer::m_Instance)
                return 0;
            auto* memory = ZGeomBuffer::m_Instance->m_BaseGeomMemoryManager;
            if (!memory)
                return 0;
            for (auto it = memory->Begin(); it != memory->End(); ++it)
            {
                auto* base = *it;
                // Compare addresses only: creation may have deleted its returned object.
                if (base->GetGeom() == result && geom_cast<ZItem>(base->GetGeom()))
                    return ZGeomBuffer::m_Instance->GeomPtrToRef(base);
            }
            return 0;
        }

        class PendingItem
        {
        public:
            PendingItem(CInventory& inventory, ZREF item, ZREF itemTemplate)
                : m_Inventory(&inventory), m_InventoryRef(inventory.m_Ref),
                  m_OwnerRef(inventory.m_pBaseGeom->GetRef()), m_ItemRef(item),
                  m_TemplateRef(itemTemplate), m_Buffer(ZGeomBuffer::m_Instance),
                  m_Events(ZEventBuffer::m_Instance), m_Engine(g_pEngineData), m_Game(g_pGameData)
            {
            }

            ~PendingItem()
            {
                if (m_Committed || !SameContext())
                    return;
                auto* item = Item();
                // A callback that repurposed the inserted object has taken responsibility for it.
                if (item && !OriginalTemplate(*item) &&
                    (!item->m_rItemOwner || TargetOwner(item->m_rItemOwner)))
                    return;
                // Undo only the membership this command inserted, even if the active target changed.
                if (m_Inserted)
                {
                    if (auto* inventory = OriginalInventory())
                        inventory->m_Inventory.RemoveIfExists(m_ItemRef);
                    m_Inserted = false;
                }
                if (!item || Listed() || !OriginalTemplate(*item))
                    return;
                if (item->m_rItemOwner && (!m_AssignedOwner || !TargetOwner(item->m_rItemOwner)))
                    return;
                item->Delete();
            }

            ZItem* Item() const
            {
                return SameContext() ? geom_cast<ZItem>(Resolve(m_ItemRef)) : nullptr;
            }

            bool TargetReady() const
            {
                if (!SameContext())
                    return false;
                auto* inventory = Inventory();
                return inventory && inventory == m_Inventory && inventory->m_Ref == m_InventoryRef &&
                    inventory->m_pBaseGeom == Resolve(m_OwnerRef) &&
                    geom_cast<ZItemTemplate>(Resolve(m_TemplateRef));
            }

            bool Ready(bool owned = false) const
            {
                auto* item = Item();
                if (!item || !TargetReady() || Resolve(item->m_rItemTemplate) != Resolve(m_TemplateRef) || Listed() ||
                    (m_Inserted && !m_Inventory->m_Inventory.Exists(m_ItemRef)))
                    return false;
                return owned ? item->m_rItemOwner && TargetOwner(item->m_rItemOwner) : item->m_rItemOwner == 0;
            }

            void AssignOwner(ZGROUP* group)
            {
                m_AssignedOwner = true;
                Item()->SetItemOwner(m_OwnerRef, group, false, true);
            }

            void Insert()
            {
                m_Inventory->m_Inventory.Add(m_ItemRef);
                m_Inserted = true;
            }

            void SetItem(ZREF ref) { m_ItemRef = ref; }
            void Commit() { m_Committed = true; }

        private:
            bool SameContext() const
            {
                return g_pSysInterface && g_pEngineData == m_Engine && g_pGameData == m_Game &&
                    ZGeomBuffer::m_Instance == m_Buffer && ZEventBuffer::m_Instance == m_Events;
            }

            CInventory* OriginalInventory() const
            {
                if (!m_Events || !m_Events->m_EventRefs || !m_Events->m_EventRefs->GetCapacity())
                    return nullptr;
                return m_Events->ConvEventRefToPtr(m_InventoryRef) == m_Inventory ? m_Inventory : nullptr;
            }

            bool TargetOwner(ZREF owner) const
            {
                return owner == m_OwnerRef || (Resolve(m_OwnerRef) && Resolve(owner) == Resolve(m_OwnerRef));
            }

            bool OriginalTemplate(const ZItem& item) const
            {
                // A missing original template still permits cleanup; a repurposed item does not.
                return item.m_rItemTemplate == m_TemplateRef ||
                    (Resolve(m_TemplateRef) && Resolve(item.m_rItemTemplate) == Resolve(m_TemplateRef));
            }

            bool Listed() const
            {
                if (!m_Events || !m_Events->m_EventRefs)
                    return true; // Cannot prove exclusive command ownership.
                auto* refs = m_Events->m_EventRefs;
                bool skippedInsertion = false;
                for (auto it = refs->Begin(); it != refs->End(); ++it)
                {
                    auto* event = **it;
                    if (!event || &event->GetProperties() != &CInventory::Info)
                        continue;
                    auto* inventory = static_cast<CInventory*>(event);
                    RefRun run;
                    inventory->m_Inventory.RunInitNxtRef(&run);
                    for (ZREF ref = inventory->m_Inventory.RunNxtRef(&run); run;
                        ref = inventory->m_Inventory.RunNxtRef(&run))
                    {
                        if (m_Inserted && !skippedInsertion && inventory == m_Inventory &&
                            event->m_Ref == m_InventoryRef && ref == m_ItemRef)
                        {
                            skippedInsertion = true;
                            continue;
                        }
                        if (Resolve(ref) == Resolve(m_ItemRef))
                            return true;
                    }
                }
                return false;
            }

            CInventory* m_Inventory;
            ZREF m_InventoryRef;
            ZREF m_OwnerRef;
            ZREF m_ItemRef;
            ZREF m_TemplateRef;
            ZGeomBuffer* m_Buffer;
            ZEventBuffer* m_Events;
            ZEngineDataBase* m_Engine;
            ZGameData* m_Game;
            bool m_AssignedOwner = false;
            bool m_Inserted = false;
            bool m_Committed = false;
        };

        // Guarded PC CInventory::AddItem (0x5C5400) template path. Never admit world instances.
        // False means native constructor-table admission failed: stop the debug batch only.
        bool GiveTemplate(CInventory& inventory, ZREF ref)
        {
            auto* itemTemplate = geom_cast<ZItemTemplate>(Resolve(ref));
            if (!itemTemplate || FindTemplate(inventory, ref))
                return true;
            if (_stricmp(itemTemplate->Name(), "KevlarVest") == 0)
            {
                // Preserve the inventory API's armor special case, which does not create an item.
                inventory.AddItem(ref);
                return true;
            }
            // Capture the target before callbacks can replace/delete it.
            PendingItem pending(inventory, 0, ref);
            if (ZGeomBuffer::m_Instance->GeomCreationLocked())
                return true;
            const uint32_t classId = itemTemplate->GetItemClassId();
            if (!pending.TargetReady())
                return true;
            const auto* classInfo = g_pEngineData->GetGeomClassInfo(classId);
            if (!classInfo || (classInfo->GetClassId() & ZItem::m_Mask) != ZItem::m_Id)
                return true;
            itemTemplate = geom_cast<ZItemTemplate>(Resolve(ref));
            if (!ZItem::CanAllocateItemTables())
            {
                printf("Give/GiveAll stopped before '%s': cannot admit four native item table allocations; "
                    "previously added items retained. Initialization/callback storage is not reserved.\n",
                    itemTemplate->Name());
                return false;
            }
            printf("Adding item %s\n", itemTemplate->Name());
            auto* result = itemTemplate->CreateItem(g_pEngineData->m_pRoot, ZItemTemplate::kItemGroupId, false, false);
            const ZREF itemRef = LiveItemRef(result);
            pending.SetItem(itemRef);
            if (!pending.Ready() || FindTemplate(inventory, ref))
                return true;
            pending.Item()->SetState(IS_HIDE, nullptr);
            if (!pending.Ready())
                return true;
            if (auto* ammoTemplate = geom_cast<ZItemTemplateAmmo>(Resolve(ref)))
            {
                const int projectiles = ammoTemplate->GetDefaultProjectilesPerMagazine();
                if (!pending.Ready())
                    return true;
                auto* ammo = geom_cast<ZItemAmmo>(pending.Item());
                if (!ammo)
                    return true;
                ammo->AddNrProjectiles(projectiles);
                if (!pending.Ready())
                    return true;
            }
            const bool ammo = geom_cast<ZItemAmmo>(pending.Item()) != nullptr;
            if (!ammo)
            {
                pending.AssignOwner(inventory.m_pBaseGeom->BaseGeom()->ParentGroup());
                if (!pending.Ready(true))
                    return true;
            }
            // No callback-bearing operation between this duplicate check and insertion.
            if (FindTemplate(inventory, ref))
                return true;
            pending.Insert();
            if (ammo)
            {
                pending.AssignOwner(nullptr);
                if (!pending.Ready(true) || FindTemplate(inventory, ref, itemRef))
                    return true;
            }
            pending.Commit();
            if (!ammo)
                if (auto* cui = Resolve(inventory.m_rCUI))
                {
                    const ZMSGID message = g_pEngineData->RegisterZMsg("MSG_ADDTOINVENTORYSELECTION", 0, __FILE__, __LINE__);
                    cui->SendCommand(message, reinterpret_cast<void*>(static_cast<uintptr_t>(itemRef)), nullptr);
                }
            return true;
        }

        bool GiveSnapshot(CInventory* inventory, REFTAB& templates)
        {
            const ZREF inventoryRef = inventory->m_Ref;
            for (int i = 0; i < templates.Count(); ++i)
            {
                auto* current = Inventory();
                if (current != inventory || current->m_Ref != inventoryRef)
                    break;
                if (!GiveTemplate(*inventory, templates.GetRefNr(i)))
                    return false;
            }
            return true;
        }

        void Usage()
        {
            printf("Usage: Give [substring]\n");
            printf("Example: 'Give Eagle' Gives a desert eagle to the hero\n");
        }
    }

    // PS2 0x2AB880; no new fields or virtual slots, inherited empty tab completion.
    CGiveCommand::CGiveCommand(const char* name, const char* description)
        : ZDebugCommand(name, description)
    {
    }

    // PS2 0x2AB068.
    void CGiveCommand::GiveItem(Glacier::ZItemTemplate* itemTemplate) const
    {
        auto* inventory = Inventory();
        if (!inventory || !itemTemplate || !itemTemplate->BaseGeom())
            return;
        UnlockedRefs unlock;
        GiveTemplate(*inventory, itemTemplate->GetRef());
    }

    // PS2 0x2AB384.
    uint32_t CGiveCommand::GiveItemsInGroup(Glacier::ZGROUP* group, const char* substring) const
    {
        auto* inventory = Inventory();
        if (!inventory || !group || !substring)
            return 0;
        UnlockedRefs unlock;
        REFTAB templates(16, 0), visited(16, 0);
        Collect(group, substring, false, templates, visited);
        GiveSnapshot(inventory, templates);
        return static_cast<uint32_t>(templates.Count());
    }

    // PS2 0x2AB480. argc includes the command; the original's argv[1] read was unchecked.
    void CGiveCommand::Execute(uint32_t argc, const char** argv)
    {
        if (argc < 2 || !argv || !argv[1])
        {
            Usage();
            return;
        }
        auto* inventory = Inventory();
        if (!inventory)
            return;
        UnlockedRefs unlock;
        const char* groups[] = {"WeaponsGroup", "ItemsGroup", "EquipmentsGroup", "ContainersGroup"};
        REFTAB templates(16, 0);
        CollectScene(groups, 4, argv[1], false, templates);
        GiveSnapshot(inventory, templates);
        if (!templates.Count())
        {
            printf("No matching items found\n");
            Usage();
        }
    }

    // PS2 0x73FDF8.
    CGiveAllCommand::CGiveAllCommand(const char* name, const char* description)
        : ZDebugCommand(name, description)
    {
    }

    // PS2 0x740194 dispatches 0x807 to CInventory::GiveAllItems (PS2 0x4C3028, PC 0x5C51E0).
    void CGiveAllCommand::Execute(uint32_t, const char**)
    {
        auto* inventory = Inventory();
        if (!inventory)
            return;
        UnlockedRefs unlock;
        const ZREF inventoryRef = inventory->m_Ref;
        const char* groups[] = {"ItemsGroup", "WeaponsGroup"};
        REFTAB templates(16, 0);
        CollectScene(groups, 2, nullptr, true, templates);
        if (!GiveSnapshot(inventory, templates))
            return;
        if (Inventory() != inventory || inventory->m_Ref != inventoryRef)
            return;
        REFTAB items(16, 0);
        Snapshot(inventory->m_Inventory, items);
        for (int i = 0; i < items.Count(); ++i)
        {
            if (Inventory() != inventory || inventory->m_Ref != inventoryRef)
                break;
            const ZREF ref = items.GetRefNr(i);
            if (!inventory->m_Inventory.Exists(ref))
                continue;
            if (auto* ammo = geom_cast<ZItemAmmo>(Resolve(ref)))
                ammo->SetNrProjectiles(999);
        }
    }
}
