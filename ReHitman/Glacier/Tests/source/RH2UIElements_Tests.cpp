#include <Tests/EngineFixture.h>
#include <BloodMoney/Engine/ZHM3OverlayCameraClass.h>
#include <BloodMoney/Engine/ZHM3ScopeNumberDisplay.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/ZRender.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>

#include <limits>
#include <BloodMoney/Game/UI/Elements/ZHM3NextPrev.h>
#include <BloodMoney/Game/UI/Elements/ZHM3Objectives.h>
#include <BloodMoney/Game/UI/Elements/ZHM3ObjectivesBrief.h>
#include <BloodMoney/Game/UI/Elements/ZHM3OpenHint.h>
#include <BloodMoney/Game/UI/Elements/ZHM3ToggleOption.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingInfo.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingNext.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingPrev.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/ZUniMemory.h>


namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHM3NextPrev) == 0x9C);
    static_assert(sizeof(ZHM3TrainingPrev) == 0x9C);
    static_assert(sizeof(ZHM3TrainingNext) == 0x9C);
    static_assert(sizeof(ZHM3TrainingInfo) == 0xDC);
    static_assert(sizeof(ZHM3ToggleOption) == 0x158);
    static_assert(sizeof(ZHM3Objectives) == 0x110);
    static_assert(sizeof(ZHM3ObjectivesBrief) == 0xE0);
    static_assert(sizeof(ZHM3OpenHint) == 0xB8);

    // PC constructor/accessor bytes confirm this base map, independently of RTP's +4 origin.
    RE_VERIFY_SIZE(ZCAMERA, 0x18C);
    RE_VERIFY_OFFSET(ZCAMERA, m_AlwaysDrawGeoms, 0x10);
    RE_VERIFY_OFFSET(ZCAMERA, m_lNrAlwaysDrawGeoms, 0x18);
    RE_VERIFY_OFFSET(ZCAMERA, CameraType, 0x1C);
    RE_VERIFY_OFFSET(ZCAMERA, m_vScale, 0x20);
    RE_VERIFY_OFFSET(ZCAMERA, CameraCon, 0x2C);
    RE_VERIFY_OFFSET(ZCAMERA, CameraListPri, 0x30);
    RE_VERIFY_OFFSET(ZCAMERA, ScrSize, 0x34);
    RE_VERIFY_OFFSET(ZCAMERA, Pers, 0x3C);
    RE_VERIFY_OFFSET(ZCAMERA, FOV, 0x40);
    RE_VERIFY_OFFSET(ZCAMERA, FOVFirstPerson, 0x44);
    RE_VERIFY_OFFSET(ZCAMERA, m_TargetLen, 0x48);
    RE_VERIFY_OFFSET(ZCAMERA, Near, 0x4C);
    RE_VERIFY_OFFSET(ZCAMERA, Far, 0x50);
    RE_VERIFY_OFFSET(ZCAMERA, BackCol, 0x54);
    RE_VERIFY_OFFSET(ZCAMERA, m_uBorderColor, 0x58);
    RE_VERIFY_OFFSET(ZCAMERA, m_fFogNear, 0x5C);
    RE_VERIFY_OFFSET(ZCAMERA, m_fFogFar, 0x60);
    RE_VERIFY_OFFSET(ZCAMERA, m_ClipPlanes, 0x64);
    RE_VERIFY_OFFSET(ZCAMERA, m_pCurrentRoom, 0x15C);
    RE_VERIFY_OFFSET(ZCAMERA, m_rCameraRoot, 0x160);
    RE_VERIFY_OFFSET(ZCAMERA, m_viewport, 0x164);
    RE_VERIFY_OFFSET(ZCAMERA, m_fViewAspect, 0x174);
    RE_VERIFY_OFFSET(ZCAMERA, m_fLightMultiplier, 0x178);
    RE_VERIFY_OFFSET(ZCAMERA, m_fOldLightMultiplier, 0x17C);
    RE_VERIFY_OFFSET(ZCAMERA, m_pCurrentRoomHint, 0x180);
    RE_VERIFY_OFFSET(ZCAMERA, m_bWideScreen, 0x184);
    RE_VERIFY_OFFSET(ZCAMERA, m_SubWindow, 0x188);

    // Authorized PC overlay ABI: unchanged extent, separate orientation and selector.
    RE_VERIFY_SIZE(ZHM3OverlayCameraClass, 0x228);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_msgGetFrameNr, 0x18C);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_msgActivate, 0x18E);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pActiveOverlay, 0x190);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_eBorderType, 0x1D4);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_eOverlayType, 0x1D8);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pShutter, 0x1DC);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_iChangeFOVStatus, 0x224);

    class MenuTestGameData : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override
        {
            ADD_FAILURE() << "UI-only fixture must not query ammunition";
            return {};
        }
    };

    class EmptyMenuElements : public ZMenuElements
    {
    public:
        void ReadXML() override {}
    };

    class OptionLocale : public ResourceCollection
    {
    public:
        const char* GetResourceText(const char* base, const char* key) override
        {
            EXPECT_STREQ(base, "AllLevels/Interface");
            if (Calls < 2)
                Keys[Calls] = zstring(key);
            ++Calls;
            return key;
        }
        int Calls = 0;
        zstring Keys[2];
    };

    class TrainingStateProbe : public ZHM3NextPrev
    {
    public:
        static void SetSharedHint(int8_t index) { m_iCurrentHint = index; }
        static int8_t SharedHint() { return m_iCurrentHint; }
    };

    class RH2UIElementsTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            EngineFixture::SetUp();
            PreviousLocale = EngineData().m_pLocaleResources;
            EngineData().m_pLocaleResources = &Locale;
            Game = ZUniMemory::New<MenuTestGameData>();
            Menu = ZUniMemory::New<EmptyMenuElements>();
            Game->m_pMenuElements = Menu;
            g_pGameData = Game;
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Menu);
            Game->m_pMenuElements = nullptr;
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            EngineData().m_pLocaleResources = PreviousLocale;
            EngineFixture::TearDown();
        }

        template <typename T>
        void ExpectFactoryType(ZHM3MenuFactory& factory, const char* name)
        {
            auto* element = factory.GUIElementFactory(name);
            auto* typed = dynamic_cast<T*>(element);
            ASSERT_NE(typed, nullptr) << name;
            ZUniMemory::Delete(typed);
        }

        OptionLocale Locale;
        ZGameData* PreviousGame = nullptr;
        MenuTestGameData* Game = nullptr;
        EmptyMenuElements* Menu = nullptr;
        ResourceCollection* PreviousLocale = nullptr;
    };

    TEST_F(RH2UIElementsTest, NavigationConstructionResetsTheSharedHint)
    {
        TrainingStateProbe::SetSharedHint(12);
        ZHM3TrainingPrev previous;
        EXPECT_EQ(TrainingStateProbe::SharedHint(), 0);
        TrainingStateProbe::SetSharedHint(7);
        ZHM3TrainingNext next;
        EXPECT_EQ(TrainingStateProbe::SharedHint(), 0);
        EXPECT_EQ(previous.m_iType, 41u);
        EXPECT_EQ(next.m_iType, 41u);
    }

    TEST_F(RH2UIElementsTest, ObjectiveConstructorsClearOwnedTextGroups)
    {
        ZHM3Objectives objectives;
        ZHM3ObjectivesBrief brief;
        for (int i = 0; i < 6; ++i)
        {
            EXPECT_EQ(objectives.m_pObjectives[i], nullptr);
            EXPECT_EQ(objectives.m_pStatus[i], nullptr);
            EXPECT_EQ(brief.m_pObjectives[i], nullptr);
        }
    }

    TEST_F(RH2UIElementsTest, ToggleParsesOptionOffsetAndKeepsBaseParameters)
    {
        ZHM3ToggleOption option;
        EXPECT_TRUE(option.m_LabelLines.empty());
        EXPECT_TRUE(option.m_ValueLines.empty());
        EXPECT_FALSE(option.m_bSettingUp);
        EXPECT_FLOAT_EQ(option.m_fOptionOffset, 0.0f);
        const char* attributes[] = {"OptionOffset", "164", "Text", "Quality", "Step", "2", nullptr};
        option.readParams(attributes, Menu);
        EXPECT_FLOAT_EQ(option.m_fOptionOffset, 164.0f);
        EXPECT_STREQ(option.m_sText.c_str(), "Quality");
        EXPECT_EQ(option.m_iStep, 2);
    }

    TEST_F(RH2UIElementsTest, ToggleSeparatesLocalizedLabelAndSelectedValue)
    {
        ZHM3ToggleOption option;
        option.m_sText = "Quality";
        option.m_asTextValues[0] = "Low";
        option.m_asTextValues[1] = "High";
        option.m_iNumOfTextAdded = 2;
        option.m_iOption = 1;
        option.m_bSettingUp = true;
        option.OptionChanged();
        EXPECT_EQ(Locale.Calls, 0);
        option.m_bSettingUp = false;
        option.OptionChanged();
        EXPECT_EQ(Locale.Calls, 2);
        EXPECT_STREQ(Locale.Keys[0].c_str(), "Quality");
        EXPECT_STREQ(Locale.Keys[1].c_str(), "High");
    }

    TEST_F(RH2UIElementsTest, FactoryUsesTheExactPcXmlNames)
    {
        ZHM3MenuFactory factory;
        ExpectFactoryType<ZHM3TrainingPrev>(factory, "TrainingPrev");
        ExpectFactoryType<ZHM3TrainingNext>(factory, "TrainingNext");
        ExpectFactoryType<ZHM3Objectives>(factory, "Objectives");
        ExpectFactoryType<ZHM3ObjectivesBrief>(factory, "ObjectivesBrief");
        ExpectFactoryType<ZHM3ToggleOption>(factory, "HM3ToggleOption");
        ExpectFactoryType<ZHM3OpenHint>(factory, "OpenHint");
        EXPECT_EQ(factory.GUIElementFactory("ToggleOption"), nullptr);
        EXPECT_EQ(factory.GUIElementFactory("trainingprev"), nullptr);
        // The existing factory does not own/release its online list in its destructor.
        ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(factory.m_pOnlineLevelStats));
        factory.m_pOnlineLevelStats = nullptr;
    }
}

namespace
{
    class OverlayBorrowedView final : public IView
    {
    public:
        ZRender* Render() override { return nullptr; }
        void Init() override {}
        void End() override {}
        const uint32_t* Viewport() override { return Bounds; }
        void EnablePostfilter() override {}
        void RemoveCameras() override { ADD_FAILURE(); }
        void SetViewport(const uint32_t*) override { ADD_FAILURE(); }
        void SetOverrideScissor(const uint32_t*) override { ADD_FAILURE(); }
        void AddCamera(ZCAMERA*) override { ADD_FAILURE(); }
        void RemoveCamera(ZCAMERA*) override { ADD_FAILURE(); }
        ZCAMERA* GetCamera(int) override { return nullptr; }
        void CreateSurface(ZDrawSurface::TARGET) override { ADD_FAILURE(); }
        void GetDrawInfo(ZOldDrawInfo*) override { ADD_FAILURE(); }
        bool IsCameraInView(ZBaseGeom*) override { return false; }
        uint32_t Bounds[4]{};
    };

    class OverlaySceneRender final : public ZRender
    {
    public:
        OverlaySceneRender() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE() << "Headless overlay tests must not present frames"; }
        void DrawMouse(int) override { ADD_FAILURE() << "Headless overlay tests must not draw a mouse"; }
        void UpdateBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); ++Updates; }
        void RemoveBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
        uint32_t Updates = 0;
    };

    class OverlayPictureProbe : public ZWINPIC
    {
    public:
        using ZWINPIC::ZWINPIC;
        void SetScale(const Vector2& scale, bool unique) override
        {
            EXPECT_FALSE(unique);
            Scale = scale;
            ++Scales;
        }
        void SetPos(float x, float y, float z) override
        {
            Position = {x, y, z};
            ++Positions;
        }
        void Hide(bool hidden) override
        {
            ++Hides;
            BaseGeom()->SetControl(hidden ? 0x800u : 0u, hidden ? 0u : 0x800u);
        }
        ZVector2 Scale;
        ZVector3 Position;
        int Scales = 0;
        int Positions = 0;
        int Hides = 0;
    };

    class OverlayMethodProbe : public ZHM3OverlayCameraClass
    {
    public:
        using ZHM3OverlayCameraClass::ZHM3OverlayCameraClass;
        using ZGEOM::SendCommand;
        void SendCommand(ZGEOM* target, ZMSGID message, void* data) override
        {
            EXPECT_EQ(data, nullptr);
            Target = target;
            Message = message;
            ++Starts;
        }
        void SendCommand(ZREF target, ZMSGID message, void* data) override
        {
            TargetRef = target;
            Message = message;
            *static_cast<float*>(data) = Frame;
            ++Queries;
        }
        void SetRootTM(const ZMat3x3& matrix, const ZVector3& position) override
        {
            Matrix = matrix;
            Position = position;
            ++Transforms;
        }
        void SetViewport(const ZVector4* viewport) override
        {
            ++Viewports;
            ZCAMERA::SetViewport(viewport);
        }
        ZGEOM* Target = nullptr;
        ZREF TargetRef = 0;
        ZMSGID Message = 0;
        float Frame = 0.0f;
        int Starts = 0;
        int Queries = 0;
        int Transforms = 0;
        int Viewports = 0;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class OverlayPropertyInput : public ISerializerStream
    {
    public:
        OverlayPropertyInput() : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame) {}
        ~OverlayPropertyInput() override { End(); }
        void Skip() override { ADD_FAILURE(); }
        bool IsSaving() const override { return false; }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { Type = type; }
        void ExchangeFooter(EPropertyType type) override { EXPECT_EQ(type, Type); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override { value = Float; }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { value = Reference; }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
        uint32_t Reference = 0;
        float Float = 0.0f;
        EPropertyType Type = PT_RawData;
    };

    class RH2OverlayTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            Window = ZUniMemory::New<OverlaySceneRender>();
            ASSERT_EQ(SysInterface().WindowFirst, Window);
            // ZGeomBuffer owns both the event buffer/singleton and the geometry-event lists.
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 48, 65536, 8192, 0x10000);
            ASSERT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
            ASSERT_NE(ZGeomEventList::m_pGeomEventListBuffers, nullptr);
            auto* rootBase = ZGeomBuffer::Instance().AllocGeom("RH2OverlayRoot", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            EngineData().m_pRoot = Root;
            Overlay = Make<ZHM3OverlayCameraClass>("Overlay");
            ASSERT_NE(Overlay, nullptr);
            InitializeTransient(*Overlay);
            SysInterface().DeltaFrameTime = 0.0f;
        }

        void TearDown() override
        {
            for (int i = 0; i < ProbeCount; ++i)
            {
                auto* base = Probes[i]->BaseGeom();
                // Also clean up correctly if a test exits before its explicit detach.
                if (auto* parent = base->ParentGroup())
                    parent->DetachGeom(base, false);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Probes[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            if (Root)
                Root->Delete();
            EngineData().m_pRoot = nullptr;
            EXPECT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
            // Geometry notifications need the renderer until every scene object is gone.
            ZUniMemory::Delete(Window);
            Window = nullptr;
            // The base fixture destroys engine data -> geometry buffer -> owned event buffer.
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* Make(const char* name, ZGROUP* parent = nullptr)
        {
            return static_cast<T*>((parent ? parent : Root)->CreateGeom(name, T::m_TypeId, false));
        }

        template <typename T>
        T* MakeProbe()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* probe = ZUniMemory::New<T>("RH2OverlayProbe", base);
            Probes[ProbeCount++] = probe;
            return probe;
        }

        static void InitializeTransient(ZHM3OverlayCameraClass& overlay)
        {
            // Synthetic probes explicitly establish the native zeroed-allocation state.
            overlay.m_pActiveOverlay = nullptr;
            overlay.m_pEventCameraOverlay = nullptr;
            overlay.m_pShutter = nullptr;
            overlay.m_pRotateGroup = nullptr;
            overlay.m_pDistanceDigitsGroup = nullptr;
            overlay.m_pZoomDigitsGroup = nullptr;
        }

        OverlayMethodProbe* MethodProbe()
        {
            auto* probe = MakeProbe<OverlayMethodProbe>();
            InitializeTransient(*probe);
            return probe;
        }

        RTP::cNode* Property(int index)
        {
            auto* node = ZHM3OverlayCameraClass::Info.First;
            for (int i = 0; i < index && node; ++i)
                node = node->m_Next;
            return node;
        }

        ZROOM* Root = nullptr;
        ZHM3OverlayCameraClass* Overlay = nullptr;
        OverlayBorrowedView View;
        ZGEOM* Probes[8]{};
        int ProbeCount = 0;
        OverlaySceneRender* Window = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    TEST_F(RH2OverlayTest, RegistersNativeIdentityAndConstructorDefaults)
    {
        EXPECT_EQ(ZHM3OverlayCameraClass::m_TypeId, 0x40041Bu);
        EXPECT_NE(ZGEOM::GetFactory().Find(ZHM3OverlayCameraClass::m_TypeId), nullptr);
        EXPECT_EQ(Overlay->GetObjectId(), ZHM3OverlayCameraClass::m_Id);
        uint32_t id = 0, mask = 0;
        Overlay->GetObjectIdAndMask(id, mask);
        EXPECT_EQ(id, ZHM3OverlayCameraClass::m_Id);
        EXPECT_EQ(mask, ZHM3OverlayCameraClass::m_Mask);
        EXPECT_EQ(Overlay->GetOldClassInfo(), ZHM3OverlayCameraClass::m_OldClassInfo);
        EXPECT_EQ(&Overlay->GetProperties(), &ZHM3OverlayCameraClass::Info);
        EXPECT_EQ(ZHM3OverlayCameraClass::Info.Super, &ZCAMERA::Info);
        EXPECT_EQ(ZHM3OverlayCameraClass::Info.Name, nullptr);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayDistance, -495.0f);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayEaseInDistance, 0.0f);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayBumpDistance, 0.0f);
        EXPECT_FALSE(Overlay->m_bUseEaseIn);
        EXPECT_FALSE(Overlay->m_bZoomShutterActive);
        EXPECT_EQ(Overlay->m_iChangeFOVStatus, 0);
        EXPECT_EQ(Overlay->m_eOverlayType, ZHM3OverlayCameraClass::eOverlay_None);
        EXPECT_EQ(Overlay->m_pSniperOverlay, nullptr);
        EXPECT_EQ(Overlay->m_pSniperShutter, nullptr);
        EXPECT_STREQ(EngineData().GetZMsgName(Overlay->m_msgGetFrameNr), "msg_getmatposframenr");
        EXPECT_STREQ(EngineData().GetZMsgName(Overlay->m_msgActivate), "activate");
        for (uint32_t coordinate : Overlay->m_ViewSize)
            EXPECT_EQ(coordinate, 0u);
        EXPECT_FLOAT_EQ(Overlay->m_viewport.z, 1.0f);
        EXPECT_FLOAT_EQ(Overlay->m_viewport.w, 1.0f);
        EXPECT_TRUE(Overlay->Save(nullptr));
        EXPECT_TRUE(Overlay->Load(nullptr));
    }

    TEST_F(RH2OverlayTest, PropertyChainHasNativeOrderFiltersOffsetsAndEnums)
    {
        const uintptr_t offsets[] = {
            0x190, 0x194, 0x198, 0x19C, 0x1A0, 0x1B8, 0x1D4, 0x1D8,
            0x1DC, 0x1E0, 0x1E4, 0x1E8, 0x1EC, 0x1F0, 0x214, 0x220, 0x224};
        auto* node = Overlay->GetProperties().First;
        for (uintptr_t offset : offsets)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 2u);
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<char>*>(node);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset),
                offset - RTP::SerializableSubobjectDelta<ZHM3OverlayCameraClass>());
            node = node->m_Next;
        }
        for (int i = 0; i < 5; ++i)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Filter, 1u);
            auto* property = reinterpret_cast<RTP::ZVirtualProperty<ZGEOMREF>*>(node);
            EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_ZGEOMREF);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
        auto* border = reinterpret_cast<RTP::ZEnumProperty*>(Property(6));
        auto* overlay = reinterpret_cast<RTP::ZEnumProperty*>(Property(7));
        EXPECT_STREQ(border->m_Info->m_Name, "EBorderType");
        EXPECT_STREQ(border->m_Info->FindItem(0u), "eTop");
        EXPECT_STREQ(border->m_Info->FindItem(1u), "eLeft");
        EXPECT_STREQ(overlay->m_Info->m_Name, "EOverlayType");
        EXPECT_STREQ(overlay->m_Info->FindItem(0u), "eNone");
        EXPECT_STREQ(overlay->m_Info->FindItem(5u), "eEventCameraOverlay");
    }

    TEST_F(RH2OverlayTest, VirtualReferenceLoadersBindAllFiveNativeTargets)
    {
        auto* group = Make<ZGROUP>("PropertyOverlay");
        OverlayPropertyInput stream;
        stream.Reference = group->GetRef();
        for (int i = 17; i < 22; ++i)
        {
            auto* property = reinterpret_cast<RTP::ZVirtualProperty<ZGEOMREF>*>(Property(i));
            property->m_VirtualTable->Load(property, stream, *Overlay);
        }
        EXPECT_EQ(Overlay->m_pBinocularOverlay, group);
        EXPECT_EQ(Overlay->m_pKeyholeOverlay, group);
        EXPECT_EQ(Overlay->m_pSniperOverlay, group);
        EXPECT_EQ(Overlay->m_pEventCameraOverlay, group);
        EXPECT_EQ(Overlay->m_pClosetOverlay, group);
        EXPECT_EQ(stream.Type, ISerializerStream::PT_UInt32);
    }

    TEST_F(RH2OverlayTest, DataFloatPropertyUsesCorrectSerializableSubobjectOrigin)
    {
        auto* property = reinterpret_cast<RTP::ZDataProperty<float>*>(Property(2));
        OverlayPropertyInput stream;
        stream.Float = -321.5f;
        property->m_VirtualTable->Load(property, stream, *Overlay);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayDistance, -321.5f);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayEaseInDistance, 0.0f);
    }

    TEST_F(RH2OverlayTest, PostLoadUsesCameraTypeAndGeomControlWithoutChangingPriority)
    {
        auto* probe = MethodProbe();
        probe->Near = 0.25f;
        probe->CameraListPri = 37;
        probe->m_lGeomControl = 0x20;
        OverlayPropertyInput stream;
        EXPECT_TRUE(probe->PostLoad(stream));
        EXPECT_EQ(probe->Viewports, 1);
        EXPECT_FLOAT_EQ(probe->Near, 1.0f);
        EXPECT_EQ(probe->m_lGeomControl, 0x25);
        EXPECT_EQ(probe->CameraType, 5);
        EXPECT_EQ(probe->CameraListPri, 37);
        EXPECT_FLOAT_EQ(probe->m_viewport.x, 0.0f);
        EXPECT_FLOAT_EQ(probe->m_viewport.w, 1.0f);
    }

    TEST_F(RH2OverlayTest, ClassInitSetsCameraConAndRegistersFrameUpdates)
    {
        const int before = Overlay->CameraCon;
        Overlay->ClassInit();
        EXPECT_EQ(Overlay->CameraCon, before | 0x290000);

        EXPECT_NE(Overlay->m_pExData, nullptr);
    }

    TEST_F(RH2OverlayTest, CopyDataCopiesOnlyNativeOverlayResourceSubset)
    {
        auto* source = Make<ZHM3OverlayCameraClass>("SourceOverlay");
        auto* group = Make<ZGROUP>("CopiedResource");
        source->m_pSniperOverlay = source->m_pKeyholeOverlay = source->m_pBinocularOverlay = group;
        source->m_pClosetOverlay = source->m_pEventCameraOverlay = source->m_pShutter = group;
        source->FOV = 0.75f;
        Overlay->m_pActiveOverlay = Root;
        Overlay->m_fOverlayBumpDistance = 123.0f;
        Overlay->m_eOverlayType = ZHM3OverlayCameraClass::eOverlay_Closet;
        Overlay->CopyData(source);
        EXPECT_EQ(Overlay->m_pSniperOverlay, group);
        EXPECT_EQ(Overlay->m_pEventCameraOverlay, group);
        EXPECT_EQ(Overlay->m_pShutter, group);
        EXPECT_EQ(Overlay->m_pActiveOverlay, Root);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayBumpDistance, 123.0f);
        EXPECT_EQ(Overlay->m_eOverlayType, ZHM3OverlayCameraClass::eOverlay_Closet);
        EXPECT_FLOAT_EQ(Overlay->FOV, 0.75f);
    }

    TEST_F(RH2OverlayTest, ActivationKeepsOrientationSeparateAndUsesShutterFallback)
    {
        auto* group = Make<ZGROUP>("Keyhole");
        auto* shutter = Make<ZGROUP>("frame_shutter", group);
        Overlay->m_pKeyholeOverlay = group;
        Overlay->m_eBorderType = ZHM3OverlayCameraClass::eBorder_Vertical;
        Overlay->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Keyhole, &View);
        EXPECT_EQ(Overlay->m_pActiveOverlay, group);
        EXPECT_EQ(Overlay->m_pShutter, shutter);
        EXPECT_EQ(Overlay->m_eOverlayType, ZHM3OverlayCameraClass::eOverlay_Keyhole);
        EXPECT_EQ(Overlay->m_eBorderType, ZHM3OverlayCameraClass::eBorder_Vertical);
        EXPECT_EQ(Overlay->m_rCameraRoot, group->GetRef());
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayDistance, -495.0f);
        EXPECT_FALSE(Overlay->m_bUseEaseIn);
    }

    TEST_F(RH2OverlayTest, SniperRetainsExistingOverlayAndHonorsUseCenter)
    {
        auto* retained = Make<ZGROUP>("Retained");
        Overlay->m_pSniperOverlay = Make<ZGROUP>("Sniper");
        Overlay->m_pActiveOverlay = retained;
        EngineData().GetSceneCom()->SetVal("USECENTER", 1);
        Overlay->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Sniper, &View);
        EXPECT_EQ(Overlay->m_pActiveOverlay, retained);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayEaseInDistance, 25.0f);
        EXPECT_FALSE(Overlay->m_bUseEaseIn);
        EngineData().GetSceneCom()->SetVal("USECENTER", 0);
        Overlay->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Sniper, &View);
        EXPECT_TRUE(Overlay->m_bUseEaseIn);
        EXPECT_FLOAT_EQ(Overlay->m_fOverlayEaseInDistance, 0.0f);
    }

    TEST_F(RH2OverlayTest, ActivationAndDeactivationOwnDistanceAlwaysDrawEntry)
    {
        auto* group = Make<ZGROUP>("EventOverlay");
        auto* distance = Make<ZHM3ScopeNumberDisplay>("DISTANCE", group);
        Overlay->m_pEventCameraOverlay = group;
        Overlay->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_EventCamera, &View);
        EXPECT_EQ(Overlay->m_pDistanceDigitsGroup, distance);
        EXPECT_EQ(Overlay->m_lNrAlwaysDrawGeoms, 1);
        EXPECT_EQ(Overlay->m_AlwaysDrawGeoms[0], distance->BaseGeom());
        const auto rootRef = Overlay->m_rCameraRoot;
        Overlay->DeactivateOverlay(&View);
        EXPECT_EQ(Overlay->m_lNrAlwaysDrawGeoms, 0);
        EXPECT_EQ(Overlay->m_pDistanceDigitsGroup, nullptr);
        EXPECT_EQ(Overlay->m_pActiveOverlay, nullptr);
        EXPECT_EQ(Overlay->m_eOverlayType, ZHM3OverlayCameraClass::eOverlay_None);
        EXPECT_EQ(Overlay->m_rCameraRoot, rootRef);
    }

    TEST_F(RH2OverlayTest, NullOverlayClearsNativeTransientSubset)
    {
        Overlay->m_pKeyholeOverlay = nullptr;
        Overlay->m_pShutter = Root;
        Overlay->m_pRotateGroup = Root;
        Overlay->ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Keyhole, &View);
        EXPECT_EQ(Overlay->m_pShutter, nullptr);
        EXPECT_EQ(Overlay->m_pRotateGroup, nullptr);
        EXPECT_EQ(Overlay->m_pBorderSeparator, nullptr);
        EXPECT_EQ(Overlay->m_pDistanceDigitsGroup, nullptr);
        EXPECT_EQ(Overlay->m_pZoomDigitsGroup, nullptr);
    }

    TEST_F(RH2OverlayTest, SeparatorUsesRectangleDifferencesAndOrientation)
    {
        auto* picture = MakeProbe<OverlayPictureProbe>();
        picture->m_iOriginalSizeX = 100;
        picture->m_iOriginalSizeY = 50;
        Overlay->m_pBorderSeparator = picture;
        Overlay->SetViewSize(10.9f, 20.1f, 210.8f, 120.9f);
        EXPECT_EQ(Overlay->m_ViewSize[0], 10u);
        EXPECT_EQ(Overlay->m_ViewSize[2], 210u);
        EXPECT_FLOAT_EQ(picture->Scale.x, 2.0f);
        EXPECT_FLOAT_EQ(picture->Scale.y, 0.1f);
        EXPECT_EQ(picture->Positions, 1);
        EXPECT_FLOAT_EQ(picture->Position.x, 0.0f);
        EXPECT_TRUE(picture->m_bModified);
        Overlay->m_eBorderType = ZHM3OverlayCameraClass::eBorder_Vertical;
        Overlay->UpdateSeparator();
        EXPECT_FLOAT_EQ(picture->Scale.x, 0.1f);
        EXPECT_FLOAT_EQ(picture->Scale.y, 2.0f);
    }

    TEST_F(RH2OverlayTest, SurfaceHideIsIdempotentAndSurfaceSizeDoesNotMoveIt)
    {
        auto* picture = MakeProbe<OverlayPictureProbe>();
        picture->m_iOriginalSizeX = 80;
        picture->m_iOriginalSizeY = 40;
        picture->BaseGeom()->SetControl(0, 0x800);
        Overlay->m_pBorderTopLeft = picture;
        Overlay->SetOverlaySurfaceHidden(false);
        EXPECT_EQ(picture->Hides, 0);
        Overlay->SetOverlaySurfaceHidden(true);
        Overlay->SetOverlaySurfaceHidden(true);
        EXPECT_EQ(picture->Hides, 1);
        Overlay->SetOverlaySurfaceHidden(false);
        EXPECT_EQ(picture->Hides, 2);
        Overlay->SetOverlaySurfaceSize(200.0f, 100.0f);
        EXPECT_FLOAT_EQ(picture->Scale.x, 2.5f);
        EXPECT_FLOAT_EQ(picture->Scale.y, 2.5f);
        EXPECT_EQ(picture->Positions, 0);
        EXPECT_TRUE(picture->m_bModified);

        // PC 0x5E2FA0 tests only the picture's own hidden bit, not inherited visibility.
        auto* parent = Make<ZROOM>("HiddenPictureParent");
        ASSERT_NE(parent, nullptr);
        parent->AttachGeom(picture, false);
        EXPECT_EQ(picture->BaseGeom()->Parent(), parent->BaseGeom());
        EXPECT_EQ(parent->ChildCount(), 1u);
        parent->BaseGeom()->SetControl(0x800u, 0u);
        EXPECT_TRUE(picture->BaseGeom()->IsHidden());
        Overlay->SetOverlaySurfaceHidden(true);
        EXPECT_EQ(picture->Hides, 3);
        EXPECT_NE(picture->BaseGeom()->Control() & 0x800u, 0u);
        Overlay->SetOverlaySurfaceHidden(true);
        EXPECT_EQ(picture->Hides, 3);
        Overlay->SetOverlaySurfaceHidden(false);
        EXPECT_EQ(picture->Hides, 4);
        EXPECT_EQ(picture->BaseGeom()->Control() & 0x800u, 0u);
        Overlay->SetOverlaySurfaceHidden(false);
        EXPECT_EQ(picture->Hides, 4);
        parent->BaseGeom()->SetControl(0u, 0x800u);
        parent->DetachGeom(picture->BaseGeom(), false);
        EXPECT_EQ(picture->BaseGeom()->Parent(), nullptr);
        EXPECT_EQ(parent->ChildCount(), 0u);
        EXPECT_GT(Window->Updates, 0u);
    }

    TEST_F(RH2OverlayTest, ShutterTargetsActiveShutterAndTracksTwoFovUpdates)
    {
        auto* probe = MethodProbe();
        probe->m_pSniperShutter = Root;
        probe->StartZoomShutter();
        EXPECT_EQ(probe->Starts, 0);
        auto* shutter = Make<ZGROUP>("ActiveShutter");
        probe->m_pShutter = shutter;
        probe->StartZoomShutter();
        EXPECT_EQ(probe->Target, shutter);
        EXPECT_EQ(probe->Message, probe->m_msgActivate);
        EXPECT_TRUE(probe->m_bZoomShutterActive);
        probe->Frame = 4.99f;
        probe->UpdateShutter();
        EXPECT_EQ(probe->m_iChangeFOVStatus, 0);
        probe->Frame = 5.0f;
        probe->UpdateShutter();
        EXPECT_EQ(probe->m_iChangeFOVStatus, 1);
        probe->UpdateShutter();
        probe->UpdateShutter();
        EXPECT_EQ(probe->m_iChangeFOVStatus, 2);
        EXPECT_EQ(probe->TargetRef, shutter->GetRef());
        EXPECT_EQ(probe->Message, probe->m_msgGetFrameNr);
        probe->Frame = -1.0f;
        probe->UpdateShutter();
        EXPECT_FALSE(probe->m_bZoomShutterActive);
    }

    TEST_F(RH2OverlayTest, EaseAndBumpKeepNativeThresholdAndOvershootBehavior)
    {
        auto* probe = MethodProbe();
        probe->m_bUseEaseIn = true;
        probe->m_fOverlayEaseInDistance = 24.0f;
        SysInterface().DeltaFrameTime = 0.1f;
        probe->UpdateEaseIn();
        EXPECT_FLOAT_EQ(probe->m_fOverlayEaseInDistance, 25.0f);
        EXPECT_TRUE(probe->m_bUseEaseIn);
        probe->m_fOverlayEaseInDistance = 26.0f;
        probe->UpdateEaseIn();
        EXPECT_FALSE(probe->m_bUseEaseIn);
        probe->AddOverlayBump(0.0f);
        EXPECT_FLOAT_EQ(probe->m_fOverlayBumpDistance, 200.0f);
        probe->AddOverlayBump(std::numeric_limits<float>::quiet_NaN());
        EXPECT_FLOAT_EQ(probe->m_fOverlayBumpDistance, 200.0f);
        probe->AddOverlayBump(0.0001220703125f);
        EXPECT_FLOAT_EQ(probe->m_fOverlayBumpDistance, 0.0001220703125f);
        auto* group = Make<ZGROUP>("FrameOverlay");
        probe->m_pActiveOverlay = group;
        probe->m_fOverlayEaseInDistance = 0.0f;
        probe->m_fOverlayBumpDistance = 10.0f;
        probe->ClassFrameUpdate();
        EXPECT_FLOAT_EQ(probe->m_fOverlayBumpDistance, -150.0f);
        EXPECT_FLOAT_EQ(probe->Position.z, -645.0f);
        EXPECT_EQ(probe->Transforms, 1);
        probe->ClassFrameUpdate();
        EXPECT_FLOAT_EQ(probe->m_fOverlayBumpDistance, 0.0f);
        EXPECT_FLOAT_EQ(probe->Position.z, -495.0f);
    }

    TEST_F(RH2OverlayTest, InactiveFrameDoesNotAdvanceEffects)
    {
        auto* probe = MethodProbe();
        probe->m_bUseEaseIn = true;
        probe->m_fOverlayBumpDistance = 100.0f;
        SysInterface().DeltaFrameTime = 1.0f;
        probe->ClassFrameUpdate();
        EXPECT_FLOAT_EQ(probe->m_fOverlayBumpDistance, 100.0f);
        EXPECT_FLOAT_EQ(probe->m_fOverlayEaseInDistance, 0.0f);
        EXPECT_EQ(probe->Transforms, 0);
    }
}
