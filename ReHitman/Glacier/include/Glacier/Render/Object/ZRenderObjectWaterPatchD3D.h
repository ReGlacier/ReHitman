#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Object/ZRenderObjectD3D.h>
#include <Glacier/Render/ZRIndexContainer.h>
#include <Glacier/Render/ZRVertexContainer.h>
#include <cstdint>

namespace Glacier
{
    class ZRenderObjectWaterPatchD3D : public ZRenderObjectD3D
    {
    public:
        ~ZRenderObjectWaterPatchD3D() override;
        ZRenderObjectInstance* CreateInstance(ZBaseGeom* pBaseGeom) override;

        ZRenderObjectWaterPatchD3D(const ZPrimHandle& hPrim, ZRenderMaterialInstance* pMaterialInstance);

        void* m_pSourceVertices; // +0x10, retained CPU vertices (stride 0x30)
        RE_ADD_PADDING(4); // +0x14, unused by the PC water-object lifecycle
        ZRIndexContainer m_IndexContainer; // +0x18
        ZRVertexContainer m_VertexContainer; // +0x34
        RE_ADD_PADDING(1); // +0x4C, unused by the PC water-object lifecycle
        uint8_t m_bHighQualityLighting; // +0x4D
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(ZRenderObjectWaterPatchD3D, 0x50); // Verified PC alloc
    RE_VERIFY_OFFSET(ZRenderObjectWaterPatchD3D, m_pSourceVertices, 0x10);
    RE_VERIFY_OFFSET(ZRenderObjectWaterPatchD3D, m_IndexContainer, 0x18);
    RE_VERIFY_OFFSET(ZRenderObjectWaterPatchD3D, m_VertexContainer, 0x34);
    RE_VERIFY_OFFSET(ZRenderObjectWaterPatchD3D, m_bHighQualityLighting, 0x4D);
}
