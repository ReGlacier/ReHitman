#include <SI/SI_Hm3Weapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>

namespace Glacier
{
    ZREF Hm3Weapon__Getweapontemplate(ZREF rWeapon)
    {
        auto* pWeapon = ref_cast<ZItemWeapon>(rWeapon);
        if (!pWeapon)
            return 0;

        auto* pTemplate = Hitman::ZHM3ItemTool::GetHM3ItemTemplateWeapon(pWeapon);
        return pTemplate ? pTemplate->GetRef() : 0;
    }

    int Hm3Weapon__Getweapontype(ZREF rWeapon)
    {
        auto* pGeom = ZGEOM::RefToPtr(rWeapon);
        if (!pGeom)
            return 0;

        ZASSERT(pGeom->IsDerivedFrom<ZItemTemplateWeapon>());
        auto* pTemplate = static_cast<ZItemTemplateWeapon*>(pGeom);
        switch (pTemplate->GetWeaponType())
        {
            case WT_PISTOL:
            case WT_REVOLVER:
                return 2;
            case WT_SUBMACHINEGUN:
                return 3;
            case WT_MACHINEGUN:
            case WT_RIFLE:
            case WT_PUMPGUN:
            case WT_SHOTGUN:
                return 4;
            default:
                return 1;
        }
    }

    double Hm3Weapon__Gettimebetweenshots(ZREF rWeapon)
    {
        auto* pTemplate = static_cast<ZItemTemplateWeapon*>(ZGEOM::RefToPtr(rWeapon));
        return pTemplate ? pTemplate->GetTimeBetweenShots() : 1.0;
    }

    int Hm3Weapon__Getweaponoperations(ZREF rWeapon)
    {
        auto* pTemplate = static_cast<ZItemTemplateWeapon*>(ZGEOM::RefToPtr(rWeapon));
        return pTemplate ? static_cast<int>(pTemplate->GetWeaponOperations()) : 0;
    }

    bool Hm3Weapon__Weaponfiresprojectiles(ZREF rWeapon)
    {
        auto* pWeapon = ref_cast<ZItemWeapon>(rWeapon);
        if (!pWeapon)
            return false;

        return Hitman::ZHM3ItemTool::GetHM3ItemTemplateWeapon(pWeapon)->CanFireProjectiles();
    }

    int Hm3Weapon__Getprojectilesinmagazine(ZREF rWeapon)
    {
        auto* pWeapon = ref_cast<ZItemWeapon>(rWeapon);
        return pWeapon ? pWeapon->GetProjectilesInMagazine() : 0;
    }

    bool Hm3Weapon__Emptyweapon(ZREF rWeapon)
    {
        if (!Hm3Weapon__Weaponfiresprojectiles(rWeapon))
            return false;

        auto* pWeapon = static_cast<ZItemWeapon*>(ZGEOM::RefToPtr(rWeapon));
        if (!pWeapon)
            return false;

        pWeapon->SetProjectilesInMagazine(0);
        pWeapon->SetBulletInChamber(false);
        return true;
    }

    bool Hm3Weapon__Setprojectilesinmagazine(ZREF rWeapon, char projectiles, bool enabled)
    {
        if (!Hm3Weapon__Weaponfiresprojectiles(rWeapon))
            return false;

        auto* pWeapon = static_cast<ZItemWeapon*>(ZGEOM::RefToPtr(rWeapon));
        if (!pWeapon)
            return false;

        pWeapon->SetProjectilesInMagazine(projectiles);
        pWeapon->SetBulletInChamber(enabled);
        return true;
    }

    bool Hm3Weapon__Weaponissmall(ZREF rWeapon)
    {
        auto* pWeapon = static_cast<ZItemWeapon*>(ZGEOM::RefToPtr(rWeapon));
        return pWeapon && static_cast<unsigned int>(pWeapon->GetWeaponTemplate()->GetWeaponType()) <= WT_SUBMACHINEGUN;
    }

    bool Hm3Weapon__Issniper(ZREF rWeapon)
    {
        auto* pWeapon = ref_cast<ZItemWeapon>(rWeapon);
        if (!pWeapon)
            return false;

        return Hitman::ZHM3ItemTool::GetHM3ItemTemplateWeapon(pWeapon)->HasSniperMode();
    }

    bool Hm3Weapon__Isdetectable(ZREF rWeapon)
    {
        auto* pContainer = ref_cast<Hitman::ZHM3ItemContainer>(rWeapon);
        return pContainer ? pContainer->IsDetectable() : false;
    }
}
