#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/D3D9.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    namespace
    {
        // IID of ID3DXEffectStateManager ({79AAB587-6DBC-4FA7-82DE-37FA1781C5CE}).
        // Defined here because the symbol normally comes from the DirectX SDK's
        // dxguid.lib, which is not available in every build environment.
        const GUID kIID_ID3DXEffectStateManager =
            {0x79AAB587, 0x6DBC, 0x4FA7, {0x82, 0xDE, 0x37, 0xFA, 0x17, 0x81, 0xC5, 0xCE}};

        // State-filtering caches of the original ZDirect3DDevice (live in game .data).
        // Layout: SStateCacheEntry records are shared by the render-state and sampler-state tables.
        struct SStateCacheEntry
        {
            uint32_t dwValue;       // +0x0
            uint32_t dwCallCount;   // +0x4
            uint32_t dwSetCount;    // +0x8
            uint32_t dwUnused;      // +0xC
            uint32_t dwEnabled;     // +0x10 (asserted non-zero on use)
        };
        static_assert(sizeof(SStateCacheEntry) == 0x14);

        constexpr uint32_t kRenderStateCount = 0xD1; // PC SetRenderState bound check
        struct SRenderStateCache
        {
            SStateCacheEntry aEntries[kRenderStateCount];
        };
        static_assert(sizeof(SRenderStateCache) == 0x1054); // ends exactly at 0x90BF9C

        constexpr uint32_t kTextureStageCount = 0x10; // PC SetTexture/SetTextureStageState bound check
        constexpr uint32_t kTextureStageStateSlots = 33; // dwords per stage, indexed by D3DTEXTURESTAGESTATETYPE
        struct STextureStageCacheEntry
        {
            IDirect3DBaseTexture9* pTexture; // +0x0
            uint32_t dwStateValues[kTextureStageStateSlots]; // +0x4
        };
        static_assert(sizeof(STextureStageCacheEntry) == 0x88);

        struct STextureStateCache
        {
            uint32_t dwSetTextureCalls; // +0x0
            uint32_t dwSetTextureSets; // +0x4
            uint32_t dwSetTextureStageStateCalls; // +0x8
            uint32_t dwSetTextureStageStateSets; // +0xC
            STextureStageCacheEntry aStages[kTextureStageCount]; // +0x10
        };
        static_assert(sizeof(STextureStateCache) == 0x890); // ends exactly at 0x90C82C

        constexpr uint32_t kSamplerCount = 0x8; // PC SetSamplerState bound check
        constexpr uint32_t kSamplerStateRecords = 13; // 65 dwords per sampler
        struct SSamplerStateCache
        {
            SStateCacheEntry aEntries[kSamplerCount * kSamplerStateRecords];
        };
        static_assert(sizeof(SSamplerStateCache) == 0x820);

        STATIC_GLOBAL_VAR(SRenderStateCache, g_RenderStateCache, 0x90AF48, {});
        STATIC_GLOBAL_VAR(STextureStateCache, g_TextureStateCache, 0x90BF9C, {});
        STATIC_GLOBAL_VAR(SSamplerStateCache, g_SamplerStateCache, 0x90C82C, {});

        // PC sub_73B120/sub_4904A0: register the render and sampler states tracked by the
        // filtering caches and store the values restored at the start of each scene.
        struct SStateCacheInitializer
        {
            SStateCacheInitializer()
            {
                RegisterRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                RegisterRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
                RegisterRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
                RegisterRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
                RegisterRenderState(D3DRS_ALPHATESTENABLE, FALSE);
                RegisterRenderState(D3DRS_ALPHAFUNC, D3DCMP_ALWAYS);
                RegisterRenderState(D3DRS_ALPHAREF, 0);
                RegisterRenderState(D3DRS_CULLMODE, D3DCULL_CW);
                RegisterRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
                RegisterRenderState(D3DRS_ZENABLE, TRUE);
                RegisterRenderState(D3DRS_ZWRITEENABLE, TRUE);
                RegisterRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
                RegisterRenderState(D3DRS_DEPTHBIAS, 0);
                RegisterRenderState(D3DRS_COLORWRITEENABLE, 0xF);
                RegisterRenderState(D3DRS_LIGHTING, FALSE);
                RegisterRenderState(D3DRS_FOGENABLE, FALSE);
                RegisterRenderState(D3DRS_FOGCOLOR, 0);
                RegisterRenderState(D3DRS_FOGSTART, 0);
                RegisterRenderState(D3DRS_FOGEND, 1);
                RegisterRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_NONE);
                RegisterRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
                RegisterRenderState(D3DRS_STENCILENABLE, FALSE);
                RegisterRenderState(D3DRS_STENCILMASK, 0xFFFFFFFF);
                RegisterRenderState(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
                RegisterRenderState(D3DRS_STENCILREF, 1);
                RegisterRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
                RegisterRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
                RegisterRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
                RegisterRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
                RegisterRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
                RegisterRenderState(D3DRS_TEXTUREFACTOR, 0);
                RegisterRenderState(D3DRS_SPECULARENABLE, FALSE);

                for (uint32_t sampler = 0; sampler < kSamplerCount; ++sampler)
                {
                    RegisterSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
                    RegisterSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
                    RegisterSamplerState(sampler, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP);
                    RegisterSamplerState(sampler, D3DSAMP_BORDERCOLOR, 0);
                    RegisterSamplerState(sampler, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                    RegisterSamplerState(sampler, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
                    RegisterSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
                    RegisterSamplerState(sampler, D3DSAMP_MAXANISOTROPY, 1);
                    RegisterSamplerState(sampler, D3DSAMP_MAXMIPLEVEL, 0);
                    RegisterSamplerState(sampler, D3DSAMP_MIPMAPLODBIAS, 0);
                }
            }

        private:
            static void RegisterRenderState(D3DRENDERSTATETYPE state, uint32_t defaultValue)
            {
                SStateCacheEntry& entry = g_RenderStateCache.aEntries[state];
                ZASSERT(!entry.dwEnabled);
                entry.dwUnused = defaultValue;
                entry.dwEnabled = 1;
            }

            static void RegisterSamplerState(uint32_t sampler, D3DSAMPLERSTATETYPE state, uint32_t defaultValue)
            {
                SStateCacheEntry& entry = g_SamplerStateCache.aEntries[sampler * kSamplerStateRecords + state];
                ZASSERT(!entry.dwEnabled);
                entry.dwUnused = defaultValue;
                entry.dwEnabled = 1;
            }
        };

        SStateCacheInitializer g_StateCacheInitializer;

        const char* GetD3DErrorName(HRESULT hResult)
        {
            switch (hResult)
            {
            case D3DERR_CONFLICTINGRENDERSTATE: return "D3DERR_CONFLICTINGRENDERSTATE";
            case D3DERR_CONFLICTINGTEXTUREFILTER: return "D3DERR_CONFLICTINGTEXTUREFILTER";
            case D3DERR_CONFLICTINGTEXTUREPALETTE: return "D3DERR_CONFLICTINGTEXTUREPALETTE";
            case D3DERR_DEVICELOST: return "D3DERR_DEVICELOST";
            case D3DERR_DEVICENOTRESET: return "D3DERR_DEVICENOTRESET";
            case D3DERR_DRIVERINTERNALERROR: return "D3DERR_DRIVERINTERNALERROR";
            case D3DERR_INVALIDCALL: return "D3DERR_INVALIDCALL";
            case D3DERR_INVALIDDEVICE: return "D3DERR_INVALIDDEVICE";
            case D3DERR_MOREDATA: return "D3DERR_MOREDATA";
            case D3DERR_NOTAVAILABLE: return "D3DERR_NOTAVAILABLE";
            case D3DERR_NOTFOUND: return "D3DERR_NOTFOUND";
            case D3DERR_OUTOFVIDEOMEMORY: return "D3DERR_OUTOFVIDEOMEMORY";
            case D3DERR_TOOMANYOPERATIONS: return "D3DERR_TOOMANYOPERATIONS";
            case D3DERR_UNSUPPORTEDALPHAARG: return "D3DERR_UNSUPPORTEDALPHAARG";
            case D3DERR_UNSUPPORTEDALPHAOPERATION: return "D3DERR_UNSUPPORTEDALPHAOPERATION";
            case D3DERR_UNSUPPORTEDCOLORARG: return "D3DERR_UNSUPPORTEDCOLORARG";
            case D3DERR_UNSUPPORTEDCOLOROPERATION: return "D3DERR_UNSUPPORTEDCOLOROPERATION";
            case D3DERR_UNSUPPORTEDFACTORVALUE: return "D3DERR_UNSUPPORTEDFACTORVALUE";
            case D3DERR_UNSUPPORTEDTEXTUREFILTER: return "D3DERR_UNSUPPORTEDTEXTUREFILTER";
            case E_INVALIDARG: return "E_INVALIDARG";
            case E_OUTOFMEMORY: return "E_OUTOFMEMORY";
            default: return "unknown error";
            }
        }

        HRESULT CheckD3DResult(const char* pCall, HRESULT hResult)
        {
            if (FAILED(hResult))
            {
                ZERROR("D3D9 call failed: %s -> %s (0x%08lX)",
                    pCall, GetD3DErrorName(hResult), static_cast<unsigned long>(hResult));
            }
            return hResult;
        }

#define RETURN_D3D_CALL(call) return CheckD3DResult(#call, (call))
#define CHECK_D3D_CALL(call) CheckD3DResult(#call, (call))

        // PC sub_4903B0: after a device BeginScene, reset the tracked render/texture/sampler
        // cache call+set counters (the cached values themselves are re-applied below).
        void ResetStateCaches()
        {
            for (uint32_t i = 0; i < kRenderStateCount; ++i)
            {
                SStateCacheEntry& entry = g_RenderStateCache.aEntries[i];
                if (entry.dwEnabled)
                {
                    entry.dwCallCount = 0;
                    entry.dwSetCount = 0;
                }
            }

            g_TextureStateCache.dwSetTextureCalls = 0;
            g_TextureStateCache.dwSetTextureSets = 0;
            g_TextureStateCache.dwSetTextureStageStateCalls = 0;
            g_TextureStateCache.dwSetTextureStageStateSets = 0;

            for (uint32_t s = 0; s < kSamplerCount; ++s)
            {
                for (uint32_t r = 0; r < kSamplerStateRecords; ++r)
                {
                    SStateCacheEntry& entry = g_SamplerStateCache.aEntries[s * kSamplerStateRecords + r];
                    entry.dwCallCount = 0;
                    entry.dwSetCount = 0;
                }
            }
        }

        // PC sub_490260: re-apply the cached render states to the device. The value at +0xC
        // (dwUnused) is pushed to the device and copied into dwValue (+0x0), which the
        // SetRenderState comparison reads.
        void ApplyRenderStatesToDevice(IDirect3DDevice9* pDevice)
        {
            for (uint32_t i = 0; i < kRenderStateCount; ++i)
            {
                SStateCacheEntry& entry = g_RenderStateCache.aEntries[i];
                if (entry.dwEnabled)
                {
                    const uint32_t dwValue = entry.dwUnused;
                    const HRESULT hResult = CHECK_D3D_CALL(pDevice->SetRenderState(static_cast<D3DRENDERSTATETYPE>(i), dwValue));
                    if (SUCCEEDED(hResult))
                        entry.dwValue = dwValue;
                }
            }
        }

        // PC sub_4902A0: invalidate the texture-stage cache (all state values -> -1, textures ->
        // nullptr) and re-apply the cached sampler states to the device.
        void ReapplyTextureAndSamplerStates(IDirect3DDevice9* pDevice)
        {
            for (uint32_t s = 0; s < kTextureStageCount; ++s)
            {
                STextureStageCacheEntry& stage = g_TextureStateCache.aStages[s];
                stage.pTexture = nullptr;
                for (uint32_t st = 0; st < kTextureStageStateSlots; ++st)
                    stage.dwStateValues[st] = 0xFFFFFFFF;
            }

            for (uint32_t s = 0; s < kSamplerCount; ++s)
            {
                for (uint32_t st = 0; st < kSamplerStateRecords; ++st)
                {
                    SStateCacheEntry& entry = g_SamplerStateCache.aEntries[s * kSamplerStateRecords + st];
                    if (entry.dwEnabled)
                    {
                        const uint32_t dwValue = entry.dwUnused;
                        const HRESULT hResult = CHECK_D3D_CALL(pDevice->SetSamplerState(s, static_cast<D3DSAMPLERSTATETYPE>(st), dwValue));
                        if (SUCCEEDED(hResult))
                            entry.dwValue = dwValue;
                    }
                }
            }
        }
    }

    ZDirect3DDevice::ZDirect3DDevice(IDirect3DDevice9* pDevice)
        : m_pDevice(pDevice)
        , m_lRefCount(0)
    {
    }

    // PC 0x004903F0. Begins the D3D scene; on success resets the state-cache counters and
    // re-applies the cached render/sampler states (the device reset them on BeginScene).
    HRESULT ZDirect3DDevice::BeginScene()
    {
        const HRESULT hResult = CheckD3DResult("IDirect3DDevice9::BeginScene", m_pDevice->BeginScene());
        if (!hResult)
        {
            ResetStateCaches();
            ApplyRenderStatesToDevice(m_pDevice);
            ReapplyTextureAndSamplerStates(m_pDevice);
        }
        return hResult;
    }

    HRESULT ZDirect3DDevice::EndScene()
    {
        RETURN_D3D_CALL(m_pDevice->EndScene());
    }

    void ZDirect3DDevice::SynchronizeStateCaches()
    {
        ApplyRenderStatesToDevice(m_pDevice);
        ReapplyTextureAndSamplerStates(m_pDevice);
    }

    HRESULT ZDirect3DDevice::ColorFill(IDirect3DSurface9* pSurface, const RECT* pRect, D3DCOLOR dwColor)
    {
        RETURN_D3D_CALL(m_pDevice->ColorFill(pSurface, pRect, dwColor));
    }

    HRESULT ZDirect3DDevice::TestCooperativeLevel()
    {
        RETURN_D3D_CALL(m_pDevice->TestCooperativeLevel());
    }

    HRESULT ZDirect3DDevice::CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentParameters, IDirect3DSwapChain9** ppSwapChain)
    {
        RETURN_D3D_CALL(m_pDevice->CreateAdditionalSwapChain(pPresentParameters, ppSwapChain));
    }

    HRESULT ZDirect3DDevice::GetSwapChain(UINT iSwapChain, IDirect3DSwapChain9** ppSwapChain)
    {
        RETURN_D3D_CALL(m_pDevice->GetSwapChain(iSwapChain, ppSwapChain));
    }

    HRESULT ZDirect3DDevice::CreateRenderTarget(UINT iWidth, UINT iHeight, D3DFORMAT format, D3DMULTISAMPLE_TYPE multiSample, DWORD msQuality, BOOL bLockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)
    {
        RETURN_D3D_CALL(m_pDevice->CreateRenderTarget(iWidth, iHeight, format, multiSample, msQuality, bLockable, ppSurface, pSharedHandle));
    }

    STDMETHODIMP ZDirect3DDevice::QueryInterface(REFIID riid, void** ppvObject)
    {
        if (riid == IID_IUnknown || riid == kIID_ID3DXEffectStateManager)
        {
            *ppvObject = this;
            AddRef();
            return S_OK;
        }

        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    STDMETHODIMP_(ULONG) ZDirect3DDevice::AddRef()
    {
        return InterlockedIncrement(&m_lRefCount);
    }

    STDMETHODIMP_(ULONG) ZDirect3DDevice::Release()
    {
        const LONG lRefCount = InterlockedDecrement(&m_lRefCount);
        if (lRefCount)
        {
            return lRefCount;
        }

        ZUniMemory::Delete(this);
        return 0;
    }

    STDMETHODIMP ZDirect3DDevice::SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix)
    {
        RETURN_D3D_CALL(m_pDevice->SetTransform(State, pMatrix));
    }

    STDMETHODIMP ZDirect3DDevice::SetMaterial(const D3DMATERIAL9* pMaterial)
    {
        RETURN_D3D_CALL(m_pDevice->SetMaterial(pMaterial));
    }

    STDMETHODIMP ZDirect3DDevice::SetLight(DWORD Index, const D3DLIGHT9* pLight)
    {
        RETURN_D3D_CALL(m_pDevice->SetLight(Index, pLight));
    }

    STDMETHODIMP ZDirect3DDevice::LightEnable(DWORD Index, BOOL Enable)
    {
        RETURN_D3D_CALL(m_pDevice->LightEnable(Index, Enable));
    }

    STDMETHODIMP ZDirect3DDevice::SetRenderState(D3DRENDERSTATETYPE State, DWORD Value)
    {
        if (State >= kRenderStateCount)
        {
            ZSAFE_ASSERT(false);
            return CheckD3DResult("IDirect3DDevice9::SetRenderState (state out of range)", D3DERR_INVALIDCALL);
        }

        SStateCacheEntry& entry = g_RenderStateCache.aEntries[State];
        if (!entry.dwEnabled)
        {
            ZSAFE_ASSERT(false);
            return CheckD3DResult("IDirect3DDevice9::SetRenderState (unregistered state)", D3DERR_INVALIDCALL);
        }

        ++entry.dwCallCount;
        if (entry.dwValue == Value)
        {
            return S_OK;
        }

        ++entry.dwSetCount;
        const HRESULT hResult = CheckD3DResult("IDirect3DDevice9::SetRenderState", m_pDevice->SetRenderState(State, Value));
        if (SUCCEEDED(hResult))
            entry.dwValue = Value;
        return hResult;
    }

    STDMETHODIMP ZDirect3DDevice::SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture)
    {
        if (Stage >= kTextureStageCount)
        {
            ZSAFE_ASSERT(false);
            return CheckD3DResult("IDirect3DDevice9::SetTexture (stage out of range)", D3DERR_INVALIDCALL);
        }

        STextureStageCacheEntry& stage = g_TextureStateCache.aStages[Stage];
        ++g_TextureStateCache.dwSetTextureCalls;
        if (stage.pTexture == pTexture)
        {
            return S_OK;
        }

        ++g_TextureStateCache.dwSetTextureSets;
        const HRESULT hResult = CheckD3DResult("IDirect3DDevice9::SetTexture", m_pDevice->SetTexture(Stage, pTexture));
        if (SUCCEEDED(hResult))
            stage.pTexture = pTexture;
        return hResult;
    }

    STDMETHODIMP ZDirect3DDevice::SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)
    {
        if (Stage >= kTextureStageCount || Type >= kTextureStageStateSlots)
        {
            ZSAFE_ASSERT(false);
            return CheckD3DResult("IDirect3DDevice9::SetTextureStageState (index out of range)", D3DERR_INVALIDCALL);
        }

        STextureStageCacheEntry& stage = g_TextureStateCache.aStages[Stage];
        ++g_TextureStateCache.dwSetTextureStageStateCalls;
        if (stage.dwStateValues[Type] == Value)
        {
            return S_OK;
        }

        ++g_TextureStateCache.dwSetTextureStageStateSets;
        const HRESULT hResult = CheckD3DResult("IDirect3DDevice9::SetTextureStageState", m_pDevice->SetTextureStageState(Stage, Type, Value));
        if (SUCCEEDED(hResult))
            stage.dwStateValues[Type] = Value;
        return hResult;
    }

    STDMETHODIMP ZDirect3DDevice::SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value)
    {
        if (Sampler >= kSamplerCount || Type >= kSamplerStateRecords)
        {
            ZSAFE_ASSERT(false);
            return CheckD3DResult("IDirect3DDevice9::SetSamplerState (index out of range)", D3DERR_INVALIDCALL);
        }

        SStateCacheEntry& entry = g_SamplerStateCache.aEntries[Sampler * kSamplerStateRecords + Type];
        if (!entry.dwEnabled)
        {
            ZSAFE_ASSERT(false);
            return CheckD3DResult("IDirect3DDevice9::SetSamplerState (unregistered state)", D3DERR_INVALIDCALL);
        }

        ++entry.dwCallCount;
        if (entry.dwValue == Value)
        {
            return S_OK;
        }

        ++entry.dwSetCount;
        const HRESULT hResult = CheckD3DResult("IDirect3DDevice9::SetSamplerState", m_pDevice->SetSamplerState(Sampler, Type, Value));
        if (SUCCEEDED(hResult))
            entry.dwValue = Value;
        return hResult;
    }

    STDMETHODIMP ZDirect3DDevice::SetNPatchMode(FLOAT NumSegments)
    {
        RETURN_D3D_CALL(m_pDevice->SetNPatchMode(NumSegments));
    }

    STDMETHODIMP ZDirect3DDevice::SetFVF(DWORD FVF)
    {
        RETURN_D3D_CALL(m_pDevice->SetFVF(FVF));
    }

    STDMETHODIMP ZDirect3DDevice::SetVertexShader(IDirect3DVertexShader9* pShader)
    {
        RETURN_D3D_CALL(m_pDevice->SetVertexShader(pShader));
    }

    STDMETHODIMP ZDirect3DDevice::SetVertexShaderConstantF(UINT Register, const FLOAT* pConstantData, UINT RegisterCount)
    {
        RETURN_D3D_CALL(m_pDevice->SetVertexShaderConstantF(Register, pConstantData, RegisterCount));
    }

    STDMETHODIMP ZDirect3DDevice::SetVertexShaderConstantI(UINT Register, const INT* pConstantData, UINT RegisterCount)
    {
        RETURN_D3D_CALL(m_pDevice->SetVertexShaderConstantI(Register, pConstantData, RegisterCount));
    }

    STDMETHODIMP ZDirect3DDevice::SetVertexShaderConstantB(UINT Register, const BOOL* pConstantData, UINT RegisterCount)
    {
        RETURN_D3D_CALL(m_pDevice->SetVertexShaderConstantB(Register, pConstantData, RegisterCount));
    }

    STDMETHODIMP ZDirect3DDevice::SetPixelShader(IDirect3DPixelShader9* pShader)
    {
        RETURN_D3D_CALL(m_pDevice->SetPixelShader(pShader));
    }

    STDMETHODIMP ZDirect3DDevice::SetPixelShaderConstantF(UINT Register, const FLOAT* pConstantData, UINT RegisterCount)
    {
        RETURN_D3D_CALL(m_pDevice->SetPixelShaderConstantF(Register, pConstantData, RegisterCount));
    }

    STDMETHODIMP ZDirect3DDevice::SetPixelShaderConstantI(UINT Register, const INT* pConstantData, UINT RegisterCount)
    {
        RETURN_D3D_CALL(m_pDevice->SetPixelShaderConstantI(Register, pConstantData, RegisterCount));
    }

    STDMETHODIMP ZDirect3DDevice::SetPixelShaderConstantB(UINT Register, const BOOL* pConstantData, UINT RegisterCount)
    {
        RETURN_D3D_CALL(m_pDevice->SetPixelShaderConstantB(Register, pConstantData, RegisterCount));
    }

    HRESULT ZDirect3DDevice::Reset(D3DPRESENT_PARAMETERS* pPresentationParameters)
    {
        RETURN_D3D_CALL(m_pDevice->Reset(pPresentationParameters));
    }

    HRESULT ZDirect3DDevice::Clear(DWORD dwCount, const D3DRECT* pRect, DWORD dwFlags, D3DCOLOR Color, float fZ, DWORD dwStencil)
    {
        RETURN_D3D_CALL(m_pDevice->Clear(dwCount, pRect, dwFlags, Color, fZ, dwStencil));
    }

    HRESULT ZDirect3DDevice::StretchRect(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect, IDirect3DSurface9* pDestSurface, const RECT* pDestRect, D3DTEXTUREFILTERTYPE Filter)
    {
        RETURN_D3D_CALL(m_pDevice->StretchRect(pSourceSurface, pSourceRect, pDestSurface, pDestRect, Filter));
    }

    HRESULT ZDirect3DDevice::SetRenderTarget(DWORD dwRenderTargetIndex, IDirect3DSurface9* pRenderTarget)
    {
        RETURN_D3D_CALL(m_pDevice->SetRenderTarget(dwRenderTargetIndex, pRenderTarget));
    }

    HRESULT ZDirect3DDevice::GetRenderTarget(DWORD dwRenderTargetIndex, IDirect3DSurface9** ppRenderTarget)
    {
        RETURN_D3D_CALL(m_pDevice->GetRenderTarget(dwRenderTargetIndex, ppRenderTarget));
    }

    HRESULT ZDirect3DDevice::SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil)
    {
        RETURN_D3D_CALL(m_pDevice->SetDepthStencilSurface(pNewZStencil));
    }

    HRESULT ZDirect3DDevice::GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface)
    {
        RETURN_D3D_CALL(m_pDevice->GetDepthStencilSurface(ppZStencilSurface));
    }

    HRESULT ZDirect3DDevice::SetViewport(const D3DVIEWPORT9* pViewport)
    {
        RETURN_D3D_CALL(m_pDevice->SetViewport(pViewport));
    }

    HRESULT ZDirect3DDevice::GetViewport(D3DVIEWPORT9* pViewport)
    {
        RETURN_D3D_CALL(m_pDevice->GetViewport(pViewport));
    }

    HRESULT ZDirect3DDevice::SetScissorRect(const RECT* pRect)
    {
        RETURN_D3D_CALL(m_pDevice->SetScissorRect(pRect));
    }

    HRESULT ZDirect3DDevice::DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount)
    {
        RETURN_D3D_CALL(m_pDevice->DrawPrimitive(PrimitiveType, StartVertex, PrimitiveCount));
    }

    HRESULT ZDirect3DDevice::DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride)
    {
        RETURN_D3D_CALL(m_pDevice->DrawPrimitiveUP(PrimitiveType, PrimitiveCount, pVertexStreamZeroData, VertexStreamZeroStride));
    }

    HRESULT ZDirect3DDevice::SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl)
    {
        RETURN_D3D_CALL(m_pDevice->SetVertexDeclaration(pDecl));
    }

    HRESULT ZDirect3DDevice::SetIndices(IDirect3DIndexBuffer9* pIndexBuffer)
    {
        RETURN_D3D_CALL(m_pDevice->SetIndices(pIndexBuffer));
    }

    HRESULT ZDirect3DDevice::SetStreamSource(uint32_t lStreamNumber, IDirect3DVertexBuffer9* pVertexBuffer, uint32_t lOffset, uint32_t lStride)
    {
        RETURN_D3D_CALL(m_pDevice->SetStreamSource(lStreamNumber, pVertexBuffer, lOffset, lStride));
    }

    HRESULT ZDirect3DDevice::CreateTexture(UINT iWidth, UINT iHeight, UINT iLevels, DWORD dwUsage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** pOutTexture, HANDLE* pHandle)
    {
        RETURN_D3D_CALL(m_pDevice->CreateTexture(iWidth, iHeight, iLevels, dwUsage, format, pool, pOutTexture, pHandle));
    }

    HRESULT ZDirect3DDevice::CreateCubeTexture(UINT iEdgeLength, UINT iLevels, DWORD dwUsage, D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9** pOutTexture, HANDLE* pHandle)
    {
        RETURN_D3D_CALL(m_pDevice->CreateCubeTexture(iEdgeLength, iLevels, dwUsage, format, pool, pOutTexture, pHandle));
    }

    HRESULT ZDirect3DDevice::CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** pOutVertexBuffer, HANDLE* pHandle)
    {
        RETURN_D3D_CALL(m_pDevice->CreateVertexBuffer(Length, Usage, FVF, Pool, pOutVertexBuffer, pHandle));
    }

    HRESULT ZDirect3DDevice::CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** pOutIndexBuffer, HANDLE* pHandle)
    {
        RETURN_D3D_CALL(m_pDevice->CreateIndexBuffer(Length, Usage, Format, Pool, pOutIndexBuffer, pHandle));
    }

    HRESULT ZDirect3DDevice::CreateVertexDeclaration(const D3DVERTEXELEMENT9* pVertexElements, IDirect3DVertexDeclaration9** ppDecl)
    {
        RETURN_D3D_CALL(m_pDevice->CreateVertexDeclaration(pVertexElements, ppDecl));
    }

    HRESULT ZDirect3DDevice::CreateVertexShader(DWORD* pFunction, IDirect3DVertexShader9** ppShader)
    {
        RETURN_D3D_CALL(m_pDevice->CreateVertexShader(pFunction, ppShader));
    }

    HRESULT ZDirect3DDevice::CreatePixelShader(DWORD* pFunction, IDirect3DPixelShader9** ppShader)
    {
        RETURN_D3D_CALL(m_pDevice->CreatePixelShader(pFunction, ppShader));
    }
    
    HRESULT ZDirect3DDevice::DrawIndexedPrimitive(D3DPRIMITIVETYPE ePrimitiveType, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount)
    {
        RETURN_D3D_CALL(m_pDevice->DrawIndexedPrimitive(ePrimitiveType, BaseVertexIndex, MinVertexIndex, NumVertices, startIndex, primCount));
    }

    HRESULT ZDirect3DDevice::CreateDepthStencilSurface(DWORD lWidth, DWORD lHeight, _D3DFORMAT Format, _D3DMULTISAMPLE_TYPE MutlisampleType, DWORD Quality, bool Discard, IDirect3DSurface9** ppSurface, HANDLE* pHandle)
    {
        RETURN_D3D_CALL(m_pDevice->CreateDepthStencilSurface(lWidth, lHeight, Format, MutlisampleType, Quality, Discard, ppSurface, pHandle));
    }

    HRESULT ZDirect3DDevice::GetDeviceCaps(D3DCAPS9* pCaps)
    {
        RETURN_D3D_CALL(m_pDevice->GetDeviceCaps(pCaps));
    }

    void ZDirect3DDevice::SetGammaRamp(UINT iSwapChain, DWORD dwFlags, const D3DGAMMARAMP* pRamp)
    {
        m_pDevice->SetGammaRamp(iSwapChain, dwFlags, pRamp);
    }

    HRESULT ZDirect3DDevice::CreateOffscreenPlainSurface(UINT iWidth, UINT iHeight, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle)
    {
        RETURN_D3D_CALL(m_pDevice->CreateOffscreenPlainSurface(iWidth, iHeight, format, pool, ppSurface, pSharedHandle));
    }

    // PC 0x004A4D50. Draws a textured quad (XYZRHW | DIFFUSE | TEX1) into g_pVBPDT1.
    void ZDirect3DDevice::DrawPlane(ZDirect3DDevice* pD3DDev, float x, float y, float w, float h, D3DCOLOR color, float z, float uMax, float vMax)
    {
        struct SQuadVertex
        {
            float x, y, z, rhw;
            D3DCOLOR color;
            float u, v;
        };
        static_assert(sizeof(SQuadVertex) == 0x1C);

        const float fX0 = x - 0.5f;
        const float fY0 = y - 0.5f;
        const float fX1 = x + w - 0.5f;
        const float fY1 = y + h - 0.5f;

        SQuadVertex* pVertices = nullptr;
        g_pVBPDT1->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_DISCARD);

        pVertices[0] = { fX0, fY0, z, 1.0f, color, 0.0f, 0.0f };
        pVertices[1] = { fX0, fY1, z, 1.0f, color, 0.0f, vMax };
        pVertices[2] = { fX1, fY0, z, 1.0f, color, uMax, 0.0f };
        pVertices[3] = { fX1, fY1, z, 1.0f, color, uMax, vMax };

        g_pVBPDT1->Unlock();

        pD3DDev->SetIndices(nullptr);
        pD3DDev->SetStreamSource(0, g_pVBPDT1, 0, sizeof(SQuadVertex));
        g_pd3dDevice->SetVertexShader(nullptr);
        g_pd3dDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        pD3DDev->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
        pD3DDev->SetStreamSource(0, nullptr, 0, 0);
    }

    // PC 0x004A5420. Full UV-rectangle variant used by the alpha-blend pass.
    void ZDirect3DDevice::DrawPlaneUV(ZDirect3DDevice* pD3DDev, float x, float y, float w, float h,
                                      D3DCOLOR color, float uMin, float vMin, float uMax, float vMax)
    {
        struct SQuadVertex
        {
            float x, y, z, rhw;
            D3DCOLOR color;
            float u, v;
        };

        SQuadVertex* pVertices = nullptr;
        g_pVBPDT1->Lock(0, 0, reinterpret_cast<void**>(&pVertices), D3DLOCK_DISCARD);
        const float x0 = x - 0.5f;
        const float y0 = y - 0.5f;
        const float x1 = x + w - 0.5f;
        const float y1 = y + h - 0.5f;
        pVertices[0] = { x0, y0, 0.0f, 1.0f, color, uMin, vMin };
        pVertices[1] = { x0, y1, 0.0f, 1.0f, color, uMin, vMax };
        pVertices[2] = { x1, y0, 0.0f, 1.0f, color, uMax, vMin };
        pVertices[3] = { x1, y1, 0.0f, 1.0f, color, uMax, vMax };
        g_pVBPDT1->Unlock();

        pD3DDev->SetIndices(nullptr);
        pD3DDev->SetStreamSource(0, g_pVBPDT1, 0, sizeof(SQuadVertex));
        pD3DDev->SetVertexShader(nullptr);
        pD3DDev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        pD3DDev->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
        pD3DDev->SetStreamSource(0, nullptr, 0, 0);
    }

    void ZDirect3DDevice::ResetState()
    {
        static_assert((D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1) == 0x144);

        g_pd3dDevice->SetRenderState(D3DRENDERSTATETYPE::D3DRS_ZENABLE, 0);
        g_pd3dDevice->SetVertexShader(nullptr);
        g_pd3dDevice->SetPixelShader(nullptr);
        g_pd3dDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        SetIndices(nullptr);
        g_pd3dDevice->SetRenderState(D3DRENDERSTATETYPE::D3DRS_ALPHATESTENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRENDERSTATETYPE::D3DRS_ALPHABLENDENABLE, TRUE);
        g_pd3dDevice->SetRenderState(D3DRENDERSTATETYPE::D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        g_pd3dDevice->SetRenderState(D3DRENDERSTATETYPE::D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        g_pd3dDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MAXMIPLEVEL, 0);
        g_pd3dDevice->SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, 0);
        g_pd3dDevice->SetTexture(0, nullptr);
        g_pd3dDevice->SetTexture(1, nullptr);
        g_pd3dDevice->SetTexture(2, nullptr);
        g_pd3dDevice->SetTexture(3, nullptr);
    }
}
