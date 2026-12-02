#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x6C9580; the postfilter tail is at 0x6C9050.
    void ZHM3LevelControlM13::PostInit2()
    {
        ZHM3LevelControl::PostInit2();
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);

        if (m_rTable)
        {
            auto* itemTemplate = Glacier::ZGEOM::RefCast<ZHM3ItemTemplateWeapon>(m_BeginningItems.GetRefNr(0));
            if (itemTemplate)
            {
                auto* hitman = gameData->m_Hitman3;
                auto* item = static_cast<Glacier::ZItemWeapon*>(hitman->GetItemInInventory(itemTemplate->GetHM3ItemType()));
                hitman->DualWeaponsEquip(item->GetRef(), false, true);
                if (hitman->IsDualWeapon(hitman->GetRHandWeapon())
                    && hitman->IsDualWeapon(hitman->GetLHandWeapon()))
                {
                    static_cast<ZHM3ItemWeaponCustom*>(item)->ClearUpgrades();
                    auto* right = static_cast<ZHM3ItemWeaponCustom*>(hitman->GetRHandWeapon());
                    auto* left = static_cast<ZHM3ItemWeaponCustom*>(hitman->GetLHandWeapon());
                    right->ClearUpgrades();
                    left->ClearUpgrades();
                    right->SetProjectilesInMagazine(right->GetProjectilesPerMagazine());
                    right->SetBulletInChamber(true);
                    left->SetProjectilesInMagazine(left->GetProjectilesPerMagazine());
                    left->SetBulletInChamber(true);
                }

                // PC restores the original inventory item here, not either hand copy.
                auto* ammoTemplate = item->GetAmmoTemplate();
                auto* ammo = hitman->GetInventoryAmmo(ammoTemplate);
                if (ammo)
                {
                    ammo->SetNrProjectiles(36);
                }
                else
                {
                    // The queued stack arguments belong to CreateItem, not GetRHandWeapon.
                    auto* createdAmmo = static_cast<Glacier::ZItemAmmo*>(ammoTemplate->CreateItem(
                        hitman->GetRHandWeapon(), Glacier::ZItemTemplate::kItemGroupId, false, false));
                    createdAmmo->SetNrProjectiles(36);
                    const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                        "MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__);
                    hitman->SendCommand(message,
                        reinterpret_cast<void*>(static_cast<uintptr_t>(createdAmmo->GetRef())), nullptr);
                    createdAmmo->Hide(true);
                }

                if (gameData->m_OSD)
                {
                    const auto* name = itemTemplate->Name();
                    gameData->m_OSD->ActionGetItem(ZHM3ItemTool::GetHM3Type(name ? name : "<NONAME>"));
                }
            }
            m_podiumControl.Init(this, m_rTable, m_rTrapDoor);
        }

        // These are M13's shadowing members, separate from the base inventory filter.
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        int reference = 0;
        engine->GetSceneCom()->GetVal("InventoryPFCollection", &reference);
        ZASSERT(reference != 0);
        auto* geom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(reference));
        m_pPFCollection = static_cast<Glacier::ZPostFilterCollectionEvent*>(geom->FindEvent("PostFilterCollection"));
        ZASSERT(m_pPFCollection);
        m_pPF = static_cast<Glacier::ZPostFilterEvent*>(
            gameData->m_Hitman3->m_pInventoryEvent->m_pBaseGeom->FindEvent("PostFilter"));
        reference = 0;
        engine->GetSceneCom()->GetVal("InventoryPFSet", &reference);
        ZASSERT(reference != 0);
        geom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(reference));
        m_pPFSet = static_cast<Glacier::ZPostFilterSetEvent*>(geom->FindEvent("PostFilterSet"));
        if (m_pPFSet)
        {
            m_pPFSet->SetiPrim(static_cast<int32_t>(m_pPFCollection->GetPostfilterIndex(1)));
            m_pPFSet->SetPriority(Glacier::CAMERA);
        }
    }
}
