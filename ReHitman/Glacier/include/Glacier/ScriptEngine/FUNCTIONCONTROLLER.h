#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ScriptEngine/Fwd.h>
#include <cstdint>


namespace Glacier
{
    using EntryPoint_t = float(*)(_ScriptState*); // DronCode: yep, I guess it's ok

    struct _FUNCTIONCONTROLLER 
    {
        EntryPoint_t m_pEntryPoint;
        uint16_t m_lFrameSize;
        uint16_t m_lDataSize;
        uint16_t* m_pSaveOffsets;
        const void* m_pUnresolvedTrailingData;
    };
    RE_VERIFY_SIZE(_FUNCTIONCONTROLLER, 0x10);
    RE_VERIFY_OFFSET(_FUNCTIONCONTROLLER, m_lFrameSize, 0x04);
    RE_VERIFY_OFFSET(_FUNCTIONCONTROLLER, m_lDataSize, 0x06);
    RE_VERIFY_OFFSET(_FUNCTIONCONTROLLER, m_pSaveOffsets, 0x08);
    RE_VERIFY_OFFSET(_FUNCTIONCONTROLLER, m_pUnresolvedTrailingData, 0x0C);

    using FUNCTIONCONTROLLER = _FUNCTIONCONTROLLER;
}
