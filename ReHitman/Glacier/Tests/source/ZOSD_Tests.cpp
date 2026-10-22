#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/ZCheatMenu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3CameraClass.h>
#include <Glacier/Camera/ZCameraSpace.h>
#include <Glacier/Debug/ZMemReadOut.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/Render/Draw/ZRenderDrawD3D.h>
#include <Glacier/Render/Entry/ZRenderEntryGeom.h>
#include <Glacier/Render/Entry/ZRenderEntryLists.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/View/ZRenderView.h>
#include <Glacier/Render/View/ZRenderViewBase.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysMem.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Tests/EngineFixture.h>
#include <bit>
#include <cstring>
#include <limits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    class OSDLineProbe : public ZLINEOBJ
    {
    public:
        using ZLINEOBJ::ZLINEOBJ;
        bool SetText(const char* text) override { m_szTextPtr = text; ++Writes; return true; }
        void Clear() override { m_szTextPtr = ""; ++Clears; }
        void SetAlpha(uint8_t alpha) override { Alpha = alpha; }
        void SetWidth(int width) override { m_iWidth = width; }
        void SetAlignment(uint8_t alignment) override { Alignment = alignment; }
        void Draw(ZDrawBuffer*, ZCameraSpace*, const ZMat3x3&, const ZVector3& position) override
        {
            ++Draws;
            Position = position;
        }
        int Writes = 0;
        int Clears = 0;
        int Draws = 0;
        int Alignment = 0;
        uint8_t Alpha = 255;
        ZVector3 Position;
    };

    class OSDDrawBuffer : public ZDrawBuffer
    {
    public:
        struct Submission
        {
            uint32_t Primitive;
            const SSpriteArray* Array;
            ZVector3 Position;
            uint8_t Priority;
            bool Local;
            uint32_t Mask;
        };
        int GetSizeX() const override { return Width; }
        int GetSizeY() const override { return Height; }
        float ViewAspectXY() const override { return static_cast<float>(Width) / Height; }
        ZRenderEntry* DrawBonesArray(uint32_t, const SBonesArray*) override { ADD_FAILURE(); return nullptr; }
        ZRenderEntry* DrawSpriteArray(uint32_t primitive, const SSpriteArray* array,
            const float*, const float* position, uint8_t priority, bool local, uint32_t mask) override
        {
            EXPECT_LT(Count, 32);
            if (Count < 32)
                Calls[Count++] = {primitive, array, ZVector3(position), priority, local, mask};
            return nullptr;
        }
        Submission Calls[32]{};
        int Count = 0;
        int Width = 640;
        int Height = 480;
    };

    class OSDSceneRender final : public ZRender
    {
    public:
        OSDSceneRender() : ZRender(0, nullptr) {}
        ~OSDSceneRender() override { ZUniMemory::Delete(MainView); }
        IView* FindView(unsigned int id) override
        {
            return MainView && MainView->m_lViewId == id ? MainView : nullptr;
        }
        void Flip() override { ADD_FAILURE() << "Headless fixture must not present frames"; }
        void DrawMouse(int) override { ADD_FAILURE() << "Headless fixture must not draw a mouse"; }
        void UpdateBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); ++Updates; }
        void RemoveBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
        uint32_t Updates = 0;
        ZRenderViewBase* MainView = nullptr;
    };

    class OSDBoundsPrimControl final : public ZPrimControlWintel
    {
    public:
        OSDBoundsPrimControl() : ZPrimControlWintel(false) {}
        bool CalcPrimCenSize(uint32_t primitive, float*, float*, bool includeLights) override
        {
            EXPECT_EQ(primitive, 0u);
            EXPECT_TRUE(includeLights);
            ++Queries;
            return false; // No primitive: retain the real ZSTDOBJ fallback-bounds path.
        }
        uint32_t Queries = 0;
    };

    struct OSDConfigurationState
    {
        void Capture()
        {
            MouseSpeed = CConfiguration::m_fMouseSpeed;
            InitConfig = CConfiguration::m_bInitConfig;
            WideScreen = CConfiguration::m_bWideScreen;
            CheatsEnabled = CConfiguration::m_bCheatsEnabled;
            for (int player = 0; player < CConfiguration::NUMBER_OF_PLAYERS; ++player)
            {
                InvertVertical[player] = CConfiguration::m_bInvertVertical[player];
                InvertHorizontal[player] = CConfiguration::m_bInvertHorizontal[player];
                ControlMode[player] = CConfiguration::m_iControlMode[player];
                AutoSave[player] = CConfiguration::m_bAutoSaveEnabled[player];
            }
        }

        void Restore() const
        {
            CConfiguration::m_fMouseSpeed = MouseSpeed;
            CConfiguration::m_bInitConfig = InitConfig;
            CConfiguration::m_bWideScreen = WideScreen;
            CConfiguration::m_bCheatsEnabled = CheatsEnabled;
            for (int player = 0; player < CConfiguration::NUMBER_OF_PLAYERS; ++player)
            {
                CConfiguration::m_bInvertVertical[player] = InvertVertical[player];
                CConfiguration::m_bInvertHorizontal[player] = InvertHorizontal[player];
                CConfiguration::m_iControlMode[player] = ControlMode[player];
                CConfiguration::m_bAutoSaveEnabled[player] = AutoSave[player];
            }
        }

        float MouseSpeed = 0.0f;
        bool InitConfig = false;
        bool WideScreen = false;
        bool CheatsEnabled = false;
        bool InvertVertical[CConfiguration::NUMBER_OF_PLAYERS]{};
        bool InvertHorizontal[CConfiguration::NUMBER_OF_PLAYERS]{};
        uint32_t ControlMode[CConfiguration::NUMBER_OF_PLAYERS]{};
        bool AutoSave[CConfiguration::NUMBER_OF_PLAYERS]{};
    };

    class OSDSerializationProbe : public ISerializerStream
    {
    public:
        OSDSerializationProbe() : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame) {}
        ~OSDSerializationProbe() override { End(); }
        void Skip() override { ADD_FAILURE(); }
        bool IsSaving() const override { return !Loading; }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { Name = name; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override {}
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType) override {}
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable* object) override
        {
            if (Name && !std::strcmp(Name, "pGeom"))
                Objects[ObjectCount++] = object;
        }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override {}
        void ExchangeData(const char*&) override {}
        void ExchangeData(double&) override {}
        void ExchangeData(float&) override {}
        void ExchangeData(uint8_t&) override {}
        void ExchangeData(int8_t&) override {}
        void ExchangeData(uint16_t&) override {}
        void ExchangeData(int16_t&) override {}
        void ExchangeData(uint32_t&) override {}
        void ExchangeData(int32_t& value) override
        {
            if (Name && !std::strncmp(Name, "m_aActorTensionLevels", 20))
            {
                if (Loading)
                    value = Tensions;
                ++Tensions;
            }
        }
        void ExchangeData(bool& value) override
        {
            if (!Name)
                return;
            if (std::strstr(Name, "Disabled"))
            {
                if (Loading)
                    value = DisabledValues[DisabledCount];
                ObservedDisabled[DisabledCount++] = value;
            }
            else if (!std::strcmp(Name, "m_bDrawActionMenu"))
            {
                if (Loading)
                    value = true;
                ActionFlag = value;
            }
            else if (!std::strcmp(Name, "m_bForcedBriefingIsOver"))
            {
                if (Loading)
                    value = true;
                BriefingFlag = value;
            }
        }
        const char* Name = nullptr;
        bool Loading = false;
        int Tensions = 0;
        int ObjectCount = 0;
        ZSerializable* Objects[2]{};
        int DisabledCount = 0;
        bool DisabledValues[3] = {true, false, true};
        bool ObservedDisabled[3]{};
        bool ActionFlag = false;
        bool BriefingFlag = false;
    };

    class OSDTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGeomBuffer = ZGeomBuffer::m_Instance;
            PreviousEventBuffer = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGeomName = g_pGeomName;
            PreviousBaseGeom = g_pBaseGeom;
            PreviousGame = g_pGameData;
            PreviousSubtitles = CConfiguration::m_bSubtitles;
            PreviousShowOSD = g_lShowOsd;
            PreviousRenderDll = g_pRenderDll;
            ConfigurationState.Capture();
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            // ZHM3GameData constructs menu options, whose ZDefaultOptions base needs configuration.
            PreviousConfiguration = SysInterface().m_pConfiguration;
            Configuration = ZUniMemory::New<CConfiguration>();
            SysInterface().m_pConfiguration = Configuration;
            ASSERT_EQ(SysInterface().GetConfiguration(), Configuration);
            // Keep real scene attachment, supplying only the headless renderer boundary.
            Window = ZUniMemory::New<OSDSceneRender>();
            ASSERT_EQ(SysInterface().WindowFirst, Window);
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 65536, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            auto* rootBase = ZGeomBuffer::Instance().AllocGeom("OSD_TEST_ROOT", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            EngineData().m_pRoot = Root;
            OSD = static_cast<ZOSD*>(Root->CreateGeom("OSD", ZOSD::m_TypeId, false));
            ASSERT_NE(OSD, nullptr);
            ASSERT_GT(Window->Updates, 0u);
            Front = CreateLine("Front");
            Outline = CreateLine("Outline");
            OSD->m_pSubtitles = Front;
            OSD->m_pSubtitleOutline = Outline;
            OSD->m_bTensionDecaying = false;
            OSD->m_bDisguiseTensionCapped = false;
            for (auto& count : OSD->m_aActorTensionLevels)
                count = 0;
            OSD->m_DisguiseSpriteArray.pSpritesRaw = &OSD->m_DisguiseSprite;
            OSD->m_pSpriteResources = Resources;
            for (int index = 0; index < 17; ++index)
                Resources[index] = {static_cast<uint32_t>(1000 + index), 128, 64};
            OSD->m_iTutorialHighlightType = ZOSD::NONE;
            OSD->m_bClearTutorialHint = false;
            OSD->m_bDrawingLocked = false;
            OSD->m_pCompassCamera = Root;
            for (int index = 0; index < 4; ++index)
            {
                OSD->m_apCompassLabels[index] = Front;
                OSD->m_apCompassOutlines[index] = Outline;
            }
            Camera = static_cast<ZHM3CameraClass*>(Root->CreateGeom("MainCamera", ZHM3CameraClass::m_TypeId, false));
            ASSERT_NE(Camera, nullptr);
            Game->m_pMainCamera = Camera;
            Camera->m_vViewPort[0] = Camera->m_vViewPort[1] = 0;
            Camera->m_vViewPort[2] = 640;
            Camera->m_vViewPort[3] = 480;
            PreviousLocale = EngineData().m_pLocaleResources;
            EngineData().m_pLocaleResources = &Locale;
            LocaleInstalled = true;
            SysInterface().m_fActualTime.secs = 0;
            SysInterface().m_fActualTimeDelta = 0.0f;
        }

        void TearDown() override
        {
            // GTest's SEH handler does not unwind test-body stack-local engine events.
            ReleaseSerializationMenus();
            if (LocaleInstalled)
                EngineData().m_pLocaleResources = PreviousLocale;
            DestroyLine(Outline);
            DestroyLine(Front);
            if (Root)
            {
                Root->Delete();
                Root = nullptr;
            }
            EngineData().m_pRoot = nullptr;
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            CConfiguration::m_bSubtitles = PreviousSubtitles;
            g_lShowOsd = PreviousShowOSD;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            ConfigurationState.Restore();
            // ZRender unlinks from WindowFirst before EngineFixture destroys the system.
            ZUniMemory::Delete(Window);
            Window = nullptr;
            EngineFixture::TearDown();
            ZUniMemory::Delete(BoundsRenderDll); // owns BoundsControl
            g_pRenderDll = PreviousRenderDll;
            ZGeomBuffer::m_Instance = PreviousGeomBuffer;
            ZEventBuffer::m_Instance = PreviousEventBuffer;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousGeomName;
            g_pBaseGeom = PreviousBaseGeom;
        }

        void ReleaseSerializationMenus()
        {
            ZUniMemory::Delete(SerializationDrop);
            SerializationDrop = nullptr;
            ZUniMemory::Delete(SerializationAction);
            SerializationAction = nullptr;
            ZUniMemory::Delete(SerializationPickup);
            SerializationPickup = nullptr;
        }

        void PrepareCompassLoad()
        {
            Window->SetSize(640, 480);
            SysInterface().m_lResolution[0] = 640;
            SysInterface().m_lResolution[1] = 480;
            // Supply only the headless view lookup; camera registration/initialization stay real.
            Window->MainView = ZUniMemory::New<ZRenderViewBase>(Window, nullptr, 0u, 0u);
            ASSERT_NE(Window->FindView(0), nullptr);
            EngineData().GetSceneCom()->SetVal("OsdCamera", 0);
            auto* frame = static_cast<ZWINPIC*>(Root->CreateGeom("CompassLoadFrame", ZWINPIC::m_TypeId, false));
            ASSERT_NE(frame, nullptr);
            OSD->m_rSubtitles = Front->GetRef();
            OSD->m_rSubtitleOutline = Outline->GetRef();
            OSD->m_rHealthFrame = frame->GetRef();
            OSD->m_rCompassFrame = frame->GetRef();
            for (int index = 0; index < 8; ++index)
                OSD->m_arCompassLabels[index] = index < 4 ? Front->GetRef() : Outline->GetRef();
            OSD->LoadInit();
            OSD->m_pCompassCamera = nullptr; // Remove the fixture's Root fallback.
        }

        OSDLineProbe* CreateLine(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            return ZUniMemory::New<OSDLineProbe>(name, base);
        }
        static void DestroyLine(OSDLineProbe* line)
        {
            if (!line)
                return;
            auto* base = line->BaseGeom();
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(line);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }

        ZOSD* OSD = nullptr;
        ZROOM* Root = nullptr;
        OSDLineProbe* Front = nullptr;
        OSDLineProbe* Outline = nullptr;
        ZHM3CameraClass* Camera = nullptr;
        ZHM3GameData* Game = nullptr;
        ZGameData* PreviousGame = nullptr;
        OSDSceneRender* Window = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        OSDConfigurationState ConfigurationState;
        ZRenderBaseDll* PreviousRenderDll = nullptr;
        ZRenderBaseDll* BoundsRenderDll = nullptr;
        OSDBoundsPrimControl* BoundsControl = nullptr;
        ZActionMenu* SerializationPickup = nullptr;
        ZActionMenu* SerializationAction = nullptr;
        ZDropDisplay* SerializationDrop = nullptr;
        bool LocaleInstalled = false;
        ZGeomBuffer* PreviousGeomBuffer = nullptr;
        ZEventBuffer* PreviousEventBuffer = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        bool PreviousSubtitles = false;
        int PreviousShowOSD = 1;
        ResourceCollection Locale;
        ResourceCollection* PreviousLocale = nullptr;
        const char* PreviousGeomName = nullptr;
        ZBaseGeom* PreviousBaseGeom = nullptr;
        ZOSD::SSpriteResource Resources[17]{};
    };

    class OSDProjectionRender final : public ZRenderWintelD3D
    {
    public:
        OSDProjectionRender() : ZRenderWintelD3D(0, nullptr) {}
        float PixelAspectXY() override { ++PixelAspectQueries; return PixelAspect; }
        float ScreenAspectXY() override { ++ScreenAspectQueries; return ZRender::ScreenAspectXY(); }
        float PixelAspect = 1.0f;
        int PixelAspectQueries = 0;
        int ScreenAspectQueries = 0;
    };

    struct OSDProjectionMemory
    {
        ZSysMem SysMem;
        // The readout constructor registers itself but leaves bookkeeping uninitialized.
        alignas(ZMemReadOut) unsigned char ReadoutStorage[sizeof(ZMemReadOut)]{};
        ZMemReadOut* Readout{znew_placement(reinterpret_cast<ZMemReadOut*>(ReadoutStorage))};

        ~OSDProjectionMemory()
        {
            SysMem.RemoveDebugHandler(Readout);
            Readout->~ZMemReadOut();
        }
    };

    class OSDProjectionTest : public OSDTest
    {
    protected:
        void SetUp() override
        {
            ASSERT_FALSE(ISysMem::Exists());
            ASSERT_FALSE(ZMemReadOut::Exists());
            // This pool outlives the fixture: allocate it before scoped SysMem so its
            // atexit destructor uses the same fallback allocator that created its buffer.
            (void)ZStringMemoryManager::Instance();
            // BeginFrame uses the real memory-color singleton; keep allocation ownership
            // consistent from base-fixture setup through all renderer/geometry teardown.
            Memory = znew_placement(reinterpret_cast<OSDProjectionMemory*>(MemoryStorage));
            BaseSetupStarted = true;
            OSDTest::SetUp();
            if (::testing::Test::HasFatalFailure())
                return;
            PreviousShared = ZSharedResourcesD3D::g_pInstance;
            ZSharedResourcesD3D::g_pInstance = nullptr;
            SharedIsolated = true;
            // Construction only: no window/device initialization or GPU allocation.
            ProjectionRender = ZUniMemory::New<OSDProjectionRender>();
            Draw = ZSharedResourcesD3D::g_pInstance->m_pRenderDrawShared;
            ProjectionCamera = static_cast<ZCAMERA*>(Root->CreateGeom(
                "HUDProjectionCamera", ZCAMERA::m_TypeId, false));
            ASSERT_NE(ProjectionCamera, nullptr);
            ZMat3x3 transform;
            mreset(transform.data);
            ProjectionCamera->SetRootTM(transform, ZVector3(0, 0, 0));
            ProjectionCamera->CameraCon = 0x298020u;
            ProjectionCamera->FOV = 0.7853981852531433f;
            ProjectionCamera->Near = 1.0f;
            ProjectionCamera->Far = 3000.0f;
            ProjectionCamera->m_fViewAspect = 1.0f;
            ProjectionCamera->m_viewport = ZVector4(0, 0, 1, 1);
            // Use a real preinstalled camera entry, leaving only GPU setup out of this path.
            const ZRenderEntryGeomCreateInfo info{nullptr, ProjectionCamera->BaseGeom(), 0u};
            auto* entry = ZUniMemory::New<ZRenderEntryGeom>(info);
            ProjectionCamera->BaseGeom()->m_lDrawId = 1;
            Draw->m_apRenderEntryLookup[1] = entry;
            Draw->m_apRenderEntries[0] = entry;
            Draw->m_lRenderEntriesCount = 1;
        }

        void TearDown() override
        {
            if (Draw)
            {
                Draw->Flush();
                Draw->m_Views.Clear();
            }
            ZUniMemory::Delete(View);
            ZUniMemory::Delete(ProjectionRender);
            if (SharedIsolated)
            {
                ZUniMemory::Delete(ZSharedResourcesD3D::g_pInstance);
                ZSharedResourcesD3D::g_pInstance = PreviousShared;
            }
            if (BaseSetupStarted)
                OSDTest::TearDown();
            if (Memory)
            {
                Memory->~OSDProjectionMemory();
                Memory = nullptr;
            }
        }

        void CheckHealthProjection(int width, int height, float pixelAspect)
        {
            ProjectionRender->SetSize(width, height);
            ProjectionRender->PixelAspect = pixelAspect;
            View = ZUniMemory::New<ZRenderView>(ProjectionRender, Draw, 0u, 666u);
            View->m_Cameras.Add(&ProjectionCamera, 0);
            ZRenderViewBase* view = View;
            Draw->m_Views.Add(&view, 0);
            ProjectionRender->PixelAspectQueries = ProjectionRender->ScreenAspectQueries = 0;

            Draw->BeginFrame();
            EXPECT_EQ(ProjectionRender->PixelAspectQueries, 1);
            EXPECT_EQ(ProjectionRender->ScreenAspectQueries, 0);
            EXPECT_FLOAT_EQ(ProjectionCamera->m_vScale.y,
                static_cast<float>(width) / (height * pixelAspect));
            EXPECT_EQ(ProjectionCamera->ScrSize, ZVector2(width, height));
            EXPECT_NE(Draw->m_apRenderEntryLookup[1]->m_lControl & ZRenderEntry::RE_NOTIFIED, 0u);

            ZCameraSpace camera{};
            camera = ProjectionCamera;
            ZMat4x4 projection;
            ProjectionRender->CreateFrustumFromCameraSpace(&projection, &camera, View->Viewport(), true, false);
            SysInterface().m_lResolution[0] = width;
            SysInterface().m_lResolution[1] = height;
            OSD->InitElementPositions();
            Resources[5].m_iWidth = Resources[5].m_iHeight = 64;
            OSD->CreateSprite(5, OSD->m_HealthSpriteArray, OSD->m_HealthSprite, 8, 38, 1);
            OSD->m_bDrawOSD = false;
            OSD->m_bDrawingLocked = true;
            g_lShowOsd = 1;
            OSDDrawBuffer buffer;
            buffer.Width = width;
            buffer.Height = height;
            ASSERT_TRUE(OSD->DrawBufferViewUpdate(&buffer, &camera));
            ASSERT_EQ(buffer.Count, 1);
            const auto& call = buffer.Calls[0];
            ASSERT_EQ(call.Array, &OSD->m_HealthSpriteArray);
            ASSERT_EQ(call.Array->pSpritesRaw, &OSD->m_HealthSprite);
            EXPECT_EQ(call.Primitive, Resources[5].m_lPrimitive);
            EXPECT_TRUE(call.Local);
            EXPECT_EQ(call.Priority, 11);
            EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 1.0f);

            // Shader recovered from the dump: mul(IN.v4Position, m44Proj).
            // Evaluate the submitted raw quad, not a separately invented camera-space scale.
            const auto& sprite = *call.Array->pSpritesRaw;
            for (int i = 0; i < 4; ++i)
            {
                SCOPED_TRACE(i);
                const float point[4] = {
                    call.Position.x + sprite.vertex[i].x * sprite.fScale.x,
                    call.Position.y + sprite.vertex[i].y * sprite.fScale.y,
                    call.Position.z + sprite.vertex[i].z, 1.0f};
                float clip[4]{};
                for (int column = 0; column < 4; ++column)
                    for (int row = 0; row < 4; ++row)
                        clip[column] += point[row] * projection.data[row * 4 + column];
                ASSERT_GT(clip[3], 0.0f);
                EXPECT_GE(clip[2], 0.0f);
                EXPECT_LE(clip[2], clip[3]);
                const float x = (clip[0] / clip[3] + 1.0f) * width * 0.5f;
                const float y = (1.0f - clip[1] / clip[3]) * height * 0.5f;
                EXPECT_NEAR(x, 61.5f + sprite.vertex[i].x * 8.0f, 0.002f);
                EXPECT_NEAR(y, height - 58.5f - sprite.vertex[i].y * 38.0f, 0.002f);
                EXPECT_GE(x, 0.0f);
                EXPECT_LT(x, width);
                EXPECT_GE(y, 0.0f);
                EXPECT_LT(y, height);
            }
        }

        alignas(OSDProjectionMemory) unsigned char MemoryStorage[sizeof(OSDProjectionMemory)]{};
        OSDProjectionMemory* Memory = nullptr;
        bool BaseSetupStarted = false;
        ZSharedResourcesD3D* PreviousShared = nullptr;
        OSDProjectionRender* ProjectionRender = nullptr;
        ZRenderDrawD3D* Draw = nullptr;
        ZRenderView* View = nullptr;
        ZCAMERA* ProjectionCamera = nullptr;
        bool SharedIsolated = false;
    };
}

TEST_F(OSDTest, RegistersPcIdentityAndPreservesNativeLayout)
{
    EXPECT_EQ(sizeof(ZOSD), 0x8FCu);
    EXPECT_EQ(sizeof(ZSTDOBJ), 0x10u);
    EXPECT_EQ(ZOSD::m_TypeId, 0x200427u);
    EXPECT_NE(ZGEOM::GetFactory().Find(ZOSD::m_TypeId), nullptr);
    EXPECT_EQ(OSD->GetOldClassInfo(), ZOSD::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    OSD->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, OSD->GetObjectId());
    EXPECT_EQ(id, ZOSD::m_Id);
    EXPECT_EQ(mask, ZOSD::m_Mask);
    EXPECT_EQ(&OSD->GetProperties(), &ZOSD::Info);
    EXPECT_EQ(ZOSD::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZOSD::Info.Name, nullptr);
}

TEST_F(OSDTest, VirtualDrawBufferControlOptsIntoPcSlot53)
{
    const ZGEOM* geom = OSD;
    EXPECT_TRUE(geom->WantDrawBufferControl());
}

TEST_F(OSDTest, RenderEntrySchedulesOsdForPerViewDrawUpdates)
{
    const ZRenderEntryGeomCreateInfo info{nullptr, OSD->BaseGeom(), 0u};
    ZRenderEntryGeom entry(info);
    EXPECT_NE(entry.m_lGeomListsControl & (1u << ZRenderEntryLists::LT_DRAWUPDATE), 0u);

    ZRenderEntryLists frameLists;
    ZRenderEntryLists viewLists;
    frameLists.m_pViewList = &viewLists;
    viewLists.m_pParent = &frameLists;
    frameLists.Add(&entry);
    frameLists.Add(&entry);

    auto* frameUpdates = frameLists.GetList(ZRenderEntryLists::LT_DRAWUPDATE);
    ASSERT_EQ(frameUpdates->Count(), 1u);
    EXPECT_EQ(*frameUpdates->Get(0), &entry);
    auto* viewUpdates = viewLists.GetList(ZRenderEntryLists::LT_DRAWUPDATE);
    ASSERT_EQ(viewUpdates->Count(), 1u);
    EXPECT_EQ(*viewUpdates->Get(0), &entry);
    EXPECT_EQ((*viewUpdates->Get(0))->GetBaseGeom()->GetGeom(), OSD);
}

TEST_F(OSDTest, ConstructorPublishesNativeDefaultsAndAudioInterface)
{
    EXPECT_EQ(Game->m_OSD, OSD);
    EXPECT_EQ(&Game->GetAudioOSDInterface(), &OSD->m_SoundDef);
    EXPECT_TRUE(OSD->m_bInitProjection);
    EXPECT_TRUE(OSD->m_bDrawOSD);
    EXPECT_TRUE(OSD->m_bShowWeaponDisplay);
    EXPECT_TRUE(OSD->m_bSubtitleAutoClear);
    EXPECT_FALSE(OSD->m_bSubtitlesActive);
    EXPECT_FALSE(OSD->m_bCrosshairVisible);
    EXPECT_FALSE(OSD->m_bEventsInitialized);
    EXPECT_EQ(OSD->m_iWeaponSprite, 18);
    EXPECT_EQ(OSD->m_fCurrentHitpointsFactor, 1.0f);
    EXPECT_EQ(OSD->m_fHealthBarScaleX, 0.0f);
    EXPECT_EQ(OSD->m_fHealthBarScaleY, 0.0f);
    EXPECT_EQ(OSD->m_fPixelScaleX, 0.0f);
    EXPECT_EQ(OSD->m_fPixelScaleY, 0.0f);
    EXPECT_EQ(OSD->m_fDrawBufferWidth, 0.0f);
    EXPECT_EQ(OSD->m_fDrawBufferHeight, 0.0f);
    EXPECT_EQ(OSD->m_vProjectionOrigin, ZVector3(0, 0, 0));
    EXPECT_EQ(OSD->m_fTargetTension, 0.0f);
    EXPECT_EQ(OSD->m_fTargetDisguise, 0.0f);
}

TEST_F(OSDTest, HasExact37UnnamedPcPropertyOffsetsAndFilters)
{
    constexpr uintptr_t offsets[] = {
        0x1D, 0x48, 0x4C, 0x74, 0x7C, 0x88, 0x94, 0x9C, 0xA0, 0xB0,
        0xB8, 0xBC, 0xC4, 0xC8, 0xCC, 0xD0, 0xD4, 0xD8, 0xDC, 0xE0, 0xE4,
        0x15C, 0x160, 0x164, 0x168, 0x184, 0x188, 0x18C, 0x190, 0x194,
        0x1A4, 0x1B8, 0x1CC, 0x1E0, 0x1F4, 0x1FC, 0x6B8};
    auto* node = ZOSD::Info.First;
    for (const auto offset : offsets)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        const auto* property = reinterpret_cast<const RTP::ZDataProperty<uint32_t>*>(node);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offset);
        const bool runtime = offset == 0x1D || offset == 0x7C || offset == 0x88 || offset == 0x9C ||
            offset == 0xA0 || offset == 0xB8 || (offset >= 0x15C && offset <= 0x190);
        EXPECT_EQ(node->m_Filter, runtime ? 2u : 1u);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(OSDTest, DrawLockMatchesPcOverrideRules)
{
    OSD->DrawOSD(false, true, false);
    OSD->DrawOSD(true, false, false);
    EXPECT_FALSE(OSD->m_bDrawOSD);
    EXPECT_TRUE(OSD->m_bDrawingLocked);
    OSD->DrawOSD(true, false, true);
    EXPECT_TRUE(OSD->m_bDrawOSD);
    EXPECT_FALSE(OSD->m_bDrawingLocked);
    OSD->DrawOSD(false, true, false);
    OSD->DrawOSD(false, false, false);
    EXPECT_FALSE(OSD->m_bDrawingLocked);
}

TEST_F(OSDTest, ClassInitDisablesSecurityOverlay)
{
    OSD->ClassInit();
    EXPECT_EQ(OSD->m_fSecOverlayLeft, -1.0f);
    EXPECT_EQ(OSD->m_fSecOverlayTop, 0.0f);
    EXPECT_EQ(OSD->m_fSecOverlayRight, 0.0f);
    EXPECT_EQ(OSD->m_fSecOverlayBottom, 0.0f);
}

TEST_F(OSDTest, LoadInitResolvesTypedSceneReferencesInPcCardinalOrder)
{
    auto* frame = static_cast<ZWINPIC*>(Root->CreateGeom("HealthFrame", ZWINPIC::m_TypeId, false));
    OSD->m_rSubtitles = Front->GetRef();
    OSD->m_rSubtitleOutline = Outline->GetRef();
    OSD->m_rHealthFrame = frame->GetRef();
    OSD->m_rCompassFrame = frame->GetRef();
    for (int index = 0; index < 8; ++index)
        OSD->m_arCompassLabels[index] = index == 2 || index == 6 ? Outline->GetRef() : Front->GetRef();
    OSD->LoadInit();
    EXPECT_EQ(OSD->m_pSubtitles, Front);
    EXPECT_EQ(OSD->m_pSubtitleOutline, Outline);
    EXPECT_EQ(OSD->m_pHealthFrame, frame);
    EXPECT_EQ(OSD->m_pCompassFrame, frame);
    EXPECT_EQ(OSD->m_apCompassLabels[0], Front);
    EXPECT_EQ(OSD->m_apCompassLabels[1], Outline);
    EXPECT_EQ(OSD->m_apCompassLabels[2], Front);
    EXPECT_EQ(OSD->m_apCompassOutlines[1], Outline);
}

TEST_F(OSDTest, CreatesScreenPlaneRawSpritesAndAtlasCoordinates)
{
    SSpriteArray array{};
    SSpriteArrayElementRaw sprite{};
    OSD->CreateSprite(5, array, sprite, 8.0f, 38.0f, 1);
    EXPECT_EQ(array.lNumSprites, 1u);
    EXPECT_EQ(array.pSpritesRaw, &sprite);
    EXPECT_EQ(sprite.vertex[0], ZVector3(0, 0, 0));
    EXPECT_EQ(sprite.vertex[1], ZVector3(1, 0, 0));
    EXPECT_EQ(sprite.vertex[2], ZVector3(1, 1, 0));
    EXPECT_EQ(sprite.vertex[3], ZVector3(0, 1, 0));
    EXPECT_EQ(sprite.uv[2], 8.0f / 128.0f);
    EXPECT_EQ(sprite.uv[1], 38.0f / 64.0f);
    for (const auto color : sprite.lColor)
        EXPECT_EQ(color, 0xFFFFFFFFu);
}

TEST_F(OSDTest, ZeroTextureDimensionsKeepRequestedUvExtents)
{
    Resources[5].m_iWidth = Resources[5].m_iHeight = 0;
    SSpriteArray array{};
    SSpriteArrayElementRaw sprite{};
    OSD->CreateSprite(5, array, sprite, 8.0f, 38.0f, 1);
    EXPECT_EQ(sprite.uv[2], 8.0f);
    EXPECT_EQ(sprite.uv[1], 38.0f);
}

TEST_F(OSDTest, CrosshairChoosesAllFourAtlasQuadrantsAndIgnoresColor)
{
    for (int type = 1; type <= 4; ++type)
    {
        OSD->m_CrosshairSprite.lColor[0] = 0x12345678;
        OSD->SetCrosshair(type, 0);
        EXPECT_TRUE(OSD->m_bCrosshairVisible);
        EXPECT_EQ(OSD->m_CrosshairSprite.uv[0], ((type - 1) % 2) * 0.5f);
        EXPECT_EQ(OSD->m_CrosshairSprite.uv[5], type > 2 ? 0.5f : 0.0f);
        EXPECT_EQ(OSD->m_CrosshairSprite.lColor[0], 0x12345678u);
    }
    OSD->SetCrosshair(0, 0);
    EXPECT_FALSE(OSD->m_bCrosshairVisible);
    OSD->SetCrosshair(5, 0);
    EXPECT_FALSE(OSD->m_bCrosshairVisible);
}

TEST_F(OSDTest, CrosshairTracksActualViewportAndNativePositiveYOffset)
{
    Camera->m_vViewPort[0] = 100;
    Camera->m_vViewPort[1] = 40;
    Camera->m_vViewPort[2] = 500;
    Camera->m_vViewPort[3] = 240;
    OSD->UpdateCrosshair();
    EXPECT_EQ(OSD->m_vCrosshairPosition, ZVector3(284.0f, 156.0f, 0.0f));
}

TEST_F(OSDTest, HealthUpdatesUvsNotUnitQuadVerticesAndPreservesNegativeInput)
{
    OSD->m_fHealthBarScaleX = 0.25f;
    OSD->m_fHealthBarScaleY = 0.5f;
    OSD->m_HealthSprite.uv[1] = 1.0f;
    OSD->m_HealthSprite.vertex[1] = ZVector3(1, 0, 0);
    EXPECT_EQ(OSD->SetHitpoints(50), 50);
    EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 0.5f);
    EXPECT_FLOAT_EQ(OSD->m_HealthSprite.uv[5], 1.0f - 9.5f);
    EXPECT_EQ(OSD->m_HealthSprite.uv[7], OSD->m_HealthSprite.uv[5]);
    EXPECT_EQ(OSD->m_HealthSprite.vertex[1], ZVector3(1, 0, 0));
    EXPECT_EQ(OSD->m_HealthSprite.fScale.x, 2.0f);
    OSD->SetHitpoints(-1);
    EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 0.5f);
    OSD->SetHitpoints(101);
    EXPECT_EQ(OSD->m_fCurrentHitpointsFactor, 1.0f);
}

TEST_F(OSDTest, TensionPriorityCountersRaiseOnlyAtHighestInterest)
{
    OSD->SetTension(4);
    EXPECT_EQ(OSD->m_fTargetTension, 100.0f);
    EXPECT_EQ(OSD->m_aActorTensionLevels[4], 1);
    OSD->SetTension(2);
    EXPECT_EQ(OSD->m_fTargetTension, 100.0f);
    OSD->IncreaseTension(2, -10.0f);
    EXPECT_EQ(OSD->m_fTargetTension, 100.0f);
    OSD->ReleaseTension(4);
    OSD->SetTension(2);
    EXPECT_EQ(OSD->m_fTargetTension, 30.0f);
    OSD->SetTensionf(80.0f);
    OSD->SetTensionf(20.0f);
    EXPECT_EQ(OSD->m_fTargetTension, 80.0f);
    OSD->SetTensionf(200.0f);
    EXPECT_EQ(OSD->m_fTargetTension, 100.0f);
}

TEST_F(OSDTest, TensionAdvancesFixedStepsAndPublishesGameState)
{
    OSD->m_fTargetTension = 60.0f;
    OSD->UpdateTension();
    EXPECT_EQ(OSD->m_fDisplayedTension, 2.0f);
    EXPECT_EQ(Game->m_fTension, 60.0f);
    EXPECT_EQ(Game->m_fTensionDelta, 58.0f);
    SysInterface().m_fActualTime.secs = 4096;
    OSD->m_fTargetTension = 0.0f;
    OSD->UpdateTension();
    EXPECT_EQ(OSD->m_fDisplayedTension, 0.0f);
    EXPECT_EQ(OSD->m_fLastTensionDecreaseTime, 4.0f);
}

TEST_F(OSDTest, TensionDecayAndNativeDisplayClamps)
{
    OSD->m_bTensionDecaying = true;
    OSD->m_fTargetTension = 100.0f;
    OSD->m_fDisplayedTension = 99.0f;
    OSD->UpdateTension();
    EXPECT_FLOAT_EQ(OSD->m_fTargetTension, 100.0f * 0.99800003f);
    EXPECT_EQ(OSD->m_fDisplayedTension, 100.0f);
    OSD->m_fTargetTension = 1.0f;
    OSD->m_fDisplayedTension = 1.0f;
    OSD->UpdateTension();
    EXPECT_EQ(OSD->m_fTargetTension, 0.0f);
    EXPECT_EQ(OSD->m_fDisplayedTension, 0.0f);
}

TEST_F(OSDTest, DisguiseUsesVerifiedRisingAndFallingHalfStepsAndColors)
{
    OSD->m_fTargetDisguise = 100.0f;
    OSD->UpdateDisguiseBar();
    EXPECT_EQ(OSD->m_fDisplayedDisguise, 0.5f);
    EXPECT_EQ(OSD->m_DisguiseSprite.lColor[0], 0xFF00AE09u);
    OSD->m_fDisplayedDisguise = 60.0f;
    OSD->m_fTargetDisguise = 70.0f;
    OSD->UpdateDisguiseBar();
    EXPECT_EQ(OSD->m_fDisplayedDisguise, 60.5f);
    EXPECT_EQ(OSD->m_DisguiseSprite.lColor[0], 0xFFE9C616u);
    OSD->m_fDisplayedDisguise = 90.0f;
    OSD->m_fTargetDisguise = 0.0f;
    OSD->UpdateDisguiseBar();
    EXPECT_EQ(OSD->m_fDisplayedDisguise, 89.5f);
    for (const auto color : OSD->m_DisguiseSprite.lColor)
        EXPECT_EQ(color, 0xFFDA0000u);
}

TEST_F(OSDTest, DisguiseCapsTensionContributionButDoesNotLowerExistingBar)
{
    OSD->m_bDisguiseTensionCapped = true;
    OSD->m_fDisplayedTension = 100.0f;
    OSD->UpdateDisguiseBar();
    EXPECT_EQ(OSD->m_fDisplayedDisguise, 59.5f);
    OSD->m_fDisplayedDisguise = 80.0f;
    OSD->UpdateDisguiseBar();
    EXPECT_EQ(OSD->m_fDisplayedDisguise, 79.5f);
}

TEST_F(OSDTest, VisibilityDecaysAndMovesInBothDirectionsWithTwoPointDeadband)
{
    OSD->m_fTargetVisibility = 80.0f;
    OSD->UpdateVisibilityBar();
    EXPECT_EQ(OSD->m_fDisplayedVisibility, 2.0f);
    EXPECT_FLOAT_EQ(OSD->m_fTargetVisibility, 80.0f * 0.99000001f);
    OSD->m_fTargetVisibility = 0.0f;
    OSD->UpdateVisibilityBar();
    EXPECT_EQ(OSD->m_fDisplayedVisibility, 0.0f);
    OSD->m_fDisplayedVisibility = 1.5f;
    OSD->UpdateVisibilityBar();
    EXPECT_EQ(OSD->m_fDisplayedVisibility, 1.5f);
}

TEST_F(OSDTest, UnorderedDecayTargetsFollowVerifiedX87Branches)
{
    OSD->m_fTargetVisibility = std::numeric_limits<float>::quiet_NaN();
    OSD->m_fDisplayedVisibility = 5.0f;
    OSD->UpdateVisibilityBar();
    EXPECT_EQ(OSD->m_fTargetVisibility, 0.0f);
    EXPECT_EQ(OSD->m_fDisplayedVisibility, 3.0f);
    OSD->m_fTargetDisguise = std::numeric_limits<float>::quiet_NaN();
    OSD->m_fDisplayedDisguise = 10.0f;
    OSD->UpdateDisguiseBar();
    EXPECT_EQ(OSD->m_fTargetDisguise, 0.0f);
    EXPECT_EQ(OSD->m_fDisplayedDisguise, 9.5f);
}

TEST_F(OSDTest, SubtitleUsesActualClockAndLengthBasedDuration)
{
    CConfiguration::m_bSubtitles = true;
    SysInterface().m_fActualTime.secs = 3072;
    ASSERT_TRUE(OSD->SetSubtitle("1234567890", 0.0f));
    EXPECT_STREQ(Front->GetText(), "1234567890");
    EXPECT_STREQ(Outline->GetText(), Front->GetText());
    EXPECT_EQ(OSD->m_fSubtitleDuration, 2.5f);
    EXPECT_EQ(OSD->m_fSubtitleStartTime, 3.0f);
    EXPECT_TRUE(OSD->m_bSubtitleFadingIn);
    EXPECT_EQ(Front->Alpha, 0);
    EXPECT_EQ(Outline->Alpha, 0);
}

TEST_F(OSDTest, SubtitleDisabledOrEmptyStartsNativeFadeOut)
{
    CConfiguration::m_bSubtitles = false;
    EXPECT_FALSE(OSD->SetSubtitle("text", 5.0f));
    EXPECT_EQ(OSD->m_fSubtitleFade, 0.99000001f);
    EXPECT_FALSE(OSD->m_bSubtitleFadingIn);
    CConfiguration::m_bSubtitles = true;
    EXPECT_FALSE(OSD->SetSubtitle(nullptr, 5.0f));
    EXPECT_FALSE(OSD->SetSubtitle("", 5.0f));
    EXPECT_EQ(OSD->m_fSubtitleDuration, 0.0f);
}

TEST_F(OSDTest, SubtitleFadeInHoldsAtOneThenExpiresAndClearsBothObjects)
{
    CConfiguration::m_bSubtitles = true;
    ASSERT_TRUE(OSD->SetSubtitle("text", 1.0f));
    SysInterface().m_fActualTimeDelta = 0.1f;
    OSD->UpdateSubtitles();
    EXPECT_EQ(OSD->m_fSubtitleFade, 1.0f);
    EXPECT_EQ(Front->Alpha, 254);
    OSD->UpdateSubtitles();
    EXPECT_TRUE(OSD->m_bSubtitlesActive);
    SysInterface().m_fActualTime.secs = 1025;
    OSD->UpdateSubtitles();
    EXPECT_FALSE(OSD->m_bSubtitlesActive);
    EXPECT_EQ(Front->Clears, 1);
    EXPECT_EQ(Outline->Clears, 1);
    EXPECT_EQ(Front->Alpha, 0);
}

TEST_F(OSDTest, SubtitleExpiryCanBeSuppressedWithoutStoppingFadeIn)
{
    CConfiguration::m_bSubtitles = true;
    ASSERT_TRUE(OSD->SetSubtitle("text", 1.0f));
    OSD->m_bSubtitleAutoClear = false;
    SysInterface().m_fActualTime.secs = 10000;
    SysInterface().m_fActualTimeDelta = 0.1f;
    OSD->UpdateSubtitles();
    EXPECT_TRUE(OSD->m_bSubtitlesActive);
    EXPECT_EQ(OSD->m_fSubtitleFade, 1.0f);
}

TEST_F(OSDTest, InitPositionsUsesResolutionAndReordersCardinalRows)
{
    SysInterface().m_lResolution[0] = 640;
    SysInterface().m_lResolution[1] = 480;
    OSD->m_apCompassLabels[0] = Front;
    OSD->m_apCompassLabels[2] = Outline;
    OSD->InitElementPositions();
    EXPECT_EQ(Front->Alignment, 17);
    EXPECT_EQ(Front->m_iWidth, 496);
    EXPECT_EQ(Front->m_iLineSpacing, -5);
    EXPECT_EQ(OSD->m_vSubtitlePosition, ZVector3(48, 380, 0));
    EXPECT_EQ(OSD->m_vWeaponDisplayPosition, ZVector3(428, 381, 0));
    EXPECT_EQ(OSD->m_vWeaponSpritePosition, ZVector3(532, 381, 0));
    EXPECT_EQ(OSD->m_apCompassLabels[0], Outline);
    EXPECT_EQ(OSD->m_apCompassLabels[2], Front);
    EXPECT_EQ(OSD->m_pActionMenuPos, ZVector3(-200, -100, 0));
    EXPECT_EQ(OSD->m_pCheatsPos, ZVector3(200, 100, 0));
}

TEST_F(OSDTest, WindowPriorityRegistersTargetCameraAndInitializesScreenSize)
{
    Window->SetSize(640, 480);
    ASSERT_EQ(Game->m_pMainCamera, Camera);
    ASSERT_EQ(Window->GetCameraList()->Count(), 0);
    ASSERT_EQ(Camera->m_SubWindow, nullptr);
    ASSERT_FLOAT_EQ(Camera->ScrSize.x, 0.0f);
    ASSERT_FLOAT_EQ(Camera->ScrSize.y, 0.0f);

    Camera->SetTargetSubWindow(1);
    EXPECT_EQ(Camera->m_SubWindow, Window);
    EXPECT_EQ(Window->GetCameraList()->Count(), 0);
    EXPECT_FLOAT_EQ(Camera->ScrSize.x, 0.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.y, 0.0f);

    Camera->SetWindowListPri(17);
    EXPECT_EQ(Camera->CameraListPri, 17);
    ASSERT_EQ(Window->GetCameraList()->Count(), 1);
    EXPECT_TRUE(Window->GetCameraList()->Exists(Camera->GetRef()));
    EXPECT_EQ(Window->GetCamera(0), Camera->GetRef());
    EXPECT_FLOAT_EQ(Camera->ScrSize.x, 640.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.y, 480.0f);
}

TEST_F(OSDTest, WindowPriorityWithoutTargetStoresValueWithoutRegisteringCamera)
{
    Window->SetSize(640, 480);
    Camera->SetTargetSubWindow(0);
    ASSERT_EQ(Camera->m_SubWindow, nullptr);
    Camera->SetWindowListPri(-7);
    EXPECT_EQ(Camera->CameraListPri, -7);
    EXPECT_EQ(Window->GetCameraList()->Count(), 0);
    EXPECT_FALSE(Window->GetCameraList()->Exists(Camera->GetRef()));
    EXPECT_FLOAT_EQ(Camera->ScrSize.x, 0.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.y, 0.0f);

    Camera->SetTargetSubWindow(1);
    EXPECT_EQ(Camera->m_SubWindow, Window);
    EXPECT_EQ(Camera->CameraListPri, -7);
    EXPECT_EQ(Window->GetCameraList()->Count(), 0);
    EXPECT_FLOAT_EQ(Camera->ScrSize.x, 0.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.y, 0.0f);
}

TEST_F(OSDTest, RepeatedWindowPrioritiesKeepOneCameraAndItsFirstSortAndInitialization)
{
    Window->SetSize(640, 480);
    Camera->SetTargetSubWindow(1);
    Camera->SetWindowListPri(10);
    auto* cameras = Window->GetCameraList();
    ASSERT_EQ(cameras->Count(), 1);
    ASSERT_FLOAT_EQ(Camera->ScrSize.x, 640.0f);
    ASSERT_FLOAT_EQ(Camera->ScrSize.y, 480.0f);
    auto* firstEntry = cameras->GetRefPtrNr(0);
    ASSERT_NE(firstEntry, nullptr);
    ASSERT_FLOAT_EQ(cameras->GetSort(firstEntry), 10.0f);

    Window->SetSize(800, 600);
    constexpr int priorities[] = {30, -5, 30};
    for (const int priority : priorities)
    {
        Camera->SetWindowListPri(priority);
        EXPECT_EQ(Camera->CameraListPri, priority);
        ASSERT_EQ(cameras->Count(), 1);
        EXPECT_EQ(Window->GetCamera(0), Camera->GetRef());
        EXPECT_EQ(cameras->GetRefPtrNr(0), firstEntry);
        EXPECT_FLOAT_EQ(cameras->GetSort(cameras->GetRefPtrNr(0)), 10.0f);
        EXPECT_FLOAT_EQ(Camera->ScrSize.x, 640.0f);
        EXPECT_FLOAT_EQ(Camera->ScrSize.y, 480.0f);
    }
}

TEST_F(OSDTest, RendererAddCameraUpdatesExistingPriorityWithoutReinsertingOrReinitializing)
{
    Window->SetSize(640, 480);
    Window->AddCamera(Camera, 0, 10.0f);
    auto* cameras = Window->GetCameraList();
    ASSERT_EQ(cameras->Count(), 1);
    ASSERT_FLOAT_EQ(Camera->ScrSize.x, 640.0f);
    ASSERT_FLOAT_EQ(Camera->ScrSize.y, 480.0f);
    auto* firstEntry = cameras->GetRefPtrNr(0);
    ASSERT_NE(firstEntry, nullptr);

    Window->SetSize(800, 600);
    // Unlike the setter, this call must itself write CameraListPri even for an existing ref.
    Window->AddCamera(Camera, 0, -12.0f);
    EXPECT_EQ(Camera->CameraListPri, -12);
    ASSERT_EQ(cameras->Count(), 1);
    EXPECT_EQ(Window->GetCamera(0), Camera->GetRef());
    EXPECT_EQ(cameras->GetRefPtrNr(0), firstEntry);
    EXPECT_FLOAT_EQ(cameras->GetSort(cameras->GetRefPtrNr(0)), 10.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.x, 640.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.y, 480.0f);
}

TEST_F(OSDTest, LoadInit2FindsPriorityRegisteredMainCameraBeforeCompassAndFrameUpdates)
{
    ASSERT_NO_FATAL_FAILURE(PrepareCompassLoad());
    ASSERT_EQ(Game->m_pMainCamera, Camera);
    ASSERT_EQ(Window->GetCameraList()->Count(), 0);
    ASSERT_EQ(OSD->m_pCompassCamera, nullptr);
    ASSERT_NE(Window->FindView(0), nullptr);
    Camera->SetTargetSubWindow(1);
    Camera->SetWindowListPri(10);
    ZMat3x3 transform;
    mreset(transform.data);
    Camera->SetRootTM(transform, ZVector3(0, 0, 0));

    OSD->LoadInit2();
    ASSERT_EQ(OSD->m_pCompassCamera, Camera);
    EXPECT_EQ(OSD->m_pOSDCamera, nullptr);
    EXPECT_FLOAT_EQ(OSD->m_fScreenWidth, 640.0f);
    EXPECT_FLOAT_EQ(OSD->m_fScreenHeight, 480.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.x, 640.0f);
    EXPECT_FLOAT_EQ(Camera->ScrSize.y, 480.0f);
    OSD->UpdateCompass();
    EXPECT_FLOAT_EQ(OSD->m_fCompassTextureOffset, 63.0f / 64.0f);
    EXPECT_FLOAT_EQ(OSD->m_CompassSprite.uv[0], 63.0f / 64.0f);
    EXPECT_FLOAT_EQ(OSD->m_avCompassLabelPositions[0].x, OSD->m_fCompassCenterX - 63.0f);

    OSD->m_fCompassTextureOffset = -1.0f;
    OSD->ClassFrameUpdate();
    EXPECT_EQ(OSD->m_pCompassCamera, Camera);
    EXPECT_FLOAT_EQ(OSD->m_fCompassTextureOffset, 63.0f / 64.0f);
    EXPECT_EQ(OSD->m_vCrosshairPosition, ZVector3(304, 256, 0));
}

TEST_F(OSDTest, LoadInit2SelectsLastHm3CameraInRenderListRatherThanMainOrLastUntypedCamera)
{
    ASSERT_NO_FATAL_FAILURE(PrepareCompassLoad());
    // The native event-camera name avoids replacing Game->m_pMainCamera in the constructor.
    auto* lastHm3Camera = static_cast<ZHM3CameraClass*>(
        Root->CreateGeom("HM3EventCamera", ZHM3CameraClass::m_TypeId, false));
    auto* lastCamera = static_cast<ZCAMERA*>(Root->CreateGeom("NonHm3Camera", ZCAMERA::m_TypeId, false));
    ASSERT_NE(lastHm3Camera, nullptr);
    ASSERT_NE(lastCamera, nullptr);
    Window->AddCamera(lastCamera, 0, 30.0f);
    Window->AddCamera(Camera, 0, 10.0f);
    Window->AddCamera(lastHm3Camera, 0, 20.0f);
    ASSERT_EQ(Window->GetCameraList()->Count(), 3);
    ASSERT_EQ(Window->GetCamera(0), Camera->GetRef());
    ASSERT_EQ(Window->GetCamera(1), lastHm3Camera->GetRef());
    ASSERT_EQ(Window->GetCamera(2), lastCamera->GetRef());
    ASSERT_EQ(Game->m_pMainCamera, Camera);
    ASSERT_EQ(OSD->m_pCompassCamera, nullptr);

    OSD->LoadInit2();
    EXPECT_EQ(OSD->m_pCompassCamera, lastHm3Camera);
    EXPECT_EQ(Game->m_pMainCamera, Camera);
}

TEST_F(OSDTest, CompassQuantizesTextureScrollAndWrapsLabels)
{
    // PC SetRootTM (0x433B40) is a no-op for parentless ROOT. Use the actual camera child.
    ASSERT_EQ(Camera->BaseGeom()->Parent(), Root->BaseGeom());
    OSD->m_pCompassCamera = Camera;
    ZMat3x3 matrix;
    mreset(matrix.data);
    Camera->SetRootTM(matrix, ZVector3(0, 0, 0));
    ZMat3x3 observedTransform;
    ZVector3 observedPosition;
    Camera->GetRootTM(observedTransform, observedPosition);
    ASSERT_EQ(observedTransform, matrix);
    ASSERT_EQ(observedPosition, ZVector3(0, 0, 0));
    OSD->m_fCompassCenterX = 400.0f;
    OSD->UpdateCompass();
    // PC mreset stores logical X in [6..8]. Negation gives (-1,0,0), not (0,0,-1).
    // acos(-1) * float(0x3EA2F983) stores 0x3F7FFFFF; truncating its 64-pixel offset gives 63.
    EXPECT_EQ(OSD->m_fCompassTextureOffset, 63.0f / 64.0f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[0], 63.0f / 64.0f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[6], 63.0f / 64.0f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[2], 2.0f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[4], 2.0f);
    constexpr float identityPositions[4] = {337.0f, 369.0f, 401.0f, 433.0f};
    for (int index = 0; index < 4; ++index)
        EXPECT_EQ(OSD->m_avCompassLabelPositions[index].x, identityPositions[index]);

    // Rotate 180 degrees about Y: direction (+1,0,0), offset zero, last label wraps by -128.
    matrix.data[6] = -1.0f;
    matrix.data[2] = -1.0f;
    Camera->SetRootTM(matrix, ZVector3(0, 0, 0));
    Camera->GetRootTM(observedTransform, observedPosition);
    ASSERT_EQ(observedTransform, matrix);
    ASSERT_EQ(observedPosition, ZVector3(0, 0, 0));
    OSD->UpdateCompass();
    EXPECT_EQ(OSD->m_fCompassTextureOffset, 0.0f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[0], 0.0f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[6], 0.0f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[2], 1.015625f);
    EXPECT_EQ(OSD->m_CompassSprite.uv[4], 1.015625f);
    constexpr float reversedPositions[4] = {400.0f, 432.0f, 464.0f, 368.0f};
    for (int index = 0; index < 4; ++index)
        EXPECT_EQ(OSD->m_avCompassLabelPositions[index].x, reversedPositions[index]);
}

TEST_F(OSDTest, FrameDispatchUpdatesSubtitleTensionCrosshairDisguiseAndVisibility)
{
    CConfiguration::m_bSubtitles = true;
    ASSERT_TRUE(OSD->SetSubtitle("frame", 5.0f));
    SysInterface().m_fActualTimeDelta = 0.01f;
    OSD->m_fTargetTension = 60.0f;
    OSD->m_fTargetDisguise = 80.0f;
    OSD->m_fTargetVisibility = 80.0f;
    OSD->m_fCompassCenterX = 400.0f;
    OSD->ClassFrameUpdate();
    EXPECT_NEAR(OSD->m_fSubtitleFade, 0.15f, 0.000001f);
    EXPECT_EQ(OSD->m_fDisplayedTension, 2.0f);
    EXPECT_EQ(OSD->m_vCrosshairPosition, ZVector3(304, 256, 0));
    EXPECT_EQ(OSD->m_fDisplayedDisguise, 2.5f);
    EXPECT_EQ(OSD->m_fDisplayedVisibility, 2.0f);
}

TEST_F(OSDTest, RenderHonorsGlobalToggleBeforeTouchingGameplayObjects)
{
    OSDDrawBuffer buffer;
    ZCameraSpace camera{};
    OSD->m_bInitProjection = false;
    g_lShowOsd = 0;
    ASSERT_TRUE(OSD->DrawBufferViewUpdate(&buffer, &camera));
    EXPECT_EQ(buffer.Count, 0);
}

TEST_F(OSDTest, LockedHiddenOsdStillSubmitsHealthWithNativePriority)
{
    OSDDrawBuffer buffer;
    ZCameraSpace camera{};
    g_lShowOsd = 1;
    OSD->m_bInitProjection = false;
    OSD->m_bDrawOSD = false;
    OSD->m_bDrawingLocked = true;
    OSD->m_vProjectionOrigin = ZVector3(-1.0f, 2.0f, 10.0f);
    OSD->m_fPixelScaleX = 0.1f;
    OSD->m_fPixelScaleY = -0.2f;
    OSD->m_vHealthPosition = ZVector3(10.0f, 20.0f, 0.0f);
    ASSERT_TRUE(OSD->DrawBufferViewUpdate(&buffer, &camera));
    ASSERT_EQ(buffer.Count, 1);
    EXPECT_EQ(buffer.Calls[0].Primitive, Resources[5].m_lPrimitive);
    EXPECT_EQ(buffer.Calls[0].Array, &OSD->m_HealthSpriteArray);
    EXPECT_EQ(buffer.Calls[0].Priority, 11);
    EXPECT_TRUE(buffer.Calls[0].Local);
    EXPECT_EQ(buffer.Calls[0].Mask, 0u);
    // PC 0x65FF90 stores scaled coordinates as float before 0x428740 adds the origin.
    EXPECT_EQ(std::bit_cast<uint32_t>(buffer.Calls[0].Position.x), 0x3D4CCCE0u);
    EXPECT_EQ(std::bit_cast<uint32_t>(buffer.Calls[0].Position.y), 0xC0066666u);
    EXPECT_EQ(buffer.Calls[0].Position.z, 10.0f);
}

TEST_F(OSDProjectionTest, BeginFramePlacesFullHealthQuadInsideDumpResolution)
{
    CheckHealthProjection(1600, 1200, 1.0f);
}

TEST_F(OSDProjectionTest, BeginFramePlacesFullHealthQuadInsideWidescreenResolution)
{
    CheckHealthProjection(1920, 1080, 1.0f);
}

TEST_F(OSDProjectionTest, BeginFrameUsesNonUnitPixelAspectInsteadOfScreenAspect)
{
    CheckHealthProjection(800, 600, 1.25f);
}

TEST_F(OSDTest, FirstHealthDrawInitializesFullBarFromNativeConstructorDefaults)
{
    OSDDrawBuffer buffer;
    ZCameraSpace camera{};
    camera.m_fPers = 2.0f;
    camera.m_fViewAspect = 0.75f;
    camera.m_fScaleY = 1.0f;
    OSD->CreateSprite(5, OSD->m_HealthSpriteArray, OSD->m_HealthSprite, 8.0f, 38.0f, 1);
    OSD->m_bDrawOSD = false;
    OSD->m_bDrawingLocked = true;
    OSD->m_vHealthPosition = ZVector3(61, 421, 0);
    g_lShowOsd = 1;

    ASSERT_TRUE(OSD->DrawBufferViewUpdate(&buffer, &camera));
    ASSERT_EQ(buffer.Count, 1);
    EXPECT_FALSE(OSD->m_bInitProjection);
    EXPECT_EQ(OSD->m_fCurrentHitpointsFactor, 1.0f);
    EXPECT_EQ(OSD->m_fDrawBufferWidth, 640.0f);
    EXPECT_EQ(OSD->m_fDrawBufferHeight, 480.0f);
    EXPECT_EQ(OSD->m_vProjectionOrigin, ZVector3(-2.5f, 1.875f, 10));
    EXPECT_EQ(OSD->m_fHealthBarScaleX, 1.0f / 128.0f);
    EXPECT_EQ(OSD->m_fHealthBarScaleY, 1.0f / 128.0f);
    EXPECT_EQ(OSD->m_fPixelScaleX, 1.0f / 128.0f);
    EXPECT_EQ(OSD->m_fPixelScaleY, -1.0f / 128.0f);
    const auto* array = buffer.Calls[0].Array;
    ASSERT_EQ(array, &OSD->m_HealthSpriteArray);
    ASSERT_EQ(array->pSpritesRaw, &OSD->m_HealthSprite);
    EXPECT_EQ(array->lNumSprites, 1u);
    EXPECT_EQ(array->pSpritesRaw->fScale.x, 8.0f / 128.0f);
    EXPECT_EQ(array->pSpritesRaw->fScale.y, 38.0f / 128.0f);
    EXPECT_EQ(array->pSpritesRaw->uv[1], 38.0f / 64.0f);
    EXPECT_EQ(array->pSpritesRaw->uv[5], 38.0f / 64.0f - 38.0f / 128.0f);
    EXPECT_EQ(array->pSpritesRaw->uv[7], array->pSpritesRaw->uv[5]);
    EXPECT_EQ(buffer.Calls[0].Position, ZVector3(-2.01953125f, -1.41796875f, 10));
    EXPECT_EQ(buffer.Calls[0].Primitive, Resources[5].m_lPrimitive);
    EXPECT_EQ(buffer.Calls[0].Priority, 11);
    EXPECT_TRUE(buffer.Calls[0].Local);
    EXPECT_EQ(buffer.Calls[0].Mask, 0u);
}

TEST_F(OSDTest, FirstHealthDrawReappliesFactorPublishedBeforeSpriteCreation)
{
    OSDDrawBuffer buffer;
    ZCameraSpace camera{};
    camera.m_fPers = 2.0f;
    camera.m_fViewAspect = 0.75f;
    camera.m_fScaleY = 1.0f;
    // Before projection exists, publication stores the factor but produces zero height.
    OSD->m_HealthSprite.uv[1] = 0.0f;
    OSD->SetHitpoints(50);
    ASSERT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 0.5f);
    ASSERT_EQ(OSD->m_HealthSprite.fScale.y, 0.0f);
    OSD->CreateSprite(5, OSD->m_HealthSpriteArray, OSD->m_HealthSprite, 8.0f, 38.0f, 1);
    OSD->m_bDrawOSD = false;
    OSD->m_bDrawingLocked = true;
    OSD->m_vHealthPosition = ZVector3(61, 421, 0);
    g_lShowOsd = 1;

    ASSERT_TRUE(OSD->DrawBufferViewUpdate(&buffer, &camera));
    ASSERT_EQ(buffer.Count, 1);
    const auto* sprite = buffer.Calls[0].Array->pSpritesRaw;
    ASSERT_EQ(sprite, &OSD->m_HealthSprite);
    EXPECT_FLOAT_EQ(sprite->fScale.y, 19.0f / 128.0f);
    EXPECT_FLOAT_EQ(sprite->uv[5], 38.0f / 64.0f - 19.0f / 128.0f);
    EXPECT_EQ(sprite->uv[7], sprite->uv[5]);
    EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 0.5f);
    EXPECT_FALSE(OSD->m_bInitProjection);
}

TEST_F(OSDTest, HealthSubmissionsUsePublishedDamageAndRecoveryWithoutReinitializingProjection)
{
    OSDDrawBuffer buffer;
    ZCameraSpace camera{};
    OSD->CreateSprite(5, OSD->m_HealthSpriteArray, OSD->m_HealthSprite, 8.0f, 38.0f, 1);
    OSD->m_bInitProjection = false;
    OSD->m_fHealthBarScaleX = OSD->m_fPixelScaleX = 1.0f / 128.0f;
    OSD->m_fHealthBarScaleY = 1.0f / 128.0f;
    OSD->m_fPixelScaleY = -1.0f / 128.0f;
    OSD->m_vProjectionOrigin = ZVector3(-2.5f, 1.875f, 10);
    OSD->m_vHealthPosition = ZVector3(61, 421, 0);
    OSD->m_bDrawOSD = false;
    OSD->m_bDrawingLocked = true;
    g_lShowOsd = 1;
    constexpr int hitpoints[] = {25, 75, 0, 100, -1, 190};
    constexpr float factors[] = {0.25f, 0.75f, 0.0f, 1.0f, 1.0f, 1.0f};

    for (int index = 0; index < 6; ++index)
    {
        SCOPED_TRACE(hitpoints[index]);
        EXPECT_EQ(OSD->SetHitpoints(hitpoints[index]), hitpoints[index]);
        ASSERT_TRUE(OSD->DrawBufferViewUpdate(&buffer, &camera));
        ASSERT_EQ(buffer.Count, index + 1);
        const auto& call = buffer.Calls[index];
        ASSERT_EQ(call.Array, &OSD->m_HealthSpriteArray);
        ASSERT_EQ(call.Array->pSpritesRaw, &OSD->m_HealthSprite);
        const auto& sprite = *call.Array->pSpritesRaw;
        EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, factors[index]);
        EXPECT_EQ(sprite.fScale.x, 8.0f / 128.0f);
        EXPECT_FLOAT_EQ(sprite.fScale.y, factors[index] * 38.0f / 128.0f);
        EXPECT_EQ(sprite.uv[1], 38.0f / 64.0f);
        EXPECT_EQ(sprite.uv[3], sprite.uv[1]);
        EXPECT_FLOAT_EQ(sprite.uv[5], 38.0f / 64.0f - factors[index] * 38.0f / 128.0f);
        EXPECT_EQ(sprite.uv[7], sprite.uv[5]);
        EXPECT_EQ(sprite.vertex[0], ZVector3(0, 0, 0));
        EXPECT_EQ(sprite.vertex[1], ZVector3(1, 0, 0));
        EXPECT_EQ(sprite.vertex[2], ZVector3(1, 1, 0));
        EXPECT_EQ(sprite.vertex[3], ZVector3(0, 1, 0));
        EXPECT_EQ(call.Position, ZVector3(-2.01953125f, -1.41796875f, 10));
        EXPECT_EQ(call.Primitive, Resources[5].m_lPrimitive);
        EXPECT_EQ(call.Priority, 11);
        EXPECT_TRUE(call.Local);
        EXPECT_EQ(call.Mask, 0u);
        EXPECT_FALSE(OSD->m_bInitProjection);
    }
}

TEST_F(OSDTest, DrawCompassSubmitsSpriteAndAllFrontOutlineLabels)
{
    OSDDrawBuffer buffer;
    ZCameraSpace camera{};
    OSD->m_pCompassFrame = static_cast<ZWINPIC*>(Root->CreateGeom("CompassFrame", ZWINPIC::m_TypeId, false));
    OSD->m_pCompassFrame->m_iNumSpriteArrays = 0;
    OSD->m_fPixelScaleX = OSD->m_fPixelScaleY = 1.0f;
    OSD->DrawCompass(&buffer, &camera);
    EXPECT_EQ(buffer.Count, 1);
    EXPECT_EQ(buffer.Calls[0].Primitive, Resources[8].m_lPrimitive);
    EXPECT_EQ(Front->Draws, 4);
    EXPECT_EQ(Outline->Draws, 4);
    EXPECT_EQ(Outline->Position.x, Front->Position.x + 1.0f);
    EXPECT_EQ(Outline->Position.y, Front->Position.y + 1.0f);
}

TEST_F(OSDTest, SecurityOverlayDisabledSentinelSkipsRandomAndSubmission)
{
    OSDDrawBuffer buffer;
    OSD->SetSecOverlay(-1, 2, 3, 4);
    OSD->UpdateSecOverlay(&buffer);
    EXPECT_EQ(buffer.Count, 0);
}

TEST_F(OSDTest, SecurityOverlayUsesHeightForPositionAndNativeMask)
{
    OSDDrawBuffer buffer;
    OSD->m_fHealthBarScaleX = OSD->m_fHealthBarScaleY = 0.5f;
    OSD->m_fPixelScaleX = 1.0f;
    OSD->m_fPixelScaleY = -1.0f;
    OSD->m_vProjectionOrigin = ZVector3(0, 0, 10);
    OSD->SetSecOverlay(10, 20, 110, 70);
    OSD->UpdateSecOverlay(&buffer);
    ASSERT_EQ(buffer.Count, 1);
    EXPECT_EQ(buffer.Calls[0].Primitive, Resources[11].m_lPrimitive);
    EXPECT_EQ(buffer.Calls[0].Position, ZVector3(10, -50, 10));
    EXPECT_EQ(buffer.Calls[0].Priority, 7);
    EXPECT_EQ(buffer.Calls[0].Mask, 0xFF00FF00u);
    EXPECT_EQ(OSD->m_SecOverlaySprite.fScale.x, 50.0f);
    EXPECT_EQ(OSD->m_SecOverlaySprite.fScale.y, 25.0f);
    for (const auto color : OSD->m_SecOverlaySprite.lColor)
        EXPECT_EQ(color, 0xFF808080u);
}

TEST_F(OSDTest, LoadSaveExchangesGeomsCountersAndNativeMenuPolarity)
{
    // ZGEOM::LoadSave must query the primitive backend even when Prim() is zero.
    BoundsRenderDll = ZUniMemory::New<ZRenderBaseDll>();
    BoundsControl = ZUniMemory::New<OSDBoundsPrimControl>();
    BoundsRenderDll->m_pPrimControl = BoundsControl;
    g_pRenderDll = BoundsRenderDll;
    const uint32_t previousEventCount = EngineData().m_EventList.m_NumberOfEvents;
    SerializationPickup = ZUniMemory::New<ZActionMenu>();
    SerializationPickup->InitBaseConRout(&ZActionMenu::ZActionMenu_Producer.m_Data);
    SerializationAction = ZUniMemory::New<ZActionMenu>();
    SerializationAction->InitBaseConRout(&ZActionMenu::ZActionMenu_Producer.m_Data);
    SerializationDrop = ZUniMemory::New<ZDropDisplay>();
    SerializationDrop->InitBaseConRout(&ZDropDisplay::ZDropDisplay_Producer.m_Data);
    SerializationPickup->m_bDisabled = SerializationAction->m_bDisabled = SerializationDrop->m_bDisabled = false;
    OSD->m_pPickupMenu = SerializationPickup;
    OSD->m_pActionMenu = SerializationAction;
    OSD->m_pDropDisplay = SerializationDrop;
    ASSERT_EQ(EngineData().m_EventList.m_NumberOfEvents, previousEventCount + 3u);
    OSD->m_rWeaponDisplay = Front->GetRef();
    OSD->m_rInfoDisplay = Outline->GetRef();
    OSDSerializationProbe stream;
    stream.Loading = true;
    OSD->LoadSave(stream, false);
    EXPECT_EQ(BoundsControl->Queries, 1u);
    ASSERT_EQ(stream.ObjectCount, 2);
    EXPECT_EQ(stream.Objects[0], static_cast<ZSerializable*>(Front));
    EXPECT_EQ(stream.Objects[1], static_cast<ZSerializable*>(Outline));
    EXPECT_EQ(stream.Tensions, 6);
    for (int index = 0; index < 6; ++index)
        EXPECT_EQ(OSD->m_aActorTensionLevels[index], index);
    EXPECT_EQ(stream.DisabledCount, 3);
    EXPECT_TRUE(SerializationPickup->m_bDisabled);
    EXPECT_FALSE(SerializationAction->m_bDisabled);
    EXPECT_TRUE(SerializationDrop->m_bDisabled);
    EXPECT_TRUE(OSD->m_bDrawActionMenu);
    EXPECT_TRUE(OSD->m_bForcedBriefingIsOver);
    ReleaseSerializationMenus();
    EXPECT_EQ(EngineData().m_EventList.m_NumberOfEvents, previousEventCount);
}
