#include <SI/SI_Guardquartercontroller.h>

#include <BloodMoney/Game/ZGuardQuarterController.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGEOM.h>

namespace Glacier
{
    namespace
    {
        Hitman::ZGuardQuarterController* GetGuardQuarterController(ZREF reference)
        {
            return static_cast<Hitman::ZGuardQuarterController*>(ZEventBuffer::Instance().ConvEventRefToPtr(reference));
        }
    }

    void Guardquartercontroller__Initializeweaponstorage(ZREF rGuardQuarterControl, ZREF rWeapon)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->InitializeWeaponStorage(rWeapon);
    }

    void Guardquartercontroller__Registeractor(ZREF rGuardQuarterControl, ZREF rActor)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->RegisterActor(rActor);
    }

    void Guardquartercontroller__Delegatetask(ZREF rGuardQuarterControl, sGQCTask task)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->DelegateTask(task);
    }

    void Guardquartercontroller__Taskdone(ZREF rGuardQuarterControl, ZREF rActor)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->TaskDone(rActor);
    }

    void Guardquartercontroller__Accepttask(ZREF rGuardQuarterControl, sGQCTask task)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->AcceptTask(task);
    }

    void Guardquartercontroller__Actornotavailable(ZREF rGuardQuarterControl, ZREF rActor)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->ActorNotAvailable(rActor);
    }

    ZREF Guardquartercontroller__Getclosestbodybagbox(ZREF rGuardQuarterControl, ZREF rGeom)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
        {
            if (auto* geom = ZGEOM::RefToPtr(rGeom))
                return controller->GetClosestBodyBagBox(geom);
        }
        return 0;
    }

    void Guardquartercontroller__Decreasebodybagboxcapacity(ZREF rGuardQuarterControl, ZREF rBodyBagBox)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->DecreaseBodyBagBoxCapacity(rBodyBagBox);
    }

    bool Guardquartercontroller__Canaddweapontostorage(ZREF rGuardQuarterControl, ZREF rWeapon)
    {
        auto* controller = GetGuardQuarterController(rGuardQuarterControl);
        return controller ? controller->CanAddWeaponToStorage(rWeapon) : false;
    }

    void Guardquartercontroller__Placeweaponinstorage(ZREF rGuardQuarterControl, ZREF rWeapon)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->PlaceWeaponInStorage(rWeapon);
    }

    void Guardquartercontroller__Removeweaponfromstorage(ZREF rGuardQuarterControl, ZREF rWeapon)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->RemoveWeaponFromStorage(rWeapon);
    }

    void Guardquartercontroller__Getstorageposdirref(ZREF rGuardQuarterControl, v3& position, v3& direction, ZREF& rStorageRef)
    {
        if (auto* controller = GetGuardQuarterController(rGuardQuarterControl))
            controller->GetStoragePosDirRef(position, direction, rStorageRef);
    }

    bool Guardquartercontroller__Isweaponinstorage(ZREF rGuardQuarterControl, ZREF rWeapon)
    {
        auto* controller = GetGuardQuarterController(rGuardQuarterControl);
        return controller ? controller->IsWeaponInStorage(rWeapon) : false;
    }

    ZREF Guardquartercontroller__Getweaponreffromstorage(ZREF rGuardQuarterControl, ZREF rWeapon)
    {
        auto* controller = GetGuardQuarterController(rGuardQuarterControl);
        return controller ? controller->GetWeaponRefFromStorage(rWeapon) : 0;
    }
}
