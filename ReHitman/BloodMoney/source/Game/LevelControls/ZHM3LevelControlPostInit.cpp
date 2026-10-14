#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Network/NetStatusMonitor_Menu_t.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZItem* AddBeginningItem(ZHitman3& hitman, Glacier::ZREF ref)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (!geom) return nullptr;
            auto* item = Glacier::geom_cast<Glacier::ZItem>(geom);
            if (!item)
            {
                auto* itemTemplate = Glacier::geom_cast<Glacier::ZItemTemplate>(geom);
                if (!itemTemplate) return nullptr;
                item = itemTemplate->CreateItem(Glacier::g_pSysInterface->m_pEngineData->m_pRoot,
                    Glacier::ZItemTemplate::kItemGroupId, false, false);
                ref = item->GetRef();
            }
            ZASSERT(CInventory::m_msgAddItemToInventory.m_MessageID != 0);
            hitman.SendCommand(static_cast<Glacier::ZMSGID>(CInventory::m_msgAddItemToInventory.m_MessageID),
                reinterpret_cast<void*>(static_cast<uintptr_t>(ref)), nullptr);
            return item;
        }
        Glacier::ZItem* InventoryItem(ZHitman3& hitman, EHM3ItemType type)
        {
            if (!hitman.m_pInventory)
            {
                ZASSERT(CInventory::m_msgGetInventoryListPtr.m_MessageID != 0);
                hitman.SendCommand(static_cast<Glacier::ZMSGID>(CInventory::m_msgGetInventoryListPtr.m_MessageID),
                    &hitman.m_pInventory, nullptr);
            }
            if (!hitman.m_pInventory) return nullptr;
            Glacier::RefRun run;
            hitman.m_pInventory->RunInitNxtRef(&run);
            for (auto ref = hitman.m_pInventory->RunNxtRef(&run); run; ref = hitman.m_pInventory->RunNxtRef(&run))
            {
                auto* item = Glacier::ZGEOM::RefCast<Glacier::ZItem>(ref);
                if (item && hitman.GetItemType(item) == type) return item;
            }
            return nullptr;
        }
    }

    void ZHM3LevelControl::PostInit2()
    {
        InitializeInventoryPostFilter();
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* system = Glacier::g_pSysInterface;
        auto& linking = gameData->m_LevelLinking;
        const int level = linking.GetCurrentLevelNum();
        auto& difficulty = linking.m_sProfile.m_aDifficulties[linking.m_sProfile.m_iDifficulty];
        difficulty.m_bMissionPreviouslyCompleted = linking.IsLevelPreviouslyCompleted(level);
        if (!system->m_pEngineData->m_LoadingGame)
        {
            const auto* name = linking.GetCurrentLevelName();
            m_bShowNotoriety = std::strcmp(name, "M00") != 0 && std::strcmp(name, "M13") != 0 && linking.m_sProfile.m_iDifficulty > 0;
            bool equipped = false;
            const auto removeMessage = system->m_pEngineData->RegisterZMsg("MSG_REMOVEITEMFROMINVENTORY", 0, __FILE__, __LINE__);
            Glacier::RefRun run;
            m_BeginningItems.RunInitNxtRef(&run);
            for (auto ref = m_BeginningItems.RunNxtRef(&run); run; ref = m_BeginningItems.RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                AddBeginningItem(*gameData->m_Hitman3, ref);
                auto* itemTemplate = Glacier::geom_cast<ZHM3ItemTemplateWeapon>(geom);
                if (!itemTemplate || itemTemplate->GetItemSize() != Glacier::ITEMSIZE_LARGE) continue;
                auto* item = InventoryItem(*gameData->m_Hitman3, itemTemplate->GetHM3ItemType());
                if (m_pNormalWeaponStorage)
                {
                    gameData->m_Hitman3->SendCommand(removeMessage,
                        reinterpret_cast<void*>(static_cast<uintptr_t>(item->GetRef())), nullptr);
                    item->SetItemOwner(0, nullptr, true, true);
                    item->SetState(Glacier::eIS_NORMAL, nullptr);
                    m_pNormalWeaponStorage->PlaceWeaponInStorage(static_cast<ZHM3ItemWeapon*>(item));
                }
                else if (!equipped)
                {
                    gameData->m_Hitman3->AttachRHandItem(item->GetRef());
                    if (gameData->m_OSD)
                        gameData->m_OSD->ActionGetItem(ZHM3ItemTool::GetHM3Type(itemTemplate->Name()));
                    equipped = true;
                }
            }
            const int stored = m_pNormalWeaponStorage ? m_pNormalWeaponStorage->GetCustomWeaponCount() : 0;
            m_iCustomWeaponsStart = stored + GetCustomWeaponsInventoryCount();
            m_iActorCount = CalcActorCount();
        }
        difficulty.m_iNotoriety = 0;
        if (linking.m_sProfile.m_iDifficulty > 0 && level > 0)
        {
            const auto& modifiers = gameData->m_pNororietySystem->m_sNotorietyModifiers;
            for (int i = 0; i < level; ++i)
            {
                SLevelStats previous{};
                linking.GetLevelStats(i, previous);
                linking.IncNotoriety(static_cast<int>(previous.m_lNotoriety));
                switch (previous.m_lNotorietyReduction)
                {
                case 1: linking.IncNotoriety(modifiers.iBribeInnocent); break;
                case 2: linking.IncNotoriety(modifiers.iBribePolice); break;
                case 3: linking.IncNotoriety(modifiers.iNewIdentity); break;
                default: break;
                }
            }
        }
        EnsureMenuNetworkStatus();
    }
}
