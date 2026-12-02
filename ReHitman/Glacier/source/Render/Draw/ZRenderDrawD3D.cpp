#include <Glacier/Render/Draw/ZRenderDrawD3D.h>
#include <Glacier/Render/View/ZRenderViewD3D.h>
#include <Glacier/Render/Entry/ZRenderEntryBones.h>
#include <Glacier/Render/Entry/ZRenderEntrySprite.h>
#include <Glacier/Render/Entry/ZRenderEntryLists.h>
#include <Glacier/Render/Cmd/ZCmdList.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRenderContext.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRenderX86.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/Render/ZViewSpace.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/ZWaterManager.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/System/ZSysMem.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZCTRLIKLNKOBJ.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Material/ZRenderMaterialSubClass.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/Prim/SPrimLight.h>
#include <Glacier/Render/Prim/SPrimLightEnvironment.h>
#include <Glacier/Render/Prim/SPrimLightOmni.h>
#include <Glacier/Render/Prim/SPrimLightSpot.h>
#include <Glacier/Render/Prim/ZPrimHandle.h>
#include <Glacier/Render/PostFilter/ZPostFilter.h>
#include <Glacier/Render/View/ZRenderView.h>
#include <Glacier/ZUniMemory.h>
#include <algorithm>
#include <cmath>
#include <cstring>


namespace Glacier
{
    // Shared by Update and command-execution regressions; no engine interface/layout change.
    void ExecuteRenderCommandsD3D(ZRender* pRender, const ZCmdList& commands);

    namespace
    {
        struct ZCommandArena
        {
            ZCmdList m_List{};
            char* m_pStorage{ nullptr };

            ~ZCommandArena()
            {
                ZUniMemory::Free(m_pStorage);
            }

            void Init()
            {
                if (!m_pStorage)
                {
                    m_pStorage = static_cast<char*>(ZUniMemory::Allocate(0x40000));
                    m_List.m_pBufferEnd = m_pStorage + 0x40000;
                }
                m_List.m_lPreTransactionNrCmds = 0;
                m_List.m_pPreTransactionCurrent = m_pStorage;
                m_List.m_lNrCmds = 0;
                m_List.m_pCurrent = m_pStorage;
                m_List.m_Buffer = m_pStorage;
            }
        };


        struct SReducedBoneLight
        {
            ZVector3 m_vColor;
            ZVector3 m_vDirection;
            float m_fIntensity;
        };

        void ReduceBoneLight(SReducedBoneLight* pLights, uint32_t& lNumLights,
                             const ZVector3& vColor, const ZVector3& vDirection)
        {
            SReducedBoneLight& light = pLights[lNumLights++];
            light.m_vColor = vColor;
            light.m_vDirection = vDirection;
            light.m_fIntensity = static_cast<float>((static_cast<double>(vColor.y) + vColor.x) + vColor.z);
            if (lNumLights < 4)
                return;

            uint32_t lWeakest = 0;
            float fWeakestIntensity = 9.9999997e37f;
            for (uint32_t i = 0; i < 4; ++i)
            {
                if (pLights[i].m_fIntensity < fWeakestIntensity)
                {
                    lWeakest = i;
                    fWeakestIntensity = pLights[i].m_fIntensity;
                }
            }

            // PC retains slot zero even when all other directions oppose the weakest.
            uint32_t lMerge = 0;
            float fBestDot = 0.0f;
            for (uint32_t i = 0; i < 4; ++i)
            {
                if (i == lWeakest)
                    continue;
                const double fDot = static_cast<double>(pLights[i].m_vDirection.y) * pLights[lWeakest].m_vDirection.y
                    + static_cast<double>(pLights[i].m_vDirection.z) * pLights[lWeakest].m_vDirection.z
                    + static_cast<double>(pLights[i].m_vDirection.x) * pLights[lWeakest].m_vDirection.x;
                if (fDot > fBestDot)
                {
                    fBestDot = static_cast<float>(fDot);
                    lMerge = i;
                }
            }

            pLights[lMerge].m_vColor += pLights[lWeakest].m_vColor;
            vscalar(pLights[lWeakest].m_vDirection.Get(), pLights[lWeakest].m_fIntensity);
            vscalar(pLights[lMerge].m_vDirection.Get(), pLights[lMerge].m_fIntensity);
            pLights[lMerge].m_vDirection += pLights[lWeakest].m_vDirection;
            ZVector3& vMergedDirection = pLights[lMerge].m_vDirection;
            if (vMergedDirection.x != 0.0f || vMergedDirection.y != 0.0f || vMergedDirection.z != 0.0f)
            {
                const double fInverseLength = 1.0 / std::sqrt(
                    static_cast<double>(vMergedDirection.x) * vMergedDirection.x
                    + static_cast<double>(vMergedDirection.y) * vMergedDirection.y
                    + static_cast<double>(vMergedDirection.z) * vMergedDirection.z);
                vMergedDirection.x = static_cast<float>(vMergedDirection.x * fInverseLength);
                vMergedDirection.y = static_cast<float>(vMergedDirection.y * fInverseLength);
                vMergedDirection.z = static_cast<float>(vMergedDirection.z * fInverseLength);
            }
            pLights[lMerge].m_fIntensity += pLights[lWeakest].m_fIntensity;
            if (lWeakest != 3)
                pLights[lWeakest] = pLights[3];
            lNumLights = 3;
        }

        ZVector3 ColorFromD3D(uint32_t lColor, float fScale, float fNormalization)
        {
            return {
                static_cast<float>(static_cast<double>((lColor >> 16) & 0xFF) * fScale * fNormalization),
                static_cast<float>(static_cast<double>((lColor >> 8) & 0xFF) * fScale * fNormalization),
                static_cast<float>(static_cast<double>(lColor & 0xFF) * fScale * fNormalization)
            };
        }

        struct SurfaceState
        {
            IDirect3DSurface9* m_pRenderTarget;
            IDirect3DSurface9* m_pDepthStencil;
            D3DVIEWPORT9 m_Viewport;
        };

        void DrawCommandObjects(ZRenderObjectInstance** ppObjects, uint32_t lCount,
                                uint32_t lLayer, ZRenderContext* pContext)
        {
            uint32_t first = 0;
            while (first < lCount)
            {
                auto* pSubClass = ppObjects[first]->m_pRenderObject->m_pMaterialInstance->m_pMaterialSubClass;
                uint32_t end = first + 1;
                while (end < lCount && ppObjects[end]->m_pRenderObject->m_pMaterialInstance->m_pMaterialSubClass == pSubClass)
                    ++end;
                const uint32_t lPasses = pSubClass->Begin(lLayer, pContext);
                for (uint32_t lPass = 0; lPass < lPasses; ++lPass)
                {
                    pSubClass->BeginPass(lPass, pContext);
                    uint32_t materialFirst = first;
                    while (materialFirst < end)
                    {
                        auto* pMaterial = ppObjects[materialFirst]->m_pRenderObject->m_pMaterialInstance;
                        uint32_t materialEnd = materialFirst + 1;
                        while (materialEnd < end && ppObjects[materialEnd]->m_pRenderObject->m_pMaterialInstance == pMaterial)
                            ++materialEnd;
                        pMaterial->Begin(pContext);
                        pMaterial->Draw(ppObjects + materialFirst, materialEnd - materialFirst, pContext);
                        pMaterial->End();
                        materialFirst = materialEnd;
                    }
                    pSubClass->EndPass();
                }
                pSubClass->End();
                first = end;
            }
        }
    }

    ZRenderDrawD3D::ZRenderDrawD3D()
        : ZRenderDraw()
    {
        // Do nothing
    }

    void ZRenderDrawD3D::InitAllocation()
    {
        memset(m_apRenderEntryLookup, 0, sizeof(m_apRenderEntryLookup));
    }

    void ZRenderDrawD3D::BeginFrame()
    {
        m_DecalMarks.BeginFrame();
        ZRenderDraw::BeginFrame();

        ZVolumeList volumeList{};
        ZBaseGeomVolume** ppVolumes = volumeList.BeginGroup(nullptr);
        ZBaseGeomVolume cameraVolumes[16]{};
        uint32_t lNumCameras = 0;

        for (uint32_t viewIndex = 0; viewIndex < m_Views.Count(); ++viewIndex)
        {
            ZRenderViewBase* pViewBase = *m_Views.Get(viewIndex);
            auto* pView = static_cast<ZRenderView*>(pViewBase);
            for (uint32_t cameraIndex = 0; cameraIndex < pView->m_Cameras.Count(); ++cameraIndex)
            {
                ZASSERT(lNumCameras < 16);
                if (lNumCameras >= 16)
                    break;

                ZCAMERA* pCamera = *pView->m_Cameras.Get(cameraIndex);
                const uint32_t* pViewport = pView->Viewport();
                pCamera->SetCam6ClipPlanes(
                    pCamera->FOV,
                    pCamera->Near,
                    pCamera->Far,
                    static_cast<int>(pViewport[2] - pViewport[0]),
                    static_cast<int>(pViewport[3] - pViewport[1]),
                    g_pSysInterface->WindowFirst->PixelAspectXY());

                ZBaseGeomVolume& volume = cameraVolumes[lNumCameras];
                pCamera->GetRootTM(volume.m_RootPosition.m0, volume.m_RootPosition.p0);
                volume.m_pBaseGeom = pCamera->BaseGeom();
                ppVolumes[lNumCameras] = &volume;
                ++lNumCameras;
            }
        }

        volumeList.EndGroup(lNumCameras);
        ZRenderEntryLists entryLists;
        ZRenderEntry* apRenderEntries[16]{};
        float vObserver[3]{};
        CreateRenderEntries(apRenderEntries, 16, &volumeList, &entryLists, nullptr, vObserver, 0.0f);
    }

    void ZRenderDrawD3D::Update(ZRender* pRender)
    {
        m_lLightBoneSelfShadowCount = 0;
        ZRenderView* apViews[32]{};
        uint32_t lNumViews = 0;
        for (uint32_t i = 0; i < m_Views.Count(); ++i)
        {
            ZRenderViewBase* pView = *m_Views.Get(i);
            if (pView && pView->m_pRender == pRender)
            {
                ZASSERT(lNumViews < 32);
                if (lNumViews == 32)
                    break;
                apViews[lNumViews++] = static_cast<ZRenderView*>(pView);
            }
        }
        static_cast<ZRenderX86*>(pRender)->m_pContext->m_pRender = pRender;

        ZRenderEntryMap entryReuse;
        for (uint32_t i = 0; i < m_lRenderEntriesCount; ++i)
        {
            ZRenderEntry* pEntry = m_apRenderEntries[i];
            if (pEntry && (pEntry->m_lControl & ZRenderEntry::RE_ADDTOREUSE) != 0)
            {
                if (pEntry->GetType() != ZRenderEntry::RT_SPRITE)
                    entryReuse.Add(pEntry->GetPrim(), pEntry);
                else
                {
                    auto* pSpriteEntry = static_cast<ZRenderEntrySprite*>(pEntry);
                    entryReuse.Add(pSpriteEntry->m_lPrim, pEntry);
                    pSpriteEntry->m_pSpriteArray = nullptr;
                }
            }
        }
        m_pEntryReuse = &entryReuse;

        ZRenderEntryLists entryLists;
        ZViewSpace viewSpace;
        static ZCommandArena commandArena;
        commandArena.Init();

        for (uint32_t i = 0; i < lNumViews; ++i)
        {
            ZRenderView* pView = apViews[i];
            for (uint32_t cameraIndex = 0; cameraIndex < pView->m_Cameras.Count(); ++cameraIndex)
            {
                ZCAMERA* pCamera = *pView->m_Cameras.Get(cameraIndex);
                ZBaseGeom* pCameraGeom = pCamera ? pCamera->BaseGeom() : nullptr;
                if (!pCamera || !pCamera->IsActive() || !pCameraGeom || !pCameraGeom->m_lDrawId)
                    continue;

                ZRenderEntry* pEntry = m_apRenderEntryLookup[pCameraGeom->m_lDrawId];
                if (pEntry)
                {
                    pEntry->GetVisible(&commandArena.m_List, nullptr, &viewSpace, pView, &entryLists);
                    viewSpace.Reset();
                }
            }
        }

        if (g_pWaterManager && g_pSysInterface)
            g_pWaterManager->FrameUpdate(
                static_cast<float>(g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f));

        for (uint32_t i = 0; i < m_lRenderEntriesCount; ++i)
        {
            if (m_apRenderEntries[i])
                m_apRenderEntries[i]->Update();
        }

        m_pEntryReuse = nullptr;
        UpdateLightList(&entryLists);

        for (uint32_t i = 0; i < m_lRenderEntriesCount; ++i)
        {
            auto* pEntry = m_apRenderEntries[i];
            auto* pGeomEntry = pEntry && pEntry->GetType() == ZRenderEntry::RT_GEOM
                ? static_cast<ZRenderEntryGeom*>(pEntry) : nullptr;
            if (pGeomEntry && pGeomEntry->GetBaseGeom()
                && (pGeomEntry->GetBaseGeom()->m_lControl & ZCUPDATELIGHT) != 0)
                pGeomEntry->m_lControl |= ZRenderEntry::RE_NEEDUPDATE;
        }

        auto* pDrawUpdate = entryLists.GetList(ZRenderEntryLists::LT_DRAWUPDATE);
        for (int i = 0; i < pDrawUpdate->Count(); ++i)
        {
            ZRenderEntryGeom* pEntry = *pDrawUpdate->Get(i);
            ZBaseGeom* pBaseGeom = pEntry ? pEntry->GetBaseGeom() : nullptr;
            ZGEOM* pGeom = pBaseGeom ? pBaseGeom->GetGeom() : nullptr;
            if (pGeom)
                pGeom->DrawUpdate();
        }
        UpdateBoneModifiers(&entryLists);

        ExecuteRenderCommandsD3D(pRender, commandArena.m_List);
        viewSpace.Reset();
        CleanupUnused();
    }

    void ExecuteRenderCommandsD3D(ZRender* pRender, const ZCmdList& commands)
    {
        auto* pContext = static_cast<ZRenderX86*>(pRender)->m_pContext;
        if (pContext)
            pContext->m_pRender = pRender;
        D3DVIEWPORT9 alphaBlendViewport{};
        SurfaceState surfaceStack[8]{};
        uint32_t surfaceDepth = 0;
        ZMat4x4 projectionStack[8]{};
        uint32_t projectionDepth = 0;
        ZMatrix currentViewMatrix{};

        for (char* pCurrent = commands.m_Buffer; pCurrent < commands.m_pCurrent; )
        {
            auto* pCommand = reinterpret_cast<ZCmdList::ZCmd*>(pCurrent);
            const auto* pData = reinterpret_cast<const uint32_t*>(pCurrent + sizeof(ZCmdList::ZCmd));
            const uint32_t* pNext = pData + pCommand->m_lNrObjects;

            switch (pCommand->m_lType)
            {
            case ZCmdList::CMD_SET_VIEW:
                if (pContext && pCommand->m_lNrObjects >= 36)
                {
                    memcpy(&currentViewMatrix, pData, sizeof(currentViewMatrix));
                    memcpy(&pContext->m_ProjectionMatrix, pData + 12,
                           sizeof(pContext->m_ProjectionMatrix));
                    pContext->m_WorldToViewMatrix = currentViewMatrix;
                    pContext->m_pRenderStats = reinterpret_cast<SRenderStats*>(pCommand->m_pRenderView);
                    memcpy(&pContext->m_vFogNearPlane[2], pData + 32, 0x10);
                }
                if (pCommand->m_lNrObjects >= 31)
                    pRender->SetFog(*reinterpret_cast<const float*>(pData + 28),
                                    *reinterpret_cast<const float*>(pData + 29), pData[30]);
                if (pCommand->m_lNrObjects >= 32)
                {
                    auto* pRenderX86 = static_cast<ZRenderX86*>(pRender);
                    pRenderX86->m_lDrawConForbidCamera = pData[31];
                    pRenderX86->m_lDrawMask = 3;
                    if ((pData[31] & 1) != 0)
                        pRenderX86->m_lDrawMask = 2;
                    if ((pData[31] & 2) != 0)
                        pRenderX86->m_lDrawMask &= ~2u;
                    if (g_pd3dDevice)
                        g_pd3dDevice->SetRenderState(D3DRS_FILLMODE,
                            pRenderX86->m_lDrawMask ? D3DFILL_SOLID : D3DFILL_WIREFRAME);
                }
                break;
            case ZCmdList::CMD_VIEWPORT_SETUP:
                pRender->SetViewport(static_cast<float>(pData[0]), static_cast<float>(pData[1]),
                                      static_cast<float>(pData[2]), static_cast<float>(pData[3]));
                break;
            case ZCmdList::CMD_VIEWPORT_CLEAR:
                pRender->ClearViewport(pData[0], pData[1]);
                break;
            case ZCmdList::CMD_SHADOW_CASTERS_START_2:
                if (pContext)
                    pContext->m_lShadowId[2] = 4;
                // PC 0x004B0AF0: slot 101, despite the legacy command name.
                static_cast<ZRenderX86*>(pRender)->ShadowRenderReceivers();
                break;
            case ZCmdList::CMD_SHADOW_RECEIVERS_START:
                // PC 0x004B0AF0: slot 102 ends the receiver pass.
                static_cast<ZRenderX86*>(pRender)->ShadowRenderEnd();
                break;
            case ZCmdList::CMD_LIGHT_SETUP:
                if (pContext && pCommand->m_lNrObjects >= 36)
                {
                    pContext->m_pCurrentLight = reinterpret_cast<const SPrimLight*>(pData[1]);
                    reinterpret_cast<uint8_t*>(&pContext->m_lShadowId[3])[0] = pData[0] != 0;
                    memcpy(&pContext->m_pRenderView, pData + 2, 0x18);
                    memcpy(&pContext->m_ObjectToViewMatrix, pData + 8, sizeof(pContext->m_ObjectToViewMatrix));
                    memcpy(&pContext->m_aLightClipMatrix[0], pData + 20, sizeof(pContext->m_aLightClipMatrix[0]));
                }
                break;
            case ZCmdList::CMD_LIGHT_SETUP_2:
                if (pContext && pCommand->m_lNrObjects >= 36)
                {
                    pContext->m_pCurrentLight = reinterpret_cast<const SPrimLight*>(pData[1]);
                    reinterpret_cast<uint8_t*>(&pContext->m_lShadowId[3])[0] = pData[0] != 0;
                    memcpy(&pContext->m_pRenderView, pData + 2, 0x18);
                    memcpy(&pContext->m_WorldToLightMatrix[0], pData + 8, sizeof(pContext->m_WorldToLightMatrix[0]));
                    memcpy(&pContext->m_aLightClipMatrix[1], pData + 20, sizeof(pContext->m_aLightClipMatrix[1]));
                }
                break;
            case ZCmdList::CMD_LIGHT_CAST_SHADOWS:
                if (pContext && pCommand->m_lNrObjects >= 29)
                {
                    memcpy(&pContext->m_WorldToLightMatrix[1], pData, sizeof(pContext->m_WorldToLightMatrix[1]));
                    memcpy(&pContext->m_aLightClipMatrix[2], pData + 12, sizeof(pContext->m_aLightClipMatrix[2]));
                    memcpy(&pContext->m_vFogNearPlane[1], pData + 28, sizeof(pContext->m_vFogNearPlane[1]));
                }
                break;
            case ZCmdList::CMD_SHADOW_SETUP:
                if (pContext && pCommand->m_lNrObjects >= 13)
                {
                    memcpy(&pContext->m_WorldToLightMatrix[2], pData, sizeof(pContext->m_WorldToLightMatrix[2]));
                    memcpy(&pContext->m_vFogNearPlane[0], pData + 12, sizeof(pContext->m_vFogNearPlane[0]));
                }
                break;
            case ZCmdList::CMD_DROP_SHADOW_SETUP:
                if (pCommand->m_lNrObjects >= 2 && pData[0])
                {
                    const auto* pLight = reinterpret_cast<const SPrimLight*>(pData[0]);
                    const uint32_t lMode = static_cast<ZRenderWintelD3D*>(pRender)->ShadowRenderCasterStart(
                        pLight->lLightType,
                        pContext ? *reinterpret_cast<const uint32_t*>(&pContext->m_vFogNearPlane[1]) : 0,
                        static_cast<uint8_t>(pData[1]) != 0);
                    static constexpr uint32_t aModeMap[6] = { 4, 5, 2, 3, 0, 1 };
                    if (pContext)
                        pContext->m_lShadowId[2] = lMode < 6 ? aModeMap[lMode] : lMode;
                }
                break;
            case ZCmdList::CMD_SHADOW_CASTERS_START:
                if (pCommand->m_pRenderEntryGeom)
                {
                    const auto* pLight = ZPrimHandle{ pCommand->m_pRenderEntryGeom->GetPrim() }.Get<SPrimLight>();
                    if (pLight)
                        static_cast<ZRenderWintelD3D*>(pRender)->ShadowRenderCasterStart(
                            pLight->lLightType, 1, false);
                }
                break;
            case ZCmdList::CMD_MIRROR_RENDER_REFLECTORS:
                static_cast<ZRenderX86*>(pRender)->MirrorRenderReflectors();
                break;
            case ZCmdList::CMD_MIRROR_RENDER_REFLECTED:
                static_cast<ZRenderX86*>(pRender)->MirrorRenderReflected();
                break;
            case ZCmdList::CMD_MIRROR_RENDER_ZHOLE:
                static_cast<ZRenderX86*>(pRender)->MirrorRenderZHole();
                break;
            case ZCmdList::CMD_MIRROR_END:
                static_cast<ZRenderX86*>(pRender)->MirrorRenderEnd();
                break;
            case ZCmdList::CMD_CLEAR_AND_BEGIN_ALPHABLEND_MAX:
                if (static_cast<ZRenderX86*>(pRender)->m_lDrawMask && g_pd3dDevice)
                {
                    g_pd3dDevice->GetViewport(&alphaBlendViewport);
                    auto* pWintel = static_cast<ZRenderWintelD3D*>(pRender);
                    g_pd3dDevice->SetRenderTarget(0, g_pRenderDll->m_lAntialias
                        ? pWintel->m_pAntialiasSurface : pWintel->m_pAlphaBlendSurface);
                    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
                    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 5);
                    g_pd3dDevice->SetViewport(&alphaBlendViewport);
                }
                break;
            case ZCmdList::CMD_BEGIN_ALPHABLEND_MAX:
                if (static_cast<ZRenderX86*>(pRender)->m_lDrawMask && g_pd3dDevice)
                {
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 1);
                    g_pd3dDevice->SetRenderTarget(0, static_cast<ZRenderWintelD3D*>(pRender)->m_pBackBufferSurface);
                    g_pd3dDevice->SetViewport(&alphaBlendViewport);
                }
                break;
            case ZCmdList::CMD_END_ALPHABLEND_MAX:
                if (static_cast<ZRenderX86*>(pRender)->m_lDrawMask && g_pd3dDevice && pCommand->m_lNrObjects >= 4)
                {
                    g_pd3dDevice->SetPixelShader(nullptr);
                    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
                    g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
                    g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 1);
                    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
                    auto* pWintel = static_cast<ZRenderWintelD3D*>(pRender);
                    if (g_pRenderDll->m_lAntialias && pWintel->m_pAntialiasSurface && pWintel->m_pAlphaBlendSurface)
                        g_pd3dDevice->StretchRect(pWintel->m_pAntialiasSurface, nullptr,
                                                 pWintel->m_pAlphaBlendSurface, nullptr, D3DTEXF_NONE);
                    g_pd3dDevice->SetTexture(0, pWintel->m_pAlphaBlendTexture);
                    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
                    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_CURRENT);
                    g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
                    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
                    g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
                    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
                    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
                    g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TEXTURE);
                    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
                    g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
                    g_pd3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
                    IDirect3DSurface9* pTarget = nullptr;
                    D3DSURFACE_DESC desc{};
                    g_pd3dDevice->GetRenderTarget(0, &pTarget);
                    if (pTarget) { pTarget->GetDesc(&desc); pTarget->Release(); }
                    const float fWidth = static_cast<float>(desc.Width);
                    const float fHeight = static_cast<float>(desc.Height);
                    ZDirect3DDevice::DrawPlaneUV(g_pd3dDevice, static_cast<float>(pData[0]),
                        static_cast<float>(pData[1]), static_cast<float>(pData[2]),
                        static_cast<float>(pData[3]), 0,
                        static_cast<float>(pData[0]) / fWidth,
                        static_cast<float>(pData[1]) / fHeight,
                        static_cast<float>(pData[0] + pData[2]) / fWidth,
                        static_cast<float>(pData[1] + pData[3]) / fHeight);
                    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                    g_pd3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
                }
                break;
            case ZCmdList::CMD_SCISSOR_SETUP:
                if (pCommand->m_lNrObjects >= 5)
                    static_cast<ZRenderX86*>(pRender)->SetScissorRect(
                        *reinterpret_cast<const float*>(pData),
                        *reinterpret_cast<const float*>(pData + 1),
                        *reinterpret_cast<const float*>(pData + 2),
                        *reinterpret_cast<const float*>(pData + 3), static_cast<uint8_t>(pData[4]) != 0);
                break;
            case ZCmdList::CMD_OBJECT_DRAW:
                if (pCommand->m_lNrObjects && pContext)
                    DrawCommandObjects(reinterpret_cast<ZRenderObjectInstance**>(const_cast<uint32_t*>(pData)),
                                       pCommand->m_lNrObjects, pCommand->m_lLayer, pContext);
                break;
            case ZCmdList::CMD_APPLY_POSTFILTER:
                if (pCommand->m_pRenderView && g_pd3dDevice)
                {
                    g_pd3dDevice->SynchronizeStateCaches();
                    if (auto* pPostFilter = pCommand->m_pRenderView->GetPostFilter())
                    {
                        pPostFilter->m_mViewMatrix = currentViewMatrix;
                        pPostFilter->Update(pCommand->m_pRenderView);
                    }
                }
                break;
            case ZCmdList::CMD_MIRROR_BEGIN:
                static_cast<ZRenderX86*>(pRender)->MirrorRenderBegin();
                break;
            case ZCmdList::CMD_OPTIMIZED_MIRROR_CLEAR_ZBUFFER:
                if (static_cast<ZRenderWintelD3D*>(pRender)->m_bStencilBufferAvailable && g_pd3dDevice)
                {
                    g_pd3dDevice->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 7);
                }
                break;
            case ZCmdList::CMD_OPTIMIZED_MIRROR_RENDER_REFLECTORS:
                if (static_cast<ZRenderWintelD3D*>(pRender)->m_bStencilBufferAvailable && g_pd3dDevice)
                {
                    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
                    g_pd3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILENABLE, TRUE);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILMASK, 0xFFFFFFFF);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILREF, 0);
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
                }
                break;
            case ZCmdList::CMD_OPTIMIZED_MIRROR_SET_STENCIL_REF:
                if (static_cast<ZRenderWintelD3D*>(pRender)->m_bStencilBufferAvailable && g_pd3dDevice && pCommand->m_lNrObjects)
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILREF, pData[0]);
                break;
            case ZCmdList::CMD_OPTIMIZED_MIRROR_RENDER_REFLECTED:
                if (static_cast<ZRenderWintelD3D*>(pRender)->m_bStencilBufferAvailable && g_pd3dDevice && pCommand->m_lNrObjects)
                {
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
                    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                    g_pd3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILENABLE, TRUE);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILREF, pData[0]);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILMASK, 0xFFFFFFFF);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
                    IDirect3DSurface9* pTarget = nullptr;
                    D3DSURFACE_DESC desc{};
                    g_pd3dDevice->GetRenderTarget(0, &pTarget);
                    if (pTarget) { pTarget->GetDesc(&desc); pTarget->Release(); }
                    for (uint32_t i = 0; i < 4; ++i)
                        g_pd3dDevice->SetTexture(i, nullptr);
                    g_pd3dDevice->SetStreamSource(0, nullptr, 0, 0);
                    g_pd3dDevice->SetIndices(nullptr);
                    g_pd3dDevice->SetPixelShader(nullptr);
                    g_pd3dDevice->SetVertexShader(nullptr);
                    ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
                        static_cast<float>(desc.Width), static_cast<float>(desc.Height), 0, 0.0f, 1.0f, 1.0f);
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 7);
                    g_pd3dDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
                }
                break;
            case ZCmdList::CMD_OPTIMIZED_MIRROR_END:
                if (g_pd3dDevice)
                    g_pd3dDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);
                break;
            case ZCmdList::CMD_CULL_NORMAL:
                static_cast<ZRenderX86*>(pRender)->SetCullingReversed(false);
                break;
            case ZCmdList::CMD_CULL_REVERSED:
                static_cast<ZRenderX86*>(pRender)->SetCullingReversed(true);
                break;
            case ZCmdList::CMD_PUSH_SURFACE:
                if (surfaceDepth < 8 && g_pd3dDevice)
                {
                    SurfaceState& state = surfaceStack[surfaceDepth++];
                    g_pd3dDevice->GetRenderTarget(0, &state.m_pRenderTarget);
                    g_pd3dDevice->GetDepthStencilSurface(&state.m_pDepthStencil);
                    g_pd3dDevice->GetViewport(&state.m_Viewport);
                }
                break;
            case ZCmdList::CMD_POP_SURFACE:
                if (surfaceDepth && g_pd3dDevice)
                {
                    SurfaceState& state = surfaceStack[--surfaceDepth];
                    g_pd3dDevice->SetRenderTarget(0, state.m_pRenderTarget);
                    g_pd3dDevice->SetDepthStencilSurface(state.m_pDepthStencil);
                    g_pd3dDevice->SetViewport(&state.m_Viewport);
                    if (state.m_pRenderTarget) state.m_pRenderTarget->Release();
                    if (state.m_pDepthStencil) state.m_pDepthStencil->Release();
                    for (uint32_t i = 0; i < static_cast<ZRenderWintelD3D*>(pRender)->m_d3dCaps.MaxSimultaneousTextures; ++i)
                        g_pd3dDevice->SetTexture(i, nullptr);
                }
                break;
            case ZCmdList::CMD_SET_SURFACE:
                if (g_pd3dDevice)
                {
                    g_pd3dDevice->SetRenderTarget(0, reinterpret_cast<IDirect3DSurface9*>(pData[0]));
                    if (pData[1])
                        g_pd3dDevice->SetDepthStencilSurface(reinterpret_cast<IDirect3DSurface9*>(pData[1]));
                    for (uint32_t i = 0; i < static_cast<ZRenderWintelD3D*>(pRender)->m_d3dCaps.MaxSimultaneousTextures; ++i)
                        g_pd3dDevice->SetTexture(i, nullptr);
                }
                break;
            case ZCmdList::CMD_COPY_SURFACE:
                if (g_pd3dDevice)
                    g_pd3dDevice->StretchRect(reinterpret_cast<IDirect3DSurface9*>(pData[0]), nullptr,
                                               reinterpret_cast<IDirect3DSurface9*>(pData[1]), nullptr, D3DTEXF_NONE);
                break;
            case ZCmdList::CMD_FILL_SURFACE:
                if (g_pd3dDevice)
                    g_pd3dDevice->ColorFill(reinterpret_cast<IDirect3DSurface9*>(pData[0]), nullptr, pData[1]);
                break;
            case ZCmdList::CMD_SET_COLOR_WRITE_MASK:
                if (g_pd3dDevice)
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, pData[0]);
                break;
            case ZCmdList::CMD_BLUR_SURFACE:
                if (ZSharedResourcesD3D::g_pInstance)
                {
                    const bool bSinglePass = static_cast<uint8_t>(pData[2]) != 0;
                    ZSharedResourcesD3D::g_pInstance->m_pBlurredSrcTexture = reinterpret_cast<IDirect3DTexture9*>(pData[0]);
                    ZSharedResourcesD3D::g_pInstance->BlurTexture(ZSharedResourcesD3D::g_pInstance->m_pBlurredSrcTexture, 2.0f, 0.0f, 2, bSinglePass);
                }
                break;
            case ZCmdList::CMD_TEXTURE_PROJECTION_INDEX:
                if (pContext)
                    pContext->m_lTextureProjectionIndex = pData[0];
                break;
            case ZCmdList::CMD_RENDER_FULLSCREEN_QUAD:
                if (g_pd3dDevice && pCommand->m_lNrObjects >= 5)
                {
                    IDirect3DSurface9* pTarget = nullptr;
                    D3DSURFACE_DESC desc{};
                    g_pd3dDevice->GetRenderTarget(0, &pTarget);
                    if (pTarget) { pTarget->GetDesc(&desc); pTarget->Release(); }
                    DWORD oldZEnable = 0, oldZWrite = 0, oldColorMask = 0;
                    g_pd3dDevice->m_pDevice->GetRenderState(D3DRS_ZENABLE, &oldZEnable);
                    g_pd3dDevice->m_pDevice->GetRenderState(D3DRS_ZWRITEENABLE, &oldZWrite);
                    g_pd3dDevice->m_pDevice->GetRenderState(D3DRS_COLORWRITEENABLE, &oldColorMask);
                    g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                    g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
                    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, pData[3]);
                    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, pData[2]);
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, pData[1]);
                    g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
                    g_pd3dDevice->SetTexture(0, nullptr);
                    g_pd3dDevice->SetPixelShader(nullptr);
                    ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
                        static_cast<float>(desc.Width), static_cast<float>(desc.Height), pData[0],
                        *reinterpret_cast<const float*>(pData + 4), 1.0f, 1.0f);
                    g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, oldZEnable);
                    g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, oldZWrite);
                    g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, oldColorMask);
                }
                break;
            case ZCmdList::CMD_SET_PROJECTION:
                if (pContext)
                    memcpy(&pContext->m_ProjectionMatrix, pData, sizeof(pContext->m_ProjectionMatrix));
                break;
            case ZCmdList::CMD_PUSH_PROJECTION:
                if (pContext && projectionDepth < 8)
                    memcpy(&projectionStack[projectionDepth++], &pContext->m_ProjectionMatrix,
                           sizeof(pContext->m_ProjectionMatrix));
                break;
            case ZCmdList::CMD_POP_PROJECTION:
                if (pContext && projectionDepth)
                    memcpy(&pContext->m_ProjectionMatrix, &projectionStack[--projectionDepth],
                           sizeof(pContext->m_ProjectionMatrix));
                break;
            case ZCmdList::CMD_SET_FIRST_PERSON_BONES:
                if (pCommand->m_lNrObjects)
                    ZBoneModifyBase::UpdateFirstPersonBones(pRender, pData[0] != 0);
                break;
            default:
                // PC 0x004B0AF0 has no cases for 0x05, 0x0C, 0x22 or 0x26.
                break;
            }

            pCurrent = const_cast<char*>(reinterpret_cast<const char*>(pNext));
        }
    }

    ZRenderViewBase* ZRenderDrawD3D::NewView(ZRender* pRender, uint32_t lViewNumber, uint32_t lViewId)
    {
        return ZUniMemory::New<ZRenderViewD3D>(pRender, this, lViewNumber, lViewId);
    }

    bool ZRenderDrawD3D::HasLightBoneSelfShadow(ZREF rLight, ZREF rBones) const
    {
        for (uint32_t i = 0; i < m_lLightBoneSelfShadowCount; ++i)
        {
            if (m_aLightBoneSelfShadows[i].m_rLight == rLight
                && m_aLightBoneSelfShadows[i].m_rBones == rBones)
                return true;
        }
        return false;
    }

    void ZRenderDrawD3D::CalcBoneLightSources(ZRenderEntryBones* pBonesEntry, float* pDirectLights)
    {
        ZBaseGeom* pBaseGeom = pBonesEntry->GetBaseGeom();
        const ZREF rBones = pBaseGeom->GetRef();
        if ((pBaseGeom->m_lControl & ZCOWNERDRAW) != 0)
            return;

        auto* pOutput = reinterpret_cast<SBoneLightData*>(pDirectLights);
        const uint32_t lShaderQuality = ZSharedResourcesD3D::g_pInstance->m_lShaderQuality;
        const double fFade = (pBonesEntry->m_lFade == 0xFF
            ? 2.0 : static_cast<double>(pBonesEntry->m_lFade) * 0.0039370079f)
            * 0.85000002f + 0.15000001f;
        const float fGlobalMultiplier = static_cast<float>(std::min(fFade, 1.0));
        const bool bNoSelfShadow = (pBonesEntry->m_lDrawDestinationOverride & 0x10) != 0;

        SReducedBoneLight reduced[4]{};
        uint32_t lNumReduced = 0;
        ZVector3 vAmbient{};
        ZVector3 vTotal{};

        const ZBaseGeom* pEnvironment = pBonesEntry->m_pEnvironment;
        if (pEnvironment && pEnvironment->m_lDrawId)
        {
            auto* pEnvironmentEntry = static_cast<ZRenderEntryGeom*>(m_apRenderEntryLookup[pEnvironment->m_lDrawId]);
            const auto* pLight = ZPrimHandle{ pEnvironment->m_lPrim }.Get<SPrimLightEnvironment>();
            if (pLight)
            {
                bool bReduce = true;
                if ((pLight->lLightControl & 2) != 0)
                    bReduce = lShaderQuality < ZSharedResourcesD3D::SHADERQUALITY_HIGH;
                else if (lShaderQuality >= ZSharedResourcesD3D::SHADERQUALITY_HIGH
                    && (pEnvironmentEntry->GetBaseGeom()->m_lControl & 0x10000) != 0
                    && HasLightBoneSelfShadow(pEnvironment->GetRef(), rBones) && !bNoSelfShadow)
                    bReduce = false;

                const float fShadowMultiplier = (pLight->lLightControl & 8) != 0 ? 1.0f : fGlobalMultiplier;
                const float fAmbientScale = pLight->fMultiplier * 0.5f;
                const float fDirectScale = static_cast<float>(static_cast<double>(fShadowMultiplier) * pLight->fMultiplier * 0.5);
                ZVector3 vDirection = pEnvironmentEntry->m_ObjectToWorldMatrix.m0.ZAxis();
                vDirection = vDirection * -1.0f;
                ZVector3 vDirect = ColorFromD3D(pLight->lDiffuseColor, fDirectScale, 0.0039215689f);
                vAmbient = ColorFromD3D(pLight->lDiffuseColorBack, fAmbientScale, 0.0039215689f);
                vTotal += vAmbient;
                vTotal += vDirect;
                if (bReduce)
                    ReduceBoneLight(reduced, lNumReduced, vDirect, vDirection);
            }
        }

        uint32_t lNumLights = 0;
        CListUser* pListUser = g_pSysInterface->m_pEngineData->GetListUser();
        uint32_t* pLights = pListUser ? pListUser->UnfoldList(&lNumLights, pBaseGeom->m_uListID) : nullptr;
        for (uint32_t i = 0; i < lNumLights; ++i)
        {
            auto* pLightGeom = reinterpret_cast<ZBaseGeom*>(pLights[i]);
            if ((pLightGeom->m_lControl & (ZCINACTIVE | ZCINVISIBLE)) != 0 || !pLightGeom->m_lDrawId)
                continue;

            auto* pLightEntry = static_cast<ZRenderEntryGeom*>(m_apRenderEntryLookup[pLightGeom->m_lDrawId]);
            const auto* pLight = ZPrimHandle{ pLightGeom->m_lPrim }.Get<SPrimLight>();
            bool bReduce = false;
            if (pLight)
            {
                bReduce = true;
                if ((pLight->lLightControl & 2) != 0)
                    bReduce = lShaderQuality < ZSharedResourcesD3D::SHADERQUALITY_HIGH;
                else if (lShaderQuality >= ZSharedResourcesD3D::SHADERQUALITY_HIGH
                    && (pLightEntry->GetBaseGeom()->m_lControl & 0x10000) != 0
                    && HasLightBoneSelfShadow(pLightGeom->GetRef(), rBones) && !bNoSelfShadow)
                    bReduce = false;
            }

            const auto* pLightExtra = static_cast<const ZLIGHT*>(pLightGeom->m_pExtraGeom);
            if (pLightExtra->m_rMasterLight)
            {
                ZGEOM* pMaster = ZGEOM::RefToPtr(pLightExtra->m_rMasterLight);
                bool bMasterInList = false;
                for (uint32_t j = 0; pMaster && j < lNumLights; ++j)
                    bMasterInList |= reinterpret_cast<ZBaseGeom*>(pLights[j]) == pMaster->BaseGeom();
                if (bMasterInList)
                    continue;
            }

            ZVector3 vDirection = pLightEntry->m_ObjectToWorldMatrix.p0 - pBonesEntry->m_ObjectToWorldMatrix.p0;
            ZVector3 vCenter;
            vmmul(vCenter.Get(), pBaseGeom->m_vCen.Get(), pBonesEntry->m_ObjectToWorldMatrix.m0.Get());
            vDirection -= vCenter;
            const float fDistance = static_cast<float>(std::sqrt(
                static_cast<double>(vDirection.z) * vDirection.z
                + static_cast<double>(vDirection.y) * vDirection.y
                + static_cast<double>(vDirection.x) * vDirection.x));
            const float fShadowMultiplier = (pLight->lLightControl & 8) != 0 ? 1.0f : fGlobalMultiplier;
            double fIntensity;
            if (pLight->lLightType == 1)
            {
                const auto* pOmni = static_cast<const SPrimLightOmni*>(pLight);
                if (!(fDistance < pOmni->fFarRange))
                    continue;
                const float fAttenuation = fDistance <= pOmni->fNearRange
                    ? 1.0f : static_cast<float>((static_cast<double>(pOmni->fFarRange) - fDistance) * pOmni->fInverseFarMinusNear);
                vscalar(vDirection.Get(), static_cast<float>(1.0 / fDistance));
                fIntensity = static_cast<double>(fShadowMultiplier) * pLight->fMultiplier * fAttenuation;
            }
            else if (pLight->lLightType == 0 || pLight->lLightType == 2)
            {
                const auto* pSpot = static_cast<const SPrimLightSpot*>(pLight);
                ZVector3 vSpotDirection = pLightEntry->m_ObjectToWorldMatrix.m0.ZAxis();
                vSpotDirection = vSpotDirection * -1.0f;
                vscalar(vDirection.Get(), static_cast<float>(1.0 / fDistance));
                const double fInverseConeRange = 1.0 / (static_cast<double>(pSpot->fCosHotSpot) - pSpot->fCosFallOff);
                float fRange = static_cast<float>(static_cast<double>(pSpot->fFarRange) * pSpot->fInverseFarMinusNear
                    - static_cast<double>(pSpot->fInverseFarMinusNear) * fDistance);
                double fCone = (static_cast<double>(vSpotDirection.z) * vDirection.z
                    + static_cast<double>(vSpotDirection.y) * vDirection.y
                    + static_cast<double>(vSpotDirection.x) * vDirection.x) * fInverseConeRange
                    - fInverseConeRange * pSpot->fCosFallOff;
                fRange = fRange >= 0.0f ? std::min(fRange, 1.0f) : 0.0f;
                fCone = fCone >= 0.0 ? std::min(fCone, 1.0) : 0.0;
                fIntensity = fCone * (static_cast<double>(fShadowMultiplier) * pLight->fMultiplier) * fRange;
            }
            else
            {
                continue;
            }

            if (!(fIntensity > 0.00012207031f))
                continue;
            ZVector3 vColor = ColorFromD3D(pLight->lDiffuseColor, 1.0f, 0.0019607844f);
            vscalar(vColor.Get(), static_cast<float>(fIntensity));
            if (bReduce)
                ReduceBoneLight(reduced, lNumReduced, vColor, vDirection);
            vTotal += vColor;
        }

        uint32_t lOutputLight = 0;
        for (; lOutputLight < lNumReduced; ++lOutputLight)
        {
            pOutput->m_aDirectLights[lOutputLight].m_vDirection = reduced[lOutputLight].m_vDirection;
            const ZVector3& vColor = reduced[lOutputLight].m_vColor;
            pOutput->m_aDirectLights[lOutputLight].m_vColor = vColor;
            pOutput->m_aDirectLights[lOutputLight].m_fIntensity = static_cast<float>(
                (static_cast<double>(vColor.z) + vColor.y + vColor.x) * 0.33329999f);
        }
        for (; lOutputLight < 3; ++lOutputLight)
        {
            pOutput->m_aDirectLights[lOutputLight] = {};
            pOutput->m_aDirectLights[lOutputLight].m_vDirection.y = 1.0f;
        }
        pOutput->m_vAmbientColor = vAmbient;
        pOutput->m_fTotalIntensity = static_cast<float>(std::min(
            (static_cast<double>(vTotal.z) + vTotal.y + vTotal.x) * 0.66666669f, 1.0));

        if (lShaderQuality <= ZSharedResourcesD3D::SHADERQUALITY_MEDIUM)
        {
            const ZVector3& vColor0 = pOutput->m_aDirectLights[0].m_vColor;
            const ZVector3& vColor1 = pOutput->m_aDirectLights[1].m_vColor;
            const ZVector3& vColor2 = pOutput->m_aDirectLights[2].m_vColor;
            const double fWeight0 = static_cast<double>(vColor0.x) + vColor0.y + vColor0.z;
            const double fWeight1 = static_cast<double>(vColor1.y) + vColor1.x + vColor1.z;
            const double fWeight2 = static_cast<double>(vColor2.y) + vColor2.z + vColor2.x;
            const double fSecond = fWeight1 / (fWeight1 + fWeight0);
            const double fThird = fWeight2 / (fWeight0 + (fWeight1 - fWeight0) * fSecond + fWeight2);
            const ZVector3& vDirection0 = pOutput->m_aDirectLights[0].m_vDirection;
            const ZVector3& vDirection1 = pOutput->m_aDirectLights[1].m_vDirection;
            const ZVector3& vDirection2 = pOutput->m_aDirectLights[2].m_vDirection;
            ZVector3 vDirection{
                static_cast<float>((static_cast<double>(vDirection1.x) - vDirection0.x) * fSecond + vDirection0.x),
                static_cast<float>((static_cast<double>(vDirection1.y) - vDirection0.y) * fSecond + vDirection0.y),
                static_cast<float>((static_cast<double>(vDirection1.z) - vDirection0.z) * fSecond + vDirection0.z)
            };
            vDirection.x = static_cast<float>((static_cast<double>(vDirection2.x) - vDirection.x) * fThird + vDirection.x);
            vDirection.y = static_cast<float>((static_cast<double>(vDirection2.y) - vDirection.y) * fThird + vDirection.y);
            vDirection.z = static_cast<float>((static_cast<double>(vDirection2.z) - vDirection.z) * fThird + vDirection.z);
            for (uint32_t i = 0; i < 3; ++i)
            {
                auto& light = pOutput->m_aDirectLights[i];
                const double fDotX = static_cast<double>(vDirection.x) * light.m_vDirection.x;
                const double fDotY = static_cast<double>(vDirection.y) * light.m_vDirection.y;
                const double fDotZ = static_cast<double>(vDirection.z) * light.m_vDirection.z;
                const double fDot = i == 0 ? fDotY + fDotX + fDotZ
                    : i == 1 ? fDotZ + fDotY + fDotX : fDotX + fDotZ + fDotY;
                if (fDot >= 0.0f)
                {
                    // PC v3mul_s writes a separate result; the mutable scalar operator changes its source.
                    const ZVector3& vColor = light.m_vColor;
                    const ZVector3 vMove = vColor * static_cast<float>(std::min(fDot, static_cast<double>(0.1f)));
                    pOutput->m_vAmbientColor += vMove;
                    light.m_vColor -= vMove;
                }
                else
                {
                    light.m_vColor = light.m_vColor * 0.1f;
                    pOutput->m_vAmbientColor += light.m_vColor;
                    light.m_vColor = {};
                }
            }
            pOutput->m_aDirectLights[0].m_vColor += pOutput->m_aDirectLights[1].m_vColor;
            pOutput->m_aDirectLights[0].m_vColor += pOutput->m_aDirectLights[2].m_vColor;
            pOutput->m_aDirectLights[0].m_vDirection = vDirection;
            pOutput->m_aDirectLights[1].m_vColor = {};
            pOutput->m_aDirectLights[2].m_vColor = {};
        }

        auto* pLnkObj = static_cast<ZLNKOBJ*>(pBaseGeom->m_pExtraGeom);
        if (pLnkObj->m_pBoneModify->m_bIsPlayer)
            static_cast<ZCTRLIKLNKOBJ*>(pLnkObj)->SetLightReceived(pOutput->m_fTotalIntensity);
    }
}
