#include <Glacier/Render/Object/ZRenderObjectInstanceWaterPatchD3D.h>
#include <Glacier/Render/Object/ZRenderObjectWaterPatchD3D.h>
#include <Glacier/Render/Prim/SPrimObjectWaterPatch.h>
#include <Glacier/Render/Prim/SVertexColorD3D.h>
#include <Glacier/Render/Light/ZRenderSoftwareLight.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRenderContext.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/ZRD3DStaticVB.h>
#include <Glacier/Render/ZRD3DStaticIB.h>
#include <Glacier/Render/ZRD3DDynamicVB.h>
#include <Glacier/Render/ZWaterManager.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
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

        // PC 0x4A1DA0 writes stream 2 as normal.xyz + height, never a source vertex.
        void FillWaterPatchGeometry(float* destination, const SVertexWaterPatchXenon* source,
            const SWaterPatchInst& patch, const ZMatrix& objectToWorld)
        {
            const int rowSize = patch.iXsegs + 1;
            const int count = rowSize * (patch.iZsegs + 1);
            for (int i = 0; i < count; ++i)
            {
                destination[4 * i] = 0.0f;
                destination[4 * i + 1] = 1.0f;
                destination[4 * i + 2] = 0.0f;
                destination[4 * i + 3] = 0.0f;
            }
            const float inverseSegX = 1.0f / patch.fSegSizeX;
            const float inverseSegZ = 1.0f / patch.fSegSizeZ;
            const auto clampIndex = [](int value, int maximum)
            {
                return value < 0 ? 0 : value > maximum ? maximum : value;
            };
            for (int rippleIndex = 0; rippleIndex < patch.iRipples; ++rippleIndex)
            {
                const auto& ripple = *patch.ripples[rippleIndex];
                const int minX = clampIndex(static_cast<int>((ripple.fXCenter - ripple.fRadius - patch.fXPos) * inverseSegX), patch.iXsegs);
                const int maxX = clampIndex(static_cast<int>((ripple.fXCenter + ripple.fRadius - patch.fXPos) * inverseSegX), patch.iXsegs);
                const int minZ = clampIndex(static_cast<int>((ripple.fZCenter - ripple.fRadius - patch.fZPos) * inverseSegZ), patch.iZsegs);
                const int maxZ = clampIndex(static_cast<int>((ripple.fZCenter + ripple.fRadius - patch.fZPos) * inverseSegZ), patch.iZsegs);
                for (int z = minZ; z <= maxZ; ++z)
                {
                    for (int x = minX; x <= maxX; ++x)
                    {
                        const int index = z * rowSize + x;
                        ZVector3 worldPosition(source[index].Pos);
                        TransformRootVector(worldPosition, objectToWorld.m0);
                        vadd(worldPosition, objectToWorld.p0);
                        const float offsetX = worldPosition.x - ripple.fXCenter;
                        const float offsetZ = worldPosition.z - ripple.fZCenter;
                        const float distanceSquared = offsetX * offsetX + offsetZ * offsetZ;
                        if (distanceSquared < ripple.fRadius * ripple.fRadius)
                        {
                            const float distance = std::sqrt(distanceSquared);
                            const float inverseDistance = 1.0f / distance;
                            const float phase = distance * ripple.fFrequency + ripple.fPhase;
                            const float amplitude = (1.0f - ripple.fOneOverRadius / inverseDistance) * ripple.fAmplitude;
                            const float slope = amplitude * ripple.fFrequency * std::cos(phase);
                            destination[4 * index] += inverseDistance * offsetX * slope;
                            destination[4 * index + 2] += inverseDistance * offsetZ * slope;
                            destination[4 * index + 3] += amplitude * std::sin(phase);
                        }
                    }
                }
            }
        }
    }

#ifdef REHITMAN_TESTS
    namespace WaterPatchRenderTestAccess
    {
        void FillGeometry(float* destination, const void* source, const SWaterPatchInst& patch, const ZMatrix& objectToWorld)
        {
            FillWaterPatchGeometry(destination, static_cast<const SVertexWaterPatchXenon*>(source), patch, objectToWorld);
        }
    }
#endif

    ZRenderObjectInstanceWaterPatchD3D::ZRenderObjectInstanceWaterPatchD3D(ZRenderObject* pRenderObject, ZBaseGeom* pBaseGeom, uint8_t bHighQualityLighting)
        : ZRenderObjectInstanceD3D(pRenderObject, pBaseGeom)
        , m_pWaterPatch(nullptr)
        , m_bHighQualityLighting(bHighQualityLighting)
    {
        const auto* pHeader = static_cast<const SPrimObjectWaterPatch*>(pRenderObject->m_hPrim);
        m_VertexContainer.Create(
            static_cast<uint32_t>((pHeader->m_iXSegs + 1) * (pHeader->m_iZSegs + 1)),
            m_bHighQualityLighting ? 3 * sizeof(SVertexColorD3D) : sizeof(SVertexColorD3D),
            ZSharedResourcesD3D::g_pInstance->m_pVertexAllocator,
            0u);
        // PC 0x4A1B60 shares the manager used by gameplay ripple producers.
        if (!g_pWaterManager)
            g_pWaterManager = ZUniMemory::New<ZWaterManager>();
        m_pWaterPatch = g_pWaterManager->AllocWaterPatch(this);
        if (m_pWaterPatch)
        {
            m_pWaterPatch->iXsegs = pHeader->m_iXSegs;
            m_pWaterPatch->iZsegs = pHeader->m_iZSegs;
            m_pWaterPatch->fSegSizeX = pHeader->m_fXSize / pHeader->m_iXSegs;
            m_pWaterPatch->fSegSizeZ = pHeader->m_fZSize / pHeader->m_iZSegs;
            ZMat3x3 transform;
            ZVector3 position(0.0f);
            if (pBaseGeom)
                pBaseGeom->GetMatPos(transform, position);
            m_pWaterPatch->fXPos = position.x + pHeader->m_vPos.x;
            m_pWaterPatch->fYPos = position.y;
            m_pWaterPatch->fZPos = position.z + pHeader->m_vPos.z;
            m_pWaterPatch->iRipples = 0;
        }
    }

    ZRenderObjectInstanceWaterPatchD3D::~ZRenderObjectInstanceWaterPatchD3D()
    {
        if (m_pWaterPatch)
            g_pWaterManager->FreeWaterPatch(this);
        m_VertexContainer.Release();
    }

    void ZRenderObjectInstanceWaterPatchD3D::Draw(ZRenderContext* pContext)
    {
        auto* pObject = RenderObject<ZRenderObjectWaterPatchD3D>();
        if (!pObject->m_VertexContainer.m_lNumVertices || !pObject->m_IndexContainer.m_pSubRanges)
            return;
        auto* pResources = ZSharedResourcesD3D::g_pInstance;
        auto* pDynamicVB = pResources->m_pDVB;
        auto* pSourceVertices = static_cast<const SVertexWaterPatchXenon*>(pObject->m_pSourceVertices);
        auto* pColorBuffer = pResources->m_pSVB->Interface();
        if (!pDynamicVB || !pSourceVertices || !pColorBuffer)
            return;

        uint32_t lVertexStart = 0;
        if (m_pWaterPatch)
        {
            auto* pDynamicVertices = static_cast<float*>(pDynamicVB->Lock(
                pObject->m_VertexContainer.m_lNumVertices, 4 * sizeof(float), lVertexStart));
            if (!pDynamicVertices)
                return;
            FillWaterPatchGeometry(pDynamicVertices, pSourceVertices, *m_pWaterPatch, pContext->m_ObjectToWorldMatrix);
            pDynamicVB->Unlock();
        }

        const uint32_t lDynamicVertexOffset = lVertexStart * 4 * sizeof(float);
        g_pd3dDevice->SetStreamSource(0u, pColorBuffer, pObject->m_VertexContainer.m_lVertexOffset, sizeof(SVertexWaterPatchXenon));
        g_pd3dDevice->SetStreamSource(1u, pColorBuffer, m_VertexContainer.m_lVertexOffset,
            m_bHighQualityLighting ? 3 * sizeof(SVertexColorD3D) : sizeof(SVertexColorD3D));
        g_pd3dDevice->SetStreamSource(2u, pDynamicVB->Interface(), lDynamicVertexOffset, 4 * sizeof(float));
        g_pd3dDevice->SetIndices(pResources->m_pSIB->Interface());
        DrawIndexedTriangles(&pObject->m_IndexContainer, pObject->m_VertexContainer.m_lNumVertices,
            reinterpret_cast<ZRenderWintelD3D*>(pContext->m_pRender), 0u);
    }

    void ZRenderObjectInstanceWaterPatchD3D::UpdateLight(const SUpdateLightData* pUpdateLightData, uint32_t lNumLights)
    {
        UpdateVertexLight(pUpdateLightData, lNumLights);
    }

    void ZRenderObjectInstanceWaterPatchD3D::UpdateVertices()
    {
        if (m_pWaterPatch)
            g_pWaterManager->UpdateRippleInfo(m_pWaterPatch);
    }

    void ZRenderObjectInstanceWaterPatchD3D::UpdateVertexLight(const SUpdateLightData* pUpdateLightData, uint32_t lNumLights)
    {
        if (!m_VertexContainer.m_lNumVertices)
            return;
        auto* pBuffer = static_cast<uint8_t*>(ZSharedResourcesD3D::g_pInstance->m_pSVB->LockedData());
        if (!pBuffer)
            return;
        auto* pDst = reinterpret_cast<SVertexColorD3D*>(pBuffer + m_VertexContainer.m_lVertexOffset);
        const auto* pObject = RenderObject<ZRenderObjectWaterPatchD3D>();
        const auto* pHeader = static_cast<const SPrimObjectWaterPatch*>(pObject->m_hPrim);
        auto* pSource = static_cast<const SVertexWaterPatchXenon*>(pObject->m_pSourceVertices);
        // PC 0x4A25A0 forces software lighting and removes bits 0x2000/0x80 first.
        const uint32_t drawMode = (pHeader->lDrawMode & 0xFFFFDF7Fu) | 0x80u;
        uint32_t remaining = m_VertexContainer.m_lNumVertices;
        while (remaining)
        {
            const uint32_t count = remaining < 32u ? remaining : 32u;
            auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
            // PC 0x4A13F0: flat +Y normals and half-intensity authored color.
            for (uint32_t i = 0; i < count; ++i)
            {
                const auto& vertex = pSource[i];
                arrays.aSrcPX[i] = vertex.Pos[0];
                arrays.aSrcPY[i] = vertex.Pos[1];
                arrays.aSrcPZ[i] = vertex.Pos[2];
                arrays.aSrcNX[i] = 0.0f;
                arrays.aSrcNY[i] = 1.0f;
                arrays.aSrcNZ[i] = 0.0f;
                arrays.aSrcCA[i] = static_cast<float>((vertex.Col >> 24) & 0xFFu) / 255.0f * 0.5f;
                arrays.aSrcCR[i] = static_cast<float>((vertex.Col >> 16) & 0xFFu) / 255.0f * 0.5f;
                arrays.aSrcCG[i] = static_cast<float>((vertex.Col >> 8) & 0xFFu) / 255.0f * 0.5f;
                arrays.aSrcCB[i] = static_cast<float>(vertex.Col & 0xFFu) / 255.0f * 0.5f;
            }
            if (m_bHighQualityLighting)
                ZRenderSoftwareLight::CalcLightHQ(count, pUpdateLightData, lNumLights, drawMode, false);
            else
                ZRenderSoftwareLight::CalcLight(count, pUpdateLightData, lNumLights, drawMode, true);

            const auto packChannel = [](float value) -> uint32_t
            {
                return static_cast<uint32_t>(static_cast<double>(value) * 255.0 + 0.5);
            };
            const auto packDirection = [](float value) -> uint32_t
            {
                const int component = static_cast<int>((static_cast<double>(value) + 1.0) * 127.5);
                return component < 0 ? 0u : component > 255 ? 255u : static_cast<uint32_t>(component);
            };
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint32_t alpha = packChannel(arrays.aSrcCA[i]) << 24;
                const uint32_t color = alpha | (packChannel(arrays.aDstCR[i]) << 16)
                    | (packChannel(arrays.aDstCG[i]) << 8) | packChannel(arrays.aDstCB[i]);
                if (m_bHighQualityLighting)
                {
                    // PC 0x4A24D0 -> 0x49D850: diffuse, direction, ambient.
                    pDst[3 * i].c = color;
                    pDst[3 * i + 1].c = (packDirection(arrays.aDirX[i]) << 16)
                        | (packDirection(arrays.aDirY[i]) << 8) | packDirection(arrays.aDirZ[i]);
                    pDst[3 * i + 2].c = alpha | (packChannel(arrays.aAmbCR[i]) << 16)
                        | (packChannel(arrays.aAmbCG[i]) << 8) | packChannel(arrays.aAmbCB[i]);
                }
                else
                    pDst[i].c = color;
            }
            pSource += count;
            pDst += count * (m_bHighQualityLighting ? 3 : 1);
            remaining -= count;
        }
    }
}
