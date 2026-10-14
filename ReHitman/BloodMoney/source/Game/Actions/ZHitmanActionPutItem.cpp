#include <BloodMoney/Game/Actions/ZHitmanActionPutItem.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Engine/ZGui.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    const char* ZHitmanActionPutItem::Name() const { return "ZHitmanActionPutItem"; }
    bool ZHitmanActionPutItem::SupportsLoadSave()
    {
        return (GetActionId() == 5 || GetActionId() == 6)
            && std::strcmp(Name(), "ZHitmanActionPutItem") == 0;
    }
    // PC 0x610940, followed by the concrete engine put-item callback 0x520BB0.
    bool ZHitmanActionPutItem::CallBack()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* hitman = static_cast<ZHitman3*>(m_pActor);
        if (game->m_OSD)
        {
            auto* item = m_pHand->GetItem();
            ZASSERT(item && item->IsDerivedFrom<Glacier::ZItem>());
            if (GetActionId() == 6)
                game->m_OSD->ActionPutItem(item);
            if (m_pActor && item->IsDerivedFrom<ZHM3ItemWeapon>() && m_pHand == m_pActor->GetRHand())
            {
                if (game->m_LevelControl)
                    game->m_LevelControl->OnHitmanPutWeaponRightHandItem(item);
                game->m_OSD->SetCrosshairVisible(false);
                EHM3ItemType type = ZHM3ItemTool::GetHM3Type(item);
                auto* menu = game->m_Gui->m_pInventoryMenu;
                if (type != menu->GetLastItemType()
                    && (!hitman->IsDualWeapon(item)
                        || menu->GetLastItemType() != EHM3ItemType::eHM3CustomHardballerPickup))
                {
                    if (type == EHM3ItemType::eHM3CustomHardballer
                        && static_cast<ZHM3ItemWeapon*>(item)->m_bDualWeapon)
                        type = EHM3ItemType::eHM3CustomHardballerPickup;
                    menu->SetLastItemType(type);
                }
            }
        }
        if (GetActionId() == 5)
            hitman->m_DontAnimateAttachers = 0;
        return Glacier::ZActionPutItem::CallBack();
    }
}
