#include <Glacier/Render/Object/ZRenderObjectWaterPatchD3D.h>
#include <Glacier/Render/Object/ZRenderObjectInstanceWaterPatchD3D.h>
#include <Glacier/Render/Prim/SPrimObjectWaterPatch.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/ZRD3DStaticVB.h>
#include <Glacier/Render/ZRD3DStaticIB.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Glacier
{
    namespace
    {
        struct SVertexWaterPatchXenon
        {
            float Pos[3];
            uint32_t Col;
            float Tex[2];
            float Tan[3];
            float Bin[3];
        };
        RE_VERIFY_SIZE(SVertexWaterPatchXenon, 0x30);
        RE_VERIFY_OFFSET(SVertexWaterPatchXenon, Col, 0x0C);
        RE_VERIFY_OFFSET(SVertexWaterPatchXenon, Tex, 0x10);
        RE_VERIFY_OFFSET(SVertexWaterPatchXenon, Tan, 0x18);
        RE_VERIFY_OFFSET(SVertexWaterPatchXenon, Bin, 0x24);
    }

    ZRenderObjectWaterPatchD3D::ZRenderObjectWaterPatchD3D(const ZPrimHandle& hPrim, ZRenderMaterialInstance* pMaterialInstance)
        : ZRenderObjectD3D(hPrim, pMaterialInstance)
        , m_pSourceVertices(nullptr)
        , m_bHighQualityLighting(0)
    {
        const auto* pHeader = static_cast<const SPrimObjectWaterPatch*>(hPrim);
        const uint32_t lXVerts = static_cast<uint32_t>(pHeader->m_iXSegs + 1);
        const uint32_t lZVerts = static_cast<uint32_t>(pHeader->m_iZSegs + 1);
        const uint32_t lVertices = lXVerts * lZVerts;
        const uint32_t lIndices = static_cast<uint32_t>(pHeader->m_iXSegs * pHeader->m_iZSegs * 6);

        auto* pVertices = static_cast<SVertexWaterPatchXenon*>(ZUniMemory::Allocate(sizeof(SVertexWaterPatchXenon) * lVertices));
        m_pSourceVertices = pVertices;
        const float xStep = pHeader->m_fXSize / pHeader->m_iXSegs;
        const float zStep = pHeader->m_fZSize / pHeader->m_iZSegs;
        const float uStep = pHeader->m_fUScale / pHeader->m_iXSegs;
        const float vStep = pHeader->m_fVScale / pHeader->m_iZSegs;
        float zPos = pHeader->m_vPos.z;
        float v = pHeader->m_fVOffset;
        for (uint32_t z = 0; z < lZVerts; ++z)
        {
            float xPos = pHeader->m_vPos.x;
            float u = pHeader->m_fUOffset;
            for (uint32_t x = 0; x < lXVerts; ++x)
            {
                SVertexWaterPatchXenon& vertex = pVertices[z * lXVerts + x];
                vertex = {};
                vertex.Pos[0] = xPos;
                vertex.Pos[1] = pHeader->m_vPos.y;
                vertex.Pos[2] = zPos;
                vertex.Col = 0xFFFFFFFFu;
                vertex.Tex[0] = u;
                vertex.Tex[1] = v;
                vertex.Tan[0] = 1.0f;
                vertex.Bin[2] = 1.0f;
                xPos += xStep;
                u += uStep;
            }
            zPos += zStep;
            v += vStep;
        }

        m_VertexContainer.Create(lVertices, sizeof(SVertexWaterPatchXenon), ZSharedResourcesD3D::g_pInstance->m_pVertexAllocator, 0u);
        if (m_VertexContainer.m_lNumVertices)
        {
            auto* pVertexBuffer = static_cast<uint8_t*>(ZSharedResourcesD3D::g_pInstance->m_pSVB->LockedData());
            memcpy(pVertexBuffer + m_VertexContainer.m_lVertexOffset, pVertices, sizeof(SVertexWaterPatchXenon) * lVertices);
        }

        m_IndexContainer.Create(lIndices, ZSharedResourcesD3D::g_pInstance->m_pIndexAllocator, 0u);
        if (!m_IndexContainer.m_pSubRanges)
            return;

        auto* pIndexBuffer = static_cast<uint16_t*>(ZSharedResourcesD3D::g_pInstance->m_pSIB->LockedData());
        ZASSERT(m_IndexContainer.m_lSubRangeCount);
        auto* pIndices = pIndexBuffer + m_IndexContainer.m_pSubRanges[0].m_lIndexOffset;
        uint32_t i = 0;
        for (int z = 0; z < pHeader->m_iZSegs; ++z)
        {
            for (int x = 0; x < pHeader->m_iXSegs; ++x)
            {
                const uint16_t a = static_cast<uint16_t>(z * lXVerts + x);
                const uint16_t b = static_cast<uint16_t>(a + 1);
                const uint16_t c = static_cast<uint16_t>(a + lXVerts);
                const uint16_t d = static_cast<uint16_t>(c + 1);
                pIndices[i++] = a; pIndices[i++] = b; pIndices[i++] = c;
                pIndices[i++] = c; pIndices[i++] = b; pIndices[i++] = d;
            }
        }
        ZASSERT(i == lIndices);
    }

    ZRenderObjectWaterPatchD3D::~ZRenderObjectWaterPatchD3D()
    {
        // VERIFIED WITH PC AT 0x4A12E0
        ZUniMemory::Free(m_pSourceVertices);
        m_pSourceVertices = nullptr;
        m_VertexContainer.Release();
        m_IndexContainer.Release();
    }

    ZRenderObjectInstance* ZRenderObjectWaterPatchD3D::CreateInstance(ZBaseGeom* pBaseGeom)
    {
        return ZUniMemory::New<ZRenderObjectInstanceWaterPatchD3D>(this, pBaseGeom, m_bHighQualityLighting);
    }
}
