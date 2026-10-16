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
        m_fShowTime = 0.0f;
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
        m_iWeaponSprite = 18;
        m_bCrosshairVisible = false;
        if (ZHM3ItemTool::GetHM3Type(item) != static_cast<EHM3ItemType>(300))
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->m_pInventoryMenu->SetLastItemType(
                EHM3ItemType::eHM3CC_FiberWire_01);
        m_pPickupMenu->ClearLastRetrieved();
    }

    int ZOSD::SetHitpoints(int hitpoints)
    {
        // PC 0x662140 preserves the previous factor for negative inputs.
        if (hitpoints > -1)
            m_fCurrentHitpointsFactor = hitpoints <= 100 ? static_cast<float>(static_cast<double>(hitpoints) * 0.0099999998f) : 1.0f;
        const double height = static_cast<double>(m_fCurrentHitpointsFactor) * m_fHealthBarScaleY * 38.0;
        m_HealthSprite.uv[5] = static_cast<float>(m_HealthSprite.uv[1] - height);
        m_HealthSprite.uv[7] = m_HealthSprite.uv[5];
        m_HealthSprite.fScale.x = m_fHealthBarScaleX * 8.0f;
        m_HealthSprite.fScale.y = static_cast<float>(height);
        return hitpoints;
    }

    // PC 0x660E00.
    void ZOSD::ActionPutItem(Glacier::ZItem*)
    {
        if (m_bNonWeaponItemEquipped)
            m_bNonWeaponItemEquipped = false;
        else
        {
            m_pWeaponDisplay->ClearWeapon();
            m_iWeaponSprite = 18;
            m_bCrosshairVisible = false;
        }
        m_pPickupMenu->ClearLastRetrieved();
    }
}
