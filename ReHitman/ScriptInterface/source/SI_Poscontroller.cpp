#include <SI/SI_Poscontroller.h>
#include <BloodMoney/Game/OnLevel/ZM13PosController.h>

namespace Glacier
{
    void Poscontroller__Addactor(ZREF rPosController, ZREF rActor)
    {
        auto* pController = static_cast<Hitman::ZM13PosController*>(ZEventBase::RefToPtr(rPosController));
        if (pController)
        {
            auto* pActor = ZGEOM::RefToPtr(rActor);
            if (pActor)
                pController->AddActor(pActor);
        }
    }

    void Poscontroller__Removeactor(ZREF rPosController, ZREF rActor)
    {
        auto* pController = static_cast<Hitman::ZM13PosController*>(ZEventBase::RefToPtr(rPosController));
        if (pController)
        {
            auto* pActor = ZGEOM::RefToPtr(rActor);
            if (pActor)
                pController->RemoveActor(pActor);
        }
    }

    v3 Poscontroller__Getposition(ZREF rPosController, ZREF rActor)
    {
        auto* controller = static_cast<Hitman::ZM13PosController*>(ZEventBase::RefToPtr(rPosController));
        auto* actor = ZGEOM::RefToPtr(rActor);
        if (!controller || !actor)
            return {};
        v3 position;
        controller->GetPosition(actor, position);
        return position;
    }
}
