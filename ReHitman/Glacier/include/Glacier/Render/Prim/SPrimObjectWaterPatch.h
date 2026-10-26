#pragma once

#include <Glacier/Render/Prim/SPrimObject.h>
#include <Glacier/Render/Prim/SPrimHeaderStripWaterPatch.h>

namespace Glacier
{
    // PC render-object payload prefix through the UV scales; not the strip header.
    // The unused serialized tail is deliberately not projected into this view.
    struct SPrimObjectWaterPatch : SPrimObject
    {
        int32_t m_iXSegs;
        int32_t m_iZSegs;
        float m_fXSize;
        float m_fZSize;
        ZVector3 m_vPos;
        uint32_t m_lFlags;
        SWaterPatchSineWaveDesc m_pWavesDesc[4];
        uint32_t m_lGroupID;
        float m_fUOffset;
        float m_fVOffset;
        float m_fUScale;
        float m_fVScale;

    };
    RE_VERIFY_SIZE(SPrimObjectWaterPatch, 0xAC);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_iXSegs, 0x28);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_iZSegs, 0x2C);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_fXSize, 0x30);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_fZSize, 0x34);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_vPos, 0x38);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_pWavesDesc, 0x48);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_lGroupID, 0x98);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_fUOffset, 0x9C);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_fVOffset, 0xA0);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_fUScale, 0xA4);
    RE_VERIFY_OFFSET(SPrimObjectWaterPatch, m_fVScale, 0xA8);
}
