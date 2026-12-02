#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/PostFilter/ZPostFilter.h>
#include <Glacier/Render/D3D9.h>


namespace Glacier
{
    class ZPostFilterWintelD3D : public ZPostFilter
    {
    public:
        // constants
        static constexpr int MAX_PALETTE_TEXTURES_NR = 12;

        // vtbl
        ~ZPostFilterWintelD3D() override;
        void Update(ZRenderViewBase* pView) override;
        void Init() override;
        void SetViewport(uint32_t x, uint32_t y, uint32_t w, uint32_t h) override;
        void FreeDeviceBuffers() override;
        void AllocateDeviceBuffers() override;
        uint32_t* GetRedPalette(uint32_t lIndex) override;
        uint32_t* GetGreenPalette(uint32_t lIndex) override;
        uint32_t* GetBluePalette(uint32_t lIndex) override;
        uint8_t* GetZBufferPalette() override;
        int UnlockRedPalette(uint32_t lIndex) override;
        int UnlockGreenPalette(uint32_t lIndex) override;
        int UnlockBluePalette(uint32_t lIndex) override;
        int UnlockZBufferPalette() override;
        int IsZPassEnable() override;
        void SetDepthBlurriness(float fBlurriness) override;
        void SetHeatShimmerSpeed(float fSpeed) override;
        void UpdateCurvePalettes() override;
        virtual void UpdateZPassEnable();

        // methods
        ZPostFilterWintelD3D();
        bool BeginPostFilter();
        void ApplyBloomFilter();
        void ApplyHeatShimmerFilter();
        void ApplyFinishFilter();
        void ApplyFeedbackFilter();
        void ApplyColorOffsetFilter();
        void ApplyNoiseFilter();
        void EndPostFilter();
        void PromoteTarget();
        void CopySourceToTarget();
        void RestoreFilterViewport();
        void ResetFilterTextureStages();
        IDirect3DTexture9* GetResolvedDepthTexture();
        void UpdateFinishSelectionPalette();
        void GenerateFinishSelection();
        void DrawFeedbackTexture(IDirect3DTexture9* pTexture);
        void ApplyColorCurve(IDirect3DTexture9* pSource, uint32_t palette, uint32_t width,
            uint32_t height, bool textureAlphaBlend = false);
        IDirect3DTexture9* BlurTexture(IDirect3DTexture9* pSource, float amount);
        void DrawBlurPass(int level, float amount, float weight, bool finalPass);
        IDirect3DTexture9* BlurRecursive(int level, float amount);
        void ApplyColorAndDepthFilter(IDirect3DTexture9*& pCurrent, IDirect3DTexture9*& pNext);

        // members
        IDirect3DSurface9* m_pSavedDepthTarget;
        uint32_t m_lSavedTargetFormat;
        uint32_t m_lSavedTargetType;
        uint32_t m_lSavedTargetUsage;
        uint32_t m_lSavedTargetPool;
        uint32_t m_lSavedTargetMultisampleType;
        uint32_t m_lSavedTargetMultisampleQuality;
        uint32_t m_lSavedTargetWidth;
        uint32_t m_lSavedTargetHeight;
        uint32_t m_iTargetBuffer;
        IDirect3DTexture9* m_pFilterTexture0;
        IDirect3DTexture9* m_pFilterTexture1;
        IDirect3DTexture9* m_pTargetTexture;
        IDirect3DTexture9* m_pSourceTexture;
        IDirect3DPixelShader9* m_pBloomAddShader;
        IDirect3DPixelShader9* m_pTextureAlphaBlendShader;
        IDirect3DTexture9* m_pHeatBumpTexture;
        IDirect3DTexture9* m_pBlurTextureEven;
        IDirect3DTexture9* m_pBlurTextureOdd;
        IDirect3DTexture9* m_pDepthColorTexture;
        IDirect3DTexture9* m_pBlurResultTexture;
        IDirect3DTexture9* m_pDepthLinearizationTexture;
        IDirect3DTexture9* m_pPaletteTexture[MAX_PALETTE_TEXTURES_NR];
        IDirect3DTexture9* m_pDepthCurveTexture;
        IDirect3DTexture9* m_pBlurSourceTexture;
        IDirect3DTexture9* m_pFinishSelectionPalette;
        IDirect3DTexture9* m_pFeedbackTexture;
        IDirect3DTexture9* m_pNoiseTexture;
        IDirect3DTexture9* m_pBloomSourceTexture;
        IDirect3DSurface9* m_pBloomSourceSurface;
        ZRender* m_pRender;
        IDirect3DVertexBuffer9* m_pNoisePositionBuffer;
        IDirect3DVertexBuffer9* m_pNoiseColorBuffer;
        IDirect3DIndexBuffer9* m_pNoiseIndexBuffer;
        IDirect3DVertexShader9* m_pNoiseVertexShader;
        IDirect3DPixelShader9* m_pBlurShader;
        IDirect3DPixelShader9* m_pDepthCurveSelectShader;
        IDirect3DPixelShader9* m_pDepthSelectShader;
        IDirect3DPixelShader9* m_pColorCurveShader;
        IDirect3DPixelShader9* m_pColorOffsetShader;
        IDirect3DPixelShader9* m_pFinishSelectionShader;
        IDirect3DPixelShader9* m_pSquaredColorMagnitudeShader;
        IDirect3DPixelShader9* m_pTextureAlphaColorCurveShader;
        IDirect3DPixelShader9* m_pNoiseShader;
        IDirect3DVertexDeclaration9* m_pNoiseVertexDeclaration;
        uint32_t m_bDepthEnabled;
        uint32_t m_bZBPassEnable;
        uint32_t m_bFeedbackUninitialized;
        uint32_t m_bHasBumpEnv;
        float m_fCachedHeatUScale;
        uint32_t m_lBlurWeightBias;
        uint32_t m_Viewport[4];
        float m_fCachedFinishSelect;
        float m_fCachedFinishBlend;
    };
    RE_VERIFY_SIZE(ZPostFilterWintelD3D, 0x1C8); // Verified PC ZRenderViewD3D::CreatePostFilter

    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pBlurTextureEven, 0xFC);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pBlurTextureOdd, 0x100);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pDepthColorTexture, 0x104);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pDepthCurveTexture, 0x140);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pBlurShader, 0x170);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pDepthCurveSelectShader, 0x174);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pDepthSelectShader, 0x178);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pColorCurveShader, 0x17C);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_lBlurWeightBias, 0x1AC);
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_pRender, 0x15C); // Verified by dtor
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_bDepthEnabled, 0x198); // Verified by ZPostFilterWintelD3D::UpdateZPassEnable
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_bZBPassEnable, 0x19C); // Verified by ZPostFilterWintelD3D::UpdateZPassEnable
    RE_VERIFY_OFFSET(ZPostFilterWintelD3D, m_bHasBumpEnv, 0x1A4); // Verified by ZPostFilterWintelD3D::UpdateZPassEnable
}