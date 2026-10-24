#include <BloodMoney/Game/UI/CMainMenu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/Elements/ZBackgroundCameraClear.h>
#include <BloodMoney/Game/UI/Elements/ZFadeGraphic.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Com/CCOMFormat.h>
#include <Glacier/Com/CCOMTypeCast.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZScene.h>
#include <Glacier/Debug/Console.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZVideoPlayer.h>
#include <Glacier/Filesystem/ZSysFileWintel.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/Render/Draw/ZRenderDrawBase.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/View/ZRenderViewBase.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/Video/ZBaseVideo.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <climits>
#include <cstring>
#include <string>
#include <type_traits>

namespace Glacier
{
    extern CCOMTypeCast CCOMTypeTable[18];
}

namespace
{
    using namespace Glacier;
    using Hitman::CMainMenu;

    static_assert(sizeof(Hitman::ZFadeGraphic) == 0x94);
    static_assert(std::is_base_of_v<ZGraphic, Hitman::ZFadeGraphic>);
    static_assert(sizeof(CMainMenu) == 0xAC);
    static_assert(std::is_same_v<decltype(&CMainMenu::SetDebugCamera), bool (CMainMenu::*)(int)>);

    template <typename T>
    class ScopedValue
    {
    public:
        ScopedValue(T& value, T replacement) : Value(value), Previous(value) { Value = replacement; }
        ~ScopedValue() { Value = Previous; }
        ScopedValue(const ScopedValue&) = delete;
        ScopedValue& operator=(const ScopedValue&) = delete;
    private:
        T& Value;
        T Previous;
    };

    ZDebugCommand* FindCommand(int* count = nullptr)
    {
        ZDebugCommand* result = nullptr;
        int matches = 0;
        for (auto* command = ZDebugCommand::First(); command; command = command->Next())
        {
            if (std::strcmp(command->Name(), "MainMenuCamera") == 0)
            {
                result = command;
                ++matches;
            }
        }
        if (count)
            *count = matches;
        return result;
    }

    template <typename T>
    void AppendState(std::string& state, const T& value)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        constexpr auto byteCount = sizeof(T);
        state.append(reinterpret_cast<const char*>(&value), byteCount);
    }

    void AppendTable(std::string& state, const REFTAB& table)
    {
        AppendState(state, table.Count());
        for (int i = 0; i < table.Count(); ++i)
            AppendState(state, table.GetRefNr(i));
    }

    class CameraView final : public IView
    {
    public:
        explicit CameraView(ZRender* render) : Renderer(render) {}
        ZRender* Render() override { return Renderer; }
        void Init() override {}
        void End() override {}
        const uint32_t* Viewport() override { return Bounds; }
        void EnablePostfilter() override {}
        void RemoveCameras() override { ++ClearCalls; Count = 0; }
        void SetViewport(const uint32_t* viewport) override { std::memcpy(Bounds, viewport, sizeof(Bounds)); }
        void SetOverrideScissor(const uint32_t*) override {}
        void AddCamera(ZCAMERA* camera) override
        {
            ASSERT_LT(Count, 96);
            if (MenuOnAdd)
            {
                for (int i = 0; i < MenuOnAdd->m_rtCameras.Count(); ++i)
                {
                    auto* other = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(MenuOnAdd->m_rtCameras.GetRefNr(i)));
                    if (other == camera)
                        continue;
                    EXPECT_FALSE(other->IsActive());
                    EXPECT_FALSE(IsCameraInView(other->BaseGeom()));
                    EXPECT_FALSE(Renderer->ChkCamera(other));
                }
            }
            ++AddCalls;
            Cameras[Count++] = camera;
        }
        void RemoveCamera(ZCAMERA* camera) override
        {
            ++RemoveCalls;
            // Deliberately remove just one occurrence, like a view with duplicate registrations.
            for (int i = 0; i < Count; ++i)
            {
                if (Cameras[i] != camera)
                    continue;
                for (int j = i + 1; j < Count; ++j)
                    Cameras[j - 1] = Cameras[j];
                Cameras[--Count] = nullptr;
                return;
            }
        }
        ZCAMERA* GetCamera(int index) override { return index >= 0 && index < Count ? Cameras[index] : nullptr; }
        void CreateSurface(ZDrawSurface::TARGET) override {}
        void GetDrawInfo(ZOldDrawInfo*) override {}
        bool IsCameraInView(ZBaseGeom* base) override
        {
            for (int i = 0; i < Count; ++i)
                if (Cameras[i]->BaseGeom() == base)
                    return true;
            return false;
        }
        int Occurrences(ZCAMERA* camera) const
        {
            int result = 0;
            for (int i = 0; i < Count; ++i)
                result += Cameras[i] == camera;
            return result;
        }
        void AppendSnapshot(std::string& state) const
        {
            AppendState(state, Count);
            AppendState(state, AddCalls);
            AppendState(state, RemoveCalls);
            AppendState(state, ClearCalls);
            AppendState(state, Bounds);
            for (int i = 0; i < Count; ++i)
                AppendState(state, Cameras[i]);
        }

        ZRender* Renderer;
        CMainMenu* MenuOnAdd = nullptr;
        ZCAMERA* Cameras[96]{};
        uint32_t Bounds[4]{};
        int Count = 0;
        int AddCalls = 0;
        int RemoveCalls = 0;
        int ClearCalls = 0;
    };

    class CameraRender final : public ZRender
    {
    public:
        CameraRender() : ZRender(0, nullptr) {}
        void Flip() override {}
        void DrawMouse(int) override {}
        void ForceAllLeave() override { ++LeaveCalls; }
        IView* FindView(unsigned int index) override { return index < 3 ? Views[index] : nullptr; }
        IView* CreateView(unsigned int index, ZDrawSurface::TARGET target) override
        {
            EXPECT_EQ(target, ZDrawSurface::SCREEN);
            return index < 3 ? Views[index] : nullptr;
        }
        IView* Views[3]{};
        int LeaveCalls = 0;
    };

    // Only unrelated pure virtuals are stubbed; FindView remains the production implementation.
    class LookupDraw final : public ZRenderDrawBase
    {
    public:
        uint32_t AddMark(const float*, const float*, uint32_t, uint32_t,
            float, float, const float*, bool, float) override { return 0; }
        void RemoveMark(uint32_t) override {}
        void ModifyMark(uint32_t, float) override {}
        void SetMarkCallBack(uint32_t, DecalViewCallback_t, void*, uint32_t) override {}
        uint32_t GetVisibleBoneObjects(ZBaseGeom**, int) override { return 0; }
        void RemoveBaseGeom(ZBaseGeom*, bool) override {}
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { return nullptr; }
    };

    class LookupRender final : public ZRender
    {
    public:
        LookupRender() : ZRender(0, nullptr) {}
        void Flip() override {}
        void DrawMouse(int) override {}
    };

    struct ScopedLookupViews
    {
        ScopedLookupViews() { Renderer.m_pRenderDraw = &Draw; }
        ~ScopedLookupViews()
        {
            // Keep stack-owned draw state out of ZRender's End/ownership path.
            Renderer.m_pRenderDraw = nullptr;
            Draw.m_Views.Clear();
            for (int i = Count - 1; i >= 0; --i)
                ZUniMemory::Delete(Views[i]);
        }

        ZRenderViewBase* Add(uint32_t id)
        {
            ZASSERT(Count < IDraw::MAX_VIEWS_NR);
            auto* view = ZUniMemory::New<ZRenderViewBase>(&Renderer, &Draw, Count, id);
            Views[Count] = view;
            Draw.m_ViewNumberToPointer[Count++] = view;
            Draw.m_Views.Add(&view, 0);
            return view;
        }

        LookupRender Renderer;
        LookupDraw Draw;
        ZRenderViewBase* Views[IDraw::MAX_VIEWS_NR]{};
        int Count = 0;
    };

    // Views have no virtual destructor and must never be handed to renderer ownership.
    struct ScopedViews
    {
        explicit ScopedViews(CMainMenu& menu)
            : First(&Renderer), Scope(&Renderer), Logo(&Renderer),
              FirstBinding(menu.m_pView1, &First), ScopeBinding(menu.m_pView2, &Scope),
              LogoBinding(menu.m_pView3, &Logo)
        {
            Renderer.Views[0] = &First;
            Renderer.Views[1] = &Scope;
            Renderer.Views[2] = &Logo;
        }
        CameraRender Renderer;
        CameraView First;
        CameraView Scope;
        CameraView Logo;
        ScopedValue<IView*> FirstBinding;
        ScopedValue<IView*> ScopeBinding;
        ScopedValue<IView*> LogoBinding;
    };

    // Match the existing game-data fixtures: options need a live configuration,
    // and the weapon-prim buffers are not initialized until InitWeaponHandles.
    class ScopedMainMenuGame
    {
    public:
        explicit ScopedMainMenuGame(ZSysInterface& sys)
            : Sys(sys), PreviousGame(g_pGameData), PreviousConfiguration(sys.m_pConfiguration)
        {
            {
                ScopedValue<bool> initConfig(CConfiguration::m_bInitConfig, false);
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            Sys.m_pConfiguration = Configuration;
            Game = ZUniMemory::New<Hitman::ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
        }
        ~ScopedMainMenuGame()
        {
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            Sys.m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
        }

        ZSysInterface& Sys;
        ZGameData* PreviousGame;
        CConfiguration* PreviousConfiguration;
        CConfiguration* Configuration = nullptr;
        Hitman::ZHM3GameData* Game = nullptr;
        ScopedValue<bool> DefaultWeapons{Hitman::g_bAddDefaultWeapons, false};
    };

    class CameraLifecycleVideo final : public ZBaseVideo
    {
    public:
        void SetFileName(const char* filename) override { ZBaseVideo::SetFileName(filename); }
        void ShowNextFrame() override {}
        bool IsLastFrame() override { return false; }
    };

    class WrongMenuEvent final : public ZEventBase
    {
    public:
        const char* EventName() override { return "MainMenu"; }
        // Inherited GetProperties deliberately returns ZEventBase::Info, not CMainMenu::Info.
    };

    class MainMenuCameraTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;

            PreviousGame = g_pGameData;
            PreviousConsole = g_pConsole;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            g_pConsole = nullptr;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            g_pGameData = nullptr;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 128, 65536, 8192, 32768);
            ASSERT_EQ(SysInterface().m_pEngineData, &EngineData());
            ASSERT_NE(EngineData().m_pScene, nullptr);
            Root = Make<ZROOM>("MainMenuTestRoot");
            EngineData().m_pRoot = Root;
            auto* branch = Make<ZGROUP>("MenuBranch");
            Append(Root, branch);
            Owner = Make<ZGROUP>("MainMenu_CameraSetup");
            Append(branch, Owner);
            Menu = MakeMenu(Owner);
            ASSERT_EQ(Owner->FindEvent("MainMenu"), Menu);
            ASSERT_EQ(&Menu->GetProperties(), &CMainMenu::Info);

            const char* names[] = {"MenuCamera_A", "MenuCamera_B", "MenuCamera_C"};
            for (int i = 0; i < 3; ++i)
            {
                Cameras[i] = Make<ZCAMERA>(names[i]);
                Cameras[i]->CameraCon &= ~0x20;
                Menu->m_rtCameras.Add(Cameras[i]->GetRef());
                Overlays[i] = Make<ZGROUP>("menu overlay");
                Overlays[i]->Hide(i != 0);
                Menu->m_rtOverlays.Add(Overlays[i]->GetRef());
            }
            Target = Make<ZGROUP>("Target!DeathOfAShowman");
            Target->Hide(true);
            Menu->m_rtTargets.Add(Target->GetRef());
            ScopeCamera = Make<ZCAMERA>("scope camera");
            LogoCamera = Make<ZCAMERA>("logo camera");
            OtherCamera = Make<ZCAMERA>("unrelated camera");
            Menu->m_pOverlayCamera = ScopeCamera;
            Menu->m_pLogoCamera = LogoCamera;
            Menu->m_rScopeCamera = ScopeCamera->GetRef();
            Menu->m_rLogoCamera = LogoCamera->GetRef();
            Menu->m_rScopeGroup = Overlays[0]->GetRef();
            Menu->m_rLogoGroup = Overlays[1]->GetRef();
        }

        void TearDown() override
        {
            // Delete heap events while their real owner/event-list/ref metadata is still valid.
            for (int i = EventCount - 1; i >= 0; --i)
                ZUniMemory::Delete(Events[i]);
            EngineData().m_pRoot = nullptr;
            for (int i = 0; i < GeomCount; ++i)
            {
                if (!Geoms[i])
                    continue;
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                if (auto* group = geom_cast<ZGROUP>(Geoms[i]))
                {
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
            for (int i = GeomCount - 1; i >= 0; --i)
                DestroyGeom(i);
            // Also release constructed base-only slots used by the guarded-reference tests.
            auto* memory = EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager;
            while (memory->Count())
                (*memory->Begin())->~ZBaseGeom();
            g_pGameData = PreviousGame;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;

            g_pConsole = PreviousConsole;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* Make(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            geom->m_eStatus = ZGEOM::STATUS_New;
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            Geoms[GeomCount++] = geom;
            return geom;
        }

        CMainMenu* MakeMenu(ZGROUP* owner)
        {
            auto* menu = ZUniMemory::New<CMainMenu>();
            menu->InitBaseConRout(&CMainMenu::CMainMenu_Producer.m_Data);
            owner->AttachEvent(*menu);
            Events[EventCount++] = menu;
            return menu;
        }

        void DestroyGeom(int index)
        {
            if (!Geoms[index])
                return;
            auto* base = Geoms[index]->BaseGeom();
            // Heap extras are not owned by ZGeomBuffer; base slots are.
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(Geoms[index]);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
            Geoms[index] = nullptr;
        }

        void Append(ZGROUP* parent, ZGEOM* child)
        {
            auto* base = child->BaseGeom();
            base->SetParent(parent->BaseGeom());
            base->SetPrev(parent->m_pGroupLast);
            if (parent->m_pGroupLast)
                parent->m_pGroupLast->SetNext(base);
            else
                parent->m_pGroupFirst = base;
            parent->m_pGroupLast = base;
            ++parent->m_NrAttachGeom;
        }

        std::string Run(const char* command)
        {
            CConsole console;
            ScopedValue<CConsole*> binding(g_pConsole, &console);
            testing::internal::CaptureStdout();
            console.ExecuteCommand(command);
            return testing::internal::GetCapturedStdout();
        }

        std::string ComState()
        {
            std::string state;
            auto* sceneCom = EngineData().GetSceneCom();
            AppendState(state, sceneCom->m_ComDat.Count());
            state.append(sceneCom->m_Memory, sizeof(sceneCom->m_Memory));
            auto* globalCom = ZEngineDataBase::GetGlobalCom();
            AppendState(state, globalCom->memoryWritePtr);
            if (globalCom->memory && globalCom->memoryWritePtr > 0)
                state.append(reinterpret_cast<const char*>(globalCom->memory), globalCom->memoryWritePtr);
            return state;
        }

        std::string Snapshot(const ScopedViews& views)
        {
            std::string state = ComState();
            AppendState(state, Menu->m_pAnimCamera);
            AppendState(state, Menu->m_pOverlayCamera);
            AppendState(state, Menu->m_pLogoCamera);
            AppendState(state, Menu->m_pView1);
            AppendState(state, Menu->m_pView2);
            AppendState(state, Menu->m_pView3);
            AppendState(state, Menu->m_rScopeCamera);
            AppendState(state, Menu->m_rLogoCamera);
            AppendState(state, Menu->m_rScopeGroup);
            AppendState(state, Menu->m_rLogoGroup);
            AppendTable(state, Menu->m_rtCameras);
            AppendTable(state, Menu->m_rtOverlays);
            AppendTable(state, Menu->m_rtTargets);
            for (int i = 0; i < GeomCount; ++i)
            {
                if (!Geoms[i])
                    continue;
                AppendState(state, Geoms[i]->BaseGeom()->Control());
                if (auto* camera = geom_cast<ZCAMERA>(Geoms[i]))
                    AppendState(state, camera->CameraCon);
            }
            views.First.AppendSnapshot(state);
            views.Scope.AppendSnapshot(state);
            views.Logo.AppendSnapshot(state);
            AppendState(state, views.Renderer.LeaveCalls);
            AppendTable(state, views.Renderer.m_Camera);
            return state;
        }

        void ExpectOverlays(int selected)
        {
            for (int i = 0; i < 3; ++i)
            {
                SCOPED_TRACE(i);
                EXPECT_EQ(Overlays[i]->BaseGeom()->IsHidden(), i != selected);
            }
        }

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;

        ZGameData* PreviousGame = nullptr;
        CConsole* PreviousConsole = nullptr;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGEOM* Geoms[128]{};
        int GeomCount = 0;
        ZEventBase* Events[8]{};
        int EventCount = 0;
        ZROOM* Root = nullptr;
        ZGROUP* Owner = nullptr;
        CMainMenu* Menu = nullptr;
        ZCAMERA* Cameras[3]{};
        ZGROUP* Overlays[3]{};
        ZGROUP* Target = nullptr;
        ZCAMERA* ScopeCamera = nullptr;
        ZCAMERA* LogoCamera = nullptr;
        ZCAMERA* OtherCamera = nullptr;
        // CComTest replaces the native REF entry with a string cast and leaves it installed.
        // SubtitleWindow must still be published/read as a REF; restore the incoming table afterwards.
        ScopedValue<CCOMTypeCast> ReferenceTypeCast{
            CCOMTypeTable[4], {('r' << 24) | (' ' << 16) | (' ' << 8) | ' ', 1,
                CCOM_TYPE_REF, 4, CCOM_FORMAT_int32}};
    };
}

using BackgroundCameraClearParameters = Tests::EngineFixture;

TEST_F(BackgroundCameraClearParameters, MissingAttributesPreservePCDefaults)
{
    class ParameterMenuElements final : public ZMenuElements
    {
    public:
        void ReadXML() override {}
    } elements;
    Hitman::ZBackgroundCameraClear element;
    const char* empty[] = {nullptr};
    element.readParams(empty, &elements);
    EXPECT_FALSE(element.m_bUseAlways);
    EXPECT_TRUE(element.m_bClear);
    EXPECT_FALSE(element.m_bRestore);
    EXPECT_FALSE(element.m_bPreviousClear);

    const char* params[] = {"Clear", "False", "Restore", "True", "UseAlways", "True", nullptr};
    element.readParams(params, &elements);
    EXPECT_TRUE(element.m_bUseAlways);
    EXPECT_FALSE(element.m_bClear);
    EXPECT_TRUE(element.m_bRestore);
}

using FadeGraphicParameters = Tests::EngineFixture;

TEST_F(FadeGraphicParameters, FactoryCreatesFadeGraphicWithExactDerivedDestruction)
{
    Hitman::ZHM3MenuFactory factory;
    // Match the other GUI fixtures: the factory destructor does not own this allocation.
    ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(factory.m_pOnlineLevelStats));
    factory.m_pOnlineLevelStats = nullptr;

    auto* element = factory.GUIElementFactory("FadeGraphic");
    ASSERT_NE(element, nullptr);
    auto* fade = dynamic_cast<Hitman::ZFadeGraphic*>(element);
    ASSERT_NE(fade, nullptr);
    EXPECT_FLOAT_EQ(fade->m_fFadeUpTime, 3.0f);
    EXPECT_FLOAT_EQ(fade->m_fOnScreenTime, 2.0f);
    EXPECT_FLOAT_EQ(fade->m_fFadeDownTime, 3.0f);
    EXPECT_FLOAT_EQ(fade->m_fElapsedTime, 0.0f);
    ZUniMemory::Delete(fade);
}

TEST_F(FadeGraphicParameters, DefaultsAndXMLParametersMatchPC)
{
    class ParameterMenuElements final : public ZMenuElements
    {
    public:
        void ReadXML() override {}
    } elements;
    Hitman::ZFadeGraphic element;
    EXPECT_FLOAT_EQ(element.m_fFadeUpTime, 3.0f);
    EXPECT_FLOAT_EQ(element.m_fOnScreenTime, 2.0f);
    EXPECT_FLOAT_EQ(element.m_fFadeDownTime, 3.0f);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 0.0f);

    const char* empty[] = {nullptr};
    element.readParams(empty, &elements);
    EXPECT_FLOAT_EQ(element.m_fFadeUpTime, 3.0f);
    EXPECT_FLOAT_EQ(element.m_fOnScreenTime, 2.0f);
    EXPECT_FLOAT_EQ(element.m_fFadeDownTime, 3.0f);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 0.0f);

    const char* params[] = {
        "FadeUpTime", "1.5", "OnScreenTime", "4.25", "FadeDownTime", "0.5",
        "Graphic", "CreditsBackground", "Priority", "7", "MirrorY", "True", nullptr};
    element.readParams(params, &elements);
    EXPECT_FLOAT_EQ(element.m_fFadeUpTime, 1.5f);
    EXPECT_FLOAT_EQ(element.m_fOnScreenTime, 4.25f);
    EXPECT_FLOAT_EQ(element.m_fFadeDownTime, 0.5f);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 0.0f);
    EXPECT_STREQ(element.m_sGraphic.c_str(), "CreditsBackground");
    EXPECT_EQ(element.m_iPriority, 7);
    EXPECT_TRUE(element.m_bMirrorY);

    const char* indefinite[] = {
        "FadeUpTime", "0", "OnScreenTime", "-1", "FadeDownTime", "0", nullptr};
    element.readParams(indefinite, &elements);
    EXPECT_FLOAT_EQ(element.m_fFadeUpTime, 0.0f);
    EXPECT_FLOAT_EQ(element.m_fOnScreenTime, -1.0f);
    EXPECT_FLOAT_EQ(element.m_fFadeDownTime, 0.0f);
}

TEST_F(MainMenuCameraTest, FadeGraphicPhasesUsePreAdvanceTimeAndStrictPCBoundaries)
{
    auto* group = Make<ZWINGROUP>("CreditsFadeGroup");
    auto* window = Make<ZWINOBJ>("CreditsBackground");
    Append(group, window);
    Hitman::ZFadeGraphic element;
    element.m_pGraphicGroup = group;
    ScopedValue<float> delta(SysInterface().m_fActualTimeDelta, 0.25f);

    const struct
    {
        float Time;
        uint8_t Alpha;
    } cases[] = {
        {0.0f, 0}, {0.75f, 63}, {1.5f, 127}, {2.25f, 190},
        {3.0f, 254}, {4.0f, 254}, {5.0f, 254},
        {5.75f, 190}, {6.5f, 127}, {7.25f, 63},
        // PC uses strict comparisons: the exact end is still opaque.
        {8.0f, 254}, {8.25f, 0}, {12.0f, 0}};
    for (bool focused : {false, true})
    {
        for (const auto& test : cases)
        {
            SCOPED_TRACE(testing::Message() << "time=" << test.Time << " focused=" << focused);
            window->SetColor(0xA5123456u, true);
            element.m_fElapsedTime = test.Time;
            element.Update(focused);
            EXPECT_EQ(window->m_dwAmount, test.Alpha);
            EXPECT_EQ(window->m_dwFaceColor, (uint32_t(test.Alpha) << 24) | 0x123456u);
            EXPECT_FLOAT_EQ(element.m_fElapsedTime, test.Time + 0.25f);
        }
    }
}

TEST_F(MainMenuCameraTest, FadeGraphicNegativeOnScreenTimeFreezesWithoutChangingAlpha)
{
    auto* group = Make<ZWINGROUP>("IndefiniteFadeGroup");
    auto* window = Make<ZWINOBJ>("IndefiniteBackground");
    Append(group, window);
    Hitman::ZFadeGraphic element;
    element.m_pGraphicGroup = group;
    element.m_fOnScreenTime = -1.0f;
    element.m_fElapsedTime = 1.5f;
    ScopedValue<float> delta(SysInterface().m_fActualTimeDelta, 1.5f);

    element.Update(false);
    EXPECT_EQ(window->m_dwAmount, 127);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 3.0f);
    // The early return must not force 254, even at the fade-up boundary.
    window->SetAlpha(71);
    element.Update(true);
    EXPECT_EQ(window->m_dwAmount, 71);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 3.0f);
    element.Update(false);
    EXPECT_EQ(window->m_dwAmount, 71);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 3.0f);

    element.m_fElapsedTime = 20.0f;
    window->SetAlpha(93);
    element.Update(true);
    EXPECT_EQ(window->m_dwAmount, 93);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 20.0f);

    element.m_fFadeUpTime = 0.0f;
    element.m_fElapsedTime = 0.0f;
    element.Update(false);
    EXPECT_EQ(window->m_dwAmount, 93);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 0.0f);
}

TEST_F(MainMenuCameraTest, FadeGraphicZeroDurationsPreserveStrictEndBoundary)
{
    auto* group = Make<ZWINGROUP>("InstantFadeGroup");
    auto* window = Make<ZWINOBJ>("InstantBackground");
    Append(group, window);
    Hitman::ZFadeGraphic element;
    element.m_pGraphicGroup = group;
    ScopedValue<float> delta(SysInterface().m_fActualTimeDelta, 0.25f);

    const struct
    {
        float Up;
        float OnScreen;
        float Down;
        float Time;
        uint8_t Alpha;
    } cases[] = {
        {0.0f, 2.0f, 0.0f, 0.0f, 254},
        {0.0f, 2.0f, 0.0f, 2.0f, 254},
        {0.0f, 2.0f, 0.0f, 2.25f, 0},
        {2.0f, 0.0f, 2.0f, 2.0f, 254},
        {2.0f, 0.0f, 2.0f, 3.0f, 127},
        {2.0f, 0.0f, 2.0f, 4.0f, 254},
        {2.0f, 0.0f, 2.0f, 4.25f, 0},
        {0.0f, 0.0f, 0.0f, 0.0f, 254},
        {0.0f, 0.0f, 0.0f, 0.25f, 0}};
    for (const auto& test : cases)
    {
        SCOPED_TRACE(testing::Message() << "up=" << test.Up << " on=" << test.OnScreen
            << " down=" << test.Down << " time=" << test.Time);
        element.m_fFadeUpTime = test.Up;
        element.m_fOnScreenTime = test.OnScreen;
        element.m_fFadeDownTime = test.Down;
        element.m_fElapsedTime = test.Time;
        window->SetAlpha(71);
        element.Update(false);
        EXPECT_EQ(window->m_dwAmount, test.Alpha);
        EXPECT_FLOAT_EQ(element.m_fElapsedTime, test.Time + 0.25f);
    }
}

TEST_F(MainMenuCameraTest, FadeGraphicOnlyChangesDirectWindowChildrenNotNestedOrUnrelated)
{
    auto* group = Make<ZWINGROUP>("DirectFadeGroup");
    auto* nestedGroup = Make<ZWINGROUP>("NestedFadeGroup");
    auto* nested = Make<ZWINOBJ>("NestedBackground");
    auto* nonWindow = Make<ZCAMERA>("FadeNonWindow");
    auto* first = Make<ZWINOBJ>("DirectBackgroundA");
    auto* second = Make<ZWINOBJ>("DirectBackgroundB");
    auto* unrelatedGroup = Make<ZWINGROUP>("UnrelatedFadeGroup");
    auto* unrelated = Make<ZWINOBJ>("UnrelatedBackground");
    Append(group, nestedGroup);
    Append(nestedGroup, nested);
    Append(group, nonWindow);
    Append(group, first);
    Append(group, second);
    Append(unrelatedGroup, unrelated);
    nested->SetAlpha(193);
    unrelated->SetAlpha(201);
    const auto nonWindowControl = nonWindow->BaseGeom()->Control();
    Hitman::ZFadeGraphic element;
    element.m_pGraphicGroup = group;
    ScopedValue<float> delta(SysInterface().m_fActualTimeDelta, 0.25f);

    element.Update(false);
    EXPECT_EQ(first->m_dwAmount, 0);
    EXPECT_EQ(second->m_dwAmount, 0);
    EXPECT_EQ(nested->m_dwAmount, 193);
    EXPECT_EQ(unrelated->m_dwAmount, 201);
    EXPECT_EQ(nonWindow->BaseGeom()->Control(), nonWindowControl);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 0.25f);

    element.m_fElapsedTime = 1.5f;
    element.Update(true);
    EXPECT_EQ(first->m_dwAmount, 127);
    EXPECT_EQ(second->m_dwAmount, 127);
    EXPECT_EQ(nested->m_dwAmount, 193);
    EXPECT_EQ(unrelated->m_dwAmount, 201);
    EXPECT_EQ(nonWindow->BaseGeom()->Control(), nonWindowControl);
    EXPECT_FLOAT_EQ(element.m_fElapsedTime, 1.75f);
}

TEST_F(MainMenuCameraTest, RenderFindViewReturnsNullForEmptyList)
{
    ScopedLookupViews views;
    EXPECT_EQ(views.Draw.FindView(0), nullptr);
    EXPECT_EQ(views.Draw.FindView(17), nullptr);
}

TEST_F(MainMenuCameraTest, RenderFindViewZeroReturnsFirstEntryRegardlessOfActualId)
{
    ScopedLookupViews views;
    auto* first = views.Add(17);
    auto* zero = views.Add(0);
    auto* last = views.Add(29);

    EXPECT_EQ(views.Draw.FindView(0), first);
    EXPECT_NE(views.Draw.FindView(0), zero);
    EXPECT_EQ(views.Draw.FindView(17), first);
    EXPECT_EQ(views.Draw.FindView(29), last);
}

TEST_F(MainMenuCameraTest, RenderFindViewReturnsNullForMissingIdInPartiallyFilledList)
{
    ScopedLookupViews views;
    views.Add(0);
    views.Add(1);
    ASSERT_EQ(views.Draw.m_Views.Count(), 2u);

    EXPECT_EQ(views.Draw.FindView(2), nullptr);
    EXPECT_EQ(views.Draw.FindView(UINT_MAX), nullptr);
}

TEST_F(MainMenuCameraTest, RenderFindViewReturnsNullForMissingIdInFullList)
{
    ScopedLookupViews views;
    for (int i = 0; i < IDraw::MAX_VIEWS_NR; ++i)
        views.Add(i + 1);
    ASSERT_EQ(views.Draw.m_Views.Count(), static_cast<uint32_t>(IDraw::MAX_VIEWS_NR));

    EXPECT_EQ(views.Draw.FindView(0), views.Views[0]);
    EXPECT_EQ(views.Draw.FindView(IDraw::MAX_VIEWS_NR), views.Views[IDraw::MAX_VIEWS_NR - 1]);
    EXPECT_EQ(views.Draw.FindView(IDraw::MAX_VIEWS_NR + 1), nullptr);
    EXPECT_EQ(views.Draw.FindView(UINT_MAX), nullptr);
}

TEST_F(MainMenuCameraTest, RenderFindViewReturnsFirstDuplicateMatch)
{
    ScopedLookupViews views;
    views.Add(9);
    auto* first = views.Add(17);
    auto* duplicate = views.Add(17);

    EXPECT_EQ(views.Draw.FindView(17), first);
    EXPECT_NE(views.Draw.FindView(17), duplicate);
}

TEST_F(MainMenuCameraTest, RenderFindViewIgnoresMatchesBeyondActiveCount)
{
    ScopedLookupViews views;
    auto* active = views.Add(9);
    auto* inactive = views.Add(17);
    views.Draw.m_Views.Remove(1);
    ASSERT_EQ(views.Draw.m_Views.Count(), 1u);
    // Removal leaves a valid matching pointer in backing storage outside the active range.
    ASSERT_EQ(views.Draw.m_Views.m_Array[1], inactive);

    EXPECT_EQ(views.Draw.FindView(0), active);
    EXPECT_EQ(views.Draw.FindView(9), active);
    EXPECT_EQ(views.Draw.FindView(17), nullptr);
}

TEST_F(MainMenuCameraTest, MovieBeginPlayTerminatesAtMissingNextViewUsingRealDrawLookup)
{
    ScopedLookupViews views;
    ASSERT_EQ(SysInterface().WindowFirst, &views.Renderer);
    auto* first = views.Add(0);
    auto* second = views.Add(1);
    auto* subtitleWindow = Make<ZGROUP>("SubtitleWindow");
    auto* subtitleCamera = Make<ZCAMERA>("subtitle camera");
    Append(subtitleWindow, subtitleCamera);
    EngineData().GetSceneCom()->SetVal("SubtitleWindow", subtitleWindow->GetRef(), CCOM_TYPE_REF);
    subtitleCamera->DeactivateCam();
    Cameras[0]->ActivateCam();
    ScopeCamera->ActivateCam();
    first->AddCamera(Cameras[0]);
    second->AddCamera(ScopeCamera);

    CameraLifecycleVideo video;
    video.OnBeginPlay();

    EXPECT_EQ(views.Renderer.m_lInCutSequence, 1);
    EXPECT_FALSE(Cameras[0]->IsActive());
    EXPECT_FALSE(ScopeCamera->IsActive());
    EXPECT_EQ(video.m_rtDisabledCameras.Count(), 2);
    EXPECT_TRUE(subtitleCamera->IsActive());
    EXPECT_EQ(subtitleCamera->m_rCameraRoot, subtitleWindow->GetRef());
    EXPECT_TRUE(first->IsCameraInView(subtitleCamera->BaseGeom()));
    EXPECT_EQ(views.Renderer.FindView(2), nullptr);

    video.OnEndPlay();
    EXPECT_EQ(views.Renderer.m_lInCutSequence, 0);
    EXPECT_TRUE(Cameras[0]->IsActive());
    EXPECT_TRUE(ScopeCamera->IsActive());
    EXPECT_EQ(video.m_rtDisabledCameras.Count(), 0);
    EXPECT_FALSE(first->IsCameraInView(subtitleCamera->BaseGeom()));
}

TEST_F(MainMenuCameraTest, MovieIsolatesEveryViewAndRestoresOnlyPreviouslyActiveCameras)
{
    ScopedViews views(*Menu);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    auto* subtitleWindow = Make<ZGROUP>("SubtitleWindow");
    auto* subtitleCamera = Make<ZCAMERA>("subtitle camera");
    Append(subtitleWindow, subtitleCamera);
    EngineData().GetSceneCom()->SetVal("SubtitleWindow", subtitleWindow->GetRef(), CCOM_TYPE_REF);
    subtitleCamera->DeactivateCam();
    subtitleCamera->SetCameraRoot(Root->GetRef());
    Cameras[0]->ActivateCam();
    OtherCamera->DeactivateCam();
    views.First.AddCamera(Cameras[0]);
    views.Scope.AddCamera(ScopeCamera);
    views.Scope.AddCamera(Cameras[0]);
    views.Scope.AddCamera(OtherCamera);
    views.Logo.AddCamera(LogoCamera);

    CameraLifecycleVideo video;
    for (int playback = 0; playback < 2; ++playback)
    {
        video.OnBeginPlay();
        EXPECT_EQ(views.Renderer.m_lInCutSequence, 1);
        EXPECT_FALSE(Cameras[0]->IsActive());
        EXPECT_FALSE(ScopeCamera->IsActive());
        EXPECT_FALSE(LogoCamera->IsActive());
        EXPECT_FALSE(OtherCamera->IsActive());
        EXPECT_EQ(video.m_rtDisabledCameras.Count(), 3);
        EXPECT_TRUE(subtitleCamera->IsActive());
        EXPECT_EQ(subtitleCamera->m_rCameraRoot, subtitleWindow->GetRef());
        EXPECT_EQ(subtitleCamera->CameraCon & 0x298000, 0x298000);
        EXPECT_EQ(views.First.Occurrences(subtitleCamera), 1);
        EXPECT_EQ(views.Renderer.m_Camera.Count(), 0);

        video.OnEndPlay();
        EXPECT_EQ(views.Renderer.m_lInCutSequence, 0);
        EXPECT_TRUE(Cameras[0]->IsActive());
        EXPECT_TRUE(ScopeCamera->IsActive());
        EXPECT_TRUE(LogoCamera->IsActive());
        EXPECT_FALSE(OtherCamera->IsActive());
        EXPECT_EQ(video.m_rtDisabledCameras.Count(), 0);
        EXPECT_EQ(views.First.Occurrences(subtitleCamera), 0);
        EXPECT_EQ(views.First.Occurrences(Cameras[0]), 1);
        EXPECT_EQ(views.Scope.Occurrences(Cameras[0]), 1);
    }
}

TEST_F(MainMenuCameraTest, VideoPlayerStopRestoresCameraActivityWithoutChangingGeomActivity)
{
    ScopedViews views(*Menu);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    Cameras[0]->DeactivateCam();
    Cameras[0]->MakeInactive();
    ScopeCamera->DeactivateCam();
    OtherCamera->DeactivateCam();
    const auto geomControl = Cameras[0]->BaseGeom()->Control();
    const auto eventRefBaseline = ZEventBuffer::Instance().m_EventRefs->Count();
    {
        ZVideoPlayer player;
        // Stack construction bypasses the factory's required rout-metadata setup.
        player.InitBaseConRout(&ZVideoPlayer::ZVideoPlayer_Producer.m_Data);
        EXPECT_EQ(player.GetRoutClassInfo(), &ZVideoPlayer::ZVideoPlayer_Producer.m_Data);
        EXPECT_NE(player.GetRef(), 0u);
        EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), eventRefBaseline + 1);
        player.m_rtDisabledCameras.Add(Cameras[0]->GetRef());
        player.m_rtDisabledCameras.Add(ScopeCamera->GetRef());
        EngineData().PauseScene(true);
        EngineData().SetOnlyEventUpdate(&player);
        SysInterface().m_bMoviePlaying = true;

        player.StopPlaying();

        EXPECT_TRUE(Cameras[0]->IsActive());
        EXPECT_TRUE(ScopeCamera->IsActive());
        EXPECT_FALSE(OtherCamera->IsActive());
        EXPECT_EQ(Cameras[0]->BaseGeom()->Control(), geomControl);
        EXPECT_EQ(player.m_rtDisabledCameras.Count(), 0);
        EXPECT_TRUE(player.m_bVideoHasPlayed);
        EXPECT_FALSE(EngineData().IsPaused());
        EXPECT_EQ(EngineData().GetOnlyEventUpdate(), nullptr);
        EXPECT_FALSE(SysInterface().m_bMoviePlaying);
    }
    EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), eventRefBaseline);
}

TEST_F(MainMenuCameraTest, MissingVideoFileBalancesBeginAndEndBeforeRestoringScene)
{
    class MissingVideoFiles final : public ZSysFileWintel
    {
    public:
        bool Exists(const char*, bool) override { return false; }
    };
    ScopedValue<ZSysFile*> filesystem(g_pSysFile, g_pSysFile);
    MissingVideoFiles files;
    ScopedViews views(*Menu);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    SysInterface().m_lResolution[0] = 640;
    SysInterface().m_lResolution[1] = 480;
    ZVideoPlayer player;
    player.InitBaseConRout(&ZVideoPlayer::ZVideoPlayer_Producer.m_Data);
    player.m_pszFilename = "Movies/missing";
    player.m_bChangeDisableRender = true;
    player.m_eDisableRenderChange = ZVideoPlayer::AFTER;
    player.BeginPlaying();

    ASSERT_NE(player.m_pPlayer, nullptr);
    EXPECT_FALSE(player.m_pPlayer->m_bInitialized);
    EXPECT_TRUE(player.m_pPlayer->EndOfFile());
    EXPECT_EQ(player.m_pPlayer->m_lResolution[0], 640);
    EXPECT_EQ(player.m_pPlayer->m_lResolution[1], 480);
    EXPECT_EQ(views.Renderer.m_lInCutSequence, 1);
    EXPECT_TRUE(EngineData().IsPaused());
    EXPECT_EQ(EngineData().GetOnlyEventUpdate(), &player);
    EXPECT_EQ(player.m_eDisableRender, ZVideoPlayer::AFTER);
    EXPECT_FALSE(player.m_bChangeDisableRender);

    player.StopPlaying();
    EXPECT_EQ(player.m_pPlayer, nullptr);
    EXPECT_EQ(views.Renderer.m_lInCutSequence, 0);
    EXPECT_FALSE(EngineData().IsPaused());
    EXPECT_EQ(EngineData().GetOnlyEventUpdate(), nullptr);
}

TEST_F(MainMenuCameraTest, MovieWithoutSubtitleWindowDoesNotChangeViewCameras)
{
    ScopedViews views(*Menu);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    Cameras[0]->ActivateCam();
    views.First.AddCamera(Cameras[0]);
    views.Scope.AddCamera(ScopeCamera);
    views.Logo.AddCamera(LogoCamera);
    CameraLifecycleVideo video;
    video.OnBeginPlay();
    EXPECT_EQ(views.Renderer.m_lInCutSequence, 1);
    EXPECT_EQ(video.m_rtDisabledCameras.Count(), 0);
    EXPECT_TRUE(Cameras[0]->IsActive());
    EXPECT_TRUE(ScopeCamera->IsActive());
    EXPECT_TRUE(LogoCamera->IsActive());
    video.OnEndPlay();
    EXPECT_EQ(views.Renderer.m_lInCutSequence, 0);
}

TEST(MainMenuCameraRegistration, RegisteredExactlyOnceBeforeConsoleConstruction)
{
    int count = 0;
    auto* command = FindCommand(&count);
    ASSERT_NE(command, nullptr);
    EXPECT_EQ(count, 1);
    CConsole first;
    CConsole second;
    EXPECT_EQ(FindCommand(&count), command);
    EXPECT_EQ(count, 1);
}

TEST_F(MainMenuCameraTest, ConsoleListsOnlyLoadedCamerasInZeroBasedOrderWithoutMutation)
{
    ASSERT_NE(FindCommand(), nullptr);
    ScopedViews views(*Menu);
    const auto before = Snapshot(views);
    const auto output = Run("MainMenuCamera");
    EXPECT_EQ(Snapshot(views), before);
    size_t previous = 0;
    for (int i = 0; i < 3; ++i)
    {
        const auto position = output.find(Cameras[i]->BaseGeom()->Name());
        ASSERT_NE(position, std::string::npos) << output;
        EXPECT_GE(position, previous);
        const auto lineStart = output.rfind('\n', position);
        const auto lineEnd = output.find('\n', position);
        const auto start = lineStart == std::string::npos ? 0 : lineStart + 1;
        EXPECT_NE(output.substr(start, lineEnd - start).find(std::to_string(i)), std::string::npos) << output;
        previous = position;
    }
    EXPECT_EQ(output.find("unrelated camera"), std::string::npos);
    EXPECT_EQ(output.find("scope camera"), std::string::npos);
    EXPECT_EQ(output.find("logo camera"), std::string::npos);
}

TEST_F(MainMenuCameraTest, ConsoleSelectsCameraTwoWithoutAnOpenFlagOrGameData)
{
    ScopedViews views(*Menu);
    EXPECT_FALSE(Cameras[2]->IsActive());
    const auto com = ComState();
    Run("MainMenuCamera 2");
    EXPECT_EQ(Menu->m_pAnimCamera, Cameras[2]);
    EXPECT_TRUE(Cameras[2]->IsActive());
    EXPECT_NE(Cameras[2]->CameraCon & 0x400000, 0);
    EXPECT_EQ(views.First.Occurrences(Cameras[2]), 1);
    EXPECT_EQ(views.Renderer.LeaveCalls, 1);
    ExpectOverlays(2);
    EXPECT_TRUE(Target->BaseGeom()->IsHidden());
    EXPECT_EQ(ComState(), com);
    EXPECT_EQ(g_pGameData, nullptr);
}

TEST_F(MainMenuCameraTest, SelectingZeroAndRepeatingSelectionDoesNotDuplicateTheViewEntry)
{
    ScopedViews views(*Menu);
    ASSERT_TRUE(Menu->SetDebugCamera(0));
    EXPECT_EQ(Menu->m_pAnimCamera, Cameras[0]);
    EXPECT_TRUE(Cameras[0]->IsActive());
    ExpectOverlays(0);
    const int adds = views.First.AddCalls;
    ASSERT_TRUE(Menu->SetDebugCamera(0));
    Run("MainMenuCamera 0");
    EXPECT_EQ(views.First.Occurrences(Cameras[0]), 1);
    EXPECT_EQ(views.First.AddCalls, adds);
    EXPECT_EQ(views.First.ClearCalls, 0);
}

TEST_F(MainMenuCameraTest, AlreadyPresentButInactiveSelectionIsActivatedUnconditionally)
{
    ScopedViews views(*Menu);
    views.First.AddCamera(Cameras[1]);
    const int adds = views.First.AddCalls;
    ASSERT_TRUE(Menu->SetDebugCamera(1));
    EXPECT_EQ(views.First.AddCalls, adds);
    EXPECT_EQ(views.First.Occurrences(Cameras[1]), 1);
    EXPECT_TRUE(Cameras[1]->IsActive());
    EXPECT_EQ(views.Renderer.LeaveCalls, 1);
    ExpectOverlays(1);
}

TEST_F(MainMenuCameraTest, Init2DeactivatesCameraListWithoutRecalculatingBoundsUntilOpenMessage)
{
    uint8_t globalStorage[0x8000]{};
    CGlobalCom globalCom(globalStorage, sizeof(globalStorage));
    ScopedValue<CGlobalCom*> globalBinding(g_pGlobalCOM, &globalCom);
    ScopedMainMenuGame game(SysInterface());
    auto& profile = game.Game->m_LevelLinking.m_sProfile;
    profile.m_iDifficulty = 0;
    profile.m_bProfileFlag5C08 = true;
    profile.m_aDifficulties[0].m_lCompletedLevels = 0;
    ASSERT_EQ(Menu->GetCurrentLevelNum(), 1); // PC activation table selects camera 1.
    globalCom.SetVal("bHM3OpenMenuOpenMessageReceived", false);
    EngineData().GetSceneCom()->SetVal("TitleMusic", 0, CCOM_TYPE_INT32);
    EngineData().GetSceneCom()->SetVal("MariaMusic", 0, CCOM_TYPE_INT32);
    ScopedViews views(*Menu);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    std::string bounds[3];
    for (int i = 0; i < 3; ++i)
    {
        auto* camera = Cameras[i];
        // The fixture starts inactive; make DeactivateCam observable for every entry.
        camera->ActivateCam();
        ASSERT_TRUE(camera->IsActive());
        camera->m_lGeomControl |= 1;
        auto* base = camera->BaseGeom();
        base->m_vCen = ZVector3(101.0f + i, 202.0f + i, 303.0f + i);
        base->m_vSize = ZVector3(404.0f + i, 505.0f + i, 606.0f + i);
        base->m_fRadius = 707.0f + i;
        AppendState(bounds[i], base->m_vCen.x);
        AppendState(bounds[i], base->m_vCen.y);
        AppendState(bounds[i], base->m_vCen.z);
        AppendState(bounds[i], base->m_vSize.x);
        AppendState(bounds[i], base->m_vSize.y);
        AppendState(bounds[i], base->m_vSize.z);
        AppendState(bounds[i], base->m_fRadius);
    }
    ScopeCamera->ActivateCam();
    LogoCamera->ActivateCam();
    OtherCamera->DeactivateCam();

    // PC 0x674DDD: FF 90 1C 02 00 00 is native slot 135, DeactivateCam,
    // not the misleading vftable[1].CalcCenSize label in the Init2 decompile.
    Menu->Init2();

    ASSERT_EQ(Menu->m_pAnimCamera, Cameras[1]);
    EXPECT_EQ(views.First.Count, 1);
    EXPECT_EQ(views.First.GetCamera(0), Cameras[1]);
    EXPECT_EQ(views.Scope.Count, 1);
    EXPECT_EQ(views.Scope.GetCamera(0), ScopeCamera);
    EXPECT_EQ(views.Logo.Count, 1);
    EXPECT_EQ(views.Logo.GetCamera(0), LogoCamera);
    const auto expectWaitingForOpen = [&]
    {
        for (auto* camera : Cameras)
            EXPECT_FALSE(camera->IsActive()) << camera->Name();
        EXPECT_FALSE(ScopeCamera->IsActive());
        EXPECT_FALSE(LogoCamera->IsActive());
        EXPECT_FALSE(OtherCamera->IsActive());
    };
    expectWaitingForOpen();
    for (int i = 0; i < 3; ++i)
    {
        SCOPED_TRACE(i);
        std::string actualBounds;
        auto* base = Cameras[i]->BaseGeom();
        AppendState(actualBounds, base->m_vCen.x);
        AppendState(actualBounds, base->m_vCen.y);
        AppendState(actualBounds, base->m_vCen.z);
        AppendState(actualBounds, base->m_vSize.x);
        AppendState(actualBounds, base->m_vSize.y);
        AppendState(actualBounds, base->m_vSize.z);
        AppendState(actualBounds, base->m_fRadius);
        EXPECT_EQ(actualBounds, bounds[i]); // A real CalcCenSize would overwrite these sentinels.
    }
    EXPECT_NE(Menu->m_lRoutCases & 0x10, 0u);
    Menu->FrameUpdate();
    expectWaitingForOpen();
    EXPECT_NE(Menu->m_lRoutCases & 0x10, 0u);

    globalCom.SetVal("bHM3OpenMenuOpenMessageReceived", true);
    Menu->FrameUpdate();

    for (int i = 0; i < 3; ++i)
        EXPECT_EQ(Cameras[i]->IsActive(), i == 1) << Cameras[i]->Name();
    EXPECT_TRUE(ScopeCamera->IsActive());
    EXPECT_TRUE(LogoCamera->IsActive());
    EXPECT_FALSE(OtherCamera->IsActive());
    EXPECT_EQ(Menu->m_lRoutCases & 0x10, 0u);
}

TEST_F(MainMenuCameraTest, ConsoleCameraFourSeparatesRendererRegistrationFromRealViewMembership)
{
    ScopedLookupViews views;
    auto* first = views.Add(0);
    auto* scope = views.Add(1);
    auto* logo = views.Add(2);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    ScopedValue<IView*> firstBinding(Menu->m_pView1, first);
    ScopedValue<IView*> scopeBinding(Menu->m_pView2, scope);
    ScopedValue<IView*> logoBinding(Menu->m_pView3, logo);
    ZCAMERA* cameras[7]{Cameras[0], Cameras[1], Cameras[2]};
    for (int i = 3; i < 7; ++i)
    {
        cameras[i] = Make<ZCAMERA>("additional menu camera");
        cameras[i]->CameraCon &= ~0x20;
        Menu->m_rtCameras.Add(cameras[i]->GetRef());
    }
    for (auto* camera : cameras)
        ASSERT_NE(views.Renderer.GetCameraList()->AddSort(camera->GetRef(), 0, 0), nullptr);
    first->AddCamera(cameras[0]);
    cameras[0]->ActivateCam();
    Menu->m_pAnimCamera = cameras[0];
    scope->AddCamera(ScopeCamera);
    logo->AddCamera(LogoCamera);
    ASSERT_NE(views.Renderer.GetCameraList()->AddSort(ScopeCamera->GetRef(), 0, 0), nullptr);
    ASSERT_NE(views.Renderer.GetCameraList()->AddSort(LogoCamera->GetRef(), 0, 0), nullptr);
    const auto com = ComState();

    EXPECT_NE(Run("MainMenuCamera 4").find("activated index 4"), std::string::npos);

    EXPECT_EQ(Menu->m_pAnimCamera, cameras[4]);
    ASSERT_EQ(first->m_Cameras.Count(), 1u);
    EXPECT_EQ(first->GetCamera(0), cameras[4]);
    for (int i = 0; i < 7; ++i)
    {
        EXPECT_EQ(cameras[i]->IsActive(), i == 4);
        if (i != 4)
            EXPECT_FALSE(views.Renderer.ChkCamera(cameras[i]));
    }
    EXPECT_TRUE(views.Renderer.ChkCamera(cameras[4]));
    EXPECT_EQ(scope->GetCamera(0), ScopeCamera);
    EXPECT_EQ(logo->GetCamera(0), LogoCamera);
    EXPECT_TRUE(views.Renderer.ChkCamera(ScopeCamera));
    EXPECT_TRUE(views.Renderer.ChkCamera(LogoCamera));
    EXPECT_EQ(ComState(), com);
    ASSERT_TRUE(Menu->SetDebugCamera(4));
    ASSERT_EQ(first->m_Cameras.Count(), 1u);
    ASSERT_TRUE(Menu->SetDebugCamera(0));
    EXPECT_EQ(first->GetCamera(0), cameras[0]);
    EXPECT_EQ(first->m_Cameras.Count(), 1u);
}

TEST_F(MainMenuCameraTest, RegisteredInactiveCamerasCanBeRemovedWithAnEmptyRealMenuView)
{
    ScopedLookupViews views;
    auto* first = views.Add(0);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    ScopedValue<IView*> firstBinding(Menu->m_pView1, first);
    for (auto* camera : Cameras)
        ASSERT_NE(views.Renderer.GetCameraList()->AddSort(camera->GetRef(), 0, 0), nullptr);
    ASSERT_EQ(first->m_Cameras.Count(), 0u);

    ASSERT_TRUE(Menu->SetDebugCamera(2));

    EXPECT_EQ(first->m_Cameras.Count(), 1u);
    EXPECT_EQ(first->GetCamera(0), Cameras[2]);
    EXPECT_FALSE(views.Renderer.ChkCamera(Cameras[0]));
    EXPECT_FALSE(views.Renderer.ChkCamera(Cameras[1]));
    EXPECT_TRUE(views.Renderer.ChkCamera(Cameras[2]));
}

TEST_F(MainMenuCameraTest, DebugCameraRemovalDoesNotTargetTheWildcardViewInsteadOfTheMenuView)
{
    ScopedLookupViews views;
    auto* unrelated = views.Add(17);
    auto* first = views.Add(0);
    ScopedValue<ZRender*> renderer(SysInterface().WindowFirst, &views.Renderer);
    ScopedValue<IView*> firstBinding(Menu->m_pView1, first);
    unrelated->AddCamera(OtherCamera);
    first->AddCamera(Cameras[0]);
    first->AddCamera(Cameras[0]);
    ASSERT_NE(views.Renderer.GetCameraList()->AddSort(Cameras[0]->GetRef(), 0, 0), nullptr);
    ASSERT_NE(views.Renderer.GetCameraList()->AddSort(Cameras[1]->GetRef(), 0, 0), nullptr);
    ASSERT_NE(views.Renderer.GetCameraList()->AddSort(OtherCamera->GetRef(), 0, 0), nullptr);
    ASSERT_EQ(views.Renderer.FindView(0), unrelated);

    ASSERT_TRUE(Menu->SetDebugCamera(2));

    EXPECT_EQ(first->m_Cameras.Count(), 1u);
    EXPECT_EQ(first->GetCamera(0), Cameras[2]);
    EXPECT_EQ(unrelated->m_Cameras.Count(), 1u);
    EXPECT_EQ(unrelated->GetCamera(0), OtherCamera);
    EXPECT_TRUE(views.Renderer.ChkCamera(OtherCamera));
    EXPECT_FALSE(views.Renderer.ChkCamera(Cameras[0]));
    EXPECT_FALSE(views.Renderer.ChkCamera(Cameras[1]));
}

TEST_F(MainMenuCameraTest, SwitchingRemovesEveryOtherLoadedCameraIncludingDuplicates)
{
    ScopedViews views(*Menu);
    ASSERT_TRUE(Menu->SetDebugCamera(0));
    Cameras[1]->ActivateCam();
    views.First.AddCamera(Cameras[0]);
    views.First.AddCamera(Cameras[1]);
    views.First.AddCamera(Cameras[1]);
    ASSERT_NE(views.Renderer.m_Camera.AddSort(Cameras[0]->GetRef(), 0.0f, 0), nullptr);
    ASSERT_NE(views.Renderer.m_Camera.AddSort(Cameras[1]->GetRef(), 0.0f, 0), nullptr);
    views.First.AddCamera(OtherCamera);
    views.Scope.AddCamera(ScopeCamera);
    views.Logo.AddCamera(LogoCamera);
    ASSERT_NE(views.Renderer.m_Camera.AddSort(OtherCamera->GetRef(), 0.0f, 0), nullptr);
    ASSERT_EQ(views.Renderer.m_Camera.Count(), 3);
    ASSERT_NE(views.Renderer.m_Camera.Find(Cameras[0]->GetRef()), nullptr);
    ASSERT_NE(views.Renderer.m_Camera.Find(Cameras[1]->GetRef()), nullptr);
    ASSERT_NE(views.Renderer.m_Camera.Find(OtherCamera->GetRef()), nullptr);
    // Prove registration is visible before testing whether switching preserves it.
    ASSERT_TRUE(views.Renderer.ChkCamera(OtherCamera));
    ASSERT_TRUE(views.Renderer.ChkCamera(Cameras[0]));
    ASSERT_TRUE(views.Renderer.ChkCamera(Cameras[1]));
    const int otherCon = OtherCamera->CameraCon;
    const int scopeCon = ScopeCamera->CameraCon;
    const int logoCon = LogoCamera->CameraCon;
    const int scopeAdds = views.Scope.AddCalls;
    const int logoAdds = views.Logo.AddCalls;
    const auto targetControl = Target->BaseGeom()->Control();
    const auto com = ComState();
    const int leaves = views.Renderer.LeaveCalls;
    views.First.MenuOnAdd = Menu;

    ASSERT_TRUE(Menu->SetDebugCamera(2));
    EXPECT_EQ(Menu->m_pAnimCamera, Cameras[2]);
    EXPECT_FALSE(Cameras[0]->IsActive());
    EXPECT_FALSE(Cameras[1]->IsActive());
    EXPECT_TRUE(Cameras[2]->IsActive());
    EXPECT_NE(Cameras[2]->CameraCon & 0x400000, 0);
    EXPECT_EQ(views.First.Occurrences(Cameras[0]), 0);
    EXPECT_EQ(views.First.Occurrences(Cameras[1]), 0);
    EXPECT_EQ(views.First.Occurrences(Cameras[2]), 1);
    EXPECT_FALSE(views.Renderer.ChkCamera(Cameras[0]));
    EXPECT_FALSE(views.Renderer.ChkCamera(Cameras[1]));
    EXPECT_EQ(views.Renderer.LeaveCalls, leaves + 3);
    EXPECT_EQ(views.First.Occurrences(OtherCamera), 1);
    EXPECT_TRUE(views.Renderer.ChkCamera(OtherCamera));
    EXPECT_EQ(OtherCamera->CameraCon, otherCon);
    EXPECT_EQ(ScopeCamera->CameraCon, scopeCon);
    EXPECT_EQ(LogoCamera->CameraCon, logoCon);
    EXPECT_EQ(views.Scope.Occurrences(ScopeCamera), 1);
    EXPECT_EQ(views.Logo.Occurrences(LogoCamera), 1);
    EXPECT_EQ(views.Scope.AddCalls, scopeAdds);
    EXPECT_EQ(views.Logo.AddCalls, logoAdds);
    EXPECT_EQ(views.Scope.RemoveCalls, 0);
    EXPECT_EQ(views.Logo.RemoveCalls, 0);
    EXPECT_EQ(views.Scope.ClearCalls, 0);
    EXPECT_EQ(views.Logo.ClearCalls, 0);
    EXPECT_EQ(Target->BaseGeom()->Control(), targetControl);
    EXPECT_EQ(ComState(), com);
    ExpectOverlays(2);

    ASSERT_TRUE(Menu->SetDebugCamera(1));
    EXPECT_FALSE(Cameras[2]->IsActive());
    EXPECT_EQ(views.First.Occurrences(Cameras[2]), 0);
    EXPECT_EQ(views.First.Occurrences(Cameras[1]), 1);
    ExpectOverlays(1);
}

TEST_F(MainMenuCameraTest, InvalidIndicesDoNotMutateAnyMenuCameraOrViewState)
{
    ScopedViews views(*Menu);
    ASSERT_TRUE(Menu->SetDebugCamera(1));
    const int indices[] = {-1, INT_MIN, Menu->m_rtCameras.Count(), INT_MAX};
    for (int index : indices)
    {
        SCOPED_TRACE(index);
        const auto before = Snapshot(views);
        EXPECT_FALSE(Menu->SetDebugCamera(index));
        EXPECT_EQ(Snapshot(views), before);
    }
}

TEST_F(MainMenuCameraTest, ConsoleRejectsOutOfRangeOverflowMalformedAndExtraArguments)
{
    ASSERT_NE(FindCommand(), nullptr);
    ScopedViews views(*Menu);
    ASSERT_TRUE(Menu->SetDebugCamera(1));
    const char* commands[] = {
        "MainMenuCamera -1", "MainMenuCamera 3", "MainMenuCamera 2147483647",
        "MainMenuCamera 999999999999999999999999999999999999",
        "MainMenuCamera -999999999999999999999999999999999999",
        "MainMenuCamera nope", "MainMenuCamera 2junk", "MainMenuCamera 1.5",
        "MainMenuCamera 0x2", "MainMenuCamera --1", "MainMenuCamera 2 0"
    };
    for (const char* command : commands)
    {
        SCOPED_TRACE(command);
        const auto before = Snapshot(views);
        Run(command);
        EXPECT_EQ(Snapshot(views), before);
    }
}

TEST_F(MainMenuCameraTest, MissingRendererSystemOrFirstViewRejectsBeforeMutation)
{
    ScopedViews views(*Menu);
    ASSERT_TRUE(Menu->SetDebugCamera(0));
    {
        ScopedValue<IView*> binding(Menu->m_pView1, nullptr);
        const auto before = Snapshot(views);
        EXPECT_FALSE(Menu->SetDebugCamera(2));
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
    {
        ScopedValue<ZRender*> binding(SysInterface().WindowFirst, nullptr);
        const auto before = Snapshot(views);
        EXPECT_FALSE(Menu->SetDebugCamera(2));
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
    {
        ScopedValue<ZSysInterface*> binding(g_pSysInterface, nullptr);
        const auto before = Snapshot(views);
        EXPECT_FALSE(Menu->SetDebugCamera(2));
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
}

TEST_F(MainMenuCameraTest, EmptyCameraTableRejectsSelectionAndListingDoesNotMutate)
{
    ScopedViews views(*Menu);
    Menu->m_rtCameras.Clear();
    const auto before = Snapshot(views);
    EXPECT_FALSE(Menu->SetDebugCamera(0));
    Run("MainMenuCamera 0");
    Run("MainMenuCamera");
    EXPECT_EQ(Snapshot(views), before);
}

TEST_F(MainMenuCameraTest, RejectsWrongTypeBaseOnlyStaleAndOutOfPoolCameraReferences)
{
    ScopedViews views(*Menu);
    ASSERT_TRUE(Menu->SetDebugCamera(0));
    auto* bare = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
    ASSERT_NE(bare, nullptr);
    auto* doomed = Make<ZCAMERA>("stale camera");
    const ZREF stale = doomed->GetRef();
    DestroyGeom(GeomCount - 1);
    auto* replacement = Make<ZCAMERA>("replacement camera");
    EXPECT_NE(replacement->GetRef(), stale);
    auto* memory = EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager;
    // GeomRefToBasePtr's direct-offset path does not itself guard pool bounds.
    const ZREF outside = 0x40000000u | (memory->GetCapacity() * sizeof(ZBaseGeom));
    const ZREF refs[] = {0, Overlays[0]->GetRef(), bare->GetRef(), stale, outside, 0xFFFFFFFFu};
    const ZREF original[] = {
        Menu->m_rtCameras.GetRefNr(0), Menu->m_rtCameras.GetRefNr(1), Menu->m_rtCameras.GetRefNr(2)
    };
    const auto rebuildCameras = [&](ZREF third)
    {
        Menu->m_rtCameras.Clear();
        Menu->m_rtCameras.Add(original[0]);
        Menu->m_rtCameras.Add(original[1]);
        Menu->m_rtCameras.Add(third);
    };
    for (ZREF ref : refs)
    {
        SCOPED_TRACE(ref);
        rebuildCameras(ref);
        ASSERT_EQ(Menu->m_rtCameras.Count(), 3);
        ASSERT_EQ(Menu->m_rtCameras.GetRefNr(0), original[0]);
        ASSERT_EQ(Menu->m_rtCameras.GetRefNr(1), original[1]);
        ASSERT_EQ(Menu->m_rtCameras.GetRefNr(2), ref);
        const auto before = Snapshot(views);
        EXPECT_FALSE(Menu->SetDebugCamera(2));
        Run("MainMenuCamera 2");
        Run("MainMenuCamera");
        EXPECT_EQ(Snapshot(views), before);
    }
    rebuildCameras(original[2]);
}

TEST_F(MainMenuCameraTest, CameraBlockSizeSixteenIsNotALoadedCameraLimit)
{
    ScopedViews views(*Menu);
    ZCAMERA* last = nullptr;
    while (Menu->m_rtCameras.Count() < 18)
    {
        last = Make<ZCAMERA>("extra loaded menu camera");
        last->CameraCon &= ~0x20;
        Menu->m_rtCameras.Add(last->GetRef());
    }
    ASSERT_NE(last, nullptr);
    last->BaseGeom()->SetName("MenuCamera_17");
    const auto beforeListing = Snapshot(views);
    EXPECT_NE(Run("MainMenuCamera").find("MenuCamera_17"), std::string::npos);
    EXPECT_EQ(Snapshot(views), beforeListing);
    Run("MainMenuCamera 17");
    EXPECT_EQ(Menu->m_pAnimCamera, last);
    EXPECT_TRUE(last->IsActive());
    EXPECT_NE(last->CameraCon & 0x400000, 0);
    EXPECT_EQ(views.First.Occurrences(last), 1);
    ExpectOverlays(17);
    const auto before = Snapshot(views);
    EXPECT_FALSE(Menu->SetDebugCamera(18));
    EXPECT_EQ(Snapshot(views), before);
    ASSERT_TRUE(Menu->SetDebugCamera(0));
    EXPECT_FALSE(last->IsActive());
    EXPECT_EQ(views.First.Occurrences(last), 0);
    EXPECT_EQ(views.First.Occurrences(Cameras[0]), 1);
}

TEST_F(MainMenuCameraTest, LookupRequiresExactOwnerNameAndTheRealMainMenuEvent)
{
    ASSERT_NE(FindCommand(), nullptr);
    ScopedViews views(*Menu);
    const char* wrongNames[] = {"mainmenu_camerasetup", "MainMenu_CameraSetup_extra", "MainMenu_Camera"};
    for (const char* name : wrongNames)
    {
        Owner->BaseGeom()->SetName(name);
        const auto before = Snapshot(views);
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
    Owner->BaseGeom()->SetName("MainMenu_CameraSetup");
    Owner->RemoveEventFromList(Menu);
    Menu->m_pBaseGeom = nullptr;
    ASSERT_EQ(Owner->FindEvent("MainMenu"), nullptr);
    const auto before = Snapshot(views);
    Run("MainMenuCamera 2");
    EXPECT_EQ(Snapshot(views), before);

    auto* wrong = ZUniMemory::New<WrongMenuEvent>();
    Events[EventCount++] = wrong;
    Owner->AttachEvent(*wrong);
    ASSERT_EQ(Owner->FindEvent("MainMenu"), wrong);
    ASSERT_NE(&wrong->GetProperties(), &CMainMenu::Info);
    Run("MainMenuCamera 2");
    EXPECT_EQ(Snapshot(views), before);
}

TEST_F(MainMenuCameraTest, LookupNeverReusesTheMenuAfterSceneOrRootRemoval)
{
    ASSERT_NE(EngineData().m_pScene, nullptr);
    ASSERT_EQ(EngineData().m_pRoot, Root);
    ScopedViews views(*Menu);
    Run("MainMenuCamera 1");
    ASSERT_EQ(Menu->m_pAnimCamera, Cameras[1]);
    {
        ScopedValue<ZScene*> binding(EngineData().m_pScene, nullptr);
        ASSERT_EQ(EngineData().m_pRoot, Root);
        const auto before = Snapshot(views);
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
    {
        ScopedValue<ZROOM*> binding(EngineData().m_pRoot, nullptr);
        const auto before = Snapshot(views);
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
    {
        auto* otherRoot = Make<ZROOM>("unrelated scene root");
        ScopedValue<ZROOM*> binding(EngineData().m_pRoot, otherRoot);
        const auto before = Snapshot(views);
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
    Run("MainMenuCamera 2");
    EXPECT_EQ(Menu->m_pAnimCamera, Cameras[2]);
}

TEST_F(MainMenuCameraTest, EmptyEngineAndGeomPoolAreHandledWithoutCachedReferences)
{
    ScopedViews views(*Menu);
    Run("MainMenuCamera 0");
    ASSERT_EQ(Menu->m_pAnimCamera, Cameras[0]);
    {
        ScopedValue<ZEngineDataBase*> binding(SysInterface().m_pEngineData, nullptr);
        const auto before = Snapshot(views);
        Run("MainMenuCamera");
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
    {
        ScopedValue<ZGeomBuffer*> binding(ZGeomBuffer::m_Instance, nullptr);
        const auto before = Snapshot(views);
        Run("MainMenuCamera");
        Run("MainMenuCamera 2");
        EXPECT_EQ(Snapshot(views), before);
    }
}
