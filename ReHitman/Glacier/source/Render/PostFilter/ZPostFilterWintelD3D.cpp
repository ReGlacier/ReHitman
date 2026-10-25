#include <Glacier/Render/PostFilter/ZPostFilterWintelD3D.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <Glacier/ZUniMemory.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Data/ZGameData.h>
#include <algorithm>
#include <utility>


namespace Glacier
{
    namespace
    {
        // PC 0x4A4BD0 saves/replays exactly these states (0x4A4AF0/0x4A4B70).
        constexpr D3DRENDERSTATETYPE g_FilterRenderStates[] = {
            D3DRS_ZENABLE, D3DRS_FILLMODE, D3DRS_ZWRITEENABLE, D3DRS_ALPHATESTENABLE,
            D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_CULLMODE, D3DRS_ALPHABLENDENABLE,
            D3DRS_FOGENABLE, D3DRS_STENCILENABLE, D3DRS_LIGHTING, D3DRS_COLORWRITEENABLE, D3DRS_BLENDOP
        };
        constexpr D3DTEXTURESTAGESTATETYPE g_FilterStageStates[] = {
            D3DTSS_COLOROP, D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_ALPHAOP,
            D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2, D3DTSS_TEXCOORDINDEX, D3DTSS_TEXTURETRANSFORMFLAGS
        };
        DWORD g_SavedFilterRenderStates[13]{};
        DWORD g_SavedFilterStageStates[4][8]{};

        // PC 0x7F8120: overlapping 32-bit additive state, advanced locally for each frame.
        uint8_t g_NoiseState[8] = {0x67, 0x52, 0x43, 0x23, 0x2F, 0xB7, 0x4A, 0x98};
        uint32_t g_NoiseColumns = 0;
        uint32_t g_NoiseRows = 0;
        uint32_t* g_pNoiseCornerColors = nullptr;

        struct PaletteLockRecord
        {
            IDirect3DTexture9* pTexture;
            D3DLOCKED_RECT lockedRect;
            uint32_t stride;
            uint32_t colors[256];
            PaletteLockRecord* pNext;
        };

        // Only active locks need storage; texture keys keep multiple postfilter instances independent.
        PaletteLockRecord* g_pPaletteLocks = nullptr;

        PaletteLockRecord** FindPaletteLock(IDirect3DTexture9* pTexture)
        {
            auto** ppRecord = &g_pPaletteLocks;
            while (*ppRecord && (*ppRecord)->pTexture != pTexture)
                ppRecord = &(*ppRecord)->pNext;
            return ppRecord;
        }

        uint32_t* LockPaletteTexture(IDirect3DTexture9* pTexture, bool vertical)
        {
            if (!pTexture || *FindPaletteLock(pTexture))
                return nullptr;
            auto* pRecord = static_cast<PaletteLockRecord*>(ZUniMemory::Allocate(sizeof(PaletteLockRecord)));
            if (!pRecord)
                return nullptr;
            pRecord->lockedRect = {};
            if (FAILED(pTexture->LockRect(0, &pRecord->lockedRect, nullptr, 0)))
            {
                ZUniMemory::Free(pRecord);
                return nullptr;
            }
            const int minimumPitch = static_cast<int>(vertical ? sizeof(uint32_t) : sizeof(pRecord->colors));
            if (!pRecord->lockedRect.pBits || pRecord->lockedRect.Pitch < minimumPitch)
            {
                pTexture->UnlockRect(0);
                ZUniMemory::Free(pRecord);
                return nullptr;
            }
            pRecord->pTexture = pTexture;
            pRecord->stride = vertical ? static_cast<uint32_t>(pRecord->lockedRect.Pitch) : sizeof(uint32_t);
            const auto* pPixels = static_cast<const uint8_t*>(pRecord->lockedRect.pBits);
            for (uint32_t entry = 0; entry < 256; ++entry)
                std::memcpy(pRecord->colors + entry, pPixels + entry * pRecord->stride, sizeof(uint32_t));
            pRecord->pNext = g_pPaletteLocks;
            g_pPaletteLocks = pRecord;
            return pRecord->colors;
        }

        int UnlockPaletteTexture(IDirect3DTexture9* pTexture, bool discardChanges = false)
        {
            if (!pTexture)
                return 0;
            auto** ppRecord = FindPaletteLock(pTexture);
            auto* pRecord = *ppRecord;
            if (!pRecord)
                return 0;
            if (!discardChanges)
            {
                auto* pPixels = static_cast<uint8_t*>(pRecord->lockedRect.pBits);
                for (uint32_t entry = 0; entry < 256; ++entry)
                    std::memcpy(pPixels + entry * pRecord->stride, pRecord->colors + entry, sizeof(uint32_t));
            }
            const HRESULT result = pTexture->UnlockRect(0);
            // Keep a failed normal unlock retryable; resource teardown must remove its record regardless.
            if (FAILED(result) && !discardChanges)
                return 0;
            *ppRecord = pRecord->pNext;
            ZUniMemory::Free(pRecord);
            return SUCCEEDED(result) ? 1 : 0;
        }

        uint32_t NoiseWord(const uint8_t* pState, uint32_t offset)
        {
            uint32_t value;
            std::memcpy(&value, pState + offset, sizeof(value));
            return value;
        }

        void SetNoiseWord(uint8_t* pState, uint32_t offset, uint32_t value)
        {
            std::memcpy(pState + offset, &value, sizeof(value));
        }

        void AdvanceNoise(uint8_t* pState)
        {
            SetNoiseWord(pState, 0, NoiseWord(pState, 0) + NoiseWord(pState, 2));
            SetNoiseWord(pState, 2, NoiseWord(pState, 2) + NoiseWord(pState, 4));
            SetNoiseWord(pState, 4, NoiseWord(pState, 4) + NoiseWord(pState, 0));
        }

        bool SetFilterTarget(IDirect3DTexture9* pTexture)
        {
            for (DWORD stage = 0; stage < 4; ++stage)
                g_pd3dDevice->SetTexture(stage, nullptr);
            IDirect3DSurface9* pSurface = nullptr;
            if (!pTexture || FAILED(pTexture->GetSurfaceLevel(0, &pSurface)))
                return false;
            const HRESULT result = g_pd3dDevice->SetRenderTarget(0, pSurface);
            pSurface->Release();
            return SUCCEEDED(result);
        }

        void CheckFilterCall(HRESULT result)
        {
            ZASSERT(SUCCEEDED(result));
        }

        void RequireFilterTarget(IDirect3DTexture9* pTexture)
        {
            const bool succeeded = SetFilterTarget(pTexture);
            ZASSERT(succeeded);
        }

        // PC 0x4A4D50/0x4A4F70/0x4A51A0 share this XYZRHW/diffuse layout.
        void DrawFilterQuad(float width, float height, uint32_t sets, const float* pUV,
            D3DCOLOR color = 0xFFFFFFFF, float x = 0.0f, float y = 0.0f)
        {
            IDirect3DVertexBuffer9* pBuffer = sets == 1 ? g_pVBPDT1
                : (sets == 2 ? g_pVBPDT2 : g_pVBPDT3);
            const uint32_t stride = 5 + 2 * sets;
            float* pVertices = nullptr;
            const HRESULT result = pBuffer->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_DISCARD);
            ZASSERT(SUCCEEDED(result));
            for (uint32_t vertex = 0; vertex < 4; ++vertex)
            {
                float* pVertex = pVertices + vertex * stride;
                pVertex[0] = x + (vertex >= 2 ? width : 0.0f) - 0.5f;
                pVertex[1] = y + (vertex & 1 ? height : 0.0f) - 0.5f;
                pVertex[2] = 0.0f;
                pVertex[3] = 1.0f;
                std::memcpy(pVertex + 4, &color, sizeof(color));
                std::memcpy(pVertex + 5, pUV + vertex * sets * 2, sets * 2 * sizeof(float));
            }
            pBuffer->Unlock();
            g_pd3dDevice->SetIndices(nullptr);
            g_pd3dDevice->SetStreamSource(0, pBuffer, 0, stride * sizeof(float));
            g_pd3dDevice->SetVertexShader(nullptr);
            g_pd3dDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | (sets << D3DFVF_TEXCOUNT_SHIFT));
            g_pd3dDevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
            g_pd3dDevice->SetStreamSource(0, nullptr, 0, 0);
        }

        void UnitQuadUV(float* pUV, uint32_t sets)
        {
            for (uint32_t vertex = 0; vertex < 4; ++vertex)
                for (uint32_t stage = 0; stage < sets; ++stage)
                {
                    *pUV++ = vertex >= 2 ? 1.0f : 0.0f;
                    *pUV++ = vertex & 1 ? 1.0f : 0.0f;
                }
        }

        // PC 0x4A51A0: XYZRHW/diffuse and three independent UV pairs.
        void DrawDepthFilterQuad(uint32_t width, uint32_t height, float depthU, float depthV)
        {
            float* pVertices = nullptr;
            if (FAILED(g_pVBPDT3->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_DISCARD)))
                return;
            for (uint32_t vertex = 0; vertex < 4; ++vertex)
            {
                float* pVertex = pVertices + vertex * 11;
                const float u = vertex >= 2 ? 1.0f : 0.0f;
                const float v = vertex & 1 ? 1.0f : 0.0f;
                pVertex[0] = u * width - 0.5f;
                pVertex[1] = v * height - 0.5f;
                pVertex[2] = 0.0f;
                pVertex[3] = 1.0f;
                const D3DCOLOR color = 0xFFFFFFFF;
                std::memcpy(pVertex + 4, &color, sizeof(color));
                pVertex[5] = pVertex[7] = u;
                pVertex[6] = pVertex[8] = v;
                pVertex[9] = u * depthU;
                pVertex[10] = v * depthV;
            }
            g_pVBPDT3->Unlock();
            g_pd3dDevice->SetIndices(nullptr);
            g_pd3dDevice->SetStreamSource(0, g_pVBPDT3, 0, 44);
            g_pd3dDevice->SetVertexShader(nullptr);
            g_pd3dDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX3);
            g_pd3dDevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
            g_pd3dDevice->SetStreamSource(0, nullptr, 0, 0);
        }
    }

    ZPostFilterWintelD3D::ZPostFilterWintelD3D()
        : ZPostFilter()
    {
        m_pSavedColorTarget = nullptr;
        m_pSavedDepthTarget = 0;
        m_lSavedTargetFormat = 0;
        m_lSavedTargetType = 0;
        m_lSavedTargetUsage = 0;
        m_lSavedTargetPool = 0;
        m_lSavedTargetMultisampleType = 0;
        m_lSavedTargetMultisampleQuality = 0;
        m_lSavedTargetWidth = 0;
        m_lSavedTargetHeight = 0;
        m_iTargetBuffer = 0;
        m_pFilterTexture0 = nullptr;
        m_pFilterTexture1 = nullptr;
        m_pTargetTexture = 0;
        m_pSourceTexture = 0;
        m_pBloomAddShader = nullptr;
        m_pTextureAlphaBlendShader = nullptr;
        m_pHeatBumpTexture = nullptr;
        m_pBlurTextureEven = nullptr;
        m_pBlurTextureOdd = nullptr;
        m_pDepthColorTexture = nullptr;
        m_pBlurResultTexture = 0;
        m_pDepthLinearizationTexture = nullptr;
        for (auto& pTexture : m_pPaletteTexture)
            pTexture = nullptr;
        m_pDepthCurveTexture = nullptr;
        m_pBlurSourceTexture = 0;
        m_pFinishSelectionPalette = nullptr;
        m_pFeedbackTexture = nullptr;
        m_pNoiseTexture = nullptr;
        m_pBloomSourceTexture = nullptr;
        m_pBloomSourceSurface = nullptr;
        m_pRender = g_pSysInterface->WindowFirst;
        m_pNoisePositionBuffer = 0;
        m_pNoiseColorBuffer = 0;
        m_pNoiseIndexBuffer = 0;
        m_pNoiseVertexShader = nullptr;
        m_pBlurShader = nullptr;
        m_pDepthCurveSelectShader = nullptr;
        m_pDepthSelectShader = nullptr;
        m_pColorCurveShader = nullptr;
        m_pColorOffsetShader = nullptr;
        m_pFinishSelectionShader = nullptr;
        m_pSquaredColorMagnitudeShader = nullptr;
        m_pTextureAlphaColorCurveShader = nullptr;
        m_pNoiseShader = nullptr;
        m_pNoiseVertexDeclaration = nullptr;
        m_bZBPassEnable = 0;
        m_bDepthEnabled = 0;
        m_bFeedbackUninitialized = 1;
        m_bHasBumpEnv = 0;
        m_fCachedHeatUScale = -1.0f;
        m_lBlurWeightBias = 0;
        m_Viewport[0] = 0;
        m_Viewport[1] = 0;
        m_Viewport[2] = 0;
        m_Viewport[3] = 0;
        m_fCachedFinishSelect = -12345678.0f;
        m_fCachedFinishBlend = -12345678.0f;
    }

    ZPostFilterWintelD3D::~ZPostFilterWintelD3D()
    {
        FreeDeviceBuffers();
        g_pPostFilter = nullptr;
        m_pRender = nullptr;
    }

    void ZPostFilterWintelD3D::Update(ZRenderViewBase*)
    {
        // PC 0x4AC3D0: preserve all eight calls and their order.
        if (!BeginPostFilter())
            return;
        // TEMPORARY_GPU_CAPTURE_BEGIN
        static uint32_t captureFrame = 0;
        const bool capture = g_pGameData->IsFrontEnd() && ++captureFrame == 30;
        const auto snapshot = [&](const char* path)
        {
            if (capture)
            {
                using SaveTextureFunction = HRESULT (WINAPI*)(LPCSTR, D3DXIMAGE_FILEFORMAT, LPDIRECT3DBASETEXTURE9, const PALETTEENTRY*);
                auto save = reinterpret_cast<SaveTextureFunction>(GetProcAddress(GetModuleHandleA("d3dx9_27.dll"), "D3DXSaveTextureToFileA"));
                if (save) save(path, D3DXIFF_PNG, m_pSourceTexture, nullptr);
            }
        };
        snapshot("B:/Projects/ReHitman/Tools/menu-filter-input.png");
        ApplyBloomFilter();
        snapshot("B:/Projects/ReHitman/Tools/menu-filter-bloom.png");
        ApplyColorAndDepthFilter(m_pSourceTexture, m_pTargetTexture);
        snapshot("B:/Projects/ReHitman/Tools/menu-filter-depth.png");
        m_iTargetBuffer = m_pTargetTexture == m_pFilterTexture0 ? 0 : 1;
        ApplyHeatShimmerFilter();
        ApplyFinishFilter();
        snapshot("B:/Projects/ReHitman/Tools/menu-filter-finish.png");
        ApplyFeedbackFilter();
        snapshot("B:/Projects/ReHitman/Tools/menu-filter-feedback.png");
        ApplyColorOffsetFilter();
        ApplyNoiseFilter();
        snapshot("B:/Projects/ReHitman/Tools/menu-filter-noise.png");
        // TEMPORARY_GPU_CAPTURE_END
        EndPostFilter();
    }

    void ZPostFilterWintelD3D::PromoteTarget()
    {
        m_pSourceTexture = m_iTargetBuffer ? m_pFilterTexture1 : m_pFilterTexture0;
        m_iTargetBuffer = 1 - m_iTargetBuffer;
        m_pTargetTexture = m_iTargetBuffer ? m_pFilterTexture1 : m_pFilterTexture0;
    }

    void ZPostFilterWintelD3D::RestoreFilterViewport()
    {
        m_pRender->SetViewport(static_cast<float>(m_Viewport[0]), static_cast<float>(m_Viewport[1]),
            static_cast<float>(m_Viewport[2]), static_cast<float>(m_Viewport[3]));
    }

    void ZPostFilterWintelD3D::ResetFilterTextureStages()
    {
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            g_pd3dDevice->SetTexture(stage, nullptr);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, stage);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_COLORARG2, D3DTA_CURRENT);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
        }
    }

    bool ZPostFilterWintelD3D::BeginPostFilter()
    {
        if (g_bDisablePostEffects || !g_pd3dDevice || !m_pFilterTexture0
            || static_cast<ZRenderWintelD3D*>(m_pRender)->m_bRequiresPowerOfTwoTextures
            || g_pRenderDll->m_fPostFilterLOD == 0.0f)
            return false;
        g_pd3dDevice->GetRenderTarget(0, &m_pSavedColorTarget);
        g_pd3dDevice->GetDepthStencilSurface(&m_pSavedDepthTarget);
        D3DSURFACE_DESC description{};
        m_pSavedColorTarget->GetDesc(&description);
        m_lSavedTargetFormat = description.Format;
        m_lSavedTargetType = description.Type;
        m_lSavedTargetUsage = description.Usage;
        m_lSavedTargetPool = description.Pool;
        m_lSavedTargetMultisampleType = description.MultiSampleType;
        m_lSavedTargetMultisampleQuality = description.MultiSampleQuality;
        m_lSavedTargetWidth = description.Width;
        m_lSavedTargetHeight = description.Height;
        // PC stores borrowed pointers; the active render view owns these surfaces.
        m_pSavedColorTarget->Release();
        m_pSavedDepthTarget->Release();
        g_pd3dDevice->SetDepthStencilSurface(nullptr);
        for (uint32_t state = 0; state < 13; ++state)
            g_pd3dDevice->m_pDevice->GetRenderState(g_FilterRenderStates[state], &g_SavedFilterRenderStates[state]);
        for (uint32_t stage = 0; stage < 4; ++stage)
            for (uint32_t state = 0; state < 8; ++state)
                g_pd3dDevice->m_pDevice->GetTextureStageState(stage, g_FilterStageStates[state],
                    &g_SavedFilterStageStates[stage][state]);
        g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
        g_pd3dDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->SetIndices(nullptr);
        g_pd3dDevice->SetStreamSource(0, nullptr, 0, 0);
        g_pd3dDevice->SetVertexShader(nullptr);
        g_pd3dDevice->SetPixelShader(nullptr);
        ResetFilterTextureStages();
        m_iTargetBuffer = 0;
        PromoteTarget();
        IDirect3DSurface9* pDestination = nullptr;
        m_pSourceTexture->GetSurfaceLevel(0, &pDestination);
        D3DSURFACE_DESC destination{};
        pDestination->GetDesc(&destination);
        RECT rectangle{0, 0, static_cast<LONG>(destination.Width), static_cast<LONG>(destination.Height)};
        const RECT* pRectangle = destination.Width == description.Width
            && destination.Height == description.Height ? nullptr : &rectangle;
        g_pd3dDevice->StretchRect(m_pSavedColorTarget, pRectangle, pDestination, pRectangle, D3DTEXF_NONE);
        pDestination->Release();
        return true;
    }

    void ZPostFilterWintelD3D::CopySourceToTarget()
    {
        IDirect3DSurface9* pSource = nullptr;
        IDirect3DSurface9* pTarget = nullptr;
        m_pSourceTexture->GetSurfaceLevel(0, &pSource);
        m_pTargetTexture->GetSurfaceLevel(0, &pTarget);
        g_pd3dDevice->StretchRect(pSource, nullptr, pTarget, nullptr, D3DTEXF_NONE);
        pSource->Release();
        pTarget->Release();
    }

    IDirect3DTexture9* ZPostFilterWintelD3D::GetResolvedDepthTexture()
    {
        auto* pRender = static_cast<ZRenderWintelD3D*>(m_pRender);
        if (g_pRenderDll->m_lAntialias)
            g_pd3dDevice->StretchRect(pRender->m_pAntialiasSurface, nullptr,
                pRender->m_pAlphaBlendSurface, nullptr, D3DTEXF_NONE);
        return pRender->m_pAlphaBlendTexture;
    }

    void ZPostFilterWintelD3D::EndPostFilter()
    {
        g_pd3dDevice->SetRenderTarget(0, m_pSavedColorTarget);
        g_pd3dDevice->SetDepthStencilSurface(m_pSavedDepthTarget);
        RestoreFilterViewport();
        // PC 0x4A5AC0 sets up only these states before the final composite.
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetStreamSource(0, nullptr, 0, 0);
        g_pd3dDevice->SetIndices(nullptr);
        g_pd3dDevice->SetVertexShader(nullptr);
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, stage);
        }
        g_pd3dDevice->SetPixelShader(nullptr);
        g_pd3dDevice->SetTexture(0, m_pSourceTexture);
        for (DWORD stage = 1; stage < 4; ++stage)
            g_pd3dDevice->SetTexture(stage, nullptr);
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
            static_cast<float>(m_lSavedTargetWidth), static_cast<float>(m_lSavedTargetHeight),
            0xFFFFFFFF, 0.0f, 1.0f, 1.0f);
        g_pd3dDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
        g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
        g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 7);
        ResetFilterTextureStages();
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        }
        for (uint32_t stage = 0; stage < 4; ++stage)
            for (uint32_t state = 0; state < 8; ++state)
                g_pd3dDevice->SetTextureStageState(stage, g_FilterStageStates[state],
                    g_SavedFilterStageStates[stage][state]);
        for (uint32_t state = 0; state < 13; ++state)
            g_pd3dDevice->SetRenderState(g_FilterRenderStates[state], g_SavedFilterRenderStates[state]);
    }

    // PC 0x4A7B60, the opaque (1, 0) blend used by 0x4AB800.
    void ZPostFilterWintelD3D::ApplyColorCurve(IDirect3DTexture9* pSource, uint32_t palette,
        uint32_t width, uint32_t height, bool textureAlphaBlend)
    {
        ZASSERT(palette < 4);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, textureAlphaBlend);
        if (textureAlphaBlend)
        {
            g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            g_pd3dDevice->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        }
        g_pd3dDevice->SetPixelShader(textureAlphaBlend ? m_pTextureAlphaColorCurveShader : m_pColorCurveShader);
        g_pd3dDevice->SetTexture(0, pSource);
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            if (stage)
                g_pd3dDevice->SetTexture(stage, m_pPaletteTexture[palette * 3 + stage - 1]);
            const DWORD filter = stage ? D3DTEXF_POINT : D3DTEXF_LINEAR;
            const DWORD address = stage ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP;
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, filter);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, filter);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, address);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, address);
        }
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
            static_cast<float>(width), static_cast<float>(height), 0, 0.0f, 1.0f, 1.0f);
        g_pd3dDevice->SetPixelShader(nullptr);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        for (DWORD stage = 0; stage < 4; ++stage)
            g_pd3dDevice->SetTexture(stage, nullptr);
    }

    // PC 0x4A7320, blur branch: four diagonal taps in the half-resolution buffers.
    void ZPostFilterWintelD3D::DrawBlurPass(int level, float amount, float weight, bool finalPass)
    {
        ZASSERT(level >= 0 && level < 7);
        amount = (std::max)(0.0f, (std::min)(1.0f, amount));
        weight = (std::max)(0.0f, (std::min)(1.0f, weight));
        // PC reads the input viewport before SetRenderTarget resets it to the target size.
        D3DVIEWPORT9 viewport{};
        g_pd3dDevice->GetViewport(&viewport);
        IDirect3DTexture9* pSource = level & 1 ? m_pBlurTextureOdd : m_pBlurTextureEven;
        IDirect3DTexture9* pTarget = finalPass ? m_pDepthColorTexture
            : (level & 1 ? m_pBlurTextureEven : m_pBlurTextureOdd);
        if (!SetFilterTarget(pTarget))
            return;
        const uint32_t shift = finalPass ? level : level + 1;
        const float offsetU = amount / static_cast<float>(viewport.Width >> shift);
        const float offsetV = amount / static_cast<float>(viewport.Height >> shift);
        const uint32_t tapWeight = static_cast<uint32_t>(
            static_cast<int8_t>(m_lBlurWeightBias) * weight * 0.80000001 + 64.0);
        const D3DCOLOR color = tapWeight * 0x01010101u;
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->SetVertexShader(nullptr);
        g_pd3dDevice->SetPixelShader(m_pBlurShader);
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            g_pd3dDevice->SetTexture(stage, pSource);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MAXANISOTROPY, 1);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        }
        float* pVertices = nullptr;
        if (FAILED(g_pVBPDT4->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_DISCARD)))
            return;
        for (uint32_t vertex = 0; vertex < 4; ++vertex)
        {
            float* pVertex = pVertices + vertex * 13;
            const float u = vertex & 1 ? 1.0f : 0.0f;
            const float v = vertex < 2 ? 1.0f : 0.0f;
            pVertex[0] = u * viewport.Width - 0.5f;
            pVertex[1] = v * viewport.Height - 0.5f;
            pVertex[2] = 0.0f;
            pVertex[3] = 1.0f;
            std::memcpy(pVertex + 4, &color, sizeof(color));
            for (uint32_t tap = 0; tap < 4; ++tap)
            {
                pVertex[5 + tap * 2] = u + (tap >= 2 ? offsetU : -offsetU);
                pVertex[6 + tap * 2] = v + (tap & 1 ? offsetV : -offsetV);
            }
        }
        g_pVBPDT4->Unlock();
        g_pd3dDevice->SetIndices(nullptr);
        g_pd3dDevice->SetStreamSource(0, g_pVBPDT4, 0, 52);
        g_pd3dDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX4);
        g_pd3dDevice->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
        g_pd3dDevice->SetStreamSource(0, nullptr, 0, 0);
        g_pd3dDevice->SetPixelShader(nullptr);
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            g_pd3dDevice->SetTexture(stage, nullptr);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        }
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, static_cast<float>(viewport.Width), 0.0f,
            2.0f, static_cast<float>(viewport.Height + 2), 0, 0.0f, 1.0f, 1.0f);
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, static_cast<float>(viewport.Height),
            static_cast<float>(viewport.Width), 2.0f, 0, 0.0f, 1.0f, 1.0f);
    }

    // PC 0x4AB3D0: descend through blur radii, then filter on the way back up.
    IDirect3DTexture9* ZPostFilterWintelD3D::BlurRecursive(int level, float amount)
    {
        if (amount < 0.0f)
            return m_pBlurResultTexture;
        if (amount > 1.0f)
        {
            const float remaining = amount - 1.0f;
            DrawBlurPass(level, remaining, remaining, false);
            IDirect3DTexture9* pResult = BlurRecursive(level + 1, remaining);
            DrawBlurPass(level + 1, remaining, 1.0f, false);
            return pResult;
        }
        DrawBlurPass(level, amount, amount, true);
        IDirect3DTexture9* pResult = level & 1 ? m_pBlurTextureOdd : m_pBlurTextureEven;
        m_pBlurResultTexture = pResult;
        if (SetFilterTarget(pResult))
        {
            D3DSURFACE_DESC description{};
            m_pDepthColorTexture->GetLevelDesc(0, &description);
            g_pd3dDevice->SetTexture(0, m_pDepthColorTexture);
            g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
                static_cast<float>(description.Width), static_cast<float>(description.Height),
                0xFFFFFFFF, 0.0f, 1.0f, 1.0f);
        }
        return pResult;
    }

    // PC 0x4AB540 / 0x4A7320(-1): seed the half-resolution chain before recursion.
    IDirect3DTexture9* ZPostFilterWintelD3D::BlurTexture(IDirect3DTexture9* pSource, float amount)
    {
        m_pBlurSourceTexture = pSource;
        if (!SetFilterTarget(m_pBlurTextureEven))
            return pSource;
        D3DSURFACE_DESC description{};
        m_pBlurTextureEven->GetLevelDesc(0, &description);
        g_pd3dDevice->SetPixelShader(nullptr);
        g_pd3dDevice->SetTexture(0, pSource);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
            static_cast<float>(description.Width), static_cast<float>(description.Height),
            0, 0.0f, 1.0f, 1.0f);
        return BlurRecursive(0, amount);
    }

    // PC 0x4AB800: two color-curve branches, blurred branch, then depth selection.
    void ZPostFilterWintelD3D::ApplyColorAndDepthFilter(
        IDirect3DTexture9*& pCurrent, IDirect3DTexture9*& pNext)
    {
        CopySourceToTarget();
        if (!SetFilterTarget(pNext))
            return;
        ApplyColorCurve(pCurrent, 0, m_Viewport[2], m_Viewport[3]);
        std::swap(pCurrent, pNext);
        if (g_pRenderDll->m_fPostFilterLOD != 2.0f)
            return;
        IDirect3DTexture9* pBlurred = pNext;
        if (m_fDepthBlur != 0.0f)
            pBlurred = BlurTexture(pNext, m_fDepthBlur * 3.7999001f);
        if (!SetFilterTarget(m_pDepthColorTexture))
            return;
        D3DSURFACE_DESC blurredDescription{};
        m_pDepthColorTexture->GetLevelDesc(0, &blurredDescription);
        ApplyColorCurve(pBlurred, 1, blurredDescription.Width, blurredDescription.Height);
        if (!SetFilterTarget(pNext))
            return;
        m_pRender->SetViewport(static_cast<float>(m_Viewport[0]), static_cast<float>(m_Viewport[1]),
            static_cast<float>(m_Viewport[2]), static_cast<float>(m_Viewport[3]));
        auto* pRender = static_cast<ZRenderWintelD3D*>(m_pRender);
        if (g_pRenderDll->m_lAntialias && pRender->m_pAntialiasSurface && pRender->m_pAlphaBlendSurface)
            g_pd3dDevice->StretchRect(pRender->m_pAntialiasSurface, nullptr,
                pRender->m_pAlphaBlendSurface, nullptr, D3DTEXF_NONE);
        g_pd3dDevice->SetPixelShader(m_bDepthEnabled ? m_pDepthCurveSelectShader : m_pDepthSelectShader);
        g_pd3dDevice->SetTexture(0, m_pDepthColorTexture);
        g_pd3dDevice->SetTexture(1, pCurrent);
        g_pd3dDevice->SetTexture(2, pRender->m_pAlphaBlendTexture);
        g_pd3dDevice->SetTexture(3, m_bDepthEnabled ? m_pDepthCurveTexture : nullptr);
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, stage == 3 ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, stage == 3 ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
        }
        D3DSURFACE_DESC depthDescription{};
        if (pRender->m_pAlphaBlendTexture)
            pRender->m_pAlphaBlendTexture->GetLevelDesc(0, &depthDescription);
        DrawDepthFilterQuad(m_Viewport[2], m_Viewport[3],
            depthDescription.Width ? static_cast<float>(m_Viewport[2]) / depthDescription.Width : 1.0f,
            depthDescription.Height ? static_cast<float>(m_Viewport[3]) / depthDescription.Height : 1.0f);
        for (DWORD stage = 0; stage < 4; ++stage)
            g_pd3dDevice->SetTexture(stage, nullptr);
        std::swap(pCurrent, pNext);
    }

    // PC 0x4AB5D0.
    void ZPostFilterWintelD3D::ApplyBloomFilter()
    {
        if (m_fBloomAmount == 0.0f)
            return;
        m_lBlurWeightBias = static_cast<uint8_t>(static_cast<int64_t>(m_fBloomAmount * 128.0 - 64.0));
        m_pBlurSourceTexture = m_pBloomSourceTexture;
        m_pBlurResultTexture = BlurTexture(m_pBlurSourceTexture, m_fBloomBlurriness * 3.7999001f);
        m_lBlurWeightBias = 0;
        RequireFilterTarget(m_pTargetTexture);
        RestoreFilterViewport();
        g_pd3dDevice->SetTexture(0, m_pBlurResultTexture);
        g_pd3dDevice->SetTexture(1, m_pSourceTexture);
        g_pd3dDevice->SetPixelShader(m_pBloomAddShader);
        float uv[4][4];
        UnitQuadUV(&uv[0][0], 2);
        DrawFilterQuad(static_cast<float>(m_Viewport[2]), static_cast<float>(m_Viewport[3]), 2,
            &uv[0][0], 0xFFFFFFFF, static_cast<float>(m_Viewport[0]), static_cast<float>(m_Viewport[1]));
        PromoteTarget();
    }

    // PC 0x4AA470: depth-selected half-size image and fixed-function bump mapping.
    void ZPostFilterWintelD3D::ApplyHeatShimmerFilter()
    {
        if (!m_bHasBumpEnv || g_pRenderDll->m_fPostFilterLOD != 2.0f || m_fHeatShimmerSpeed == 0.0f)
            return;
        RequireFilterTarget(m_pBlurTextureEven);
        D3DSURFACE_DESC halfSize{};
        m_pBlurTextureEven->GetLevelDesc(0, &halfSize);
        g_pd3dDevice->SetPixelShader(m_pDepthCurveSelectShader);
        g_pd3dDevice->SetTexture(0, m_pSourceTexture);
        g_pd3dDevice->SetTexture(1, m_pSourceTexture);
        g_pd3dDevice->SetTexture(2, GetResolvedDepthTexture());
        g_pd3dDevice->SetTexture(3, m_pDepthCurveTexture);
        for (DWORD stage = 0; stage < 4; ++stage)
        {
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, stage == 3 ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, stage == 3 ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
        }
        DrawDepthFilterQuad(halfSize.Width, halfSize.Height, 1.0f, 1.0f);
        if (m_fCachedHeatUScale != m_fHeatShimmerUScale)
        {
            D3DLOCKED_RECT locked{};
            CheckFilterCall(m_pHeatBumpTexture->LockRect(0, &locked, nullptr, 0));
            for (uint32_t row = 0; row < 32; ++row)
            {
                auto* pRow = static_cast<uint8_t*>(locked.pBits) + row * locked.Pitch;
                const uint8_t rowBump = static_cast<uint8_t>(static_cast<int64_t>(
                    (std::rand() * 0.000030518509 * 256.0 - 128.0) * m_fHeatShimmerUScale * 0.1));
                for (uint32_t column = 0; column < 32; ++column)
                {
                    pRow[column * 2] = rowBump;
                    pRow[column * 2 + 1] = static_cast<uint8_t>(static_cast<int64_t>(
                        (std::rand() * 0.000030518509 * 256.0 - 128.0) * m_fHeatShimmerUScale * 0.1));
                }
            }
            m_pHeatBumpTexture->UnlockRect(0);
        }
        CopySourceToTarget();
        RequireFilterTarget(m_pTargetTexture);
        RestoreFilterViewport();
        ResetFilterTextureStages();
        g_pd3dDevice->SetPixelShader(nullptr);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_BUMPENVMAP);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_BUMPENVMAP);
        const float bumpScale = 0.2f; // PC 0x7F80F8
        DWORD bumpBits;
        std::memcpy(&bumpBits, &bumpScale, sizeof(bumpBits));
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_BUMPENVMAT00, bumpBits);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_BUMPENVMAT01, 0);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_BUMPENVMAT10, 0);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_BUMPENVMAT11, bumpBits);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        g_pd3dDevice->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        g_pd3dDevice->SetTexture(0, m_pHeatBumpTexture);
        g_pd3dDevice->SetTexture(1, m_pBlurTextureEven);
        float uv[4][4];
        UnitQuadUV(&uv[0][0], 2);
        const int32_t speedTicks = static_cast<int32_t>(m_fHeatShimmerSpeed * 1024.0);
        const int64_t scrollTicks = (static_cast<int64_t>(g_pSysInterface->FrameTime.secs) * speedTicks) >> 10;
        const int32_t spanTicks = static_cast<int32_t>(m_fHeatShimmerVScale * 10.0 * -1024.0);
        for (uint32_t vertex = 0; vertex < 4; ++vertex)
        {
            uv[vertex][1] = static_cast<float>(scrollTicks - (vertex & 1 ? spanTicks : 0)) * 0.0009765625f;
            uv[vertex][2] *= static_cast<float>(m_Viewport[2]) / m_lSavedTargetWidth;
            uv[vertex][3] *= static_cast<float>(m_Viewport[3]) / m_lSavedTargetHeight;
        }
        DrawFilterQuad(static_cast<float>(m_Viewport[2]), static_cast<float>(m_Viewport[3]), 2, &uv[0][0]);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
        g_pd3dDevice->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE | D3DTA_COMPLEMENT);
        g_pd3dDevice->SetTexture(0, m_pSourceTexture);
        UnitQuadUV(&uv[0][0], 2);
        DrawFilterQuad(static_cast<float>(m_lSavedTargetWidth), static_cast<float>(m_lSavedTargetHeight), 2, &uv[0][0]);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        ResetFilterTextureStages();
        m_fCachedHeatUScale = m_fHeatShimmerUScale;
        PromoteTarget();
    }

    // PC 0x4A59B0.
    void ZPostFilterWintelD3D::UpdateFinishSelectionPalette()
    {
        if (m_fCachedFinishSelect == m_fFinishSelectAmount && m_fCachedFinishBlend == m_fFinishBlendAmount)
            return;
        D3DLOCKED_RECT locked{};
        CheckFilterCall(m_pFinishSelectionPalette->LockRect(0, &locked, nullptr, 0));
        auto* pColors = static_cast<uint32_t*>(locked.pBits);
        const double threshold = 1.0 - m_fFinishBlendAmount;
        for (uint32_t entry = 0; entry < 256; ++entry)
        {
            const double selected = (entry * 0.0039215689 - threshold) / (1.0 - threshold);
            if (selected <= 0.0)
                pColors[entry] = 0;
            else
            {
                const double alpha = (std::min)(1.0,
                    selected * (1.0 - m_fFinishSelectAmount) + m_fFinishSelectAmount);
                pColors[entry] = static_cast<uint32_t>(alpha * 255.0) << 24;
            }
        }
        m_pFinishSelectionPalette->UnlockRect(0);
        m_fCachedFinishSelect = m_fFinishSelectAmount;
        m_fCachedFinishBlend = m_fFinishBlendAmount;
    }

    // PC 0x4A9E10: square RGB at half resolution, convert selection to full-size alpha.
    void ZPostFilterWintelD3D::GenerateFinishSelection()
    {
        UpdateFinishSelectionPalette();
        RequireFilterTarget(m_pDepthColorTexture);
        D3DSURFACE_DESC halfSize{};
        m_pDepthColorTexture->GetLevelDesc(0, &halfSize);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->SetTexture(0, m_pSourceTexture);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetPixelShader(m_pSquaredColorMagnitudeShader);
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
            static_cast<float>(halfSize.Width), static_cast<float>(halfSize.Height), 0xFF000000, 0.0f, 1.0f, 1.0f);
        RequireFilterTarget(m_pTargetTexture);
        RestoreFilterViewport();
        g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 8);
        g_pd3dDevice->SetTexture(0, m_pDepthColorTexture);
        g_pd3dDevice->SetTexture(1, m_pFinishSelectionPalette);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetPixelShader(m_pFinishSelectionShader);
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
            static_cast<float>(m_Viewport[2]), static_cast<float>(m_Viewport[3]), 0xFF000000, 0.0f, 1.0f, 1.0f);
        g_pd3dDevice->SetPixelShader(nullptr);
        g_pd3dDevice->SetTexture(0, m_pSourceTexture);
        g_pd3dDevice->SetTexture(1, nullptr);
        g_pd3dDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 7);
        ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
            static_cast<float>(m_Viewport[2]), static_cast<float>(m_Viewport[3]), 0xFF000000, 0.0f, 1.0f, 1.0f);
        g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
        g_pd3dDevice->SetTexture(0, nullptr);
        PromoteTarget();
    }

    // PC 0x4AC1E0.
    void ZPostFilterWintelD3D::ApplyFinishFilter()
    {
        if (m_fFinishBlendAmount == 0.0f)
            return;
        g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
        GenerateFinishSelection();
        m_pBlurSourceTexture = m_pSourceTexture;
        if (m_fFinishBlur != 0.0f)
        {
            g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 8);
            m_pBlurResultTexture = BlurTexture(m_pBlurSourceTexture, m_fFinishBlur * 3.7999001f);
            RequireFilterTarget(m_pBlurResultTexture);
            D3DSURFACE_DESC size{};
            m_pBlurResultTexture->GetLevelDesc(0, &size);
            g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 7);
            g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            g_pd3dDevice->SetTexture(0, m_pBlurSourceTexture);
            ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
                static_cast<float>(size.Width), static_cast<float>(size.Height), 0xFFFFFFFF, 0.0f, 1.0f, 1.0f);
            m_pBlurSourceTexture = m_pBlurResultTexture;
            g_pd3dDevice->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
        }
        CopySourceToTarget();
        RequireFilterTarget(m_pTargetTexture);
        ApplyColorCurve(m_pBlurSourceTexture, 3, m_lSavedTargetWidth, m_lSavedTargetHeight, true);
        PromoteTarget();
    }

    // PC 0x4A8090: two-axis rotation/zoom of the last-buffer sample about its centre.
    void ZPostFilterWintelD3D::DrawFeedbackTexture(IDirect3DTexture9* pTexture)
    {
        D3DSURFACE_DESC size{};
        pTexture->GetLevelDesc(0, &size);
        const double angleX = static_cast<double>(m_fLastBlendAngleX) * 0.017453292f;
        const double angleY = static_cast<double>(m_fLastBlendAngleY) * 0.017453292f;
        float basisX[2] = {static_cast<float>(std::cos(angleX)), static_cast<float>(std::sin(angleY))};
        float basisY[2] = {static_cast<float>(-std::sin(angleX)), static_cast<float>(std::cos(angleY))};
        for (uint32_t axis = 0; axis < 2; ++axis)
        {
            basisX[axis] *= m_fLastBlendZoomX;
            basisY[axis] *= m_fLastBlendZoomY;
        }
        const float inverseWidth = static_cast<float>(1.0 / size.Width);
        const float inverseHeight = static_cast<float>(1.0 / size.Height);
        float uv[4][2];
        for (uint32_t vertex = 0; vertex < 4; ++vertex)
        {
            const double x = (vertex >= 2 ? 0.5 : -0.5) * size.Width;
            const double y = (vertex & 1 ? 0.5 : -0.5) * size.Height;
            const float transformedX = static_cast<float>(x * basisX[0] + y * basisY[0]);
            const float transformedY = static_cast<float>(x * basisX[1] + y * basisY[1]);
            const float centeredX = transformedX + static_cast<float>(0.5 * size.Width);
            const float centeredY = transformedY + static_cast<float>(0.5 * size.Height);
            uv[vertex][0] = centeredX * inverseWidth;
            uv[vertex][1] = centeredY * inverseHeight;
        }
        ResetFilterTextureStages();
        for (DWORD stage = 1; stage < 4; ++stage)
        {
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
            g_pd3dDevice->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        g_pd3dDevice->SetPixelShader(nullptr);
        const float lastWeight = m_fLastBlendAmountLastBuffer * 0.5f;
        const float frameWeight = m_fLastBlendAmountFrameBuffer;
        const auto drawCurrent = [&](float amount)
        {
            g_pd3dDevice->SetTexture(0, m_pSourceTexture);
            ZDirect3DDevice::DrawPlane(g_pd3dDevice, 0.0f, 0.0f,
                static_cast<float>(m_lSavedTargetWidth), static_cast<float>(m_lSavedTargetHeight),
                (static_cast<uint32_t>(amount * 255.0) << 24) | 0xFFFFFF, 0.0f, 1.0f, 1.0f);
        };
        g_pd3dDevice->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        if (lastWeight == -1.0f && frameWeight == -1.0f)
        {
            g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        }
        else if (lastWeight == 1.0f && frameWeight == 1.0f)
        {
            g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
            g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        }
        else if (lastWeight == 1.0f && frameWeight == 0.0f)
            g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        else
        {
            g_pd3dDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
            drawCurrent(frameWeight);
            g_pd3dDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
        }
        g_pd3dDevice->SetTexture(0, pTexture);
        DrawFilterQuad(static_cast<float>(m_lSavedTargetWidth), static_cast<float>(m_lSavedTargetHeight), 1,
            &uv[0][0], (static_cast<uint32_t>(lastWeight * 255.0) << 24) | 0xFFFFFF);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    }

    // PC 0x4ABFC0: initialize history on the first enabled frame; palette 2 stores the next history.
    void ZPostFilterWintelD3D::ApplyFeedbackFilter()
    {
        if (m_fLastBlendAmountLastBuffer == 0.0f)
        {
            m_bFeedbackUninitialized = 1;
            return;
        }
        if (!m_bFeedbackUninitialized)
        {
            CopySourceToTarget();
            IDirect3DTexture9* pHistory = m_pFeedbackTexture;
            if (m_fLastBlur != 0.0f)
            {
                m_pBlurSourceTexture = pHistory;
                pHistory = BlurTexture(pHistory, m_fLastBlur * 3.7999001f);
                m_pBlurResultTexture = pHistory;
            }
            RequireFilterTarget(m_pTargetTexture);
            g_pd3dDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            DrawFeedbackTexture(pHistory);
            g_pd3dDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
            g_pd3dDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            PromoteTarget();
        }
        else
            m_bFeedbackUninitialized = 0;
        RequireFilterTarget(m_pFeedbackTexture);
        D3DSURFACE_DESC history{};
        m_pFeedbackTexture->GetLevelDesc(0, &history);
        ApplyColorCurve(m_pSourceTexture, 2, history.Width, history.Height);
    }

    // PC 0x4A8980.
    void ZPostFilterWintelD3D::ApplyColorOffsetFilter()
    {
        bool enabled = false;
        for (uint32_t channel = 0; channel < 3; ++channel)
            enabled = enabled || m_fOffset[channel][0] != 0.0f || m_fOffset[channel][1] != 0.0f;
        if (!enabled)
            return;
        RequireFilterTarget(m_pTargetTexture);
        float uv[4][6];
        for (uint32_t vertex = 0; vertex < 4; ++vertex)
            for (uint32_t channel = 0; channel < 3; ++channel)
            {
                uv[vertex][channel * 2] = (vertex >= 2 ? 1.0f : 0.0f)
                    + m_fOffset[channel][0] / m_lSavedTargetWidth;
                uv[vertex][channel * 2 + 1] = (vertex & 1 ? 1.0f : 0.0f)
                    + m_fOffset[channel][1] / m_lSavedTargetHeight;
            }
        g_pd3dDevice->SetPixelShader(m_pColorOffsetShader);
        for (DWORD stage = 0; stage < 3; ++stage)
        {
            g_pd3dDevice->SetTexture(stage, m_pSourceTexture);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            g_pd3dDevice->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        }
        DrawFilterQuad(static_cast<float>(m_lSavedTargetWidth), static_cast<float>(m_lSavedTargetHeight), 3, &uv[0][0]);
        g_pd3dDevice->SetPixelShader(nullptr);
        PromoteTarget();
    }

    // PC 0x4A8FD0: 64-pixel tiles, shared corner opacity, two vertex streams.
    void ZPostFilterWintelD3D::ApplyNoiseFilter()
    {
        if (m_fNoiseMax == 0.0f)
            return;
        const uint32_t maximum = static_cast<uint32_t>(m_fNoiseMax * 255.0);
        const uint32_t range = static_cast<uint32_t>((static_cast<double>(m_fNoiseMax) - m_fNoiseMin) * 255.0);
        const uint32_t rgb = (static_cast<uint32_t>(m_fNoiseColor[0] * 255.0) << 16)
            | (static_cast<uint32_t>(m_fNoiseColor[1] * 255.0) << 8)
            | static_cast<uint32_t>(m_fNoiseColor[2] * 255.0);
        AdvanceNoise(g_NoiseState);
        SetNoiseWord(g_NoiseState, 0, NoiseWord(g_NoiseState, 0) + 0x01010101);
        SetNoiseWord(g_NoiseState, 4, NoiseWord(g_NoiseState, 4) + 0x01010101);
        uint8_t state[8];
        std::memcpy(state, g_NoiseState, sizeof(state));
        D3DLOCKED_RECT noise{};
        CheckFilterCall(m_pNoiseTexture->LockRect(0, &noise, nullptr, 0));
        for (uint32_t offset = 0; offset < static_cast<uint32_t>(noise.Pitch) * 64; offset += 8)
        {
            AdvanceNoise(state);
            const uint32_t first = NoiseWord(state, 0);
            const uint32_t second = NoiseWord(state, 4);
            std::memcpy(static_cast<uint8_t*>(noise.pBits) + offset, &first, sizeof(first));
            std::memcpy(static_cast<uint8_t*>(noise.pBits) + offset + 4, &second, sizeof(second));
        }
        m_pNoiseTexture->UnlockRect(0);
        const uint32_t columns = (m_lSavedTargetWidth + 63) >> 6;
        const uint32_t rows = (m_lSavedTargetHeight + 63) >> 6;
        const uint32_t tiles = columns * rows;
        if (!m_pNoisePositionBuffer || !m_pNoiseColorBuffer || !m_pNoiseIndexBuffer
            || columns != g_NoiseColumns || rows != g_NoiseRows)
        {
            if (m_pNoisePositionBuffer) m_pNoisePositionBuffer->Release();
            if (m_pNoiseColorBuffer) m_pNoiseColorBuffer->Release();
            if (m_pNoiseIndexBuffer) m_pNoiseIndexBuffer->Release();
            m_pNoisePositionBuffer = nullptr;
            m_pNoiseColorBuffer = nullptr;
            m_pNoiseIndexBuffer = nullptr;
            g_NoiseColumns = columns;
            g_NoiseRows = rows;
            if (g_pNoiseCornerColors)
                ZUniMemory::Free(g_pNoiseCornerColors);
            g_pNoiseCornerColors = static_cast<uint32_t*>(ZUniMemory::Allocate(
                sizeof(uint32_t) * (columns + 1) * (rows + 1)));
            CheckFilterCall(g_pd3dDevice->CreateVertexBuffer(96 * tiles, 0, 0,
                D3DPOOL_DEFAULT, &m_pNoisePositionBuffer, nullptr));
            CheckFilterCall(g_pd3dDevice->CreateVertexBuffer(48 * tiles, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY,
                0, D3DPOOL_DEFAULT, &m_pNoiseColorBuffer, nullptr));
            CheckFilterCall(g_pd3dDevice->CreateIndexBuffer(12 * tiles, 0, D3DFMT_INDEX16,
                D3DPOOL_DEFAULT, &m_pNoiseIndexBuffer, nullptr));
            float* pPositions = nullptr;
            CheckFilterCall(m_pNoisePositionBuffer->Lock(0, 0, reinterpret_cast<void**>(&pPositions), 0));
            for (uint32_t row = 0; row < rows; ++row)
                for (uint32_t column = 0; column < columns; ++column)
                    for (uint32_t vertex = 0; vertex < 4; ++vertex)
                    {
                        const float x = static_cast<float>((column + (vertex & 1 ? 1 : 0)) * 64);
                        const float y = static_cast<float>((row + (vertex >= 2 ? 1 : 0)) * 64);
                        *pPositions++ = static_cast<float>((x - 0.5 - m_lSavedTargetWidth * 0.5)
                            / m_lSavedTargetWidth * 2.0);
                        *pPositions++ = static_cast<float>((y - 0.5 - m_lSavedTargetHeight * 0.5)
                            / m_lSavedTargetHeight * -2.0);
                        *pPositions++ = 1.0f;
                        *pPositions++ = 1.0f;
                        *pPositions++ = x / m_lSavedTargetWidth;
                        *pPositions++ = y / m_lSavedTargetHeight;
                    }
            m_pNoisePositionBuffer->Unlock();
            uint16_t* pIndices = nullptr;
            CheckFilterCall(m_pNoiseIndexBuffer->Lock(0, 0, reinterpret_cast<void**>(&pIndices), 0));
            for (uint32_t tile = 0; tile < tiles; ++tile)
            {
                const uint16_t first = static_cast<uint16_t>(tile * 4);
                *pIndices++ = first;
                *pIndices++ = first + 1;
                *pIndices++ = first + 2;
                *pIndices++ = first + 2;
                *pIndices++ = first + 1;
                *pIndices++ = first + 3;
            }
            m_pNoiseIndexBuffer->Unlock();
        }
        if (range)
            for (uint32_t corner = 0; corner < (columns + 1) * (rows + 1); ++corner)
            {
                AdvanceNoise(state);
                const uint32_t alpha = static_cast<uint8_t>(maximum - ((range * state[0]) >> 8));
                g_pNoiseCornerColors[corner] = rgb | (alpha << 24);
            }
        float* pColors = nullptr;
        CheckFilterCall(m_pNoiseColorBuffer->Lock(0, 0, reinterpret_cast<void**>(&pColors), D3DLOCK_DISCARD));
        for (uint32_t row = 0; row < rows; ++row)
            for (uint32_t column = 0; column < columns; ++column)
            {
                const float u = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                const float v = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                for (uint32_t vertex = 0; vertex < 4; ++vertex)
                {
                    const uint32_t corner = (row + (vertex >= 2 ? 1 : 0)) * (columns + 1)
                        + column + (vertex & 1 ? 1 : 0);
                    const uint32_t color = range ? g_pNoiseCornerColors[corner] : rgb | (maximum << 24);
                    std::memcpy(pColors++, &color, sizeof(color));
                    *pColors++ = u + (vertex & 1 ? m_fNoiseScale : 0.0f);
                    *pColors++ = v + (vertex >= 2 ? m_fNoiseScale : 0.0f);
                }
            }
        m_pNoiseColorBuffer->Unlock();
        RequireFilterTarget(m_pTargetTexture);
        g_pd3dDevice->SetPixelShader(m_pNoiseShader);
        g_pd3dDevice->SetTexture(0, m_pNoiseTexture);
        g_pd3dDevice->SetTexture(1, m_pSourceTexture);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        g_pd3dDevice->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        g_pd3dDevice->SetVertexShader(m_pNoiseVertexShader);
        g_pd3dDevice->SetVertexDeclaration(m_pNoiseVertexDeclaration);
        g_pd3dDevice->SetStreamSource(0, m_pNoisePositionBuffer, 0, 24);
        g_pd3dDevice->SetStreamSource(1, m_pNoiseColorBuffer, 0, 12);
        g_pd3dDevice->SetIndices(m_pNoiseIndexBuffer);
        g_pd3dDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, 4 * tiles, 0, 2 * tiles);
        g_pd3dDevice->SetVertexShader(nullptr);
        g_pd3dDevice->SetStreamSource(0, nullptr, 0, 0);
        g_pd3dDevice->SetStreamSource(1, nullptr, 0, 0);
        g_pd3dDevice->SetIndices(nullptr);
        g_pd3dDevice->SetPixelShader(nullptr);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        ResetFilterTextureStages();
        PromoteTarget();
    }

    void ZPostFilterWintelD3D::Init()
    {
        m_bHasBumpEnv = true;

        if (!g_pd3dDevice)
        {
            m_bHasBumpEnv = false;
            return;
        }

        D3DCAPS9 caps;
        g_pd3dDevice->GetDeviceCaps(&caps);

        const DWORD kRequiredBumpCaps = D3DTEXOPCAPS_BUMPENVMAP | D3DTEXOPCAPS_BUMPENVMAPLUMINANCE;
        if ((caps.TextureOpCaps & kRequiredBumpCaps) == 0)
        {
            m_bHasBumpEnv = false;
            return;
        }

        UINT lWidth = 32;
        UINT lHeight = 32;
        UINT mipLevels = 1;
        D3DFORMAT lFormat = D3DFMT_V8U8; // 60 = 0x3C

        HRESULT hr = D3DXCheckTextureRequirements(
            g_pd3dDevice->m_pDevice,
            &lWidth,
            &lHeight,
            &mipLevels,
            0,                  // Usage
            &lFormat,
            D3DPOOL_MANAGED     // Pool = 1
        );

        if (FAILED(hr) || lWidth != 32 || lHeight != 32 || lFormat != D3DFMT_V8U8)
        {
            m_bHasBumpEnv = false;
        }
    }

    void ZPostFilterWintelD3D::SetViewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
    {
        if (m_Viewport[0] != x || m_Viewport[1] != y || m_Viewport[2] != w || m_Viewport[3] != h)
        {
            m_Viewport[0] = x;
            m_Viewport[1] = y;
            m_Viewport[2] = w;
            m_Viewport[3] = h;

            FreeDeviceBuffers();
            AllocateDeviceBuffers();
        }
    }

    void ZPostFilterWintelD3D::FreeDeviceBuffers()
    {
        for (int i = 0; i < MAX_PALETTE_TEXTURES_NR; ++i)
            UnlockPaletteTexture(m_pPaletteTexture[i], true);
        if (!m_pRender) return;

        for (int i = 0; i < MAX_PALETTE_TEXTURES_NR; ++i)
        {
            D3D_SAFE_RELEASE(m_pPaletteTexture[i]);
        }
        D3D_SAFE_RELEASE(m_pFilterTexture0);
        D3D_SAFE_RELEASE(m_pFilterTexture1);
        D3D_SAFE_RELEASE(m_pBloomAddShader);
        D3D_SAFE_RELEASE(m_pTextureAlphaBlendShader);
        D3D_SAFE_RELEASE(m_pHeatBumpTexture);
        D3D_SAFE_RELEASE(m_pBlurTextureEven);
        D3D_SAFE_RELEASE(m_pBlurTextureOdd);
        D3D_SAFE_RELEASE(m_pDepthColorTexture);
        D3D_SAFE_RELEASE(m_pDepthLinearizationTexture);
        D3D_SAFE_RELEASE(m_pDepthCurveTexture);
        D3D_SAFE_RELEASE(m_pFinishSelectionPalette);
        D3D_SAFE_RELEASE(m_pFeedbackTexture);
        D3D_SAFE_RELEASE(m_pNoiseTexture);
        if (m_pBloomSourceSurface)
        {
            m_pBloomSourceSurface->Release();
            m_pBloomSourceSurface = nullptr;
        }
        D3D_SAFE_RELEASE(m_pBloomSourceTexture);
        D3D_SAFE_RELEASE(m_pNoisePositionBuffer);
        D3D_SAFE_RELEASE(m_pNoiseColorBuffer);
        D3D_SAFE_RELEASE(m_pNoiseIndexBuffer);
        D3D_SAFE_RELEASE(m_pNoiseVertexShader);
        D3D_SAFE_RELEASE(m_pBlurShader);
        D3D_SAFE_RELEASE(m_pDepthCurveSelectShader);
        D3D_SAFE_RELEASE(m_pDepthSelectShader);
        D3D_SAFE_RELEASE(m_pColorCurveShader);
        D3D_SAFE_RELEASE(m_pColorOffsetShader);
        D3D_SAFE_RELEASE(m_pFinishSelectionShader);
        D3D_SAFE_RELEASE(m_pSquaredColorMagnitudeShader);
        D3D_SAFE_RELEASE(m_pTextureAlphaColorCurveShader);
        D3D_SAFE_RELEASE(m_pNoiseShader);
        D3D_SAFE_RELEASE(m_pNoiseVertexDeclaration);
    }

    void ZPostFilterWintelD3D::AllocateDeviceBuffers()
    {
        if (!m_pRender || !g_pd3dDevice)
            return;

        const auto* pRender = static_cast<ZRenderWintelD3D*>(m_pRender);
        if (pRender->m_bRequiresPowerOfTwoTextures || !(pRender->m_d3dCaps.PixelShaderVersion & 0xFFFF)
            || (!g_pGameData->IsFrontEnd() && g_pRenderDll->m_fPostFilterLOD == 0.0f))
            return;
        const UINT lWidth = m_Viewport[2];
        const UINT lHeight = m_Viewport[3];
        if (!lWidth || !lHeight)
            return;

        g_pd3dDevice->CreateTexture(lWidth, lHeight, 1, D3DUSAGE_RENDERTARGET,
            D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pFilterTexture0, nullptr);
        g_pd3dDevice->CreateTexture(lWidth, lHeight, 1, D3DUSAGE_RENDERTARGET,
            D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pFilterTexture1, nullptr);
        g_pd3dDevice->CreateTexture(lWidth, lHeight, 1, D3DUSAGE_RENDERTARGET,
            D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pBloomSourceTexture, nullptr);
        g_pd3dDevice->CreateTexture((std::max)(1u, lWidth / 2), (std::max)(1u, lHeight / 2), 1,
            D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pBlurTextureEven, nullptr);
        g_pd3dDevice->CreateTexture((std::max)(1u, lWidth / 2), (std::max)(1u, lHeight / 2), 1,
            D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pBlurTextureOdd, nullptr);
        g_pd3dDevice->CreateTexture((std::max)(1u, lWidth / 2), (std::max)(1u, lHeight / 2), 1,
            D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pDepthColorTexture, nullptr);
        g_pd3dDevice->CreateTexture((std::max)(1u, lWidth / 4), (std::max)(1u, lHeight / 4), 1,
            D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_pFeedbackTexture, nullptr);
        if (m_pBloomSourceTexture)
            m_pBloomSourceTexture->GetSurfaceLevel(0, &m_pBloomSourceSurface);

        // PC palettes are 256 entries; red/blue are vertical and green is horizontal.
        for (int i = 0; i < MAX_PALETTE_TEXTURES_NR; ++i)
        {
            const UINT width = i % 3 == 1 ? 256u : 1u;
            const UINT height = i % 3 == 1 ? 1u : 256u;
            g_pd3dDevice->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8,
                D3DPOOL_MANAGED, &m_pPaletteTexture[i], nullptr);
            D3DLOCKED_RECT palette{};
            if (m_pPaletteTexture[i] && SUCCEEDED(m_pPaletteTexture[i]->LockRect(0, &palette, nullptr, 0)))
            {
                for (uint32_t entry = 0; entry < 256; ++entry)
                {
                    auto* pEntry = static_cast<uint8_t*>(palette.pBits)
                        + (width == 1 ? entry * palette.Pitch : entry * sizeof(uint32_t));
                    const uint32_t color = entry << (16 - (i % 3) * 8);
                    std::memcpy(pEntry, &color, sizeof(color));
                }
                m_pPaletteTexture[i]->UnlockRect(0);
            }
        }

        // PC 0x4A62D0 maps projected Z to a 0..255 linear-distance index (near=5, far=20000).
        CheckFilterCall(g_pd3dDevice->CreateTexture(256, 256, 1, 0, D3DFMT_L8,
            D3DPOOL_MANAGED, &m_pDepthLinearizationTexture, nullptr));
        D3DLOCKED_RECT depthLookup{};
        CheckFilterCall(m_pDepthLinearizationTexture->LockRect(0, &depthLookup, nullptr, 0));
        uint32_t depthIndex = 0;
        for (uint32_t distanceIndex = 1; distanceIndex <= 256; ++distanceIndex)
        {
            const double distance = distanceIndex * 78.125;
            const uint32_t end = static_cast<uint32_t>((distance - 5.0) / distance * 65536.0);
            while (depthIndex < end)
            {
                static_cast<uint8_t*>(depthLookup.pBits)[(depthIndex >> 8) * depthLookup.Pitch
                    + (depthIndex & 255)] = static_cast<uint8_t>(distanceIndex - 1);
                ++depthIndex;
            }
        }
        while (depthIndex < 65536)
        {
            static_cast<uint8_t*>(depthLookup.pBits)[(depthIndex >> 8) * depthLookup.Pitch
                + (depthIndex & 255)] = 255;
            ++depthIndex;
        }
        m_pDepthLinearizationTexture->UnlockRect(0);
        g_pd3dDevice->CreateTexture(256, 1, 1, 0, D3DFMT_L8,
            D3DPOOL_MANAGED, &m_pDepthCurveTexture, nullptr);
        g_pd3dDevice->CreateTexture(256, 1, 1, 0, D3DFMT_A8R8G8B8,
            D3DPOOL_MANAGED, &m_pFinishSelectionPalette, nullptr);
        g_pd3dDevice->CreateTexture(64, 64, 1, 0, D3DFMT_A8,
            D3DPOOL_MANAGED, &m_pNoiseTexture, nullptr);
        if (m_bHasBumpEnv)
            g_pd3dDevice->CreateTexture(32, 32, 1, 0, D3DFMT_V8U8,
                D3DPOOL_MANAGED, &m_pHeatBumpTexture, nullptr);

        // PC 0x4A62D0: original ps.1.1 programs, not replacement HLSL filters.
        DWORD depthCurveShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000042, 0xB00F0001, 0x00000042,
            0xB00F0002, 0x00000046, 0xB00F0003, 0xB0E40002, 0x00000001, 0x80180000,
            0xB0AA0003, 0x00000012, 0x80070000, 0x80FF0000, 0xB0E40000, 0xB0E40001,
            0x0000FFFF,
        };
        DWORD depthSelectShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000042, 0xB00F0001, 0x00000042,
            0xB00F0002, 0x00000001, 0x80180000, 0xB0AA0002, 0x00000012, 0x80070000,
            0x80FF0000, 0xB0E40000, 0xB0E40001, 0x0000FFFF,
        };
        DWORD colorCurveShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000045, 0xB00F0001, 0xB0E40000,
            0x00000046, 0xB00F0002, 0xB0E40000, 0x00000046, 0xB00F0003, 0xB0E40000,
            0x00000002, 0x80070000, 0xB0E40001, 0xB0E40003, 0x00000002, 0x80070000,
            0x80E40000, 0xB0E40002, 0x40000001, 0x80080000, 0x90FF0000, 0x0000FFFF,
        };
        DWORD blurShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000042, 0xB00F0001, 0x00000042,
            0xB00F0002, 0x00000042, 0xB00F0003, 0x00000005, 0x800F0000, 0xB0E40000,
            0x90E40000, 0x00000004, 0x800F0000, 0xB0E40001, 0x90E40000, 0x80E40000,
            0x00000004, 0x800F0000, 0xB0E40002, 0x90E40000, 0x80E40000, 0x00000004,
            0x800F0000, 0xB0E40003, 0x90E40000, 0x80E40000, 0x0000FFFF,
        };
        g_pd3dDevice->CreatePixelShader(depthCurveShader, &m_pDepthCurveSelectShader);
        g_pd3dDevice->CreatePixelShader(depthSelectShader, &m_pDepthSelectShader);
        g_pd3dDevice->CreatePixelShader(colorCurveShader, &m_pColorCurveShader);
        g_pd3dDevice->CreatePixelShader(blurShader, &m_pBlurShader);

        colorCurveShader[22] = 0xB0FF0000; // PC texture-alpha palette variant at +0x18C
        CheckFilterCall(g_pd3dDevice->CreatePixelShader(colorCurveShader, &m_pTextureAlphaColorCurveShader));
        DWORD bloomAddShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000042, 0xB00F0001, 0x00000002,
            0x800F0000, 0xB0E40000, 0xB0E40001, 0x0000FFFF,
        };
        CheckFilterCall(g_pd3dDevice->CreatePixelShader(bloomAddShader, &m_pBloomAddShader));
        DWORD textureAlphaBlendShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000042, 0xB00F0001, 0x00000012,
            0x80070000, 0xB0FF0000, 0xB0E40000, 0xB0E40001, 0x40000001, 0x80080000,
            0xB0FF0000, 0x0000FFFF,
        };
        CheckFilterCall(g_pd3dDevice->CreatePixelShader(textureAlphaBlendShader, &m_pTextureAlphaBlendShader));
        DWORD finishSelectionShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000045, 0xB00F0001, 0xB0E40000,
            0x00000001, 0x8F080000, 0xB0FF0001, 0x40000001, 0x80070000, 0xB0FF0001,
            0x0000FFFF,
        };
        CheckFilterCall(g_pd3dDevice->CreatePixelShader(finishSelectionShader, &m_pFinishSelectionShader));
        DWORD colorSquareShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000008, 0x800F0000, 0xB0E40000,
            0xB0E40000, 0x0000FFFF,
        };
        CheckFilterCall(g_pd3dDevice->CreatePixelShader(colorSquareShader, &m_pSquaredColorMagnitudeShader));
        DWORD noiseShader[] = {
            0xFFFF0101, 0x00000042, 0xB00F0000, 0x00000042, 0xB00F0001, 0x00000005,
            0x80180000, 0xB0FF0000, 0x90FF0000, 0x00000012, 0x800F0000, 0x80FF0000,
            0x90E40000, 0xB0E40001, 0x0000FFFF,
        };
        CheckFilterCall(g_pd3dDevice->CreatePixelShader(noiseShader, &m_pNoiseShader));
        DWORD colorOffsetShader[] = {
            0xFFFF0101, 0x00000051, 0xA00F0000, 0x3F800000, 0x00000000, 0x00000000,
            0x00000000, 0x00000051, 0xA00F0001, 0x00000000, 0x3F800000, 0x00000000,
            0x00000000, 0x00000051, 0xA00F0002, 0x00000000, 0x00000000, 0x3F800000,
            0x00000000, 0x00000042, 0xB00F0000, 0x00000042, 0xB00F0001, 0x00000042,
            0xB00F0002, 0x00000005, 0x800F0000, 0xB0E40000, 0xA0E40000, 0x00000004,
            0x800F0000, 0xB0E40001, 0xA0E40001, 0x80E40000, 0x00000004, 0x800F0000,
            0xB0E40002, 0xA0E40002, 0x80E40000, 0x00000005, 0x800F0000, 0x90E40000,
            0x80E40000, 0x0000FFFF,
        };
        CheckFilterCall(g_pd3dDevice->CreatePixelShader(colorOffsetShader, &m_pColorOffsetShader));
        DWORD noiseVertexShader[] = {
            0xFFFE0101, 0x0000001F, 0x80000000, 0x900F0000, 0x0000001F, 0x80000005,
            0x900F0001, 0x0000001F, 0x80010005, 0x900F0002, 0x0000001F, 0x8000000A,
            0x900F0003, 0x00000001, 0xC00F0000, 0x90E40000, 0x00000001, 0xE00F0000,
            0x90E40001, 0x00000001, 0xE00F0001, 0x90E40002, 0x00000001, 0xD00F0000,
            0x90E40003, 0x0000FFFF,
        };
        CheckFilterCall(g_pd3dDevice->CreateVertexShader(noiseVertexShader, &m_pNoiseVertexShader));
        const D3DVERTEXELEMENT9 noiseElements[] = {
            {0, 0, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
            {0, 16, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
            {1, 0, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
            {1, 4, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
            D3DDECL_END()
        };
        CheckFilterCall(g_pd3dDevice->CreateVertexDeclaration(noiseElements, &m_pNoiseVertexDeclaration));
        m_fCachedHeatUScale = -1.0f;
        m_fCachedFinishSelect = -12345678.0f;
        m_fCachedFinishBlend = -12345678.0f;
        m_lBlurWeightBias = 0;
    }

    uint32_t* ZPostFilterWintelD3D::GetRedPalette(uint32_t lIndex)
    {
        if (lIndex >= MAX_PALETTE_TEXTURES_NR / 3 || !m_pPaletteTexture[lIndex * 3])
            return nullptr;
        return LockPaletteTexture(m_pPaletteTexture[lIndex * 3], true);
    }

    uint32_t* ZPostFilterWintelD3D::GetGreenPalette(uint32_t lIndex)
    {
        if (lIndex >= MAX_PALETTE_TEXTURES_NR / 3 || !m_pPaletteTexture[lIndex * 3 + 1])
            return nullptr;
        return LockPaletteTexture(m_pPaletteTexture[lIndex * 3 + 1], false);
    }

    uint32_t* ZPostFilterWintelD3D::GetBluePalette(uint32_t lIndex)
    {
        if (lIndex >= MAX_PALETTE_TEXTURES_NR / 3 || !m_pPaletteTexture[lIndex * 3 + 2])
            return nullptr;
        return LockPaletteTexture(m_pPaletteTexture[lIndex * 3 + 2], true);
    }

    uint8_t* ZPostFilterWintelD3D::GetZBufferPalette()
    {
        if (!m_pDepthCurveTexture)
            return nullptr;
        D3DLOCKED_RECT lockedRect;
        return SUCCEEDED(m_pDepthCurveTexture->LockRect(0, &lockedRect, nullptr, 0))
            ? static_cast<uint8_t*>(lockedRect.pBits) : nullptr;
    }

    int ZPostFilterWintelD3D::UnlockRedPalette(uint32_t lIndex)
    {
        if (lIndex >= MAX_PALETTE_TEXTURES_NR / 3 || !m_pPaletteTexture[lIndex * 3])
            return 0;
        return UnlockPaletteTexture(m_pPaletteTexture[lIndex * 3]);
    }

    int ZPostFilterWintelD3D::UnlockGreenPalette(uint32_t lIndex)
    {
        if (lIndex >= MAX_PALETTE_TEXTURES_NR / 3 || !m_pPaletteTexture[lIndex * 3 + 1])
            return 0;
        return UnlockPaletteTexture(m_pPaletteTexture[lIndex * 3 + 1]);
    }

    int ZPostFilterWintelD3D::UnlockBluePalette(uint32_t lIndex)
    {
        if (lIndex >= MAX_PALETTE_TEXTURES_NR / 3 || !m_pPaletteTexture[lIndex * 3 + 2])
            return 0;
        return UnlockPaletteTexture(m_pPaletteTexture[lIndex * 3 + 2]);
    }

    int ZPostFilterWintelD3D::UnlockZBufferPalette()
    {
        if (!m_pDepthCurveTexture)
            return 0;
        return SUCCEEDED(m_pDepthCurveTexture->UnlockRect(0)) ? 1 : 0;
    }

    int ZPostFilterWintelD3D::IsZPassEnable()
    {
        return m_bZBPassEnable;
    }

    void ZPostFilterWintelD3D::SetDepthBlurriness(float fBlurriness)
    {
        m_fDepthBlur = fBlurriness;
    }

    void ZPostFilterWintelD3D::SetHeatShimmerSpeed(float fSpeed)
    {
        m_fHeatShimmerSpeed = fSpeed;
        UpdateZPassEnable();
    }

    void ZPostFilterWintelD3D::UpdateCurvePalettes()
    {
        const uint32_t* pZBufferPalette = reinterpret_cast<const uint32_t*>(GetZBufferPalette());
        if (!pZBufferPalette)
            return;

        uint32_t lColorMask = 0;

        for (int i = 0; i < 64; ++i)
        {
            lColorMask |= pZBufferPalette[i];
        }

        UnlockZBufferPalette();

        m_bDepthEnabled = (lColorMask != 0);
        UpdateZPassEnable();
    }

    void ZPostFilterWintelD3D::UpdateZPassEnable()
    {
        m_bZBPassEnable = g_pRenderDll->m_fPostFilterLOD == 2.0f && (m_bDepthEnabled || (m_bHasBumpEnv && m_fHeatShimmerSpeed > 0.0f));
    }
}
