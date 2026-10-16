#include <SI/SI_Zusepoint.h>
#include <BloodMoney/Game/OnLevel/ZUsePoint.h>

namespace Glacier
{
    void Zusepoint__Lock(ZREF rUsePoint)
    {
        auto* pGeom = ZGEOM::RefToPtr(rUsePoint);
        if (pGeom->IsDerivedFrom<Hitman::ZUsePoint>())
            static_cast<Hitman::ZUsePoint*>(pGeom)->m_bLocked = true;
        else
            ZWARN3("Lock: Usepoint function called on non-usepoint geom: %s", pGeom->Name());
    }

    void Zusepoint__Unlock(ZREF rUsePoint)
    {
        auto* pGeom = ZGEOM::RefToPtr(rUsePoint);
        if (pGeom->IsDerivedFrom<Hitman::ZUsePoint>())
            static_cast<Hitman::ZUsePoint*>(pGeom)->m_bLocked = false;
        else
            ZWARN3("Unlock: Usepoint function called on non-usepoint geom: %s", pGeom->Name());
    }

    void Zusepoint__Changeprobability(ZREF rUsePoint, float probability)
    {
        auto* pGeom = ZGEOM::RefToPtr(rUsePoint);
        if (pGeom->IsDerivedFrom<Hitman::ZUsePoint>())
            static_cast<Hitman::ZUsePoint*>(pGeom)->m_fProbability = probability;
        else
            ZWARN3("ChangeProbability: Usepoint function called on non-usepoint geom: %s", pGeom->Name());
    }

    void Zusepoint__Relocate(ZREF rUsePoint)
    {
        auto* pGeom = ZGEOM::RefToPtr(rUsePoint);
        if (pGeom->IsDerivedFrom<Hitman::ZUsePoint>())
            static_cast<Hitman::ZUsePoint*>(pGeom)->Relocate();
        else
            ZWARN3("Relocate: Usepoint function called on non-usepoint geom: %s", pGeom->Name());
    }

    bool Zusepoint__Islocked(ZREF rUsePoint)
    {
        auto* pGeom = ZGEOM::RefToPtr(rUsePoint);
        if (pGeom->IsDerivedFrom<Hitman::ZUsePoint>())
            return static_cast<Hitman::ZUsePoint*>(pGeom)->m_bLocked;
        ZWARN3("IsLocked: Usepoint function called on non-usepoint geom: %s", pGeom->Name());
        return false;
    }
}
