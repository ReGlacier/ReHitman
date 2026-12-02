#include <Tests/EngineFixture.h>

#include <Glacier/LoaderSequence/ZLoader_Sequence_Player.h>
#include <Glacier/LoaderSequence/ZLoader_Sequence_Wintel_D3D.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Filesystem/ZSysFileWintel.h>

#include <cmath>


namespace
{
    using namespace Glacier;

    class LoaderRender final : public ZRender
    {
    public:
        LoaderRender() : ZRender(0, nullptr) {}
        void Flip() override { ++Flips; }
        void DrawMouse(int) override {}
        int GetSizeX() override { return 1280; }
        int GetSizeY() override { return 800; }
        void ProgressBar(float percent, unsigned int color1, unsigned int color2) override
        {
            ++Bars;
            Percent = percent;
            Color1 = color1;
            Color2 = color2;
        }

        int Flips = 0;
        int Bars = 0;
        float Percent = 0.0f;
        unsigned int Color1 = 0;
        unsigned int Color2 = 0;
    };

    // The actual SDK interface, with only the VB locking used by InitGeometry
    // implemented. No D3D device or GPU is created by these tests.
    class LoaderVertexBuffer final : public IDirect3DVertexBuffer9
    {
    public:
        struct Vertex
        {
            float X, Y, Z, W;
            DWORD Color;
            float U, V;
        };
        static_assert(sizeof(Vertex) == 0x1C);

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) noexcept override { return E_NOINTERFACE; }
        ULONG STDMETHODCALLTYPE AddRef() noexcept override { return 1; }
        ULONG STDMETHODCALLTYPE Release() noexcept override { return 1; }
        HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice9**) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, const void*, DWORD, DWORD) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, void*, DWORD*) noexcept override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID) noexcept override { return E_NOTIMPL; }
        DWORD STDMETHODCALLTYPE SetPriority(DWORD) noexcept override { return 0; }
        DWORD STDMETHODCALLTYPE GetPriority() noexcept override { return 0; }
        void STDMETHODCALLTYPE PreLoad() noexcept override {}
        D3DRESOURCETYPE STDMETHODCALLTYPE GetType() noexcept override { return D3DRTYPE_VERTEXBUFFER; }
        HRESULT STDMETHODCALLTYPE Lock(UINT offset, UINT size, void** data, DWORD flags) noexcept override
        {
            EXPECT_EQ(offset, 0u);
            EXPECT_EQ(size, 0u);
            EXPECT_EQ(flags, 0u);
            ++Locks;
            if (FAILED(LockResult))
                return LockResult;
            *data = Vertices;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE Unlock() noexcept override { ++Unlocks; return S_OK; }
        HRESULT STDMETHODCALLTYPE GetDesc(D3DVERTEXBUFFER_DESC*) noexcept override { return E_NOTIMPL; }

        Vertex Vertices[4]{};
        HRESULT LockResult = S_OK;
        int Locks = 0;
        int Unlocks = 0;
    };

    class LoaderSequenceTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            Tests::EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            PreviousPlayer = ZLoader_Sequence_Player::m_pLoader_Sequence_Player;
            PreviousRenderEnabled = ZLoader_Sequence_Wintel_D3D::m_bRender_Enabled;
            PreviousEnableRender = ZLoader_Sequence_Wintel_D3D::m_bEnable_Render;
            PreviousDisableRender = ZLoader_Sequence_Wintel_D3D::m_bDisable_Render;
            PreviousStop = ZLoader_Sequence_Wintel_D3D::m_bStopIt;
            PreviousEvent = ZLoader_Sequence_Wintel_D3D::m_hLoadPictureVBEvent;
            Render = ZUniMemory::New<LoaderRender>();
            Player = ZUniMemory::New<ZLoader_Sequence_Wintel_D3D>();
            ZLoader_Sequence_Player::m_pLoader_Sequence_Player = Player;
        }

        void TearDown() override
        {
            // Geometry tests lend stack-owned records to the real player.
            Player->m_aObjects = nullptr;
            Player->m_iTotalObjects = 0;
            ZLoader_Sequence_Player::m_pLoader_Sequence_Player = PreviousPlayer;
            ZUniMemory::Delete(Player);
            ZUniMemory::Delete(Render);
            ZLoader_Sequence_Wintel_D3D::m_bRender_Enabled = PreviousRenderEnabled;
            ZLoader_Sequence_Wintel_D3D::m_bEnable_Render = PreviousEnableRender;
            ZLoader_Sequence_Wintel_D3D::m_bDisable_Render = PreviousDisableRender;
            ZLoader_Sequence_Wintel_D3D::m_bStopIt = PreviousStop;
            ZLoader_Sequence_Wintel_D3D::m_hLoadPictureVBEvent = PreviousEvent;
            Tests::EngineFixture::TearDown();
        }

        void LoadScript()
        {
            constexpr char script[] =
                "<Loader_Sequence_Script>"
                "<Screen Screen_Size=\"640,400\" Full_Progress_Time=\"10\"/>"
                "<Key_Frame Time=\"0\"><Picture_Settings Picture=\"loader\" Position=\"0,0\"/></Key_Frame>"
                "<Key_Frame Time=\"2\"><Picture_Settings Picture=\"loader\" Position=\"100,40\"/></Key_Frame>"
                "</Loader_Sequence_Script>";
            Player->pReader = ZUniMemory::New<ZLoader_Sequence_Script>();
            Player->pReader->Load_Script(script, sizeof(script));
        }

        void AttachGeometry()
        {
            Sprite.m_usSize[0] = 64;
            Sprite.m_usSize[1] = 32;
            Sprite.m_iCustomParamX = 10;
            Sprite.m_iCustomParamY = 20;
            Sprite.pVertexBuffer = &Buffer;
            Object.pSubObjectsArray = &Sprite;
            Object.iSubObjectCount = 1;
            Player->m_aObjects = &Object;
            Player->m_iTotalObjects = 1;
        }

        LoaderRender* Render = nullptr;
        ZLoader_Sequence_Wintel_D3D* Player = nullptr;
        LoaderVertexBuffer Buffer;
        ZGeometrySubObject Sprite{};
        ZGeometryObjectHeader Object{};
        ZLoader_Sequence_Player_Base* PreviousPlayer = nullptr;
        bool PreviousRenderEnabled = false;
        bool PreviousEnableRender = false;
        bool PreviousDisableRender = false;
        bool PreviousStop = false;
        void* PreviousEvent = nullptr;
    };

    TEST(LoaderSequence, NativePlatformFactoryIsRegistered)
    {
        EXPECT_EQ(ZLoader_Sequence_Player::m_pCreate_Func, &ZLoader_Sequence_Wintel_D3D::Produce);
    }

    TEST_F(LoaderSequenceTest, NoScriptDispatchesNativeProgressBarWithPCColors)
    {
        ZLoader_Sequence_Player::Set_Progress(-1.0f);
        ZLoader_Sequence_Player::Set_Progress(0.0f);
        EXPECT_EQ(Render->Bars, 0);

        ZLoader_Sequence_Player::Set_Progress(0.4f);
        ASSERT_EQ(Render->Bars, 1);
        EXPECT_FLOAT_EQ(Render->Percent, 0.4f);
        EXPECT_EQ(Render->Color1, 0xFF7F0000u);
        EXPECT_EQ(Render->Color2, 0xFF7F0000u);

        ZLoader_Sequence_Player::Set_Progress(2.0f);
        EXPECT_EQ(Render->Bars, 2);
        EXPECT_FLOAT_EQ(Render->Percent, 1.0f);
    }

    TEST_F(LoaderSequenceTest, EngineLoadPercentReachesNativeFallback)
    {
        EngineData().InitAllocSequencePercent(nullptr, false);
        EngineData().SetAllocSequencePercent(AS_ZIPLOAD, nullptr, 1.0f);
        ASSERT_EQ(Render->Bars, 1);
        EXPECT_FLOAT_EQ(Render->Percent, 0.1f);
    }

    TEST_F(LoaderSequenceTest, ScriptProgressDoesNotDrawFallbackBar)
    {
        LoadScript();
        ZLoader_Sequence_Player::Set_Progress(0.75f);
        EXPECT_FLOAT_EQ(Player->pReader->m_fProgress, 0.75f);
        ZLoader_Sequence_Player::Set_Progress(2.0f);
        EXPECT_FLOAT_EQ(Player->pReader->m_fProgress, 1.0f);
        EXPECT_EQ(Render->Bars, 0);
    }

    class LoaderSequenceFiles final : public ZSysFileWintel
    {
    public:
        bool Exists(const char* name, bool noBig) override
        {
            EXPECT_FALSE(noBig);
            ++Probes;
            LastName = name;
            return false; // Stop before opening any real loader assets.
        }

        int Probes = 0;
        MYSTR LastName;
    };

    struct LoaderSceneCase
    {
        const char* DefaultScene;
        const char* EngineScene;
        bool LoadsSequence;
    };

    class LoaderSequenceSceneTest : public LoaderSequenceTest,
        public testing::WithParamInterface<LoaderSceneCase>
    {
    protected:
        void SetUp() override
        {
            PreviousDevice = g_pd3dDevice;
            PreviousFiles = g_pSysFile;
            LoaderSequenceTest::SetUp();
            Window = CreateWindowExA(0, "STATIC", "LoaderSequence", WS_POPUP,
                0, 0, 64, 64, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
            ASSERT_NE(Window, nullptr);
            D3D = Direct3DCreate9(D3D_SDK_VERSION);
            ASSERT_NE(D3D, nullptr);
            D3DPRESENT_PARAMETERS present{};
            present.Windowed = TRUE;
            present.SwapEffect = D3DSWAPEFFECT_DISCARD;
            present.hDeviceWindow = Window;
            present.BackBufferWidth = present.BackBufferHeight = 64;
            present.BackBufferFormat = D3DFMT_A8R8G8B8;
            const HRESULT result = D3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF,
                Window, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &present, &Device);
            if (FAILED(result))
                GTEST_SKIP() << "D3D9 NULLREF unavailable: " << static_cast<unsigned long>(result);
            Wrapper = ZUniMemory::New<ZDirect3DDevice>(Device);
            g_pd3dDevice = Wrapper;
            Files = ZUniMemory::New<LoaderSequenceFiles>();
            SysInterface().WindowFirst = Render;
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Files);
            g_pSysFile = PreviousFiles;
            ZUniMemory::Delete(Wrapper);
            if (Device) Device->Release();
            if (D3D) D3D->Release();
            if (Window) DestroyWindow(Window);
            LoaderSequenceTest::TearDown();
            g_pd3dDevice = PreviousDevice;
        }

        HWND Window = nullptr;
        IDirect3D9* D3D = nullptr;
        IDirect3DDevice9* Device = nullptr;
        ZDirect3DDevice* Wrapper = nullptr;
        ZDirect3DDevice* PreviousDevice = nullptr;
        LoaderSequenceFiles* Files = nullptr;
        ZSysFile* PreviousFiles = nullptr;
    };

    TEST_P(LoaderSequenceSceneTest, StartUsesPCDefaultSceneSubstringGate)
    {
        const auto& scene = GetParam();
        SCOPED_TRACE(scene.DefaultScene);
        SysInterface().m_sDefaultScene = scene.DefaultScene;
        EngineData().m_FileName = scene.EngineScene;
        ZLoader_Sequence_Wintel_D3D::m_bDisable_Render = true;
        ZLoader_Sequence_Wintel_D3D::m_bEnable_Render = true;
        ZLoader_Sequence_Wintel_D3D::m_bRender_Enabled = false;
        ZLoader_Sequence_Wintel_D3D::m_bStopIt = true;

        Player->Start();

        EXPECT_EQ(Files->Probes, scene.LoadsSequence ? 2 : 0);
        if (scene.LoadsSequence)
            EXPECT_STREQ(Files->LastName, "Scenes\\M01\\Loader_Sequence.ZIP");
        EXPECT_EQ(Render->Flips, 2); // PC clears/flips even when the sequence is skipped.
        EXPECT_FALSE(ZLoader_Sequence_Wintel_D3D::m_bDisable_Render);
        EXPECT_FALSE(ZLoader_Sequence_Wintel_D3D::m_bEnable_Render);
        EXPECT_TRUE(ZLoader_Sequence_Wintel_D3D::m_bRender_Enabled);
        EXPECT_FALSE(ZLoader_Sequence_Wintel_D3D::m_bStopIt);
        EXPECT_EQ(Player->pReader, nullptr);
        EXPECT_EQ(Player->m_hThread, nullptr);

        // Skipping the scripted sequence does not suppress PC's fallback bar.
        ZLoader_Sequence_Player::Set_Progress(0.5f);
        EXPECT_EQ(Render->Bars, 1);
        EXPECT_FLOAT_EQ(Render->Percent, 0.5f);
    }

    INSTANTIATE_TEST_SUITE_P(PCSceneGate, LoaderSequenceSceneTest, testing::Values(
        LoaderSceneCase{"Scenes\\M01\\M01_intro.ZIP", "Scenes\\M01\\M01_intro.ZIP", false},
        LoaderSceneCase{"Scenes\\M01\\M01_prelevel.ZIP", "Scenes\\M01\\M01_prelevel.ZIP", false},
        LoaderSceneCase{"Scenes\\M01\\M01_premission.ZIP", "Scenes\\M01\\M01_premission.ZIP", false},
        LoaderSceneCase{"Scenes\\M01\\M01_main.ZIP", "Scenes\\M01\\M01_main.ZIP", true},
        LoaderSceneCase{"Scenes\\M01\\M01_MAIN.zip", "Scenes\\M01\\M01_MAIN.zip", true},
        LoaderSceneCase{"Scenes\\M01\\M01_mAiN.GMS", "Scenes\\M01\\M01_mAiN.GMS", true},
        LoaderSceneCase{"main", "Scenes\\M01\\M01_main.ZIP", true},
        // PC searches the entire default scene, not a filename suffix or GetSceneName().
        LoaderSceneCase{"Scenes\\MainMenu\\intro.ZIP", "Scenes\\M01\\M01_intro.ZIP", true},
        LoaderSceneCase{"Scenes\\M01\\M01_intro.ZIP", "Scenes\\M01\\M01_main.ZIP", false},
        LoaderSceneCase{"Scenes\\M01\\M01_main.ZIP", "Scenes\\M01\\M01_intro.ZIP", true}));

    TEST_F(LoaderSequenceTest, OriginPictureUsesDesignResolutionInsteadOfDividingByZeroPosition)
    {
        LoadScript();
        AttachGeometry();
        Player->m_fCurrentTime = 0.0f;
        Player->InitGeometry(0, 0);

        ASSERT_EQ(Buffer.Locks, 1);
        ASSERT_EQ(Buffer.Unlocks, 1);
        for (const auto& vertex : Buffer.Vertices)
        {
            EXPECT_TRUE(std::isfinite(vertex.X));
            EXPECT_TRUE(std::isfinite(vertex.Y));
            EXPECT_FLOAT_EQ(vertex.Z, 0.0f);
            EXPECT_FLOAT_EQ(vertex.W, 1.0f);
            EXPECT_EQ(vertex.Color, 0xFFFFFFFFu);
        }
        EXPECT_FLOAT_EQ(Buffer.Vertices[0].X, 20.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[0].Y, 40.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[1].X, 20.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[1].Y, 104.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[2].X, 148.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[2].Y, 40.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[3].X, 148.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[3].Y, 104.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[3].U, 1.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[3].V, 1.0f);
    }

    TEST_F(LoaderSequenceTest, AnimatedPositionDoesNotChangeSpriteScale)
    {
        LoadScript();
        AttachGeometry();
        Player->m_fCurrentTime = 1.0f;
        Player->InitGeometry(0, 0);

        EXPECT_FLOAT_EQ(Buffer.Vertices[0].X, 70.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[0].Y, 60.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[3].X - Buffer.Vertices[0].X, 128.0f);
        EXPECT_FLOAT_EQ(Buffer.Vertices[3].Y - Buffer.Vertices[0].Y, 64.0f);
    }

    TEST_F(LoaderSequenceTest, FailedVertexBufferLockDoesNotUnlockOrWrite)
    {
        LoadScript();
        AttachGeometry();
        Buffer.LockResult = D3DERR_INVALIDCALL;
        Player->InitGeometry(0, 0);
        EXPECT_EQ(Buffer.Locks, 1);
        EXPECT_EQ(Buffer.Unlocks, 0);
        EXPECT_FLOAT_EQ(Buffer.Vertices[0].W, 0.0f);
    }

    struct PlayerCalls
    {
        int Starts = 0;
        int Finishes = 0;
        int Destroys = 0;
        float Progress = 0.0f;
    };

    class RecordingPlayer final : public ZLoader_Sequence_Player_Base
    {
    public:
        explicit RecordingPlayer(PlayerCalls* calls) : Calls(calls) {}
        ~RecordingPlayer() override { ++Calls->Destroys; }
        void Start() override { ++Calls->Starts; }
        void Finish() override { ++Calls->Finishes; }
        void Progress(float value) override { Calls->Progress = value; }
        void Disable_Render() override {}
        void Enable_Render() override {}
        PlayerCalls* Calls;
    };

    PlayerCalls* FactoryCalls = nullptr;
    ZLoader_Sequence_Player_Base* CreateRecordingPlayer()
    {
        return ZUniMemory::New<RecordingPlayer>(FactoryCalls);
    }

    TEST(LoaderSequence, BeginProgressAndEndFollowPCPlayerLifecycle)
    {
        const auto previousFactory = ZLoader_Sequence_Player::m_pCreate_Func;
        auto* previousPlayer = ZLoader_Sequence_Player::m_pLoader_Sequence_Player;
        PlayerCalls oldCalls;
        PlayerCalls newCalls;
        FactoryCalls = &newCalls;
        ZLoader_Sequence_Player::m_pCreate_Func = &CreateRecordingPlayer;
        ZLoader_Sequence_Player::m_pLoader_Sequence_Player = ZUniMemory::New<RecordingPlayer>(&oldCalls);

        ZLoader_Sequence_Player::Begin();
        EXPECT_EQ(oldCalls.Finishes, 1);
        EXPECT_EQ(oldCalls.Destroys, 1);
        EXPECT_EQ(newCalls.Starts, 1);
        ZLoader_Sequence_Player::Set_Progress(0.5f);
        EXPECT_FLOAT_EQ(newCalls.Progress, 0.5f);
        ZLoader_Sequence_Player::End();
        EXPECT_EQ(newCalls.Finishes, 2);
        EXPECT_EQ(newCalls.Destroys, 1);
        EXPECT_EQ(ZLoader_Sequence_Player::m_pLoader_Sequence_Player, nullptr);
        ZLoader_Sequence_Player::End();
        EXPECT_EQ(newCalls.Destroys, 1);

        ZLoader_Sequence_Player::m_pLoader_Sequence_Player = previousPlayer;
        ZLoader_Sequence_Player::m_pCreate_Func = previousFactory;
        FactoryCalls = nullptr;
    }
}
