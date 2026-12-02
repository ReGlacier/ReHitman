#pragma once

#include <Glacier/ReGlacier.h>
#include <cstdint>

namespace Glacier
{
    // Verified serialized prefix only; the type/count/controller tables follow this prefix.
    // Do not use sizeof(SSoundDataInfo) as the size of the complete bank information record.
    struct SSoundDataInfo
    {
        uint32_t m_lMappingMatrix;
        uint32_t m_StreamFilenameOffset;
        uint32_t m_DefaultGroup;
    };

    RE_VERIFY_OFFSET(SSoundDataInfo, m_lMappingMatrix, 0x0);
    RE_VERIFY_OFFSET(SSoundDataInfo, m_StreamFilenameOffset, 0x4);
    RE_VERIFY_OFFSET(SSoundDataInfo, m_DefaultGroup, 0x8);
}
