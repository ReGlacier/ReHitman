#include <SI/SI_Friskbox.h>
#include <BloodMoney/Background/ZFriskBox.h>

namespace Glacier
{
    namespace
    {
        Hitman::ZFriskBox* GetFriskBox(ZREF reference)
        {
            return static_cast<Hitman::ZFriskBox*>(ZGEOM::RefToPtr(reference));
        }
    }

    void Friskbox__Addguardtofriskbox(ZREF rFriskbox, ZREF rGuard)
    {
        if (auto* box = GetFriskBox(rFriskbox))
            box->AddGuardToFriskBox(rGuard);
    }

    void Friskbox__Removeguardfromfriskbox(ZREF rFriskbox, ZREF rGuard)
    {
        if (auto* box = GetFriskBox(rFriskbox))
            box->RemoveGuardFromFriskBox(rGuard);
    }

    void Friskbox__Setenabled(ZREF rFriskbox, bool enabled)
    {
        if (auto* box = GetFriskBox(rFriskbox))
            box->SetEnabled(enabled);
    }

    char Friskbox__Isenabled(ZREF rFriskbox)
    {
        auto* box = GetFriskBox(rFriskbox);
        return box ? box->IsEnabled() : 0;
    }

    char Friskbox__Playfriskokanimmirrored(ZREF rFriskbox, ZREF rActor)
    {
        auto* box = GetFriskBox(rFriskbox);
        return box ? box->PlayFriskOKAnimMirrored(rActor) : 0;
    }

    void Friskbox__Addsuitcase(ZREF rFriskbox, ZREF rSuitcase)
    {
        if (auto* box = GetFriskBox(rFriskbox))
            box->AddSuitcase(rSuitcase);
    }

    void Friskbox__Removesuitcase(ZREF rFriskbox, ZREF rSuitcase)
    {
        if (auto* box = GetFriskBox(rFriskbox))
            box->RemoveSuitcase(rSuitcase);
    }

    char Friskbox__Ishitmancarryingconfsuitcase(ZREF rFriskbox)
    {
        auto* box = GetFriskBox(rFriskbox);
        return box ? box->IsHitmanCarryingConfSuitcase() : 0;
    }

    void Friskbox__Setsuitcaseplaced(ZREF rFriskbox, ZREF rSuitcase)
    {
        if (auto* box = GetFriskBox(rFriskbox))
            box->SetSuitcasePlaced(rSuitcase);
    }

    char Friskbox__Issurrendweaponenabled(ZREF rFriskbox)
    {
        auto* box = GetFriskBox(rFriskbox);
        return box ? box->IsSurrendWeaponEnabled() : 0;
    }

    char Friskbox__Canpickupweaponsitems(ZREF rFriskbox)
    {
        auto* box = GetFriskBox(rFriskbox);
        return box ? box->CanPickupWeaponsItems() : 0;
    }

    void Friskbox__Sethitmanssuitcasechecked(ZREF rFriskbox, bool checked)
    {
        if (auto* box = GetFriskBox(rFriskbox))
            box->SetHitmansSuitcaseChecked(checked);
    }
}
