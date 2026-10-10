#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/ZRenderWintel.h>
#include <Glacier/Render/D3D9.h>


namespace Glacier
{
    class ZCAMERA;
    class ZCameraSpace;

    // PC vtable 0x007638EC (160 slots). The Direct3D9 render implementation. Owns the D3D device,
    // swap chain, offscreen/antialias surfaces, Bink video texture and the present parameters.
    class ZRenderWintelD3D : public ZRenderWintel
    {
    public:
        // vtbl (overrides)
        ~ZRenderWintelD3D() override;
        void ColorFill() override; // slot 9 (PC 0x00488BE0) - fills the colour/antialias surfaces
        bool BeginScene() override; // PC 0x00488C20
        bool EndScene() override; // PC 0x00488CB0
        void Flip() override; // implements the base pure virtual (PC 0x0048BE70)
        void Dump(const char* pName) override; // PC 0x00489430
        void SetViewport(const float, const float, const float, const float) override; // PC 0x00488CF0
        void ClearViewport(const unsigned int, const unsigned int) override; // PC 0x00488EA0
        void SetProjection(const float, const float, const float, const float, const float, const float, const bool) override; // PC 0x00489160
        void SetModelView(const float* pMatrix, const float* pPos, const float, const float) override; // PC 0x0042A470
        void SetFog(const float, const float, const unsigned int) override; // PC 0x00489170
        const char* GetRenderName() override; // PC 0x00488410
        void ProgressBar(const float, const unsigned int, const unsigned int) override; // PC 0x0048ABB0
        void GetRenderCaps(_GLC_RENDERCAPS* pRenderCaps) override; // PC 0x004888E0
        // PC 0x004889C0 — Wintel D3D keeps its OWN by-value SetRenderState overload:
        // the D3D-owned states (1,2,3,5,7,8) consume lValue directly, and the
        // default branch reinterprets it as the pointer the ZRenderX86 virtual
        // expects. Callers pass 0 for states like GLC_RENDERSTATE_DXT.
        virtual void SetRenderState(const _GLC_RENDERSTATE eRenderState, const unsigned int lValue); // PC 0x004889C0
        void SetGammaValue(const float fGamma) override; // PC 0x00489370
        unsigned int ShadowRenderLayerId() override; // PC 0x00489C30
        bool ShadowRenderStart(unsigned int) override; // PC 0x00489C50
        unsigned int NumShadowRenderCasterPasses(unsigned int) override; // PC 0x00489C60
        unsigned int ShadowRenderCasterStart(unsigned int, unsigned int) override; // PC 0x005BD050
        void ShadowRenderCasters(unsigned int) override; // PC 0x00489F10
        void ShadowRenderReceivers() override; // PC 0x0048A010
        void ShadowRenderEnd() override; // PC 0x0048A130
        void SetScissorRect(float fLeft, float fRight, float fBottom, float fTop, bool bSetOrReset) override; // PC 0x00488E20
        bool MirrorRenderBegin() override; // PC 0x00489810
        void MirrorRenderReflectors() override; // PC 0x00489880
        void MirrorRenderReflected() override; // PC 0x004898C0
        bool MirrorRenderZHole() override; // PC 0x0048AD40
        void MirrorRenderEnd() override; // PC 0x00489900
        void* LockOffscreenSurface(int* pPitch, unsigned int* pWidth, int* pHeight, SZVRECT* pRect) override; // PC 0x004899B0
        void UnlockOffscreenSurface(void* pSurface) override; // PC 0x00489A10
        void BlitOffscreenSurface() override; // PC 0x00489A30
        bool CreateOffscreenSurface(int, int) override; // PC 0x00489930
        void DestroyOffscreenSurface() override; // PC 0x00489970
        void OnPaint(int) override; // PC 0x00488590 (implements the Wintel pure virtual)
        void OnSize(unsigned int lWidth, unsigned int lHeight) override; // PC 0x0048AA60
        void Clear() override; // PC 0x00489330
        void Init() override; // PC 0x0048B280 (implements the Wintel pure virtual)
        bool BackupBufferExists() override; // PC 0x004884F0 (tests D3DCAPS9::MaxAnisotropy)
        int AdjustWindow(const char* pWindowTitle) override; // PC 0x00489310 (base + Clear)

        // ZRenderWintelD3D (new virtuals, PC vtable slots 156-159)
        virtual void OnCopyData(); // PC slot 156 (stub)
        virtual void MakeMe(HWND hWnd); // PC 0x00489270
        virtual unsigned int ShadowRenderCasterStart(unsigned int lCaster, unsigned int lPass, bool bSetScissor); // PC 0x00489C90
        virtual void PlotOffsetAlloc(int lX, int lY, const char* pszName, ZOffsetAlloc* pAllocator, uint32_t lTotalSize); // PC 0x00489670

        // methods
        ZRenderWintelD3D(int hInstance, void* hParentWnd); // PC 0x00488300
        static bool m_bInScene; // scene-in-progress flag (PC ZRenderWintelD3D::m_bInScene)
        void FreeViewBuffers(); // PC 0x004887E0
        void InitSwapChain();   // PC 0x004885D0
        void sub_48AB70();      // PC 0x0048AB70 (post-device-reset reallocation)
        static void HandleOverrideSLIOption(); // PC 0x00488420 (NVCPL SLI override)
        void CreateFrustumFromCameraSpace(ZMat4x4* pMatProj, ZCameraSpace* pCameraSpace,
            const uint32_t* pViewport, bool bInfiniteFar, bool bFirstPersonMode); // PC 0x00488F00

        // members
        bool m_bReserved1524;             // +0x1524
        bool m_bReserved1525;             // +0x1525
        bool m_bMatroxG550Workaround;      // +0x1526
        bool m_bOffscreenSurfaceRequested; // +0x1527
        int m_iOffscreenSurfaceWidth;     // +0x1528 (set by CreateOffscreenSurface)
        int m_iOffscreenSurfaceHeight;    // +0x152C
        D3DCAPS9 m_d3dCaps;              // +0x1530 (PC GetDeviceCaps destination, 0x130 bytes)
        D3DPRESENT_PARAMETERS m_d3dPresentParameters; // +0x1660 (0x38 bytes)
        UINT m_uActiveAdapter;             // +0x1698
        HMONITOR m_hAdapterMonitor;         // +0x169C
        IDirect3DSwapChain9* m_pSwapChain;  // +0x16A0
        IDirect3DSurface9* m_pBackBufferSurface; // +0x16A4
        IDirect3DSurface9* m_pDepthStencilSurface; // +0x16A8
        bool m_bRequiresPowerOfTwoTextures; // +0x16AC
        bool m_bHardwareTnLEnabled;         // +0x16AD
        bool m_bStencilBufferAvailable;     // +0x16AE
        bool m_bEMBMUVLAvailable;           // +0x16AF
        int m_bUseMMX;                      // +0x16B0 (PC writes the low byte)
        int m_lReserved16B4;                // +0x16B4
        IDirect3DTexture9* m_pAlphaBlendTexture; // +0x16B8
        IDirect3DSurface9* m_pAlphaBlendSurface; // +0x16BC
        IDirect3DSurface9* m_pAntialiasSurface; // +0x16C0
        RE_ADD_PADDING(0x28);               // +0x16C4
        IDirect3DTexture9* m_pViewTextures[2]; // +0x16EC
        IDirect3DSurface9* m_pViewSurfaces[2]; // +0x16F4
        IDirect3DSurface9* m_pViewDepthStencilSurface; // +0x16FC
        int m_lViewBufferIndex;             // +0x1700
        IDirect3DTexture9* m_pBinkVideoTexture; // +0x1704
        int m_lVendorTextureStageLimit;     // +0x1708 (8 normally, 0 for SiS)
        RE_ADD_PADDING(4);                  // +0x170C
        int m_lReserved1710;                // +0x1710
        RE_ADD_PADDING(0x80);             // +0x1714
    };
    RE_VERIFY_SIZE(ZRenderWintelD3D, 0x1794); // Verified PC alloc
    RE_VERIFY_OFFSET(ZRenderWintelD3D, m_d3dCaps, 0x1530);             // Verified by ZRenderWintelD3D::Init
    RE_VERIFY_OFFSET(ZRenderWintelD3D, m_d3dPresentParameters, 0x1660); // Verified by ZRenderWintelD3D::Ctor
    RE_VERIFY_OFFSET(ZRenderWintelD3D, m_pSwapChain, 0x16A0);           // Verified by ZRenderWintelD3D::Ctor
    RE_VERIFY_OFFSET(ZRenderWintelD3D, m_pBackBufferSurface, 0x16A4);   // Verified by ZRenderWintelD3D::InitSwapChain
    RE_VERIFY_OFFSET(ZRenderWintelD3D, m_pAntialiasSurface, 0x16C0);    // Verified by ZRenderWintelD3D::Ctor
    RE_VERIFY_OFFSET(ZRenderWintelD3D, m_pViewTextures, 0x16EC);        // Verified by ZRenderWintelD3D::InitSwapChain
    RE_VERIFY_OFFSET(ZRenderWintelD3D, m_pBinkVideoTexture, 0x1704);    // Verified by ZRenderWintelD3D::Ctor
}
