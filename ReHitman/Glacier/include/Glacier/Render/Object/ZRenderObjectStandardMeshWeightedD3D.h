#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Object/ZRenderObjectD3D.h>
#include <Glacier/Render/ZRIndexContainer.h>
#include <Glacier/Render/ZRVertexContainer.h>


namespace Glacier
{
    class ZRenderObjectStandardMeshWeightedD3D : public ZRenderObjectD3D
    {
    public:
        ~ZRenderObjectStandardMeshWeightedD3D() override;
        ZRenderObjectInstance* CreateInstance(ZBaseGeom* pBaseGeom) override;
        void Update() override;

        ZRenderObjectStandardMeshWeightedD3D(const ZPrimHandle& hPrim, ZRenderMaterialInstance* pMaterialInstance);

        ZRIndexContainer m_IndexContainer; // +0x10
        ZRVertexContainer m_VertexContainer; // +0x2C
    };
    RE_VERIFY_SIZE(ZRenderObjectStandardMeshWeightedD3D, 0x44);
    RE_VERIFY_OFFSET(ZRenderObjectStandardMeshWeightedD3D, m_IndexContainer, 0x10);
    RE_VERIFY_OFFSET(ZRenderObjectStandardMeshWeightedD3D, m_VertexContainer, 0x2C);
}
