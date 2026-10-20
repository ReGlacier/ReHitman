#include <BloodMoney/Game/UI/Elements/ZStartMission.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Com/CGlobalCom.h>

namespace Hitman
{
    ZStartMission::ZStartMission() = default;

    void ZStartMission::Click(Glacier::eZWUserEvents event, int subId, Glacier::ZXMLGUISystem* gui)
    {
        if (m_iActivateButton == static_cast<int>(event))
        {
            auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            static_cast<ZHM3MenuElements*>(game->m_pMenuElements)->m_pSaveInterface->RenewKeepSave();
            ZHM3GameData::GiveDefaultWeapons();

            auto& linking = game->m_LevelLinking;
            sSuitcaseItem item;
            if (linking.GetSuitcaseItem(EHM3ItemType::eHM3CustomHardballer, item)
                && (item.m_lUpgradeMask & 0x1000u) != 0)
            {
                linking.RemoveItemFromSuitcase(EHM3ItemType::eHM3CustomHardballer);
                item.m_eItemType = static_cast<int>(EHM3ItemType::eHM3CustomHardballerPickup);
                item.m_lNumAmmo = 36;
                item.m_bInSuitcase = true;
                linking.AddAvailableItem(item, true);
            }

            int count;
            uint32_t hashes[256];
            game->GetSuitcaseWeaponPrims(count, hashes);
            Glacier::g_pGlobalCOM->SetVal("WeaponHashes", reinterpret_cast<const char*>(hashes),
                static_cast<int>(sizeof(uint32_t)) * count, Glacier::CCOM_TYPE_CHAR);
            Glacier::g_pGlobalCOM->SetVal("WeaponHashesCount", count, Glacier::CCOM_TYPE_INT32);
        }
        ZLoadScene::Click(event, subId, gui);
    }
}
