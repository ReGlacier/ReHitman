#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace
    {
        Glacier::REFTAB* Inventory(ZHM3WeaponsControl& control)
        {
            Glacier::REFTAB* inventory;
            control.m_pHitman->SendCommand(control.m_msgGetInventoryListPtr, &inventory, nullptr);
            return inventory;
        }
        Glacier::ZItemAmmo* FindAmmo(Glacier::REFTAB* inventory, Glacier::ZItemTemplateAmmo* ammoTemplate)
        {
            Glacier::RefRun run;
            inventory->RunInitNxtRef(&run);
            for (auto ref = inventory->RunNxtRef(&run); run; ref = inventory->RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom && geom->IsDerivedFrom<Glacier::ZItemAmmo>())
                {
                    auto* ammo = static_cast<Glacier::ZItemAmmo*>(geom);
                    if (ammo->GetItemTemplate() == ammoTemplate) return ammo;
                }
            }
            return nullptr;
        }
    }
    int ZHM3WeaponsControl::GetNumberOfAmmoClips(Glacier::ZItemWeapon* weapon)
    {
        auto* inventory = Inventory(*this);
        if (!inventory->Count()) return 0;
        auto* weaponTemplate = weapon->GetWeaponTemplate();
        if (!weaponTemplate || !weaponTemplate->CanHaveMagazines()) return 0;
        auto* ammo = FindAmmo(inventory, weaponTemplate->GetAmmoTemplate(0));
        if (!ammo) return 0;
        m_iNrAmmoProjectiles = ammo->GetNrProjectiles();
        if (ammo->GetNrProjectiles() > 0 && ammo->GetNrProjectiles() < weapon->GetProjectilesPerMagazine()) return 1;
        return ammo->GetNrProjectiles() / weapon->GetProjectilesPerMagazine();
    }
    void ZHM3WeaponsControl::UpdateWeaponBulletInfo(Glacier::ZItemWeapon* weapon)
    {
        if (!weapon || !weapon->IsDerivedFrom<Glacier::ZItemWeapon>() || weapon != m_pHitman->GetRHandItem()) return;
        if (weapon->GetWeaponTemplate()->GetWeaponType() == 10 || !weapon->GetWeaponTemplate()->CanFireProjectiles()) return;
        m_iProjectilesInMagazine = weapon->GetProjectilesInMagazine();
        weapon->GetBulletInChamber();
        int spare = 999;
        if (!Glacier::g_pEngineData->m_bInfAmmo)
        {
            auto* ammo = FindAmmo(Inventory(*this), weapon->GetWeaponTemplate()->GetAmmoTemplate(0));
            spare = ammo ? ammo->GetNrProjectiles() : 0;
        }
        if (m_pHitman->IsDualWeaponInBothHands())
            m_iProjectilesInMagazine += m_pHitman->GetLHandWeapon()->GetProjectilesInMagazine();
        if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
            osd->GetWeaponDisplay()->UpdateWeaponBullets(m_iProjectilesInMagazine, spare);
    }
    void ZHM3WeaponsControl::ReloadWeapon(Glacier::ZItemWeapon* weapon, bool force)
    {
        // PC 0x630690, including the human-shield down/reload/up handoff.
        if (!weapon)
        {
            auto* item = m_pHitman->GetRHandItem();
            if (!item->IsDerivedFrom<Glacier::ZItemWeapon>()) return;
            weapon = static_cast<Glacier::ZItemWeapon*>(item);
        }
        if ((force || !weapon->GetProjectilesInMagazine())
            && (GetNumberOfAmmoClips(weapon) || Glacier::g_pEngineData->m_bInfAmmo))
        {
            auto* shield = static_cast<ZHM3MovementHumanShield*>(m_pHitman->GetMovement(Glacier::HM3MC_HUMANSHIELD));
            if (!m_pHitman->m_pHumanShieldTarget || shield->m_eStatus == ZHM3MovementHumanShield::eReloadDown
                || shield->m_eStatus == ZHM3MovementHumanShield::eReload)
            {
                if (m_pHitman->CurrentLnkActionId() != 13 && m_pHitman->CurrentLnkActionId() != 12
                    && ((force && m_pHitman->m_pHumanShieldTarget) || !m_pHitman->m_pHumanShieldTarget))
                {
                    if (!weapon->GetProjectilesInMagazine()) m_Flags.m_bReloadCausedByEmptyWeapon = true;
                    m_pHitman->Reload(weapon);
                    UpdateWeaponBulletInfo(weapon);
                }
            }
            else shield->ActivateReload();
        }
        else if (!weapon->GetBulletInChamber() && m_iProjectilesInMagazine
            && m_pHitman->CurrentLnkActionId() != 14 && m_pHitman->CurrentLnkActionId() != 15)
            m_pHitman->Chamber(weapon);
    }
}
