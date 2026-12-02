#include <SI/SI_Bloodtrail.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Debug/sCall_u.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    bool Bloodtrail__Isbloodtrail(ZREF rGeom)
    {
        auto* geom = ZGEOM::RefToPtr(rGeom);
        if (!geom)
        {
            ZMSG_CH(chScript, "ERROR: BloodTrail.IsBloodTrail pGeomObj is NULL");
            return false;
        }
        return geom->IsDerivedFrom<Hitman::ZBloodTrail>();
    }

    ZREF Bloodtrail__Getnexttrailpoint(ZREF rTrail)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_pTrailControl;
        auto* trail = static_cast<Hitman::ZBloodTrail*>(ZGEOM::RefToPtr(rTrail));
        control->GetElementByPointer(trail);
        auto* next = control->GetNextElementInTrail();
        return next ? next->GetRef() : 0;
    }

    int Bloodtrail__Gettrailnumber(ZREF rTrail)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_pTrailControl;
        return control->GetTrailByPointer(static_cast<Hitman::ZBloodTrail*>(ZGEOM::RefToPtr(rTrail)));
    }

    void Bloodtrail__Deactivatetrail(ZREF rTrail)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_pTrailControl;
        control->DeactivateTrail(static_cast<Hitman::ZBloodTrail*>(ZGEOM::RefToPtr(rTrail)));
    }
}
