#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/ZUniAssert.h>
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
    // PC 0x62F250; called at 0x60072F, 0x60079F and 0x5FBDF3.
    void ZHM3WeaponsControl::UpdateWeaponInfo(WeaponInfo* info, ZHM3ItemWeapon* weapon)
    {
        ZASSERT(info && weapon && m_pHitman);
        if (!info || !weapon || !m_pHitman)
            return;

        info->m_pAnimReloadWeapon = nullptr;
        info->m_pAnimChamberWeapon = nullptr;
        info->m_pAnimReloadOneHand = nullptr;

        int reloadCount = 0;
        if (auto* custom = Glacier::geom_cast<ZHM3ItemWeaponCustom>(weapon))
            reloadCount = custom->m_nNumOfReloads;
        auto* itemTemplate = Glacier::geom_cast<ZHM3ItemTemplateWeapon>(weapon->GetItemTemplate());
        ZASSERT(itemTemplate != nullptr);
        if (!itemTemplate)
            return;

        // PC 0x519A60 samples FRand even for invalid handles and uses only the low flag byte.
        const auto resolve = [this](Glacier::ZAnimVariationHandle handle)
        {
            return m_pHitman->GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(m_pHitman->m_iAnimVariationFlags),
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        };
        const char* reloadName = itemTemplate->GetAnimNameActorReload(reloadCount);
        const char* chamberName = itemTemplate->GetAnimNameActorChamber();
        info->m_pGround = Glacier::geom_cast<Glacier::ZLNKOBJ>(weapon->FindGeom("Ground*", nullptr));
        if (info->m_pGround)
        {
            if (reloadName && *reloadName)
                info->m_pAnimReloadWeapon = resolve(m_pHitman->GetAnimVariationHandle(reloadName));
            if (chamberName && *chamberName)
                info->m_pAnimChamberWeapon = resolve(m_pHitman->GetAnimVariationHandle(chamberName));
        }
        if (!info->m_pAnimReloadWeapon)
        {
            const Glacier::ZAnimVariationHandle* fallback = nullptr;
            switch (weapon->GetWeaponTemplate()->GetWeaponType())
            {
            case Glacier::WT_PISTOL: fallback = &m_pHitman->m_pReloadPistolRight; break;
            case Glacier::WT_REVOLVER: fallback = &m_pHitman->m_pReloadRevolverRight; break;
            case Glacier::WT_SUBMACHINEGUN: fallback = &m_pHitman->m_pReloadSubMachineGunRight; break;
            case Glacier::WT_MACHINEGUN:
            case Glacier::WT_RIFLE: fallback = &m_pHitman->m_pReloadRifle; break;
            // Both PC jump-table arms read +0x260, not the pumpgun handle at +0x262.
            case Glacier::WT_PUMPGUN:
            case Glacier::WT_SHOTGUN: fallback = &m_pHitman->m_pReloadShotgun; break;
            case Glacier::WT_ROCKETLAUNCHER: fallback = &m_pHitman->m_pReloadRPG; break;
            default: break;
            }
            if (fallback)
                info->m_pAnimReloadWeapon = resolve(*fallback);
        }
        if (static_cast<unsigned int>(weapon->GetWeaponTemplate()->GetWeaponType()) <= Glacier::WT_REVOLVER)
            info->m_pAnimReloadOneHand = resolve(m_pHitman->m_pReloadGunOneHand);

        if (ZHM3ItemTool::GetHM3Type(weapon) == EHM3ItemType::eHM3Gun_NailGun_01)
        {
            info->m_pAnimReloadWeapon = resolve(m_pHitman->m_pReloadGunOneHand);
            info->m_pAnimReloadOneHand = resolve(m_pHitman->m_pReloadGunOneHand);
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
