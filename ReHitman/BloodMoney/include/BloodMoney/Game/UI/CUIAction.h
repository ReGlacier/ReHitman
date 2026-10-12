#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ZREF.h>
#include <Glacier/ZMessageResolver.h>

namespace Glacier
{
    class ZGEOM;
}

namespace Hitman
{
    Glacier::ZREF AddCUIAction(
        Glacier::ZGEOM* pTarget,
        const char* pszLocalizedAction,
        const char* pszActionName,
        int iActionType,
        Glacier::ZMSGID msgCommand,
        Glacier::ZREF rReceiver,
        int iPriority,
        int iRange);

    void RemoveCUIAction(Glacier::ZGEOM* pTarget, const char* pszActionName);
}
