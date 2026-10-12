#include <BloodMoney/Game/UI/CUIAction.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>

namespace Hitman
{
    // PC 0x5D3C10
    Glacier::ZREF AddCUIAction(
        Glacier::ZGEOM* pTarget,
        const char* pszLocalizedAction,
        const char* pszActionName,
        int iActionType,
        Glacier::ZMSGID msgCommand,
        Glacier::ZREF rReceiver,
        int iPriority,
        int iRange)
    {
        auto* pEvent = pTarget->AddEvent("ZGEOM_Action");
        if (!pEvent)
            return 0;

        auto* pAction = static_cast<Glacier::ZAction*>(pEvent);
        pAction->Initialize(
            pszLocalizedAction,
            pszActionName,
            static_cast<Glacier::EActionType>(iActionType),
            msgCommand,
            rReceiver,
            iPriority,
            iRange,
            0);
        return pAction->GetRef();
    }

    // PC 0x5D3BA0
    void RemoveCUIAction(Glacier::ZGEOM* pTarget, const char* pszActionName)
    {
        const Glacier::ZMSGID msgRemoveNamedAction = Glacier::g_pEngineData->RegisterZMsg(
            "RemoveNamedAction", 0, __FILE__, __LINE__);
        pTarget->SendCommand(
            msgRemoveNamedAction,
            const_cast<char*>(pszActionName),
            nullptr);
    }
}
