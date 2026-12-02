#include <Tests/EngineFixture.h>
#include <Glacier/Render/Cmd/ZCmdList.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Material/ZRenderMaterialSubClass.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRenderContext.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>
#include <cstring>

namespace Glacier
{
    // The production executor used by ZRenderDrawD3D::Update; no test-only dispatch copy.
    void ExecuteRenderCommandsD3D(ZRender* render, const ZCmdList& commands);
}

namespace
{
    using namespace Glacier;

    struct DrawSnapshot
    {
        IDirect3DSurface9* Target = nullptr;
        IDirect3DSurface9* Depth = nullptr;
        D3DVIEWPORT9 Viewport{};
        DWORD Stencil = 0, StencilFunc = 0, StencilRef = 0, StencilWriteMask = 0;
        DWORD ZWrite = 0, ZFunc = 0, ColorWrite = 0, Scissor = 0;
    };

    class LightPassRender final : public ZRenderWintelD3D
    {
    public:
        LightPassRender() : ZRenderWintelD3D(0, nullptr) {}
        float PixelAspectXY() override { return 1.0f; }
        void ShadowRenderCasters(unsigned int) override { ADD_FAILURE() << "0x0A must not dispatch caster setup"; }
        void ShadowRenderReceivers() override
        {
            EXPECT_EQ(m_pContext->m_lShadowId[2], 4u);
            EXPECT_EQ(m_bShadowMode, InitialShadowMode);
            Record(1);
            if (NativeDevice) ZRenderWintelD3D::ShadowRenderReceivers();
        }
        void ShadowRenderEnd() override
        {
            Record(3);
            if (NativeDevice) ZRenderWintelD3D::ShadowRenderEnd();
        }
        void Record(int event)
        {
            ASSERT_LT(EventCount, 4u);
            Events[EventCount++] = event;
        }
        void ObserveDraw(ZRenderContext* context)
        {
            EXPECT_EQ(context, m_pContext);
            EXPECT_EQ(context->m_pRender, this);
            EXPECT_EQ(context->m_lShadowId[2], 4u);
            EXPECT_EQ(m_bShadowMode, InitialShadowMode);
            ASSERT_LT(DrawCount, 2u);
            Record(2);
            auto& snapshot = Snapshots[DrawCount++];
            if (!NativeDevice) return;
            ASSERT_EQ(NativeDevice->GetRenderTarget(0, &snapshot.Target), S_OK);
            ASSERT_EQ(NativeDevice->GetDepthStencilSurface(&snapshot.Depth), S_OK);
            snapshot.Target->Release();
            snapshot.Depth->Release();
            EXPECT_EQ(NativeDevice->GetViewport(&snapshot.Viewport), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_STENCILENABLE, &snapshot.Stencil), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_STENCILFUNC, &snapshot.StencilFunc), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_STENCILREF, &snapshot.StencilRef), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_STENCILWRITEMASK, &snapshot.StencilWriteMask), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_ZWRITEENABLE, &snapshot.ZWrite), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_ZFUNC, &snapshot.ZFunc), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_COLORWRITEENABLE, &snapshot.ColorWrite), S_OK);
            EXPECT_EQ(NativeDevice->GetRenderState(D3DRS_SCISSORTESTENABLE, &snapshot.Scissor), S_OK);
        }
        bool InitialShadowMode = false;
        IDirect3DDevice9* NativeDevice = nullptr;
        unsigned int EventCount = 0, DrawCount = 0;
        int Events[4]{};
        DrawSnapshot Snapshots[2]{};
    };

    class ReceiverSubClass final : public ZRenderMaterialSubClass
    {
    public:
        explicit ReceiverSubClass(ZRenderContext* context)
            : ZRenderMaterialSubClass("light pass execution", nullptr, 0, 0, 0), Context(context) {}
        uint32_t Begin(uint32_t layer, const ZRenderContext* context) override
        {
            EXPECT_EQ(layer, 5u);
            EXPECT_EQ(context, Context);
            ++Begins;
            return 1;
        }
        void BeginPass(uint32_t pass, const ZRenderContext* context) override
        {
            EXPECT_EQ(pass, 0u);
            EXPECT_EQ(context, Context);
            ++Passes;
        }
        void EndPass() override { ++PassEnds; }
        void End() override { ++Ends; }
        void Draw(const ZRenderMaterialInstance*, ZRenderObjectInstance**, uint32_t, ZRenderContext*) override
        { ADD_FAILURE() << "material probe owns draw submission"; }
        ZRenderMaterialInstance* CreateMaterialInstance(const SRMaterialProperties*, uint32_t) override { return nullptr; }
        ZRenderObject* CreateRenderObject(const ZPrimHandle&, ZRenderMaterialInstance*) override { return nullptr; }
        ZRenderContext* Context;
        unsigned int Begins = 0, Passes = 0, PassEnds = 0, Ends = 0;
    };

    class ReceiverMaterial final : public ZRenderMaterialInstance
    {
    public:
        ReceiverMaterial(ReceiverSubClass* subClass, LightPassRender* render)
            : ZRenderMaterialInstance("receiver", subClass, nullptr, 0), Render(render) {}
        void Begin(ZRenderContext* context) override { EXPECT_EQ(context, Render->m_pContext); ++Begins; }
        void Draw(ZRenderObjectInstance** objects, uint32_t count, ZRenderContext* context) override
        {
            ASSERT_EQ(count, 1u);
            ASSERT_EQ(objects[0], ExpectedObject);
            Render->ObserveDraw(context);
        }
        void End() override { ++Ends; }
        ZRenderObject* CreateRenderObject(const ZPrimHandle&) override { return nullptr; }
        void FreeRenderObject(ZRenderObject*) override {}
        LightPassRender* Render;
        ZRenderObjectInstance* ExpectedObject = nullptr;
        unsigned int Begins = 0, Ends = 0;
    };

    class ReceiverObject final : public ZRenderObject
    {
    public:
        explicit ReceiverObject(ZRenderMaterialInstance* material) : ZRenderObject(ZPrimHandle{0}, material) {}
        ZRenderObjectInstance* CreateInstance(ZBaseGeom*) override { return nullptr; }
    };
    class ReceiverInstance final : public ZRenderObjectInstance
    {
    public:
        explicit ReceiverInstance(ZRenderObject* object) : ZRenderObjectInstance(object, nullptr) {}
        void Draw(ZRenderContext*) override { ADD_FAILURE() << "material probe owns draw submission"; }
    };

    class LightPassExecutionTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousShared = ZSharedResourcesD3D::g_pInstance;
            PreviousDevice = g_pd3dDevice;
            EngineFixture::SetUp();
            g_pd3dDevice = nullptr;
            ZSharedResourcesD3D::g_pInstance = nullptr;
            Render = ZUniMemory::New<LightPassRender>();
            PreviousContext = Render->m_pContext;
            Render->m_pContext = &Context;
            Render->m_bShadowMode = false;
            Context.m_lShadowId[2] = 99;
            Commands.m_Buffer = reinterpret_cast<char*>(Storage);
            Commands.m_pCurrent = Commands.m_Buffer;
            Commands.m_pBufferEnd = Commands.m_Buffer + sizeof(Storage);
        }
        void TearDown() override
        {
            if (Render) Render->m_pContext = PreviousContext;
            ZUniMemory::Delete(Render);
            ZUniMemory::Delete(ZSharedResourcesD3D::g_pInstance);
            ZSharedResourcesD3D::g_pInstance = PreviousShared;
            EngineFixture::TearDown();
            g_pd3dDevice = PreviousDevice;
        }
        ZCmdList::ZCmd* Add(ZCmdList::CMD type)
        {
            auto* command = Commands.Current();
            *command = {};
            command->m_lType = type;
            command->m_pCmdList = &Commands;
            Commands.NextCommand();
            return command;
        }
        void ExecuteReceiverSequence(bool includeIgnoredEnd = false)
        {
            ReceiverSubClass subClass(&Context);
            ReceiverMaterial material(&subClass, Render);
            ReceiverObject object(&material);
            ReceiverInstance instance(&object);
            material.ExpectedObject = &instance;
            Add(ZCmdList::CMD_SHADOW_CASTERS_START_2);
            if (includeIgnoredEnd) Add(ZCmdList::CMD_SHADOW_END);
            auto* draw = Add(ZCmdList::CMD_OBJECT_DRAW);
            draw->m_lLayer = 5;
            draw->AddObject(&instance);
            Add(ZCmdList::CMD_SHADOW_RECEIVERS_START);
            draw = Add(ZCmdList::CMD_OBJECT_DRAW);
            draw->m_lLayer = 5;
            draw->AddObject(&instance);
            ExecuteRenderCommandsD3D(Render, Commands);
            ASSERT_EQ(Render->EventCount, 4u);
            EXPECT_EQ(Render->Events[0], 1); // receiver setup before material draw
            EXPECT_EQ(Render->Events[1], 2);
            EXPECT_EQ(Render->Events[2], 3); // teardown before the following draw
            EXPECT_EQ(Render->Events[3], 2);
            EXPECT_EQ(Render->DrawCount, 2u);
            EXPECT_EQ(subClass.Begins, 2u);
            EXPECT_EQ(subClass.Passes, 2u);
            EXPECT_EQ(subClass.PassEnds, 2u);
            EXPECT_EQ(subClass.Ends, 2u);
            EXPECT_EQ(material.Begins, 2u);
            EXPECT_EQ(material.Ends, 2u);
            EXPECT_EQ(Render->m_bShadowMode, Render->InitialShadowMode);
        }
        ZSharedResourcesD3D* PreviousShared = nullptr;
        ZDirect3DDevice* PreviousDevice = nullptr;
        ZRenderContext* PreviousContext = nullptr;
        LightPassRender* Render = nullptr;
        ZRenderContext Context{};
        ZCmdList Commands{};
        uint32_t Storage[256]{};
    };

    TEST_F(LightPassExecutionTest, DispatchesReceiverThenEndAroundActualObjectCommands)
    {
        ExecuteReceiverSequence();
    }

    TEST_F(LightPassExecutionTest, DoesNotLatchOrClearExistingRenderShadowMode)
    {
        Render->InitialShadowMode = true;
        Render->m_bShadowMode = true;
        ExecuteReceiverSequence();
    }

    TEST_F(LightPassExecutionTest, Command0CRemainsIgnored)
    {
        ExecuteReceiverSequence(true);
    }

    template <typename T> void ReleaseCom(T*& pointer)
    {
        if (pointer) pointer->Release();
        pointer = nullptr;
    }

    // NULLREF does not provide depth textures. Only the texture-to-surface contract is
    // adapted: Wintel still binds/queries a distinct real native depth surface on the device.
    class SurfaceBackedDepthTexture final : public IDirect3DTexture9
    {
    public:
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) noexcept override { return Unexpected(); }
        ULONG STDMETHODCALLTYPE AddRef() noexcept override { return ++References; }
        ULONG STDMETHODCALLTYPE Release() noexcept override { EXPECT_GT(References, 0u); return --References; }
        HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9**) noexcept override { return Unexpected(); }
        HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void*, DWORD, DWORD) noexcept override { return Unexpected(); }
        HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void*, DWORD*) noexcept override { return Unexpected(); }
        HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) noexcept override { return Unexpected(); }
        DWORD STDMETHODCALLTYPE SetPriority(DWORD) noexcept override { Unexpected(); return 0; }
        DWORD STDMETHODCALLTYPE GetPriority() noexcept override { Unexpected(); return 0; }
        void STDMETHODCALLTYPE PreLoad() noexcept override { Unexpected(); }
        D3DRESOURCETYPE STDMETHODCALLTYPE GetType() noexcept override { Unexpected(); return D3DRTYPE_TEXTURE; }
        DWORD STDMETHODCALLTYPE SetLOD(DWORD) noexcept override { Unexpected(); return 0; }
        DWORD STDMETHODCALLTYPE GetLOD() noexcept override { Unexpected(); return 0; }
        DWORD STDMETHODCALLTYPE GetLevelCount() noexcept override { Unexpected(); return 0; }
        HRESULT STDMETHODCALLTYPE SetAutoGenFilterType(D3DTEXTUREFILTERTYPE) noexcept override { return Unexpected(); }
        D3DTEXTUREFILTERTYPE STDMETHODCALLTYPE GetAutoGenFilterType() noexcept override { Unexpected(); return D3DTEXF_NONE; }
        void STDMETHODCALLTYPE GenerateMipSubLevels() noexcept override { Unexpected(); }
        HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT, D3DSURFACE_DESC*) noexcept override { return Unexpected(); }
        HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT level, IDirect3DSurface9** surface) noexcept override
        {
            EXPECT_EQ(level, 0u);
            if (level || !surface || !Surface) return D3DERR_INVALIDCALL;
            ++SurfaceQueries;
            Surface->AddRef();
            *surface = Surface;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE LockRect(UINT, D3DLOCKED_RECT*, const RECT*, DWORD) noexcept override { return Unexpected(); }
        HRESULT STDMETHODCALLTYPE UnlockRect(UINT) noexcept override { return Unexpected(); }
        HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT*) noexcept override { return Unexpected(); }
        static HRESULT Unexpected()
        {
            ADD_FAILURE() << "unexpected depth-texture adapter method; only GetSurfaceLevel is under test";
            return E_NOTIMPL;
        }
        IDirect3DSurface9* Surface = nullptr; // borrowed from the fixture
        ULONG References = 1;
        unsigned int SurfaceQueries = 0;
    };

    class NativeLightPassExecutionTest : public LightPassExecutionTest,
        public testing::WithParamInterface<ZSharedResourcesD3D::SHADOWMODE>
    {
    protected:
        void SetUp() override
        {
            LightPassExecutionTest::SetUp();
            PreviousShadowDepth = g_pShadowMapDepthBuffers;
            PreviousDepthUserData = g_texShadowDepth.m_pUserData;
            memcpy(&PreviousDepthSlot, g_texShadowDepth.m_usSize, sizeof(PreviousDepthSlot));
            PreviousViewportInited = g_bD3DViewportInited;
            PreviousViewport = g_sD3DViewport;
            PreviousTextureUnits = g_dwTextureUnits;
            PreviousShowVolumes = g_lShowShadowVolumes;
            for (unsigned int i = 0; i < 4; ++i)
            {
                memcpy(&PreviousSlots[i], g_texShadowMapColor[i].m_usSize, sizeof(PreviousSlots[i]));
                PreviousUserData[i] = g_texShadowMapColor[i].m_pUserData;
            }
            Window = CreateWindowExA(0, "STATIC", "LightPassExecution", WS_POPUP,
                0, 0, 64, 64, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
            ASSERT_NE(Window, nullptr);
            Interface = Direct3DCreate9(D3D_SDK_VERSION);
            ASSERT_NE(Interface, nullptr);
            D3DPRESENT_PARAMETERS present{};
            present.Windowed = TRUE;
            present.SwapEffect = D3DSWAPEFFECT_DISCARD;
            present.hDeviceWindow = Window;
            present.BackBufferWidth = present.BackBufferHeight = 64;
            present.BackBufferFormat = D3DFMT_A8R8G8B8;
            present.EnableAutoDepthStencil = TRUE;
            present.AutoDepthStencilFormat = D3DFMT_D24S8;
            ASSERT_EQ(Interface->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, Window,
                D3DCREATE_SOFTWARE_VERTEXPROCESSING, &present, &Device), S_OK);
            Wrapper = ZUniMemory::New<ZDirect3DDevice>(Device);
            g_pd3dDevice = Wrapper;
            Wrapper->SynchronizeStateCaches();
            for (unsigned int i = 0; i < StateCount; ++i)
                ASSERT_EQ(Device->GetRenderState(States[i], &PreviousStates[i]), S_OK);
            SavedStates = true;
            // NULLREF may create successfully without implicit backbuffer/depth surfaces.
            // Own explicit main surfaces so restoration checks never depend on swap-chain defaults.
            ASSERT_EQ(Device->CreateRenderTarget(64, 64, D3DFMT_A8R8G8B8,
                D3DMULTISAMPLE_NONE, 0, FALSE, &MainTarget, nullptr), S_OK);
            ASSERT_EQ(Device->CreateDepthStencilSurface(64, 64, D3DFMT_D24S8,
                D3DMULTISAMPLE_NONE, 0, TRUE, &MainDepth, nullptr), S_OK);
            ASSERT_EQ(Device->SetRenderTarget(0, MainTarget), S_OK);
            ASSERT_EQ(Device->SetDepthStencilSurface(MainDepth), S_OK);
            Render->m_pBackBufferSurface = MainTarget;
            Render->m_pDepthStencilSurface = MainDepth;
            Render->m_d3dCaps = {};
            Render->NativeDevice = Device;
            ZSharedResourcesD3D::g_pInstance->m_eShadowMode = GetParam();
            ZSharedResourcesD3D::g_pInstance->m_iShaderResolution = 32;
            g_dwTextureUnits = 0;
            g_lShowShadowVolumes = false;
            g_bD3DViewportInited = false;
            MainViewport = {3, 4, 48, 44, 0.0f, 1.0f};
            ASSERT_EQ(Wrapper->SetViewport(&MainViewport), S_OK);
            ASSERT_EQ(Wrapper->SetRenderState(D3DRS_ZWRITEENABLE, TRUE), S_OK);
            ASSERT_EQ(Wrapper->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE), S_OK);
            if (GetParam() == ZSharedResourcesD3D::SHADOWMODE_STENCIL) return;
            for (unsigned int i = 0; i < 5; ++i)
                ASSERT_EQ(Device->CreateTexture(32, 32, 1, D3DUSAGE_RENDERTARGET,
                    D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &Textures[i], nullptr), S_OK);
            for (unsigned int i = 0; i < 4; ++i)
            {
                memcpy(g_texShadowMapColor[i].m_usSize, &Textures[i], sizeof(IDirect3DTexture9*));
                g_texShadowMapColor[i].m_pUserData = Textures[4]; // valid, distinct decoy
            }
            ASSERT_EQ(Device->CreateDepthStencilSurface(32, 32, D3DFMT_D24S8,
                D3DMULTISAMPLE_NONE, 0, TRUE, &ShadowDepth, nullptr), S_OK);
            g_pShadowMapDepthBuffers = ShadowDepth;
            if (GetParam() == ZSharedResourcesD3D::SHADOWMODE_DEPTH)
            {
                ASSERT_EQ(Device->CreateDepthStencilSurface(32, 32, D3DFMT_D16,
                    D3DMULTISAMPLE_NONE, 0, TRUE, &DepthTextureSurface, nullptr), S_OK);
                DepthTextureAdapter.Surface = DepthTextureSurface;
                DepthTexture = &DepthTextureAdapter;
                g_texShadowDepth.m_pUserData = DepthTexture;
                memcpy(g_texShadowDepth.m_usSize, &Textures[4], sizeof(IDirect3DTexture9*));
                g_sD3DViewport = MainViewport;
            }
        }
        void TearDown() override
        {
            if (Wrapper && SavedStates)
                for (unsigned int i = 0; i < StateCount; ++i)
                    EXPECT_EQ(Wrapper->SetRenderState(States[i], PreviousStates[i]), S_OK);
            if (Device && MainTarget && MainDepth)
            {
                EXPECT_EQ(Device->SetRenderTarget(0, MainTarget), S_OK);
                EXPECT_EQ(Device->SetDepthStencilSurface(MainDepth), S_OK);
            }
            for (unsigned int i = 0; i < 4; ++i)
            {
                memcpy(g_texShadowMapColor[i].m_usSize, &PreviousSlots[i], sizeof(PreviousSlots[i]));
                g_texShadowMapColor[i].m_pUserData = PreviousUserData[i];
            }
            memcpy(g_texShadowDepth.m_usSize, &PreviousDepthSlot, sizeof(PreviousDepthSlot));
            g_texShadowDepth.m_pUserData = PreviousDepthUserData;
            g_pShadowMapDepthBuffers = PreviousShadowDepth;
            g_bD3DViewportInited = PreviousViewportInited;
            g_sD3DViewport = PreviousViewport;
            g_dwTextureUnits = PreviousTextureUnits;
            g_lShowShadowVolumes = PreviousShowVolumes;
            if (Render)
            {
                Render->m_pBackBufferSurface = nullptr;
                Render->m_pDepthStencilSurface = nullptr;
                Render->NativeDevice = nullptr;
            }
            ReleaseCom(MainTarget);
            ReleaseCom(MainDepth);
            ReleaseCom(ShadowDepth);
            ReleaseCom(DepthTexture);
            ReleaseCom(DepthTextureSurface);
            for (auto*& texture : Textures) ReleaseCom(texture);
            g_pd3dDevice = nullptr;
            ZUniMemory::Delete(Wrapper);
            ReleaseCom(Device);
            ReleaseCom(Interface);
            if (Window) DestroyWindow(Window);
            LightPassExecutionTest::TearDown();
        }
        void ExpectTarget(IDirect3DSurface9* expected)
        {
            IDirect3DSurface9* target = nullptr;
            ASSERT_EQ(Device->GetRenderTarget(0, &target), S_OK);
            EXPECT_EQ(target, expected);
            ReleaseCom(target);
        }
        void ExpectMainViewport(const D3DVIEWPORT9& viewport)
        {
            EXPECT_EQ(viewport.X, MainViewport.X);
            EXPECT_EQ(viewport.Y, MainViewport.Y);
            EXPECT_EQ(viewport.Width, MainViewport.Width);
            EXPECT_EQ(viewport.Height, MainViewport.Height);
            EXPECT_FLOAT_EQ(viewport.MinZ, MainViewport.MinZ);
            EXPECT_FLOAT_EQ(viewport.MaxZ, MainViewport.MaxZ);
        }
        static constexpr D3DRENDERSTATETYPE States[] = {
            D3DRS_ALPHABLENDENABLE, D3DRS_COLORWRITEENABLE, D3DRS_ZWRITEENABLE,
            D3DRS_ZFUNC, D3DRS_CULLMODE, D3DRS_STENCILENABLE, D3DRS_STENCILFUNC,
            D3DRS_STENCILREF, D3DRS_STENCILWRITEMASK, D3DRS_STENCILMASK,
            D3DRS_STENCILPASS, D3DRS_STENCILFAIL, D3DRS_STENCILZFAIL, D3DRS_SCISSORTESTENABLE};
        static constexpr unsigned int StateCount = sizeof(States) / sizeof(States[0]);
        DWORD PreviousStates[StateCount]{};
        bool SavedStates = false;
        HWND Window = nullptr;
        IDirect3D9* Interface = nullptr;
        IDirect3DDevice9* Device = nullptr;
        ZDirect3DDevice* Wrapper = nullptr;
        IDirect3DSurface9* MainTarget = nullptr;
        IDirect3DSurface9* MainDepth = nullptr;
        IDirect3DSurface9* ShadowDepth = nullptr;
        IDirect3DTexture9* Textures[5]{};
        IDirect3DTexture9* DepthTexture = nullptr;
        IDirect3DSurface9* DepthTextureSurface = nullptr;
        SurfaceBackedDepthTexture DepthTextureAdapter;
        D3DVIEWPORT9 MainViewport{}, PreviousViewport{};
        IDirect3DSurface9* PreviousShadowDepth = nullptr;
        void* PreviousDepthUserData = nullptr;
        uint32_t PreviousSlots[4]{}, PreviousDepthSlot = 0;
        void* PreviousUserData[4]{};
        uint32_t PreviousTextureUnits = 0;
        bool PreviousViewportInited = false, PreviousShowVolumes = false;
    };

    TEST_P(NativeLightPassExecutionTest, RestoresReceiverTargetAndEndsBeforeFollowingDraw)
    {
        const auto mode = GetParam();
        // Call the real caster setup, but never replace the receiver/end command dispatch.
        if (mode == ZSharedResourcesD3D::SHADOWMODE_STENCIL)
        {
            EXPECT_EQ(Render->ShadowRenderCasterStart(0, 0, false), 4u);
            Render->ZRenderWintelD3D::ShadowRenderCasters(0);
        }
        else
        {
            // Exercise every first-word color slot, each with valid but different user data.
            for (unsigned int pass = 0; pass < 4; ++pass)
            {
                ASSERT_EQ(Render->ShadowRenderCasterStart(0, pass, mode == ZSharedResourcesD3D::SHADOWMODE_COLOR), pass);
                IDirect3DSurface9* expected = nullptr;
                ASSERT_EQ(Textures[mode == ZSharedResourcesD3D::SHADOWMODE_COLOR ? pass : 0]->GetSurfaceLevel(0, &expected), S_OK);
                ExpectTarget(expected);
                ReleaseCom(expected);
                IDirect3DSurface9* depth = nullptr;
                ASSERT_EQ(Device->GetDepthStencilSurface(&depth), S_OK);
                if (mode == ZSharedResourcesD3D::SHADOWMODE_COLOR)
                {
                    EXPECT_EQ(depth, ShadowDepth);
                }
                else
                {
                    EXPECT_EQ(depth, DepthTextureSurface);
                    EXPECT_NE(depth, ShadowDepth);
                }
                ReleaseCom(depth);
            }
        }
        ExecuteReceiverSequence();
        const auto& receiver = Render->Snapshots[0];
        const auto& after = Render->Snapshots[1];
        EXPECT_EQ(receiver.Target, MainTarget);
        EXPECT_EQ(receiver.Depth, MainDepth);
        EXPECT_EQ(after.Target, MainTarget);
        EXPECT_EQ(after.Depth, MainDepth);
        ExpectMainViewport(receiver.Viewport);
        ExpectMainViewport(after.Viewport);
        if (mode == ZSharedResourcesD3D::SHADOWMODE_STENCIL)
        {
            EXPECT_EQ(receiver.Stencil, TRUE);
            EXPECT_EQ(receiver.StencilFunc, static_cast<DWORD>(D3DCMP_EQUAL));
            EXPECT_EQ(receiver.StencilRef, 128u);
            EXPECT_EQ(receiver.StencilWriteMask, 0u);
            EXPECT_EQ(receiver.ZWrite, FALSE);
            EXPECT_EQ(receiver.ZFunc, static_cast<DWORD>(D3DCMP_LESSEQUAL));
            EXPECT_EQ(receiver.ColorWrite, 15u);
            EXPECT_EQ(after.Stencil, FALSE);
            EXPECT_EQ(after.ZWrite, TRUE);
        }
        else
        {
            EXPECT_EQ(receiver.Scissor, FALSE);
            EXPECT_EQ(after.Scissor, FALSE);
            EXPECT_EQ(g_texShadowDepth.m_pUserData, mode == ZSharedResourcesD3D::SHADOWMODE_DEPTH
                ? DepthTexture : PreviousDepthUserData);
            if (mode == ZSharedResourcesD3D::SHADOWMODE_DEPTH)
            {
                EXPECT_EQ(DepthTextureAdapter.SurfaceQueries, 4u);
                EXPECT_EQ(DepthTextureAdapter.References, 1u);
            }
            if (mode == ZSharedResourcesD3D::SHADOWMODE_COLOR) EXPECT_FALSE(g_bD3DViewportInited);
            for (unsigned int pass = 0; pass < 4; ++pass)
                EXPECT_EQ(g_texShadowMapColor[pass].m_pUserData, Textures[4]);
        }
    }

    INSTANTIATE_TEST_SUITE_P(ShadowModes, NativeLightPassExecutionTest, testing::Values(
        ZSharedResourcesD3D::SHADOWMODE_STENCIL,
        ZSharedResourcesD3D::SHADOWMODE_COLOR,
        ZSharedResourcesD3D::SHADOWMODE_DEPTH));
}
