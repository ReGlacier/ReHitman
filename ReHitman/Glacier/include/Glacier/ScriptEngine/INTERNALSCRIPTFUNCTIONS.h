#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ScriptEngine/Fwd.h>


namespace Glacier
{
    struct _INTERNALSCRIPTFUNCTIONS
    {
        // In the DLL: current state. In engine ISF: address of the DLL's Z_ISF table.
        _ScriptState* RunningThread;
    };
    RE_VERIFY_SIZE(_INTERNALSCRIPTFUNCTIONS, 4);

    using INTERNALSCRIPTFUNCTIONS = _INTERNALSCRIPTFUNCTIONS;
}