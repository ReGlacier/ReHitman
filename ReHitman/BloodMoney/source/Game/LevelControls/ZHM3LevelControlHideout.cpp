#include <BloodMoney/Game/LevelControls/ZHM3LevelControlHideout.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x6B32C0 constructs only the base before installing the Hideout vptr.
    // The ammo count is reset by Init, not by construction.
    ZHM3LevelControlHideout::ZHM3LevelControlHideout() = default;
    ZHM3LevelControlHideout::~ZHM3LevelControlHideout() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlHideout::Properties()
    {
        return Info;
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlHideout::GetProperties() const
    {
        return Properties();
    }

    // PC 0x6B2BD0.
    void ZHM3LevelControlHideout::Init()
    {
        ZHM3LevelControl::Init();
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* linking = &game->m_LevelLinking;
        if (linking && !linking->IsGameInProgress())
            linking->Init(0, "SingleSceneRun", false);
        game->m_Gui->m_bMapDisabled = true;
        m_iNumberOfAmmoTypes = 0;
    }

    void ZHM3LevelControlHideout::Init2() { ZHM3LevelControl::Init2(); }
    void ZHM3LevelControlHideout::PostInit2() {}
    void ZHM3LevelControlHideout::End() { ZHM3LevelControl::End(); }
    void ZHM3LevelControlHideout::FrameUpdate() { ZHM3LevelControl::FrameUpdate(); }
    void ZHM3LevelControlHideout::MusicInit() { ZHM3LevelControl::MusicInit(); }
    void ZHM3LevelControlHideout::CharacterKilled(Glacier::ZREF actorRef)
    {
        ZHM3LevelControl::CharacterKilled(actorRef);
    }
    int ZHM3LevelControlHideout::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZHM3LevelControl::Command(command, data);
        return 0;
    }

    // PC 0x6B31E0: do not invoke the ordinary mission-completion statistics path.
    void ZHM3LevelControlHideout::MissionCompleted()
    {
        auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        Glacier::zstring scene("HitmanBloodmoney");
        if (linking.IsGameInProgress() && linking.GetNextSceneHideout(true))
        {
            linking.GetNextLevelName(true);
            scene = linking.GetNextSceneName();
        }
        Glacier::g_pEngineData->UnloadScene();
        Glacier::g_pEngineData->LoadScene(scene.c_str());
    }

    // PC 0x6B2EE0. A valid item reference is a script-call precondition.
    bool ZHM3LevelControlHideout::CheckItem(Glacier::ZREF itemRef)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(itemRef);
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        bool available = false;
        if (linking && geom)
        {
            if (auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(geom))
            {
                const int count = linking->GetNumAvailableItems();
                for (int index = 0; index < count; ++index)
                {
                    sSuitcaseItem item;
                    if (linking->GetAvailableItemByIndex(index, item)
                        && static_cast<int>(weapon->GetHM3ItemType()) == item.m_eItemType)
                    {
                        auto* weaponTemplate = static_cast<Glacier::ZItemTemplateWeapon*>(weapon->GetItemTemplate());
                        auto* ammoTemplate = Glacier::geom_cast<ZHM3ItemTemplateAmmo>(weaponTemplate->GetAmmoTemplate(0));
                        if (ammoTemplate)
                            AddAvailableAmmoType(ammoTemplate->GetHM3ItemType());
                        available = true;
                        break;
                    }
                }
            }
            else if (auto* ammo = Glacier::geom_cast<ZHM3ItemAmmo>(geom))
            {
                available = IsAmmoTypeAvailable(ammo->GetHM3ItemType());
            }
        }
        geom->Hide(!available);
        return available;
    }

    // PC 0x6B3020; the QWORD mask test precedes the dual-action bit test.
    bool ZHM3LevelControlHideout::CheckCustomWeaponState(Glacier::ZREF itemRef)
    {
        ZWeaponUpgradeUtils upgrades;
        EUpgradeType upgrade = UT_Dummy;
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        auto* weapon = Glacier::ZGEOM::RefCast<ZHM3ItemWeaponCustom>(itemRef);
        if (!linking || !weapon)
            return false;

        sSuitcaseItem item;
        if (linking->GetAvailableItem(static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon)), item) == -1)
        {
            weapon->ClearUpgrades();
            return false;
        }
        if (ZHM3ItemTool::GetHM3Type(weapon) == EHM3ItemType::eHM3CustomHardballer
            && item.m_lUpgradeMask != 0
            && (item.m_lUpgradeMask & (uint64_t{1} << UT_DualAction)) != 0)
        {
            ReplaceCustomPistolWithDualShit(weapon, item);
            return true;
        }
        if (item.m_lUpgradeMask != 0
            && upgrades.GetNextEnabledUpgrade(static_cast<EHM3ItemType>(item.m_eItemType), upgrade, true))
        {
            do
            {
                weapon->AddUpgrade(upgrade);
            } while (upgrades.GetNextEnabledUpgrade(static_cast<EHM3ItemType>(item.m_eItemType), upgrade, false));
        }
        weapon->ApplyUpgrades(true);
        return true;
    }

    // PC 0x6B2D00. The two arguments and separate matrix/position locals are
    // established by the instruction stream; Hex-Rays aliases its stack locals.
    void ZHM3LevelControlHideout::ReplaceCustomPistolWithDualShit(ZHM3ItemWeapon* weapon, sSuitcaseItem& item)
    {
        ZWeaponUpgradeUtils upgrades;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        hitman->AddItemToInventory(EHM3ItemType::eHM3CustomHardballerPickup, false);
        auto* pickup = static_cast<ZHM3ItemWeaponCustom*>(hitman->GetItemInInventory(EHM3ItemType::eHM3CustomHardballerPickup));
        if (!pickup)
            return;

        pickup->SetItemOwner(0, nullptr, true, true);
        pickup->SetState(Glacier::eIS_NORMAL, nullptr);
        auto* masterTemplate = hitman->DualWeaponsGetMasterWeaponTemplate(
            static_cast<ZHM3ItemTemplateWeapon*>(pickup->GetItemTemplate()));
        ZHM3ItemWeapon* right;
        ZHM3ItemWeapon* left;
        hitman->DualWeaponsCreateWeapons(masterTemplate, &right, &left);
        auto* customRight = static_cast<ZHM3ItemWeaponCustom*>(right);
        auto* customLeft = static_cast<ZHM3ItemWeaponCustom*>(left);
        EUpgradeType upgrade;
        if (item.m_lUpgradeMask != 0
            && upgrades.GetNextEnabledUpgrade(EHM3ItemType::eHM3CustomHardballer, upgrade, true))
        {
            do
            {
                pickup->AddUpgrade(upgrade);
                customRight->AddUpgrade(upgrade);
                customLeft->AddUpgrade(upgrade);
            } while (upgrades.GetNextEnabledUpgrade(EHM3ItemType::eHM3CustomHardballer, upgrade, false));
        }
        pickup->ApplyUpgrades(false);
        customRight->ApplyUpgrades(true);
        customLeft->ApplyUpgrades(false);
        pickup->SetProjectilesInMagazine(2 * customRight->GetProjectilesPerMagazine());
        hitman->DualWeaponsDestroyWeapons(masterTemplate, false);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        weapon->GetMainItemRootTM(matrix, position);
        position.y -= 15.0f;
        pickup->SetRootTM(matrix, position);
        weapon->SetState(Glacier::IS_HIDE, nullptr);
    }

    // PC 0x6B2C80. The count increments even after the 15-element array fills.
    void ZHM3LevelControlHideout::AddAvailableAmmoType(EHM3ItemType type)
    {
        for (int i = 0; i < m_iNumberOfAmmoTypes; ++i)
        {
            if (m_eAvailableAmmoType[i] == type)
                return;
        }
        if (m_iNumberOfAmmoTypes < 15)
            m_eAvailableAmmoType[m_iNumberOfAmmoTypes] = type;
        ++m_iNumberOfAmmoTypes;
    }

    // PC 0x6B2CD0 uses the count verbatim, rather than clamping it to 15.
    bool ZHM3LevelControlHideout::IsAmmoTypeAvailable(EHM3ItemType type) const
    {
        for (int i = 0; i < m_iNumberOfAmmoTypes; ++i)
        {
            if (m_eAvailableAmmoType[i] == type)
                return true;
        }
        return false;
    }


    namespace
    {
        using namespace Glacier::RTP;
        ZDataProperty<Glacier::ZGEOMREF> WaterSplash{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlHideout, m_rWaterSplashParticleSystem))};
        ZDataProperty<Glacier::REFTAB32> SuitcaseBoxes{
            .m_Node = {.m_Next = WaterSplash, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlHideout, m_rtSuitcaseBoxes)};
        ZDataProperty<Glacier::ZGEOMREF> SecurityDevice{
            .m_Node = {.m_Next = SuitcaseBoxes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlHideout, m_rSecurityDevice))};
        ZDataProperty<Glacier::ZSDOwner> Music{
            .m_Node = {.m_Next = SecurityDevice, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlHideout, m_Music)};
        ZDataProperty<Glacier::REFTAB32> Clothes{
            .m_Node = {.m_Next = Music, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlHideout, m_rtClothlist)};
        ZDataProperty<Glacier::REFTAB32> BeginningItems{
            .m_Node = {.m_Next = Clothes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlHideout, m_BeginningItems)};

    }

    // PC class info 0x9B3E60; initializers 0x74A980/0x74A9C0/0x74A9E0.
    // Restore the registrar's class name; the RTP parent is ZEventBase, not ZHM3LevelControl.
    DEFINE_ROUT_CLASS(ZHM3LevelControlHideout, ZBoxPrimitive, LevelControlHideout,
        0x130, 1, 0x0080F13C, BeginningItems, Glacier::ZEventBase);
}
