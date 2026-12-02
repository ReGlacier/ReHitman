#include <Glacier/Render/Video/ZWintelVideoBink.h>
#include <Glacier/Render/ZRenderX86.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Debug/Console.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

namespace Glacier
{
    struct ZWintelVideoBinkTestAccess
    {
        static void InitializeSurface(ZWintelVideoBink& video) { video.InitializeOffscreenSurface(); }
        static void SetStartTime(ZWintelVideoBink& video, uint32_t time) { video.m_lPlaybackStartTime = time; }
        static uint32_t StartTime(const ZWintelVideoBink& video) { return video.m_lPlaybackStartTime; }
    };
}

namespace
{
    using namespace Glacier;

    class PresentationRender final : public ZRenderX86
    {
    public:
        PresentationRender() : ZRenderX86(0, nullptr)
        {
            m_bFlipDisabled = false;
            std::memset(Pixels, 0xCD, sizeof(Pixels));
        }
        void DrawMouse(int) override {}
        bool BeginScene() override { Calls.emplace_back("begin"); return BeginResult; }
        bool EndScene() override { Calls.emplace_back("end"); return true; }
        void ClearViewport(unsigned int flags, unsigned int color) override
        {
            EXPECT_EQ(flags, 1u);
            EXPECT_EQ(color, 0u);
            Calls.emplace_back("clear");
        }
        void Update() override
        {
            Calls.emplace_back("update");
            EXPECT_TRUE(m_bFlipDisabled);
            EXPECT_EQ(m_lInCutSequence, 0);
        }
        void Flip() override
        {
            Calls.emplace_back(m_bFlipDisabled ? "flip-disabled" : "flip-enabled");
        }
        void* LockOffscreenSurface(int* pitch, unsigned int* width, int* height, SZVRECT* rect) override
        {
            EXPECT_EQ(rect, nullptr);
            Calls.emplace_back("lock");
            *pitch = 16;
            *width = 3;
            *height = 2;
            return Pixels;
        }
        void UnlockOffscreenSurface(void* surface) override
        {
            EXPECT_EQ(surface, Pixels);
            Calls.emplace_back("unlock");
        }
        void BlitOffscreenSurface() override
        {
            Calls.emplace_back("blit");
            for (unsigned char pixel : Pixels)
                EXPECT_EQ(pixel, 0);
        }
        void DestroyOffscreenSurface() override { Calls.emplace_back("destroy"); }

        unsigned char Pixels[32];
        bool BeginResult = true;
        std::vector<std::string> Calls;
    };

    class VideoPresentationTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
        }
    };

    class UpdatePresentationRender final : public ZRender
    {
    public:
        UpdatePresentationRender() : ZRender(0, nullptr) { m_bInitialized = true; }
        bool BeginScene() override { Calls.emplace_back("begin"); return BeginResult; }
        bool EndScene() override { Calls.emplace_back("end"); return true; }
        void Flip() override { Calls.emplace_back("flip"); }
        void UpdateCameras() override { Calls.emplace_back("cameras"); }
        void UpdateShortCuts() override {}
        void PlotStatCounters(int) override {}
        int GetTextSizeY() override { return 0; }
        void DrawMouse(int) override {}

        bool BeginResult = true;
        std::vector<std::string> Calls;
    };

    class VideoRenderUpdateTest : public VideoPresentationTest
    {
    protected:
        void SetUp() override
        {
            PreviousDll = g_pRenderDll;
            PreviousConsole = g_pConsole;
            PreviousTris = g_lNumTris;
            PreviousStatFlags = g_lTrisPerSecFlags;
            PreviousStatTime = g_ttLastTime;
            PreviousTrisPerSec = g_fTrisPerSec;
            VideoPresentationTest::SetUp();
            g_pConsole = nullptr;
            SysInterface().m_bInitialized = true;
            PreviousAnimation = EngineData().m_AnimationManager;
            EngineData().m_AnimationManager = nullptr;
            Dll = ZUniMemory::New<ZRenderBaseDll>();
            // Update only tests this buffer for presence; no primitive is consumed.
            Dll->m_pPrimBuffer = &PrimitiveBuffer;
            g_pRenderDll = Dll;
        }

        void TearDown() override
        {
            Dll->m_pPrimBuffer = nullptr;
            ZUniMemory::Delete(Dll);
            g_pRenderDll = nullptr;
            EngineData().m_AnimationManager = PreviousAnimation;
            VideoPresentationTest::TearDown();
            g_pRenderDll = PreviousDll;
            g_pConsole = PreviousConsole;
            g_lNumTris = PreviousTris;
            g_lTrisPerSecFlags = PreviousStatFlags;
            g_ttLastTime = PreviousStatTime;
            g_fTrisPerSec = PreviousTrisPerSec;
        }

        ZRenderBaseDll* Dll = nullptr;
        ZRenderBaseDll* PreviousDll = nullptr;
        CConsole* PreviousConsole = nullptr;
        Animation::Manager* PreviousAnimation = nullptr;
        uint32_t PreviousTris = 0;
        uint32_t PreviousStatFlags = 0;
        TIMETYPE PreviousStatTime{};
        float PreviousTrisPerSec = 0.0f;
        char PrimitiveBuffer = 0;
    };

    const std::vector<std::string> EndCalls = {
        "lock", "unlock", "begin", "clear", "blit", "end", "update", "flip-disabled",
        "lock", "unlock", "begin", "clear", "blit", "end", "update", "flip-disabled",
        "clear", "flip-enabled", "clear", "flip-enabled"
    };
}

TEST_F(VideoRenderUpdateTest, SuccessfulUpdateFlipsDuringCutSequenceWhenFlipIsEnabled)
{
    UpdatePresentationRender render;
    render.m_lInCutSequence = 2;
    render.m_bFlipDisabled = false;

    render.ZRender::Update();

    EXPECT_EQ(render.Calls, (std::vector<std::string>{"begin", "cameras", "end", "flip"}));
    EXPECT_EQ(render.m_lInCutSequence, 2);
    EXPECT_FALSE(render.m_bFlipDisabled);
}

TEST_F(VideoRenderUpdateTest, SuccessfulUpdateSuppressesFlipOnlyWhenFlipIsDisabled)
{
    UpdatePresentationRender render;
    render.m_bFlipDisabled = true;
    for (int count : {0, 2})
    {
        render.m_lInCutSequence = count;
        render.Calls.clear();

        render.ZRender::Update();

        EXPECT_EQ(render.Calls, (std::vector<std::string>{"begin", "cameras", "end"}));
        EXPECT_EQ(render.m_lInCutSequence, count);
        EXPECT_TRUE(render.m_bFlipDisabled);
    }
}

TEST_F(VideoRenderUpdateTest, FailedBeginSceneFlipsRegardlessOfFlipFlagOrCutSequenceCount)
{
    UpdatePresentationRender render;
    render.BeginResult = false;
    for (bool disabled : {false, true})
        for (int count : {0, 2})
        {
            render.m_bFlipDisabled = disabled;
            render.m_lInCutSequence = count;
            render.Calls.clear();

            render.ZRender::Update();

            EXPECT_EQ(render.Calls, (std::vector<std::string>{"begin", "flip"}));
            EXPECT_EQ(render.m_lInCutSequence, count);
            EXPECT_EQ(render.m_bFlipDisabled, disabled);
        }
}

TEST_F(VideoPresentationTest, InitialClearUsesReturnedWidthAndPitchWithoutClearingPadding)
{
    PresentationRender render;
    ZWintelVideoBink video;
    ZWintelVideoBinkTestAccess::SetStartTime(video, 42);
    ZWintelVideoBinkTestAccess::InitializeSurface(video);

    EXPECT_EQ(render.Calls, (std::vector<std::string>{"lock", "unlock"}));
    for (int row = 0; row < 2; ++row)
        for (int byte = 0; byte < 16; ++byte)
            EXPECT_EQ(render.Pixels[row * 16 + byte], byte < 12 ? 0 : 0xCD);
    EXPECT_EQ(ZWintelVideoBinkTestAccess::StartTime(video), 0u);
}

TEST_F(VideoPresentationTest, BeginDisablesAutomaticFlipWithoutResettingInitializedTimestamp)
{
    PresentationRender render;
    ZWintelVideoBink video;
    video.m_bInitialized = true;
    ZWintelVideoBinkTestAccess::SetStartTime(video, 42);
    video.OnBeginPlay();
    EXPECT_EQ(render.m_lInCutSequence, 1);
    EXPECT_TRUE(render.m_bFlipDisabled);
    EXPECT_EQ(ZWintelVideoBinkTestAccess::StartTime(video), 42u);
    EXPECT_TRUE(render.Calls.empty());
    video.OnEndPlay();
}

TEST_F(VideoPresentationTest, EndClearsBothSurfaceAndPresentationPhasesBeforeDestruction)
{
    PresentationRender render;
    {
        ZWintelVideoBink video;
        video.m_bInitialized = true;
        video.OnBeginPlay();
        video.OnEndPlay();
        EXPECT_EQ(render.Calls, EndCalls);
        EXPECT_EQ(render.m_lInCutSequence, 0);
        EXPECT_FALSE(render.m_bFlipDisabled);
        EXPECT_TRUE(video.m_bInitialized);
        for (unsigned char pixel : render.Pixels)
            EXPECT_EQ(pixel, 0);
    }
    auto expected = EndCalls;
    expected.emplace_back("destroy");
    EXPECT_EQ(render.Calls, expected);
}

TEST_F(VideoPresentationTest, UninitializedBeginAndEndBalanceWithoutSurfaceOrPresentationCalls)
{
    PresentationRender render;
    for (bool disabled : {false, true})
    {
        render.m_bFlipDisabled = disabled;
        {
            ZWintelVideoBink video;
            video.OnBeginPlay();
            EXPECT_EQ(render.m_lInCutSequence, 1);
            EXPECT_EQ(render.m_bFlipDisabled, disabled);
            video.OnEndPlay();
            EXPECT_EQ(render.m_lInCutSequence, 0);
            EXPECT_EQ(render.m_bFlipDisabled, disabled);
        }
        EXPECT_EQ(render.m_bFlipDisabled, disabled);
        EXPECT_TRUE(render.Calls.empty());
    }
}

TEST_F(VideoPresentationTest, DestructorDoesNotRepeatEndPlayOrClearAndPresent)
{
    PresentationRender render;
    {
        ZWintelVideoBink video;
        video.m_bInitialized = true;
    }
    EXPECT_EQ(render.Calls, (std::vector<std::string>{"destroy"}));
    EXPECT_EQ(render.m_lInCutSequence, 0);
}

TEST_F(VideoPresentationTest, ConsecutiveClipsDoNotInheritPixelsOrAutomaticFlipState)
{
    PresentationRender render;
    for (int clip = 0; clip < 2; ++clip)
    {
        render.Calls.clear();
        std::memset(render.Pixels, 0xCD, sizeof(render.Pixels));
        ZWintelVideoBink video;
        video.m_bInitialized = true;
        ZWintelVideoBinkTestAccess::InitializeSurface(video);
        video.OnBeginPlay();
        EXPECT_TRUE(render.m_bFlipDisabled);
        render.Calls.clear();
        video.OnEndPlay();
        EXPECT_EQ(render.Calls, EndCalls);
        EXPECT_FALSE(render.m_bFlipDisabled);
        EXPECT_EQ(render.m_lInCutSequence, 0);
    }
}

TEST_F(VideoPresentationTest, FailedBeginSceneDoesNotSkipNativeEndPresentationSequence)
{
    PresentationRender render;
    render.BeginResult = false;
    ZWintelVideoBink video;
    video.m_bInitialized = true;
    video.OnBeginPlay();
    video.OnEndPlay();
    EXPECT_EQ(render.Calls, EndCalls);
}
