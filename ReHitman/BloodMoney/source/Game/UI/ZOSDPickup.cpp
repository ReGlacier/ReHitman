#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmo.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{

    void ZOSD::ActionGetItem(EHM3ItemType itemType)
    {
        m_iWeaponSprite = ZHM3ItemTool::GetHM3OSDSpriteID(itemType);
        const bool large = ZHM3ItemTool::SpriteSizeLarge(itemType);
        m_vWeaponSpritePosition.y = static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1]) - 38.0f - 61.0f + (large ? 30.0f : 32.0f);
        m_pWeaponDisplay->SetCurrentItem(itemType, large);
        m_pPickupMenu->ClearLastRetrieved();
    }

    // PC 0x662240: unlike the enum overload, nonweapon templates preserve or set the equipped-item state.
    void ZOSD::ActionGetItem(Glacier::ZItem* item)
    {
        auto* itemTemplate = item->GetItemTemplate();
        if (itemTemplate)
        {
            if (itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>())
            {
                ActionGetItem(static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate)->GetHM3ItemType());
                m_bNonWeaponItemEquipped = false;
                m_pPickupMenu->ClearLastRetrieved();
                return;
            }
            if (!itemTemplate->IsDerivedFrom<ZHM3ItemTemplateContainer>() && !itemTemplate->IsDerivedFrom<ZHM3ItemTemplateAmmo>())
                m_bNonWeaponItemEquipped = true;
        }
        m_pPickupMenu->ClearLastRetrieved();
    }
}
