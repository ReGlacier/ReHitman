#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{

    void ZOSD::ActionGetItem(EHM3ItemType itemType)
    {
        m_fieldA4 = ZHM3ItemTool::GetHM3OSDSpriteID(itemType);
        const bool large = ZHM3ItemTool::SpriteSizeLarge(itemType);
        m_fWeaponPickupY = static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1]) - 38.0f - 61.0f + (large ? 30.0f : 32.0f);
        m_pWeaponDisplay->SetCurrentItem(itemType, large);
        m_pPickupMenu->ClearLastRetrieved();
    }
}
