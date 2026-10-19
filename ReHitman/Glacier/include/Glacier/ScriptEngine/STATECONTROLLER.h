#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ScriptEngine/FUNCTIONCONTROLLER.h>
#include <cstdint>


namespace Glacier
{
    struct _STATECONTROLLER;

    struct _STATECONTROLLER
    {
        const FUNCTIONCONTROLLER* m_pRun;
        const FUNCTIONCONTROLLER* m_pEnter;
        const FUNCTIONCONTROLLER* m_pDestroy;
        ProcessMessage_t ProcessMessage;
        const void* m_pFunctionsVirtualTable;
        const uint16_t m_lLevel;
        const uint16_t m_lScriptLevel;
        const _STATECONTROLLER* m_pParent;
        uint16_t* m_pSaveOffsets;
        const void* m_pUnresolvedTrailingData;
    };

    RE_VERIFY_SIZE(_STATECONTROLLER, 0x24);
    RE_VERIFY_OFFSET(_STATECONTROLLER, m_lLevel, 0x14);
    RE_VERIFY_OFFSET(_STATECONTROLLER, m_lScriptLevel, 0x16);
    RE_VERIFY_OFFSET(_STATECONTROLLER, m_pParent, 0x18);
    RE_VERIFY_OFFSET(_STATECONTROLLER, m_pSaveOffsets, 0x1C);
    RE_VERIFY_OFFSET(_STATECONTROLLER, m_pUnresolvedTrailingData, 0x20);

    using STATECONTROLLER = _STATECONTROLLER;
}