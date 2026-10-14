#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZGui.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>

namespace Hitman
{
    // PC 0x66E970.
    void ZWeaponDisplay::ClearWeapon()
    {
        m_bClearing = true;
        m_fTargetVisibility = 0.0f;
        m_bFadingOut = true;
        m_fDisplayTime = 0.0f;
        m_bShowWeapon = false;
        m_bShowBulletInfo = false;
    }

    // PC 0x6621C0. Container-template drops deliberately leave the UI unchanged.
    void ZOSD::ActionDropItem(Glacier::ZItem* item)
    {
        auto* itemTemplate = item->GetItemTemplate();
        if (itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateContainer>())
            return;
        m_pWeaponDisplay->ClearWeapon();
        m_fieldA4 = 18;
        m_field14 = 0;
        if (ZHM3ItemTool::GetHM3Type(item) != static_cast<EHM3ItemType>(300))
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->m_pInventoryMenu->SetLastItemType(
                EHM3ItemType::eHM3CC_FiberWire_01);
        m_pPickupMenu->ClearLastRetrieved();
    }

    int ZOSD::SetHitpoints(int hitpoints)
    {
        // PC 0x662140 preserves the previous factor for negative inputs.
        if (hitpoints > -1)
            m_fCurrentHitpointsFactor = hitpoints <= 100 ? static_cast<float>(hitpoints) * 0.0099999998f : 1.0f;
        const float height = m_fCurrentHitpointsFactor * m_fHealthBarScaleY * 38.0f;
        m_fHealthBarTop = m_fHealthBarBottom - height;
        m_fHealthBarSecondaryTop = m_fHealthBarTop;
        m_fHealthBarWidth = m_fHealthBarScaleX * 8.0f;
        m_fHealthBarHeight = height;
        return hitpoints;
    }

    // PC 0x660E00.
    void ZOSD::ActionPutItem(Glacier::ZItem*)
    {
        if (m_fieldA0)
            m_fieldA0 = 0;
        else
        {
            m_pWeaponDisplay->ClearWeapon();
            m_fieldA4 = 18;
            m_field14 = 0;
        }
        m_pPickupMenu->ClearLastRetrieved();
    }
}
