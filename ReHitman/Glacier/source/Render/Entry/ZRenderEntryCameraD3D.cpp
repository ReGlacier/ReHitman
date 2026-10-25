#include <Glacier/Render/Entry/ZRenderEntryCameraD3D.h>
#include <Glacier/Render/Prim/SPrimLightSpot.h>
#include <Glacier/Render/Prim/SPrimLightSpotSquare.h>
#include <Glacier/Render/Prim/ZPrimHandle.h>
#include <Glacier/Render/Prim/SPrimLight.h>
#include <Glacier/Render/Prim/ELightType.h>
#include <Glacier/Render/Cmd/ZRenderCommands.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/Entry/SRenderEntryNotifyInfo.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Camera/ZCameraSpace.h>
#include <Glacier/Render/ZVolumeList.h>
#include <Glacier/Render/Draw/ZDrawBufferSimple.h>
#include <Glacier/Render/Draw/ZDrawSurfaceD3D.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/Render/PostFilter/ZPostFilterWintelD3D.h>
#include <Glacier/Render/ZRenderWintelD3DDll.h>
#include <Glacier/Render/ZRenderX86.h>
#include <Glacier/Render/ZViewSpace.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Render/ZShadowListBuild.h>
#include <Glacier/Render/ZShadowListUser.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/Entry/ZRenderEntryLists.h>
#include <Glacier/Render/Entry/ZRenderEntryBones.h>
#include <Glacier/Render/View/ZRenderView.h>
#include <Glacier/Geom/ZENVIRONMENT.h>

#include <cstring>


namespace Glacier
{
    namespace
    {
        struct ViewCommandPayload
        {
            ZMatrix mWorldToView;
            ZMat4x4 mProjection;
            float fFogNear;
            float fFogFar;
            uint32_t lFogColor;
            uint32_t lDrawConForbid;
            float aCameraPlane[4];
        };
        RE_VERIFY_SIZE(ViewCommandPayload, 0x90);

        struct SurfaceCommandPayload
        {
            IDirect3DSurface9* pColor;
            IDirect3DSurface9* pDepth;
        };
        RE_VERIFY_SIZE(SurfaceCommandPayload, 0x8);

        struct SurfaceCopyPayload
        {
            IDirect3DSurface9* pSource;
            IDirect3DSurface9* pDestination;
        };
        RE_VERIFY_SIZE(SurfaceCopyPayload, 0x8);

        // PC 0x7F81E8, clamped by the depth producer at 0x4BB62C.
        float g_PostFilterDepthFarScale = 0.5f;

        bool IsPostFilterDepthPassEnabled(const ZPostFilterWintelD3D* pPostFilter)
        {
            // PC slot 17 (0x64D920) reads +0x19C, not the base's false-returning implementation.
            return pPostFilter->m_bZBPassEnable != 0;
        }

        struct ShadowCandidate
        {
            const ZBaseGeom* pLight;
            const ZBaseGeom* pCaster;
            const ZBaseGeom** ppReceivers;
            uint32_t lNumReceivers;
            float fPriority;
            float fDistance;
        };

        struct ShadowProjectionPayload
        {
            uint8_t lType;
            uint8_t pad[3];
            uint32_t lPrim;
            uint8_t data[0x88];
        };
        RE_VERIFY_SIZE(ShadowProjectionPayload, 0x90);

        struct ShadowReceiverPayload
        {
            uint8_t data[0x74];
        };
        RE_VERIFY_SIZE(ShadowReceiverPayload, 0x74);

        struct ShadowSetupPayload
        {
            float mProjection[12];
            uint32_t lColor;
        };
        RE_VERIFY_SIZE(ShadowSetupPayload, 0x34);

        ZCmdList::ZCmd* BeginShadowCommand(ZCmdList* pCmdList, ZRenderView* pRenderView, ZCmdList::CMD eType)
        {
            auto* pCmd = pCmdList->Current();
            pCmd->m_lType = eType;
            pCmd->m_pRenderEntryGeom = nullptr;
            pCmd->m_pCmdList = pCmdList;
            pCmd->m_pRenderView = pRenderView;
            pCmd->m_lLayer = 0;
            pCmd->m_lNrObjects = 0;
            pCmdList->NextCommand();
            return pCmd;
        }

        template <typename T>
        void AddShadowPayload(ZCmdList::ZCmd* pCmd, const T& payload)
        {
            pCmd->AddData(const_cast<T*>(&payload), sizeof(payload));
        }

        ZCmdList::ZCmd* BeginCommand(ZCmdList* pCmdList, ZRenderView* pView, ZCmdList::CMD eType);

        void AddSurfaceCommand(ZCmdList* pCmdList, ZRenderView* pView)
        {
            SurfaceCommandPayload payload {};
            if (pView->m_pDrawSurface->m_lTarget == ZDrawSurface::SCREEN)
            {
                auto* pRender = static_cast<ZRenderWintelD3D*>(pView->m_pRender);
                payload.pColor = pRender->m_pBackBufferSurface;
                payload.pDepth = pRender->m_pDepthStencilSurface;
            }
            else
            {
                auto* pSurface = static_cast<ZDrawSurfaceD3D*>(pView->m_pDrawSurface);
                payload.pColor = pSurface->m_pColorSurface;
                payload.pDepth = pSurface->m_pDepthSurface;
            }

            ZCmdList::ZCmd* pCmd = BeginCommand(pCmdList, nullptr, ZCmdList::CMD_SET_SURFACE);
            pCmd->AddData(&payload, sizeof(payload));
        }

        void AddViewportClearCommand(ZCmdList* pCmdList, ZRenderView* pView, uint32_t lFlags, uint32_t lColor)
        {
            uint32_t payload[2] { lFlags, lColor };
            ZCmdList::ZCmd* pCmd = BeginCommand(pCmdList, pView, ZCmdList::CMD_VIEWPORT_CLEAR);
            pCmd->AddData(payload, sizeof(payload));
        }

        ZRenderEntry* EntryForBaseGeom(ZRenderDraw* pDraw, const ZBaseGeom* pBaseGeom)
        {
            return pBaseGeom && pBaseGeom->m_lDrawId
                ? pDraw->m_apRenderEntryLookup[pBaseGeom->m_lDrawId & 0x7FFFu]
                : nullptr;
        }

        ZCmdList::ZCmd* BeginCommand(ZCmdList* pCmdList, ZRenderView* pView, ZCmdList::CMD eType)
        {
            auto* pCmd = pCmdList->Current();
            pCmd->m_lType = eType;
            pCmd->m_pRenderEntryGeom = nullptr;
            pCmd->m_pCmdList = pCmdList;
            pCmd->m_pRenderView = pView;
            pCmd->m_lLayer = 0;
            pCmd->m_lNrObjects = 0;
            pCmdList->NextCommand();
            return pCmd;
        }

    }

    ZRenderEntryCameraD3D::ZRenderEntryCameraD3D(const ZRenderEntryGeomCreateInfo& sInfo)
        : ZRenderEntryCamera(sInfo)
    {
        int32_t lEnableDotShadows = 0;
        g_pEngineData->GetSceneCom()->GetVal("PC_XBOX_EnableDotFadeDropShadows", &lEnableDotShadows);
        g_PC_XBOX_EnableDotFadeDropShadows = lEnableDotShadows != 0;
    }

    ZRenderEntryCameraD3D::~ZRenderEntryCameraD3D() = default;

    float ZRenderEntryCameraD3D::CalculatePostFilterDepthFar(const ZCameraSpace& cameraSpace, float& farScale)
    {
        if (farScale < 0.1f)
            farScale = 0.1f;
        else if (farScale > 1.0f)
            farScale = 1.0f;
        // PC 0x4BB673 reads camera-space +0x100 (far), not +0xFC (near).
        return cameraSpace.GetFar() * farScale;
    }

    void ZRenderEntryCameraD3D::GetVisible(ZCmdList* pCmdList, ZRenderEntryGeom*, ZViewSpace* pViewSpace, ZRenderView* pView, ZRenderEntryLists* pEntryList)
    {
        uint32_t lColorWriteMask = 7;
        ZCmdList::ZCmd* pColorMaskCommand = BeginCommand(pCmdList, pView, ZCmdList::CMD_SET_COLOR_WRITE_MASK);
        pColorMaskCommand->AddData(&lColorWriteMask, sizeof(lColorWriteMask));

        ZBaseGeom* pCameraBaseGeom = GetBaseGeom();
        if (!pCameraBaseGeom || !pCameraBaseGeom->GetGeom())
            return;

        auto* pCamera = static_cast<ZCAMERA*>(pCameraBaseGeom->GetGeom());
        auto* pRender = static_cast<ZRenderWintelD3D*>(pView->m_pRender);
        auto* pRenderX86 = static_cast<ZRenderX86*>(pRender);
        auto* pDraw = static_cast<ZRenderDraw*>(IDraw::Instance());

        ZCameraSpace cameraSpace;
        cameraSpace = pCamera;
        pViewSpace->SetClipPlanesFromCameraSpace(&cameraSpace);

        const float fLODScale = std::tan(cameraSpace.CalcFieldOfViewX() * 0.5f) /
            std::tan(0.5881760120391846f) * 0.01f;
        m_fLODScale = fLODScale;

        const ZVector3 vObserver = m_ObjectToWorldMatrix.p0;
        const uint32_t* pViewViewport = pView->Viewport();
        ZVector4 cameraViewport;
        pCamera->GetViewport(&cameraViewport);
        const uint32_t lViewWidth = pViewViewport[2] - pViewViewport[0];
        const uint32_t lViewHeight = pViewViewport[3] - pViewViewport[1];
        const uint32_t lViewportX = pViewViewport[0] + static_cast<uint32_t>(lViewWidth * cameraViewport.x);
        const uint32_t lViewportY = pViewViewport[1] + static_cast<uint32_t>(lViewHeight * cameraViewport.y);
        const uint32_t lViewportRight = pViewViewport[0] + static_cast<uint32_t>(lViewWidth * (cameraViewport.x + cameraViewport.z));
        const uint32_t lViewportBottom = pViewViewport[1] + static_cast<uint32_t>(lViewHeight * (cameraViewport.y + cameraViewport.w));
        const uint32_t lViewportWidth = lViewportRight - lViewportX;
        const uint32_t lViewportHeight = lViewportBottom - lViewportY;

        pRender->CreateFrustumFromCameraSpace(
            reinterpret_cast<ZMat4x4*>(&m_matProjection), &cameraSpace, pViewViewport, true, false);

        m_lDrawConForbid = pRenderX86->m_lDrawConForbidRender;
        if (pCamera->CameraCon & 0x2000)
            m_lDrawConForbid |= 2;
        if (pCamera->CameraCon & 0x1000)
            m_lDrawConForbid |= 1;

        ZVolumeList volumeList {};
        ZBaseGeomVolume aAlwaysDrawVolumes[3] {};
        uint32_t lNumAlwaysDrawVolumes = 0;

        if (pCamera->m_lNrAlwaysDrawGeoms)
        {
            ZBaseGeomVolume** ppVolumes = volumeList.BeginGroup(nullptr);
            for (int32_t i = 0; i < pCamera->m_lNrAlwaysDrawGeoms; ++i)
            {
                ZBaseGeom* pBaseGeom = pCamera->m_AlwaysDrawGeoms[i];
                if (!pBaseGeom)
                    continue;

                ZBaseGeomVolume& volume = aAlwaysDrawVolumes[lNumAlwaysDrawVolumes];
                pBaseGeom->GetRootTM(volume.m_RootPosition.m0, volume.m_RootPosition.p0);
                volume.m_pBaseGeom = pBaseGeom;
                ppVolumes[lNumAlwaysDrawVolumes++] = &volume;
            }
            volumeList.EndGroup(lNumAlwaysDrawVolumes);
        }

        if ((pCamera->CameraCon & 0x10000) == 0)
        {
            if (ZGEOM* pParticleController = ZGEOM::RefToPtr(g_pEngineData->m_rParticleControllerGeom))
            {
                ZBaseGeomVolume** ppVolumes = volumeList.BeginGroup(nullptr);
                ZBaseGeomVolume& volume = aAlwaysDrawVolumes[lNumAlwaysDrawVolumes++];
                volume.m_pBaseGeom = pParticleController->BaseGeom();
                ppVolumes[0] = &volume;
                volumeList.EndGroup(1);
            }
        }

        pViewSpace->GetVisibleVolumesIncludingBackdrop(&volumeList, this, (m_lDrawConForbid & 2) == 0);

        ZRenderEntryLists lists;
        pEntryList->m_pViewList = &lists;
        ZRenderEntry* apRenderEntries[2048] {};
        const uint32_t lNumRenderEntries = pDraw->CreateRenderEntries(apRenderEntries, 2048,
            &volumeList, pEntryList, this, const_cast<float*>(&vObserver.x), fLODScale);

        auto* pDrawUpdate = lists.GetList(ZRenderEntryLists::LT_DRAWUPDATE);
        ZDrawBufferSimple drawBuffer(apRenderEntries + lNumRenderEntries, lViewportWidth, lViewportHeight);
        for (uint32_t i = 0; i < pDrawUpdate->Count(); ++i)
        {
            auto* pEntry = *pDrawUpdate->Get(i);
            pEntry->GetBaseGeom()->GetGeom()->DrawBufferViewUpdate(&drawBuffer, &cameraSpace);
        }
        const uint32_t lTotalRenderEntries = lNumRenderEntries + drawBuffer.m_lNumRenderEntries;
        ZASSERT(lTotalRenderEntries <= 2048);


        auto* pEnvironment = lists.GetList(ZRenderEntryLists::LT_ENVIRONMENT);
        for (uint32_t i = 0; i < pEnvironment->Count(); ++i)
        {
            if (auto* pEntry = *pEnvironment->Get(i))
                pEntry->GetVisible(pCmdList, this, pViewSpace, pView, pEntryList);
        }

        AddSurfaceCommand(pCmdList, pView);
        CmdSetViewport(pCmdList, lViewportX, lViewportY, lViewportWidth, lViewportHeight);


        if ((pCamera->CameraCon & 0x8000) == 0)
        {
            uint32_t lCameraType = static_cast<uint32_t>(pCamera->CameraType);
            if ((pRender->m_bLetterBox && lCameraType == 4) || (pCamera->CameraCon & 0x800000))
                lCameraType = 0;

            if (lCameraType == 4)
            {
                const uint32_t lBackColor = pCamera->BackCol & 0x00FFFFFF;
                const uint32_t lBorderColor = pCamera->m_uBorderColor & 0x00FFFFFF;
                const uint32_t lScreenWidth = static_cast<uint32_t>(pRender->GetSizeX());
                const uint32_t lScreenHeight = static_cast<uint32_t>(pRender->GetSizeY());

                if (!lBackColor && !lBorderColor)
                {
                    CmdSetViewport(pCmdList, 0, 0, lScreenWidth, lScreenHeight);
                    AddViewportClearCommand(pCmdList, pView, 3, 0);
                }
                else
                {
                    CmdSetViewport(pCmdList, 0, 0, lScreenWidth, lViewportY);
                    AddViewportClearCommand(pCmdList, pView, 3, lBorderColor);

                    const uint32_t lViewportBottom = lViewportY + lViewportHeight;
                    CmdSetViewport(pCmdList, 0, lViewportBottom, lScreenWidth,
                        lScreenHeight - lViewportBottom);
                    AddViewportClearCommand(pCmdList, pView, 3, lBorderColor);
                }

                CmdSetViewport(pCmdList, lViewportX, lViewportY, lViewportWidth, lViewportHeight);
                if (lBackColor || lBorderColor)
                    AddViewportClearCommand(pCmdList, pView, 3, lBackColor);
            }
            else if (lCameraType == 5)
            {
                AddViewportClearCommand(pCmdList, pView, 2, 0);
            }
            else
            {
                const uint32_t lClearColor = lCameraType
                    ? pCamera->BackCol | 0xFF000000
                    : pCamera->BackCol & 0x00FFFFFF;
                AddViewportClearCommand(pCmdList, pView, 3, lClearColor);
            }
        }

        ViewCommandPayload viewPayload {};
        tmat(viewPayload.mWorldToView.m0.Get(), cameraSpace.m_CameraToRoot.m0.Get());
        vmtmul(viewPayload.mWorldToView.p0.Get(), cameraSpace.m_CameraToRoot.p0.Get(), cameraSpace.m_CameraToRoot.m0.Get());
        vneg(viewPayload.mWorldToView.p0.Get());
        std::memcpy(&viewPayload.mProjection, &m_matProjection, sizeof(viewPayload.mProjection));
        viewPayload.fFogNear = cameraSpace.GetFogNear();
        viewPayload.fFogFar = cameraSpace.GetFogFar();
        viewPayload.lFogColor = cameraSpace.GetFogColor();
        viewPayload.lDrawConForbid = m_lDrawConForbid;
        viewPayload.aCameraPlane[0] = -cameraSpace.m_CameraToRoot.m0.data[0];
        viewPayload.aCameraPlane[1] = -cameraSpace.m_CameraToRoot.m0.data[1];
        viewPayload.aCameraPlane[2] = -cameraSpace.m_CameraToRoot.m0.data[2];
        viewPayload.aCameraPlane[3] = vdot(cameraSpace.m_CameraToRoot.p0.Get(), cameraSpace.m_CameraToRoot.m0.data);
        ZCmdList::ZCmd* pViewCommand = BeginCommand(pCmdList, pView, ZCmdList::CMD_SET_VIEW);
        pViewCommand->m_pRenderEntryGeom = this;
        pViewCommand->AddData(&viewPayload, sizeof(viewPayload));

        const uint32_t lDrawDestination = (pCamera->CameraCon & 0x1000000) ? 1u : 17u;
        CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
            vObserver, fLODScale, 1, lDrawDestination, 3);

        // TODO: Finish me after BuildDrawChainDropShadows command payloads are fully reversed.
        // PC: BuildDrawChainDropShadows(this, pView, pCmdList, pEntryList, &lMaxShadowProjections);

        auto* pLights = lists.GetList(ZRenderEntryLists::LT_LIGHT);
        for (uint32_t i = 0; i < pLights->Count(); ++i)
        {
            if (auto* pEntry = *pLights->Get(i))
                pEntry->GetVisible(pCmdList, this, pViewSpace, pView, pEntryList);
        }

        ZRenderEntry* apEnvironment[2048] {};
        uint32_t lNumEnvironment = 0;
        for (uint32_t i = 0; i < pEnvironment->Count(); ++i)
            apEnvironment[lNumEnvironment++] = *pEnvironment->Get(i);
        if (lNumEnvironment)
        {
            // PC 0x4B9A50 initializes destination alpha before the environment pass.
            uint32_t aQuadStates[4] { 0, 8, 0, 0 };
            float fDepth = 1.0f;
            auto* pQuadCommand = BeginCommand(pCmdList, pView, ZCmdList::CMD_RENDER_FULLSCREEN_QUAD);
            pQuadCommand->AddData(aQuadStates, sizeof(aQuadStates));
            pQuadCommand->AddData(&fDepth, sizeof(fDepth));
            lColorWriteMask = 8;
            BeginCommand(pCmdList, pView, ZCmdList::CMD_SET_COLOR_WRITE_MASK)->AddData(
                &lColorWriteMask, sizeof(lColorWriteMask));
            CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apEnvironment), lNumEnvironment,
                vObserver, fLODScale, 13, 1, 3);
            lColorWriteMask = 15;
            BeginCommand(pCmdList, pView, ZCmdList::CMD_SET_COLOR_WRITE_MASK)->AddData(
                &lColorWriteMask, sizeof(lColorWriteMask));
            SurfaceCopyPayload copy { pRender->m_pBackBufferSurface, pRender->m_pViewSurfaces[1] };
            BeginCommand(pCmdList, pView, ZCmdList::CMD_COPY_SURFACE)->AddData(&copy, sizeof(copy));
        }

        CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
            vObserver, fLODScale, 6, lDrawDestination, 3);
        CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
            vObserver, fLODScale, 7, lDrawDestination, 3);
        CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
            vObserver, fLODScale, 8, lDrawDestination, 3);
        CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
            vObserver, fLODScale, 1, lDrawDestination, 4);
        CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
            vObserver, fLODScale, 7, lDrawDestination, 4);
        CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
            vObserver, fLODScale, 8, lDrawDestination, 4);

        auto* pPostFilter = static_cast<ZPostFilterWintelD3D*>(pView->GetPostFilter());
        const bool bApplyPostFilter = !g_bDisablePostEffects
            && (pCamera->CameraCon & 0x400000u) != 0 && pPostFilter;
        const bool bFirstPerson = (pCamera->CameraCon & 0x1000000u) != 0;
        const auto setSurface = [&](IDirect3DSurface9* pColor)
        {
            SurfaceCommandPayload payload { pColor, nullptr };
            BeginCommand(pCmdList, nullptr, ZCmdList::CMD_SET_SURFACE)->AddData(&payload, sizeof(payload));
        };
        const auto setColorWriteMask = [&](uint32_t mask)
        {
            BeginCommand(pCmdList, pView, ZCmdList::CMD_SET_COLOR_WRITE_MASK)->AddData(&mask, sizeof(mask));
        };
        const auto setFirstPersonBones = [&](uint32_t enabled)
        {
            BeginCommand(pCmdList, nullptr, ZCmdList::CMD_SET_FIRST_PERSON_BONES)->AddData(&enabled, sizeof(enabled));
        };
        const auto setView = [&](ViewCommandPayload& payload)
        {
            auto* pCommand = BeginCommand(pCmdList, pView, ZCmdList::CMD_SET_VIEW);
            pCommand->m_pRenderEntryGeom = this;
            pCommand->AddData(&payload, sizeof(payload));
        };
        const auto drawEntries = [&](uint32_t layer, uint32_t destination)
        {
            auto* pCommand = pCmdList->Current();
            CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(apRenderEntries), lTotalRenderEntries,
                vObserver, fLODScale, layer, destination, 7);
            return pCommand->m_lNrObjects;
        };
        const auto firstPersonProjection = [&](bool emitCommand)
        {
            ZMat4x4 projection;
            pRender->CreateFrustumFromCameraSpace(&projection, &cameraSpace, pViewViewport, true, true);
            if (emitCommand)
                BeginCommand(pCmdList, nullptr, ZCmdList::CMD_SET_PROJECTION)->AddData(&projection, sizeof(projection));
        };

        // PC 0x4B9A50: render bloom contributors before the independent depth transaction.
        if (bApplyPostFilter)
        {
            if (pPostFilter->m_fBloomAmount > 0.0f && pPostFilter->m_fBloomBlurriness > 0.0f)
            {
                BeginCommand(pCmdList, nullptr, ZCmdList::CMD_PUSH_SURFACE);
                setSurface(g_pRenderDll->m_lAntialias ? pRender->m_pAntialiasSurface : pPostFilter->m_pBloomSourceSurface);
                setColorWriteMask(7);
                AddViewportClearCommand(pCmdList, pView, 1, 0xFF000000);
                CmdSetViewport(pCmdList, lViewportX, lViewportY, lViewportWidth, lViewportHeight);
                ViewCommandPayload bloomView = viewPayload;
                pRender->CreateFrustumFromCameraSpace(&bloomView.mProjection, &cameraSpace, pViewViewport, true, false);
                setView(bloomView);
                if (bFirstPerson)
                {
                    setFirstPersonBones(1);
                    BeginCommand(pCmdList, nullptr, ZCmdList::CMD_PUSH_PROJECTION);
                    firstPersonProjection(true);
                    setColorWriteMask(0);
                    drawEntries(1, 0x10);
                    setColorWriteMask(7);
                    BeginCommand(pCmdList, nullptr, ZCmdList::CMD_POP_PROJECTION);
                    setFirstPersonBones(0);
                }
                drawEntries(1, 2);
                auto* pStaticShadows = lists.GetList(ZRenderEntryLists::LT_STATICSHADOW);
                ZASSERT(pStaticShadows->Count() < 512);
                const ZRenderEntry* apBloomShadows[512];
                uint32_t lNumBloomShadows = 0;
                for (uint32_t i = 0; i < pStaticShadows->Count(); ++i)
                {
                    auto* pEntry = *pStaticShadows->Get(i);
                    if ((pEntry->m_lControl & ZRenderEntry::RE_STATIC_SHADOW_SUB) == 0)
                        apBloomShadows[lNumBloomShadows++] = pEntry;
                }
                CmdDrawEntries(pCmdList, pView, apBloomShadows, lNumBloomShadows,
                    vObserver, fLODScale, 4, 0x12, 7);
                if (g_pRenderDll->m_lAntialias)
                {
                    SurfaceCopyPayload copy { pRender->m_pAntialiasSurface, pPostFilter->m_pBloomSourceSurface };
                    BeginCommand(pCmdList, pView, ZCmdList::CMD_COPY_SURFACE)->AddData(&copy, sizeof(copy));
                }
                BeginCommand(pCmdList, nullptr, ZCmdList::CMD_POP_SURFACE);
            }

            // PC rolls back the entire depth packet when neither layer contributes objects.
            pCmdList->m_lPreTransactionNrCmds = pCmdList->m_lNrCmds;
            pCmdList->m_pPreTransactionCurrent = pCmdList->m_pCurrent;
            BeginCommand(pCmdList, nullptr, ZCmdList::CMD_PUSH_SURFACE);
            setSurface(g_pRenderDll->m_lAntialias ? pRender->m_pAntialiasSurface : pRender->m_pAlphaBlendSurface);
            uint32_t lCameraType = static_cast<uint32_t>(pCamera->CameraType);
            if ((pRender->m_bLetterBox && lCameraType == 4) || (pCamera->CameraCon & 0x800000))
                lCameraType = 0;
            uint32_t lDepthClearFlags = 1;
            if (lCameraType == 4)
            {
                const uint32_t lScreenWidth = static_cast<uint32_t>(pRender->GetSizeX());
                const uint32_t lScreenHeight = static_cast<uint32_t>(pRender->GetSizeY());
                const uint32_t lBorderColor = pCamera->m_uBorderColor & 0x00FFFFFF;
                CmdSetViewport(pCmdList, 0, 0, lScreenWidth, lViewportY);
                AddViewportClearCommand(pCmdList, pView, 3, lBorderColor);
                const uint32_t lViewportBottom = lViewportY + lViewportHeight;
                CmdSetViewport(pCmdList, 0, lViewportBottom, lScreenWidth, lScreenHeight - lViewportBottom);
                AddViewportClearCommand(pCmdList, pView, 3, lBorderColor);
            }
            else if (lCameraType == 5)
            {
                lDepthClearFlags = 2;
            }
            CmdSetViewport(pCmdList, lViewportX, lViewportY, lViewportWidth, lViewportHeight);
            AddViewportClearCommand(pCmdList, pView, lDepthClearFlags, 0xFFFFFFFF);
            ViewCommandPayload depthView = viewPayload;
            pRender->CreateFrustumFromCameraSpace(&depthView.mProjection, &cameraSpace, pViewViewport, true, false);
            depthView.fFogNear = 0.0f;
            depthView.fFogFar = CalculatePostFilterDepthFar(cameraSpace, g_PostFilterDepthFarScale);
            depthView.lFogColor = 0xFFFFFFFF;
            setView(depthView);
            const bool bDepthPassEnabled = IsPostFilterDepthPassEnabled(pPostFilter);
            uint32_t lDepthObjects = bDepthPassEnabled ? drawEntries(9, 1) : 0;
            lDepthObjects += drawEntries(10, 4);
            if (bFirstPerson && bDepthPassEnabled)
            {
                setFirstPersonBones(1);
                AddViewportClearCommand(pCmdList, pView, 2, 0);
                BeginCommand(pCmdList, nullptr, ZCmdList::CMD_PUSH_PROJECTION);
                firstPersonProjection(true);
                lDepthObjects += drawEntries(9, 0x10);
                BeginCommand(pCmdList, nullptr, ZCmdList::CMD_POP_PROJECTION);
                setFirstPersonBones(0);
            }
            BeginCommand(pCmdList, nullptr, ZCmdList::CMD_POP_SURFACE);
            if (!lDepthObjects)
            {
                pCmdList->m_lNrCmds = pCmdList->m_lPreTransactionNrCmds;
                pCmdList->m_pCurrent = pCmdList->m_pPreTransactionCurrent;
            }
        }

        if (bFirstPerson)
        {
            setFirstPersonBones(1);
            AddViewportClearCommand(pCmdList, pView, 2, 0);
            BeginCommand(pCmdList, nullptr, ZCmdList::CMD_PUSH_PROJECTION);
            // PC emits SET_PROJECTION here only inside the enabled-postfilter branch.
            firstPersonProjection(bApplyPostFilter);
            drawEntries(1, 0x10);
            drawEntries(7, 0x10);
            BeginCommand(pCmdList, nullptr, ZCmdList::CMD_POP_PROJECTION);
            setFirstPersonBones(0);
        }
        if (bApplyPostFilter)
            BeginCommand(pCmdList, pView, ZCmdList::CMD_APPLY_POSTFILTER);

        pEntryList->m_pViewList = nullptr;
    }

    ZRenderEntryCameraD3D* ZRenderEntryCameraD3D::Create(const ZRenderEntryGeomCreateInfo& sInfo)
    {
        if (!sInfo.m_pBaseGeom)
            return nullptr;

        const auto* pGeom = sInfo.m_pBaseGeom->GetGeom();
        const bool bCamera = pGeom
            ? pGeom->IsDerivedFrom<ZCAMERA>()
            : sInfo.m_pBaseGeom->IsDerivedFromStdObj(ZCAMERA::m_Id);
        if (!bCamera)
            return nullptr;

        return ZUniMemory::New<ZRenderEntryCameraD3D>(sInfo);
    }

    void ZRenderEntryCameraD3D::BuildDrawChainDropShadows(ZRenderEntryGeom* pParentRenderEntryGeom, ZRenderView* pRenderView, ZCmdList* pCmdList, ZRenderEntryLists* pGeomList, uint32_t* plMaxProjections)
    {
        auto* pShared = ZSharedResourcesD3D::g_pInstance;
        auto* pListUser = g_pEngineData->m_pListUser;
        if (!pShared || !pListUser || !g_pSysInterface->m_lShadowDetail || !pShared->m_lShadowMapPassesNr)
            return;
        const char* pName = pParentRenderEntryGeom->GetBaseGeom()->Name();
        if (pName && strcmp(pName, "ZWindowsCamera") == 0)
            return;

        auto* pLists = pGeomList->m_pViewList;
        if (!pLists)
            return;
        auto* pDraw = IDraw::Instance<ZRenderDraw>();
         const ZVector3 vObserver = m_ObjectToWorldMatrix.p0;
        const float fLODScale = m_matProjection._11;

        uint8_t aCompiled[4096] {};
        ZShadowListBuild builder;
        builder.Init(aCompiled, sizeof(aCompiled));
        auto* pLights = pLists->GetList(ZRenderEntryLists::LT_LIGHT);
         for (uint32_t i = 0; i < pLights->Count(); ++i)
         {
            auto* pLightEntry = *pLights->Get(i);
            auto* pLight = pLightEntry ? pLightEntry->GetBaseGeom() : nullptr;
             if (pLight && !pLight->IsDerivedFrom<ZENVIRONMENT>())
             {
                 // The PC build also rejects light primitive bone-declaration
                 // chunks here. SPrimInfo is not represented in the current
                 // headers, so do not invent its payload layout.
                 builder.ProcessLight(pListUser, pLight);
             }
        }
        builder.ProcessEnvironment(pLists->GetList(ZRenderEntryLists::LT_BONES));
        builder.Compile();

        ZRenderEntry* apRenderEntries[2048] {};
        uint32_t lNumEntries = 0;
        auto* pStatic = pLists->GetList(ZRenderEntryLists::LT_STATICSHADOW);
        for (uint32_t i = 0; i < pStatic->Count(); ++i)
        {
            auto* pEntry = *pStatic->Get(i);
            if (pEntry && (pEntry->m_lControl & ZRenderEntry::RE_STATIC_SHADOW_SUB) == 0)
                apRenderEntries[lNumEntries++] = pEntry;
        }
        CmdDrawEntries(pCmdList, pRenderView, const_cast<const ZRenderEntry**>(apRenderEntries), lNumEntries,
            vObserver, fLODScale, 4, 1, 7);

        ShadowCandidate aCandidates[16] {};
        uint32_t lNumCandidates = 0;
        ZShadowListUser user;
        user.Init(aCompiled);
        for (int s = 0; s < user.GetNumSets(); ++s)
        {
            SetHeader* pSet = user.GetSetHeader();
            for (int c = 0; c < pSet->lNumCasters; ++c)
            {
                CasterHeader* pCaster = user.GetCasterHeader();
                const ZBaseGeom** ppReceivers = user.GetReceiverBase(pCaster->lNumReceivers);
                ZRenderEntry* pCasterEntry = EntryForBaseGeom(pDraw, pCaster->pCaster);
                if (!pCasterEntry)
                    continue;
                auto* pBonesEntry = static_cast<ZRenderEntryBones*>(pCasterEntry);
                const float fDistance = pBonesEntry->m_fMinDistanceToObservers;
                if (fDistance > 2000.0f)
                    continue;
                const float fFade = clamp((2000.0f - fDistance) * 0.21333334f, 0.0f, 64.0f);
                const float fPriority = CalculateShadowIntensity(pSet->pLight, pCaster->pCaster) *
                    (1.0f - fDistance * 0.00015f) * fFade;
                if (fPriority <= 0.0f)
                    continue;
                uint32_t lInsert = lNumCandidates;
                while (lInsert && fPriority > aCandidates[lInsert - 1].fPriority)
                    --lInsert;
                if (lInsert >= 16)
                    continue;
                const uint32_t lEnd = (std::min)(lNumCandidates, 15u);
                for (uint32_t lMove = lEnd; lMove > lInsert; --lMove)
                    aCandidates[lMove] = aCandidates[lMove - 1];
                aCandidates[lInsert] = { pSet->pLight, pCaster->pCaster, ppReceivers,
                    static_cast<uint32_t>(pCaster->lNumReceivers), fPriority, fDistance };
                lNumCandidates = (std::min)(lNumCandidates + 1, 16u);
            }
        }

        const uint32_t lBatchSize = (std::min)(4u, static_cast<uint32_t>(pShared->m_lShadowMapPassesNr));
        for (uint32_t first = 0; first < lNumCandidates; first += lBatchSize)
        {
            const uint32_t count = (std::min)(lBatchSize, lNumCandidates - first);
            bool abValid[4] {};
            for (uint32_t i = 0; i < count; ++i)
            {
                const ShadowCandidate& candidate = aCandidates[lNumCandidates - first - i - 1];
                ZRenderEntry* pCaster = EntryForBaseGeom(pDraw, candidate.pCaster);
                if (!pCaster)
                    continue;
                abValid[i] = true;
                 ShadowProjectionPayload projection {};
                projection.lType = 1;
                projection.lPrim = candidate.pLight->m_lPrim;
                AddShadowPayload(BeginShadowCommand(pCmdList, pRenderView, static_cast<ZCmdList::CMD>(3)), projection);
                ShadowReceiverPayload receiver {};
                AddShadowPayload(BeginShadowCommand(pCmdList, pRenderView, static_cast<ZCmdList::CMD>(6)), receiver);
                const ZRenderEntry* pCasterEntries[] = { pCaster };
                CmdDrawEntries(pCmdList, pRenderView, pCasterEntries, 1, vObserver, fLODScale, 2, 0x19, 7);
            }
            BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_SHADOW_CASTERS_START_2);
            for (uint32_t i = 0; i < count; ++i)
            {
                if (!abValid[i])
                    continue;
                const ShadowCandidate& candidate = aCandidates[lNumCandidates - first - i - 1];
                lNumEntries = 0;
                for (uint32_t r = 0; r < candidate.lNumReceivers && lNumEntries < 2048; ++r)
                    if (auto* pEntry = EntryForBaseGeom(pDraw, candidate.ppReceivers[r]))
                        apRenderEntries[lNumEntries++] = pEntry;
                ShadowReceiverPayload receiver {};
                AddShadowPayload(BeginShadowCommand(pCmdList, pRenderView, static_cast<ZCmdList::CMD>(6)), receiver);
                CmdDrawEntries(pCmdList, pRenderView, const_cast<const ZRenderEntry**>(apRenderEntries), lNumEntries,
                    vObserver, fLODScale, 5, 1, 7);
            }
            BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_SHADOW_RECEIVERS_START);

            for (uint32_t i = 0; i < count; ++i)
            {
                if (!abValid[i])
                    continue;
                const ShadowCandidate& candidate = aCandidates[lNumCandidates - first - i - 1];
                ShadowReceiverPayload receiver {};
                AddShadowPayload(BeginShadowCommand(pCmdList, pRenderView, static_cast<ZCmdList::CMD>(6)), receiver);
                ShadowSetupPayload setup {};
                memcpy(setup.mProjection, candidate.pCaster->m_mMat, sizeof(candidate.pCaster->m_mMat));
                const uint32_t alpha = static_cast<uint32_t>((std::min)(candidate.fPriority * 4.24f, 255.0f));
                setup.lColor = (alpha << 24) | 0x00FFFFFFu;
                AddShadowPayload(BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_SHADOW_SETUP), setup);
                BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_CLEAR_AND_BEGIN_ALPHABLEND_MAX);
                lNumEntries = 0;
                for (uint32_t r = 0; r < candidate.lNumReceivers && lNumEntries < 2048; ++r)
                    if (auto* pEntry = EntryForBaseGeom(pDraw, candidate.ppReceivers[r]))
                        apRenderEntries[lNumEntries++] = pEntry;
                CmdDrawEntries(pCmdList, pRenderView, const_cast<const ZRenderEntry**>(apRenderEntries), lNumEntries,
                    vObserver, fLODScale, 3, 1, 7);
                BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_BEGIN_ALPHABLEND_MAX);
            }
        }

        BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_CLEAR_AND_BEGIN_ALPHABLEND_MAX);
        lNumEntries = 0;
        for (uint32_t i = 0; i < pStatic->Count(); ++i)
        {
            auto* pEntry = *pStatic->Get(i);
            if (pEntry && (pEntry->m_lControl & ZRenderEntry::RE_STATIC_SHADOW_SUB) != 0)
                apRenderEntries[lNumEntries++] = pEntry;
        }
        CmdDrawEntries(pCmdList, pRenderView, const_cast<const ZRenderEntry**>(apRenderEntries), lNumEntries,
            vObserver, fLODScale, 0x11, 1, 7);

        auto* pBones = pLists->GetList(ZRenderEntryLists::LT_BONES);
        uint32_t lMaxProjections = 0;
        for (uint32_t i = 0; i < pBones->Count(); ++i)
        {
            auto* pEntry = *pBones->Get(i);
            if (pEntry)
                lMaxProjections = (std::max)(lMaxProjections, pEntry->m_unk14);
        }
        if (plMaxProjections)
            *plMaxProjections = lMaxProjections;
        BuildDrawChainStaticShadowTextureProjections(pCmdList, lMaxProjections,
            *reinterpret_cast<ZStackArray<1024, ZRenderEntryGeom*>*>(pBones), pRenderView,
            vObserver, fLODScale, 0, 0xC);
        BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_BEGIN_ALPHABLEND_MAX);
        const uint32_t* pViewport = pRenderView->Viewport();
        uint32_t viewport[4] { pViewport[0], pViewport[1], pViewport[2] - pViewport[0], pViewport[3] - pViewport[1] };
        auto* pViewportCmd = BeginShadowCommand(pCmdList, pRenderView, ZCmdList::CMD_END_ALPHABLEND_MAX);
        pViewportCmd->AddData(viewport, sizeof(viewport));
    }

    void ZRenderEntryCameraD3D::BuildDrawChainStaticShadowTextureProjections(
        ZCmdList* pCmdList,
        uint32_t lMaxProjections,
        ZStackArray<1024u, ZRenderEntryGeom*>& LnkList,
        ZRenderView* pRenderView,
        const ZVector3& vObserver,
        float fLODScale,
        uint32_t lType,
        uint32_t lLayer)
    {
        auto* const pRenderDraw = static_cast<ZRenderDraw*>(IDraw::Instance());

        for (uint32_t lProjection = 0; lProjection < lMaxProjections; ++lProjection)
        {
            ZRenderEntry* apRenderEntries[2048] {};
            uint32_t lNumRenderEntries = 0;

            for (uint32_t i = 0; i < LnkList.Count(); ++i)
            {
                ZRenderEntryGeom* pEntry = *LnkList.Get(i);
                if (!pEntry || pEntry->m_unk14 <= lProjection)
                    continue;

                auto* pInstance = pEntry->m_RenderEntryInstanceTable[lProjection];
                if (!pInstance || !pInstance->pRenderObjectInstance
                    || (pInstance->pRenderObjectInstance->m_lFlags & 0x20000000u) != (lType << 29))
                    continue;

                ZASSERT(lNumRenderEntries < 2048);
                apRenderEntries[lNumRenderEntries++] = pEntry;

                ZStackArray<1024, ZRenderEntry::ZAttachedBaseGeom> attachedGeoms;
                pEntry->GetAttachedBaseGeoms(&attachedGeoms);
                for (uint32_t j = 0; j < attachedGeoms.Count(); ++j)
                {
                    const uint16_t lDrawId = attachedGeoms.Get(j)->m_pBaseGeom->m_lDrawId;
                    if (!lDrawId)
                        continue;

                    ZRenderEntry* pAttachedEntry = pRenderDraw->m_apRenderEntryLookup[lDrawId & 0x7FFFu];
                    if (pAttachedEntry)
                    {
                        ZASSERT(lNumRenderEntries < 2048);
                        apRenderEntries[lNumRenderEntries++] = pAttachedEntry;
                    }
                }
            }

            if (!lNumRenderEntries)
                continue;

            ZCmdList::ZCmd* pCmd = pCmdList->Current();
            pCmd->m_lType = static_cast<ZCmdList::CMD>(40);
            pCmd->m_pRenderEntryGeom = nullptr;
            pCmd->m_pCmdList = pCmdList;
            pCmd->m_pRenderView = pRenderView;
            pCmd->m_lLayer = 18;
            pCmd->m_lNrObjects = 0;
            pCmdList->NextCommand();

            *reinterpret_cast<uint32_t*>(pCmd->AddData(sizeof(uint32_t))) = lProjection;

            SRenderEntryNotifyInfo sNotifyInfo {};
            sNotifyInfo.fLODScale = fLODScale;
            sNotifyInfo.vObserver[0] = vObserver.x;
            sNotifyInfo.vObserver[1] = vObserver.y;
            sNotifyInfo.vObserver[2] = vObserver.z;

            for (uint32_t i = 0; i < lNumRenderEntries; ++i)
            {
                auto* pEntry = apRenderEntries[i];
                pEntry->CalcLODMask(&sNotifyInfo);
                pEntry->AddToDrawChain(pCmd, 0, 1u << lLayer, 1, 7, false);
            }
        }
    }

    float ZRenderEntryCameraD3D::CalculateShadowIntensity(const ZBaseGeom* pLight, const ZBaseGeom* pCaster)
    {
        ZVector3 vCaster;
        ZVector3 vVect(0.0f, 1.0f, 0.0f);

        pCaster->GetCen(vCaster);
        pCaster->GetRootPoint(vCaster);
        const_cast<ZBaseGeom*>(pLight)->GetLocalPointVect(vCaster, vVect);

        const auto* const pLightPrim = ZPrimHandle{ pLight->m_lPrim }.Get<SPrimLightSpot>();

        if (pLightPrim->lLightType == LTENVIRONMENT || pLightPrim->lLightType == LTDIRECTIONAL)
        {
            return 1.0f;
        }
        else if (pLightPrim->lLightType > 2u)
        {
            return 0.0f;
        }

        const float fDist = 1.0f / (pLightPrim->fFarRange - pLightPrim->fNearRange);
        const float fInvDist = -fDist;
        const float fIntensity = pLightPrim->fFarRange * fDist;

        ZVector3 vToLight;
        const float fRadialBottleneck = (std::max)(0.0f, vnorm(vToLight.Get(), vCaster.Get()) - pCaster->m_fRadius);
        const float fAttenuation = clamp(fIntensity + fRadialBottleneck * fInvDist, 0.0f, 1.0f);

        vneg(vToLight.Get());

        float fShadowIntensity;
        if (g_PC_XBOX_EnableDotFadeDropShadows)
        {
            const float fDotFade = vdot(vToLight.Get(), vVect.Get()) * fAttenuation;
            fShadowIntensity = (std::max)(0.0f, fDotFade);
        }
        else
        {
            fShadowIntensity = fAttenuation;
        }

        const uint8_t lLightType = pLightPrim->lLightType;
        if (lLightType != LTSPOT && lLightType != LTSPOTSQUARE)
        {
            return fShadowIntensity;
        }

        if (vCaster.z <= 0.0f)
        {
            return 0.0f;
        }

        float fConeFactor;
        if (lLightType == LTSPOTSQUARE)
        {
            const auto* const pSquare = static_cast<const SPrimLightSpotSquare*>(pLightPrim);
            const float fTanFallOff = std::tan(pSquare->fFallOff);
            const float fSquareSize = std::sqrt(pSquare->fAspect) * fTanFallOff;
            const float fHotSpotRange = 1.0f - std::tan(pSquare->fHotSpot) / fTanFallOff;
            const float fInvDepth = 1.0f / vCaster.z;
            const float fOffset = -1.0f / fHotSpotRange;
            float fX = std::fabs((1.0f / (fHotSpotRange * fSquareSize)) * vCaster.x * fInvDepth) + fOffset;
            float fY = std::fabs((1.0f / (fSquareSize / pSquare->fAspect * fHotSpotRange)) * vCaster.y * fInvDepth) + fOffset;
            fX = clamp(fX, -1.0f, 0.0f);
            fY = clamp(fY, -1.0f, 0.0f);
            fConeFactor = fY * fX;
        }
        else
        {
            const float fInvRange = 1.0f / (pLightPrim->fCosHotSpot - pLightPrim->fCosFallOff);
            const float fCone = fInvRange * (-vToLight.z - pLightPrim->fCosFallOff);
            fConeFactor = clamp(fCone, 0.0f, 1.0f);
        }

        return fShadowIntensity * fConeFactor * fConeFactor * (3.0f - 2.0f * fConeFactor);
    }
}
