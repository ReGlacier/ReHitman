#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    void ZWeaponDisplay::SetCurrentItem(EHM3ItemType itemType, bool)
    {
        Glacier::zstring key;
        key.format("AllLevels/Items/%s/Shortname", ZHM3ItemTool::GetHM3ItemName(itemType));
        SetText(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", key.c_str()), 0.0f);
        m_bShowWeapon = true;
        m_bShowBulletInfo = false;
        m_fUpgradeDisplayTime = 0.0f;
        const int type = static_cast<int>(itemType);
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (type >= 51 && (type <= 52 || type == 54))
            if (gameData->m_LevelControl) UpdateWeaponBullets(gameData->m_LevelControl->GetSyringeUsed(itemType), 0);
        if (type >= 2 && type <= 7)
        {
            ZWeaponUpgradeUtils upgrades;
            sSuitcaseItem item;
            if (gameData->m_LevelLinking.GetAvailableItem(type, item) >= 0 && (item.m_lUpgradeMask & (1ull << 17)))
                m_fUpgradeDisplayTime = 10.0f;
        }
    }
}
