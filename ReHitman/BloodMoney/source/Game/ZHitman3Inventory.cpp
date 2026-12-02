#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementStates.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <string.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_pInventoryEvent, 0xB40);
    RE_VERIFY_OFFSET(ZHitman3, m_pInventory, 0xB44);
    RE_VERIFY_OFFSET(ZHitman3, m_pWeaponsGroup, 0xB48);
    RE_VERIFY_OFFSET(ZHitman3, m_DualWeaponsTemplateList, 0x1140);
    RE_VERIFY_OFFSET(SDualWeapons, m_pTemplate, 0x0);
    RE_VERIFY_OFFSET(SDualWeapons, m_pRight, 0x4);
    RE_VERIFY_OFFSET(SDualWeapons, m_pLeft, 0x8);
    RE_VERIFY_OFFSET(SDualWeapons, m_nRightAmmo, 0xC);
    RE_VERIFY_OFFSET(SDualWeapons, m_nLeftAmmo, 0x10);

    // PC 0x618910. The event owns the list; the inventory base only caches its address.
    void ZHM3Inventory::InitInventory()
    {
        auto* hitman = static_cast<ZHitman3*>(this);
        auto* inventory = hitman->FindEvent("Inventory");
        if (!inventory)
            inventory = hitman->AddEvent("ZGEOM_Inventory");
        m_pInventoryEvent = static_cast<CInventory*>(inventory);
        m_pWeaponsGroup = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(
            Glacier::g_pSysInterface->m_pEngineData->GetSceneVar("WeaponsGroup")));
        ZASSERT(CInventory::m_msgGetInventoryListPtr);
        hitman->SendCommand(CInventory::m_msgGetInventoryListPtr, &m_pInventory, nullptr);
    }

    // PC 0x5EC070.
    void ZHitman3::CancelSuitcasePackUnpack()
    {
        if (!m_bSuitcasePackUnpackActive)
            return;

        m_bSuitcasePackUnpackActive = false;
        StopAllAnims(false);
        m_pMovementGuideToMatPos->RemoveControl();
        m_pMovementGuideToMatPos->m_bPosReached = false;
        if (!m_bSuitcasePackUnpackInitialPosReached)
        {
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->m_bCameraModeTransition = false;
            EnableControls();
        }
        m_bSuitcasePackUnpackInitialPosReached = false;
    }

    // PC 0x618290. Restart after synchronous removal because the inventory's blocks may change.
    void ZHM3Inventory::RemoveWeaponsFromInventory(Glacier::REFTAB* keep)
    {
        auto* hitman = static_cast<ZHitman3*>(this);
        hitman->SendCommand(CInventory::m_msgGetInventoryListPtr, &m_pInventory, nullptr);
        if (m_pInventory == nullptr)
            return;
        while (m_pInventory->Count() != 0)
        {
            Glacier::RefRun run;
            m_pInventory->RunInitNxtRef(&run);
            bool removed = false;
            for (Glacier::ZREF ref = m_pInventory->RunNxtRef(&run); run; ref = m_pInventory->RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom == nullptr || !geom->IsDerivedFrom<ZHM3ItemWeapon>())
                    continue;
                if (keep != nullptr && keep->Count() != 0 && keep->Exists(ref))
                    continue;
                hitman->SendCommand(CInventory::m_msgRemoveItemFromInventory,
                    reinterpret_cast<void*>(static_cast<uintptr_t>(ref)), nullptr);
                removed = true;
                break;
            }
            if (!removed)
                return;
        }
    }

    // PC 0x5F3270; PS2 0x547D54.
    void ZHitman3::PlayTransferWeaponAnim()
    {
        if (CurrentLnkActionId() != 0)
            return;
        auto* left = GetLHandItem();
        auto* right = GetRHandItem();
        if (left != nullptr && left->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED)
            return;
        if (right != nullptr && right->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED)
            return;
        ActivateAnim(m_pPullItemRight, left != nullptr || right == nullptr ? 1 : 0x8001);
    }
    RE_VERIFY_OFFSET(ZHitman3, m_pPullItemRight, 0xBAC);

    // PC 0x617EC0. The PC const method lazily fills its inventory cache.
    Glacier::ZREF ZHM3Inventory::IsItemInInventory(const char* itemName, bool templateName) const
    {
        if (!m_pInventory)
        {
            auto* inventory = const_cast<ZHM3Inventory*>(this);
            auto* hitman = static_cast<ZHitman3*>(inventory);
            hitman->SendCommand(CInventory::m_msgGetInventoryListPtr, &inventory->m_pInventory, nullptr);
        }
        if (!m_pInventory)
            return 0;

        Glacier::RefRun run;
        m_pInventory->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_pInventory->RunNxtRef(&run); run; ref = m_pInventory->RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            ZASSERT(geom);
            if (geom && geom->IsDerivedFrom<Glacier::ZItem>())
            {
                const char* name = templateName
                    ? static_cast<Glacier::ZItem*>(geom)->GetItemTemplate()->Name()
                    : geom->Name();
                if (_stricmp(name, itemName) == 0)
                    return geom->GetRef();
            }
        }
        return 0;
    }

    // PC 0x617FD0. Only the four runtime HM3 item families participate.
    Glacier::ZItem* ZHM3Inventory::GetItemInInventory(EHM3ItemType type)
    {
        if (!m_pInventory)
            static_cast<ZHitman3*>(this)->SendCommand(CInventory::m_msgGetInventoryListPtr, &m_pInventory, nullptr);
        if (!m_pInventory)
            return nullptr;

        Glacier::RefRun run;
        m_pInventory->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_pInventory->RunNxtRef(&run); run; ref = m_pInventory->RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (!geom || !geom->IsDerivedFrom<Glacier::ZItem>())
                continue;

            EHM3ItemType candidate;
            if (geom->IsDerivedFrom<ZHM3Item>())
                candidate = static_cast<ZHM3Item*>(geom)->GetHM3ItemType();
            else if (geom->IsDerivedFrom<ZHM3ItemWeapon>())
                candidate = static_cast<ZHM3ItemWeapon*>(geom)->GetHM3ItemType();
            else if (geom->IsDerivedFrom<ZHM3ItemAmmo>())
                candidate = static_cast<ZHM3ItemAmmo*>(geom)->GetHM3ItemType();
            else if (geom->IsDerivedFrom<ZHM3ItemContainer>())
                candidate = static_cast<ZHM3ItemContainer*>(geom)->GetHM3ItemType();
            else
                continue;

            if (candidate == type)
                return static_cast<Glacier::ZItem*>(geom);
        }
        return nullptr;
    }

    // PC 0x6183B0. Admission is dispatched through the owning hitman's events.
    Glacier::ZItem* ZHM3Inventory::AddItemToInventory(const char* itemName, bool allowDuplicate)
    {
        if (!allowDuplicate && IsItemInInventory(itemName, true))
            return nullptr;

        Glacier::ZItemTemplate* itemTemplate = nullptr;
        const char* groups[] = {"WeaponsGroup", "ItemsGroup", "EquipmentsGroup", "ContainersGroup"};
        for (const char* groupName : groups)
        {
            int groupRef = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal(groupName, &groupRef);
            auto* group = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(groupRef));
            itemTemplate = ZHM3ItemTemplate::FindInGroup(group, itemName);
            if (itemTemplate)
                break;
        }
        if (!itemTemplate)
            return nullptr;

        auto* item = itemTemplate->CreateItem(Glacier::g_pEngineData->m_pRoot,
            Glacier::ZItemTemplate::kItemGroupId, false, false);
        static_cast<ZHitman3*>(this)->SendCommand(CInventory::m_msgAddItemToInventory,
            reinterpret_cast<void*>(item->GetRef()), nullptr);
        return item;
    }

    // PC 0x618550 and template-creation path 0x6184D0.
    Glacier::ZItem* ZHM3Inventory::AddItemToInventory(Glacier::ZREF reference)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(reference);
        if (!geom)
            return nullptr;
        Glacier::ZItem* item;
        if (geom->IsDerivedFrom<Glacier::ZItem>())
            item = static_cast<Glacier::ZItem*>(geom);
        else if (geom->IsDerivedFrom<Glacier::ZItemTemplate>())
            item = static_cast<Glacier::ZItemTemplate*>(geom)->CreateItem(
                Glacier::g_pSysInterface->m_pEngineData->m_pRoot,
                Glacier::ZItemTemplate::kItemGroupId, false, false);
        else
            return nullptr;
        static_cast<ZHitman3*>(this)->SendCommand(CInventory::m_msgAddItemToInventory,
            reinterpret_cast<void*>(static_cast<uintptr_t>(item->GetRef())), nullptr);
        return item;
    }

    // PC 0x6185F0
    Glacier::ZItem* ZHM3Inventory::AddItemToInventory(EHM3ItemType type, bool allowDuplicate)
    {
        return AddItemToInventory(ZHM3ItemTool::GetHM3ItemName(type), allowDuplicate);
    }

    // PC 0x6187B0. Start at the group's own base geom and use recursive traversal.
    ZHM3ItemTemplateWeapon* ZHM3Inventory::GetWeaponTemplateInWeaponsGroup(EHM3ItemType type)
    {
        for (auto* node = m_pWeaponsGroup->BaseGeom(); node; m_pWeaponsGroup->RecurGetNext(&node))
        {
            auto* geom = node->GetGeom();
            const bool weaponTemplate = geom ? geom->IsDerivedFrom<ZHM3ItemTemplateWeapon>()
                : node->IsDerivedFromStdObj(ZHM3ItemTemplateWeapon::m_Id);
            if (weaponTemplate)
            {
                auto* itemTemplate = static_cast<ZHM3ItemTemplateWeapon*>(geom);
                if (itemTemplate->GetHM3ItemType() == type)
                    return itemTemplate;
            }
        }
        return nullptr;
    }

    // PC 0x5EC630. Only the custom dual-hardballer pickup maps to a master.
    ZHM3ItemTemplateWeapon* ZHitman3::DualWeaponsGetMasterWeaponTemplate(ZHM3ItemTemplateWeapon* pickupTemplate)
    {
        if (pickupTemplate->GetHM3ItemType() == EHM3ItemType::eHM3CustomHardballerPickup)
            return GetWeaponTemplateInWeaponsGroup(EHM3ItemType::eHM3CustomHardballer);
        return nullptr;
    }

    // PC 0x5FB890. Reuse cached pairs; new pairs keep independent ammo counters.
    void ZHitman3::DualWeaponsCreateWeapons(ZHM3ItemTemplateWeapon* weaponTemplate,
        ZHM3ItemWeapon** right, ZHM3ItemWeapon** left)
    {
        SDualWeapons* pair = nullptr;
        for (uint32_t i = 0; i < m_DualWeaponsTemplateList.Count(); ++i)
        {
            auto* candidate = m_DualWeaponsTemplateList.Get(i);
            if (candidate->m_pTemplate == weaponTemplate)
            {
                pair = candidate;
                break;
            }
        }
        if (!pair)
        {
            auto* rightWeapon = static_cast<ZHM3ItemWeapon*>(weaponTemplate->CreateItem(
                Glacier::g_pEngineData->m_pRoot, Glacier::ZItemTemplate::kItemGroupId, false, false));
            auto* leftWeapon = static_cast<ZHM3ItemWeapon*>(weaponTemplate->CreateItem(
                Glacier::g_pEngineData->m_pRoot, Glacier::ZItemTemplate::kItemGroupId, false, false));
            rightWeapon->m_bDualWeapon = true;
            leftWeapon->m_bDualWeapon = true;
            SDualWeapons record{weaponTemplate, rightWeapon, leftWeapon, 0, 0};
            const auto index = m_DualWeaponsTemplateList.Add(&record);
            pair = m_DualWeaponsTemplateList.Get(index);
        }
        *right = pair->m_pRight;
        *left = pair->m_pLeft;
        (*right)->SetState(Glacier::IS_HIDE, nullptr);
        (*right)->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), false, true);
        (*left)->SetState(Glacier::IS_HIDE, nullptr);
        (*left)->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), false, true);
    }

    // PC 0x5FBA00. "Destroy" releases ownership but retains both cached objects.
    void ZHitman3::DualWeaponsDestroyWeapons(ZHM3ItemTemplateWeapon* weaponTemplate, bool keepRight)
    {
        for (uint32_t i = 0; i < m_DualWeaponsTemplateList.Count(); ++i)
        {
            auto* pair = m_DualWeaponsTemplateList.Get(i);
            if (pair->m_pTemplate != weaponTemplate)
                continue;
            if (!keepRight)
            {
                pair->m_pRight->SetState(Glacier::IS_HIDE, nullptr);
                pair->m_pRight->SetItemOwner(0, Glacier::g_pEngineData->m_pRoot, true, false);
            }
            pair->m_pLeft->SetState(Glacier::IS_HIDE, nullptr);
            pair->m_pLeft->SetItemOwner(0, Glacier::g_pEngineData->m_pRoot, true, false);
            return;
        }
    }
}
