#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/CEaseInOut.h>
#include <BloodMoney/Game/ZBloodTrails.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHitman3AutoAim.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZActionController.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZMovementBase.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(!std::is_abstract_v<ZHitman3>);
    static_assert(std::is_constructible_v<ZHitman3, const char*, ZBaseGeom*>);
    static_assert(std::is_same_v<decltype(&ZHitman3::ControlBody), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::Initialize), void (ZHitman3::*)()>);
    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(sizeof(ZHM3Inventory) == 0x0C);
    static_assert(sizeof(ZHM3InputControl) == 0x1C);
    static_assert(sizeof(ZHM3MovementControl) == 0x48);
    static_assert(sizeof(ZHitman3ControlMouseStrafe) == 0x18);
    static_assert(sizeof(ZHitman3ControlMouse) == 0x24);
    static_assert(sizeof(ZHitman3ControlConsoleStrafe) == 0x30);
    static_assert(sizeof(ZHitman3ControlConsole) == 0x28);
    static_assert(!std::has_virtual_destructor_v<ZHitman3ControlBase>);

    template <typename T>
    class ScopedValue
    {
    public:
        ScopedValue(T& value, T replacement) : Value(value), Previous(value) { Value = replacement; }
        ~ScopedValue() { Value = Previous; }
    private:
        T& Value;
        T Previous;
    };

    struct EmptyMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        EmptyMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(EmptyMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(EmptyMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(EmptyMaterialStream, Data);
        }
    };

    using PackedBytes = stlp::vector<char>;

    struct ConstructionPackedInputStream final : ZInputStreamBase
    {
        const PackedBytes& Bytes;
        size_t Offset = 0;

        explicit ConstructionPackedInputStream(const PackedBytes& bytes) : Bytes(bytes)
        {
            m_ChangeEndianness = false;
        }

        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const auto remaining = static_cast<uint32_t>(Bytes.size() - Offset);
            const auto count = size < remaining ? size : remaining;
            if (count)
                std::memcpy(address, &Bytes[Offset], count);
            Offset += count;
            return count;
        }

        uint32_t ReadChangeEndianness(char* address, uint32_t size, uint32_t mask) override
        {
            uint32_t count = 0;
            while (count < size && Offset < Bytes.size())
            {
                address[count ^ mask] = Bytes[Offset++];
                ++count;
            }
            return count;
        }
    };

    struct ConstructionPackedOutputStream final : IOutputStream
    {
        PackedBytes Bytes;

        uint32_t Write(const void* address, uint32_t size) override
        {
            const auto* data = static_cast<const char*>(address);
            Bytes.insert(Bytes.end(), data, data + size);
            return 0;
        }
    };

    template <typename T>
    void AppendPacked(PackedBytes& bytes, const T& value)
    {
        const auto* data = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), data, data + sizeof(T));
    }

    PackedBytes ConstructionPackedHeader(ISerializerStream::EType type, ISerializerStream::EContent content)
    {
        PackedBytes bytes;
        static constexpr char signature[] = "IOPacked v0.1";
        bytes.insert(bytes.end(), signature, signature + sizeof(signature));
        AppendPacked<uint8_t>(bytes, 0);
        AppendPacked<uint32_t>(bytes, type);
        AppendPacked<uint32_t>(bytes, content);
        if (type & ISerializerStream::TYPE_StringTable)
        {
            static constexpr char words[] = "\0CodecRoom";
            AppendPacked<uint32_t>(bytes, 1); // Largest token; token zero is the empty name.
            AppendPacked<uint32_t>(bytes, sizeof(words));
            bytes.insert(bytes.end(), words, words + sizeof(words));
        }
        AppendPacked<uint32_t>(bytes, 0); // No object records or post-load callbacks.
        return bytes;
    }

    template <typename T>
    void AppendPackedField(PackedBytes& bytes, ISerializerStream::EType type, ZPackedStream::ETag tag, const T& value)
    {
        if (type & ISerializerStream::TYPE_Tags)
            AppendPacked<uint8_t>(bytes, static_cast<uint8_t>(tag));
        AppendPacked(bytes, value);
    }

    struct FinishConstructionPackedStream
    {
        ISerializerStream& Stream;
        ~FinishConstructionPackedStream()
        {
            // Failed tag assertions must report a test failure, not abort later in
            // ISerializerStream's unfinished-stream destructor. These streams have
            // no object records, so End cannot invoke scene post-load callbacks.
            if (!Stream.m_Finished)
                Stream.End();
        }
    };

    // PC own-chain indices, not names: all 105 nodes have null member names.
    constexpr uint32_t CurrentRoomPropertyIndex = 63;
    constexpr uint32_t AccessoryCountPropertyIndex = 28;
    constexpr uint32_t ForceThirdPersonCountPropertyIndex = 29;
    constexpr uint32_t PackedSentinel = 0x13579BDF;

    RTP::cProperty* HitmanPropertyAt(uint32_t index)
    {
        auto* node = ZHitman3::Info.First;
        while (node && index--)
            node = node->m_Next;
        return reinterpret_cast<RTP::cProperty*>(node);
    }

    class ConstructionInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class ZHitman3ConstructionTest : public Tests::EngineFixture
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
            PreviousGame = g_pGameData;
            PreviousInput = SysInput::instance;
            PreviousAction = Action::instance;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});

            EngineFixture::SetUp();
            PreviousRoot = EngineData().m_pRoot;
            // EngineFixture deliberately does not publish its dummy system interface.
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                ScopedValue<bool> defaults(CConfiguration::m_bInitConfig, false);
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            Input = ZUniMemory::New<ConstructionInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            BaselineEventRefs = ZEventBuffer::Instance().m_EventRefs->Count();
            Game = ZUniMemory::New<ZHM3GameData>();
            // These tables normally arrive later through InitWeaponHandles.
            Game->m_pTotalWeaponPrims = nullptr;
            Game->m_pUsedWeaponPrims = nullptr;
            Game->m_pBigWeaponPrims = nullptr;
        }

        void TearDown() override
        {
            DestroyHitman();
            // Delete the attached room first; its pooled Delete detaches it from Root.
            if (Room)
                Room->Delete();
            if (Root)
                Root->Delete();
            EngineData().m_pRoot = PreviousRoot;
            // Options borrow Configuration; all geometry and game data die before it.
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
            ZUniMemory::Delete(Actions);
            Action::instance = PreviousAction;
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        void ConstructHitman()
        {
            ASSERT_EQ(Hitman, nullptr);
            Base = ZGeomBuffer::Instance().AllocGeom("Ground", ZHitman3::m_TypeId, nullptr);
            ASSERT_NE(Base, nullptr) << "ZHitman3 must have a concrete geometry producer";
            ASSERT_NE(Base->GetGeom(), nullptr);
            Hitman = dynamic_cast<ZHitman3*>(Base->GetGeom());
            ASSERT_NE(Hitman, nullptr);
            // ZIKLNKOBJ's ctor currently leaves this pointer indeterminate, although
            // its destructor reads it. Bind the real embedded dispatcher, without
            // running scene ClassInit (which needs cameras, suits and movements).
            Hitman->ZIKLNKOBJ::CreateActionDispatcher();
        }

        void DestroyHitman()
        {
            if (!Hitman)
                return;
            auto* consoleStrafe = static_cast<ZHitman3ControlConsoleStrafe*>(Hitman->m_pControlConsoleStrafe);
            Hitman->Delete();
            Hitman = nullptr;
            Base = nullptr;
            // PC 0x62D4F0 omits this allocation; do not leak it from each test.
            ZUniMemory::Delete(consoleStrafe);
        }

        void InstallRoomTree()
        {
            ASSERT_EQ(Root, nullptr);
            auto* rootBase = ZGeomBuffer::Instance().AllocGeom("ROOT", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = dynamic_cast<ZROOM*>(rootBase->GetGeom());
            ASSERT_NE(Root, nullptr);
            EngineData().m_pRoot = Root;
            auto* roomBase = ZGeomBuffer::Instance().AllocGeom("CodecRoom", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(roomBase, nullptr);
            Room = dynamic_cast<ZROOM*>(roomBase->GetGeom());
            ASSERT_NE(Room, nullptr);
            Root->AttachGeom(Room, false);
            ASSERT_EQ(Room->BaseGeom()->ParentGroup(), Root);
            ASSERT_NE(Room->GetRef(), 0u);
            ASSERT_EQ(EngineData().GetREFByName("CodecRoom"), Room->GetRef());
        }

        void LoadOwnLevelRoom(ISerializerStream::EType type, bool namedRoom)
        {
            SCOPED_TRACE(::testing::Message() << "type=" << type << " namedRoom=" << namedRoom);
            auto bytes = ConstructionPackedHeader(type, ISerializerStream::CONTENT_LevelFile);
            // Hand-authored PC wire data: the entire own level chain is ONE string.
            if (type & ISerializerStream::TYPE_StringTable)
                AppendPackedField(bytes, type, ZPackedStream::TAG_String, namedRoom ? 1u : 0u);
            else
            {
                const char* name = namedRoom ? "CodecRoom" : "";
                const auto length = static_cast<uint32_t>(std::strlen(name));
                AppendPackedField(bytes, type, ZPackedStream::TAG_String, length);
                bytes.insert(bytes.end(), name, name + length);
            }
            const auto sentinelOffset = bytes.size();
            AppendPackedField(bytes, type, ZPackedStream::TAG_Container, PackedSentinel);

            Hitman->m_pCurrentRoom = namedRoom ? nullptr : Room;
            Hitman->m_fHitpoints = 87.0f;
            Hitman->m_CurrentStatusExtended = 0x2468u;
            auto ownInfo = Hitman->GetProperties();
            ownInfo.Super = nullptr; // No inherited properties or scene PreLoad dependencies.
            ConstructionPackedInputStream stream(bytes);
            ZPackedInput input(&stream);
            FinishConstructionPackedStream finish{input};
            ASSERT_NO_THROW(RTP::LoadSerializable(Hitman, &ownInfo, input));
            EXPECT_EQ(Hitman->m_pCurrentRoom, namedRoom ? Room : nullptr);
            EXPECT_FLOAT_EQ(Hitman->m_fHitpoints, 87.0f);
            EXPECT_EQ(Hitman->m_CurrentStatusExtended, 0x2468u);
            ASSERT_EQ(stream.Offset, sentinelOffset);
            uint32_t sentinel = 0;
            ASSERT_NO_THROW(input.ExchangeContainer(ZToken::Void, &sentinel));
            EXPECT_EQ(sentinel, PackedSentinel);
            EXPECT_EQ(stream.Offset, bytes.size());
            input.End();
        }

        ZHitman3* Hitman = nullptr;
        ZBaseGeom* Base = nullptr;
        ZHM3GameData* Game = nullptr;
        uint32_t BaselineEventRefs = 0;
        ZROOM* Root = nullptr;
        ZROOM* Room = nullptr;

    private:
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
        EmptyMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        ScopedValue<BS_Runtime::ZMaterialDescriptionDB*> Materials{
            BS_Runtime::ZMaterialDescriptionDB::m_Instance, BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        ScopedValue<TScenePropertyID> ContactDust{ZIKLNKOBJ::ContactDepris, ZIKLNKOBJ::ContactDepris};
        ScopedValue<TAudioPropertyID> ContactSound{
            ZLNKWHANDS::m_MaterialProperty_SoundContact, ZLNKWHANDS::m_MaterialProperty_SoundContact};
        ScopedValue<TAudioPropertyID> SoundMaterial{
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial, ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        ScopedValue<ZMSGID> CutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd, ZLNKWHANDS::s_msgCutSequenceEnd};
        ScopedValue<bool> StaticAnims{
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS, ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        ScopedValue<float> TurnX{g_fHitmanControlTurnX, g_fHitmanControlTurnX};
        ScopedValue<float> TurnY{g_fHitmanControlTurnY, g_fHitmanControlTurnY};
        ScopedValue<float> ZoomFactor{g_fHitmanControlZoomTurnFactor, g_fHitmanControlZoomTurnFactor};
        ZROOM* PreviousRoot = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        ZActionManager* PreviousAction = nullptr;
        ConstructionInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
    };

    enum class ClassInit2Step { Movement, Camera, HeadBone };
    using ClassInit2Steps = stlp::vector<ClassInit2Step>;

    class ClassInit2Movement final : public ZMovementBase
    {
    public:
        ClassInit2Movement(ZHitman3* hitman, ClassInit2Steps& steps)
            : ZMovementBase(hitman, 31), Hitman(hitman), Steps(steps) {}

        void ClassInit2() override
        {
            Steps.push_back(ClassInit2Step::Movement);
            // This callback is reached through ZPlayer::ClassInit2, not a test substitute.
            EXPECT_EQ(Hitman->m_rThis, 0u);
            EXPECT_FALSE(Hitman->m_bPostInit);
            EXPECT_FLOAT_EQ(Hitman->m_fHitpoints, -60.0f);
            auto* controller = ZActionController::GetCurrentController(false);
            EvaluatorsAtInit = controller ? controller->m_iEvaluators : 0;
        }

        int EvaluatorsAtInit = -1;
    private:
        ZHitman3* Hitman;
        ClassInit2Steps& Steps;
    };

    class ClassInit2Camera final : public ZHM3Camera
    {
    public:
        ClassInit2Camera(ZHitman3* hitman, ClassInit2Steps& steps) : Hitman(hitman), Steps(steps)
        {
            InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
        }

        void SetFollowGeom(ZREF ref) override
        {
            ++FollowCalls;
            FollowRef = ref;
            Steps.push_back(ClassInit2Step::Camera);
            EXPECT_EQ(ref, Hitman->GetRef());
            EXPECT_EQ(Hitman->m_rThis, ref);
            auto* controller = ZActionController::GetCurrentController(false);
            ASSERT_NE(controller, nullptr);
            ASSERT_EQ(controller->m_iEvaluators, 1);
            ASSERT_NE(controller->m_apDistCheck[0], nullptr);
            EXPECT_EQ(controller->m_apDistCheck[0]->GetOtherObj(), ref);
            // Camera binding precedes the zone, difficulty, inventory and guide work.
            EXPECT_EQ(Hitman->m_pZoneControl, nullptr);
            EXPECT_FALSE(Hitman->m_bPostInit);
            EXPECT_FLOAT_EQ(Hitman->m_fHitpoints, -60.0f);
            EXPECT_EQ(Hitman->m_pInventoryEvent, nullptr);
            EXPECT_EQ(Hitman->m_pMovementGuideList->m_pGuideList, nullptr);
        }

        int FollowCalls = 0;
        ZREF FollowRef = 0;
    private:
        ZHitman3* Hitman;
        ClassInit2Steps& Steps;
    };

    class ClassInit2Prim final : public ZPrimControlWintel
    {
    public:
        explicit ClassInit2Prim(ClassInit2Steps& steps) : ZPrimControlWintel(false), Steps(steps)
        {
            std::memset(Lookup, 0xFF, sizeof(Lookup));
            Lookup[7] = 23;
        }

        const uint8_t* GetBoneIdToIndexLookup(uint32_t prim) override
        {
            EXPECT_EQ(prim, 1u);
            Steps.push_back(ClassInit2Step::HeadBone);
            // Observe the native HeadBoneIndex call after InitInventory and guide Init2.
            EXPECT_TRUE(Hitman->m_bPostInit);
            EXPECT_EQ(Hitman->m_pZoneControl, ExpectedZone);
            EXPECT_EQ(Hitman->m_pMovementGuideList->m_pGuideList, ExpectedGuide);
            EXPECT_NE(Hitman->m_pInventoryEvent, nullptr);
            if (Hitman->m_pInventoryEvent)
                EXPECT_EQ(Hitman->m_pInventory, Hitman->m_pInventoryEvent->GetInventoryList());
            const auto settings = static_cast<ZHM3GameData*>(g_pGameData)->GetDifficultySettings();
            EXPECT_FLOAT_EQ(Hitman->m_fHitpoints, static_cast<float>(settings.ihitmanhitpoints));
            EXPECT_FLOAT_EQ(Hitman->m_fHitpointsMax, static_cast<float>(settings.ihitmanhitpoints));
            EXPECT_EQ(Hitman->m_iHitmanHitpoints, settings.ihitmanhitpoints);
            EXPECT_FLOAT_EQ(Hitman->m_fFallingDamageMultiplier, settings.ffallingdamagemultiplier);
            EXPECT_FLOAT_EQ(Hitman->m_fLockPickTimeMultiplier, settings.flockpicktimemultiplier);
            EXPECT_EQ(Hitman->m_bAllowHeadShotsAgainstHitman, settings.bheadshotsagainsthitman);
            EXPECT_FLOAT_EQ(Hitman->m_fAdrenalineHitpoints, 0.0f);
            EXPECT_FLOAT_EQ(Hitman->m_fAdrenalineTimer, 0.0f);
            EXPECT_FLOAT_EQ(Hitman->m_GrabData.radius, -5.0f);
            EXPECT_FLOAT_EQ(Hitman->m_fMapClosedTime, -81.0f);
            return Lookup;
        }

        ZHitman3* Hitman = nullptr;
        ZGEOM* ExpectedZone = nullptr;
        ZLIST* ExpectedGuide = nullptr;
        uint8_t Lookup[256];
    private:
        ClassInit2Steps& Steps;
    };

    class ZHitman3ClassInit2Test : public ZHitman3ConstructionTest
    {
    protected:
        void SetUp() override
        {
            ZHitman3ConstructionTest::SetUp();
            PreviousRender = g_pRenderDll;
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prim = ZUniMemory::New<ClassInit2Prim>(Steps);
            Render->m_pPrimControl = Prim;
            g_pRenderDll = Render;
            // Match the second scene-init phase: AddEvent must run Init/Init2 so
            // CallEvents dispatches the real inventory command (New is inactive).
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_Init2;
            Game->m_LevelLinking.m_sProfile.m_iDifficulty = eeROOKIE;
            ASSERT_NO_FATAL_FAILURE(InstallRoomTree());
            ASSERT_NO_FATAL_FAILURE(ConstructForClassInit2());
        }

        void TearDown() override
        {
            // Public ClassInit2 is exercised without a full scene DoInit. Its newly
            // created controller may therefore not reach the status that calls End.
            if (auto* controller = ZActionController::GetCurrentController(false))
                controller->End();
            if (Base)
                Base->m_lPrim = 0;
            DestroyHitman();
            ZUniMemory::Delete(Camera);
            if (Room)
            {
                Room->Delete();
                Room = nullptr;
            }
            if (Root)
            {
                Root->Delete();
                Root = nullptr;
            }
            EngineData().m_pRoot = nullptr;
            for (ZREF ref : SceneRefs)
                EXPECT_EQ(ZGEOM::RefToPtr(ref), nullptr);
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
            // Render owns Prim; leave it alive until all native geometries are gone.
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            ZHitman3ConstructionTest::TearDown();
        }

        void ConstructForClassInit2()
        {
            ASSERT_NO_FATAL_FAILURE(ConstructHitman());
            ZMessageResolver::ResolveAll();
            Base->m_lPrim = 1;
            Prim->Hitman = Hitman;
            Hitman->m_pCameraControl = nullptr;
            Hitman->m_pWeaponsGroup = nullptr;
            Hitman->m_pBloodTrails = nullptr;
            Hitman->m_pFootPrints = nullptr;
            Hitman->m_pSuitcaseUnpackSniper = nullptr;
            Hitman->m_pSuitcasePackSniper = nullptr;
            Hitman->m_pPackFlightCase = nullptr;
            Hitman->m_pUnPackFlightCase = nullptr;
            Hitman->m_pHitmanDeathSequenceIngame = nullptr;
            Hitman->m_pPostFilterAnimDeathSequence = nullptr;
            Hitman->m_rThis = 0;
            Hitman->m_pZoneControl = nullptr;
            Hitman->m_bPostInit = false;
            Hitman->m_fHitpoints = -60.0f;
            Hitman->m_fHitpointsMax = -61.0f;
            Hitman->m_iHitmanHitpoints = -62;
            Hitman->m_bAllowHeadShotsAgainstHitman = true;
            Hitman->m_fFallingDamageMultiplier = -63.0f;
            Hitman->m_fLockPickTimeMultiplier = -64.0f;
            Hitman->m_fAdrenalineHitpoints = 65.0f;
            Hitman->m_fAdrenalineTimer = 66.0f;
            Hitman->m_BoneGrabIndex = -67;
            Hitman->m_GrabData.radius = -5.0f;
            Hitman->m_fMapClosedTime = -81.0f;
            Hitman->m_fDeathSequencePostFilterNrFrames = -82.0f;
            Hitman->m_pMovementGuideList->m_pGuideList = nullptr;
            // A real movement in a sparse high slot observes the base-class call.
            ASSERT_EQ(Hitman->ZPlayer::m_Movements[31], nullptr);
            Movement = ZUniMemory::New<ClassInit2Movement>(Hitman, Steps);
            Hitman->RegisterMovement(Movement);
        }

        template <typename T>
        T* MakeSceneGeom(const char* name)
        {
            auto* base = ZGeomBuffer::Instance().AllocGeom(name, T::m_TypeId, nullptr);
            EXPECT_NE(base, nullptr);
            auto* geom = base ? dynamic_cast<T*>(base->GetGeom()) : nullptr;
            EXPECT_NE(geom, nullptr);
            if (geom)
            {
                // These are lookup-only markers in a headless scene. Suppress
                // room draw-list attachment before parenting native ZSTDOBJs.
                base->SetControl(ZCINVISIBLE, 0u);
                Root->AttachGeom(geom, false);
                EXPECT_EQ(base->ParentGroup(), Root);
                SceneRefs.push_back(geom->GetRef());
                EXPECT_EQ(ZGEOM::RefToPtr(geom->GetRef()), geom);
            }
            return geom;
        }

        void Publish(const char* key, ZGEOM* geom)
        {
            ASSERT_NE(geom, nullptr);
            EngineData().GetSceneCom()->SetVal(key, static_cast<int>(geom->GetRef()), CCOM_TYPE_INT32);
            ASSERT_EQ(EngineData().GetSceneVar(key), geom->GetRef());
        }

        void ExpectSteps(bool withCamera = false)
        {
            ASSERT_EQ(Steps.size(), withCamera ? 3u : 2u);
            EXPECT_EQ(Steps[0], ClassInit2Step::Movement);
            if (withCamera)
                EXPECT_EQ(Steps[1], ClassInit2Step::Camera);
            EXPECT_EQ(Steps[Steps.size() - 1], ClassInit2Step::HeadBone);
        }

        void ExpectInventory()
        {
            auto* inventory = dynamic_cast<CInventory*>(Hitman->FindEvent("Inventory"));
            ASSERT_NE(inventory, nullptr);
            EXPECT_EQ(Hitman->m_pInventoryEvent, inventory);
            EXPECT_EQ(inventory->m_pBaseGeom, Hitman);
            EXPECT_EQ(ZEventBase::RefToPtr(inventory->GetRef()), inventory);
            EXPECT_EQ(Hitman->m_pInventory, inventory->GetInventoryList());
        }

        void ExpectDifficulty(const SDifficultySettings& settings)
        {
            EXPECT_FLOAT_EQ(Hitman->m_fHitpoints, static_cast<float>(settings.ihitmanhitpoints));
            EXPECT_FLOAT_EQ(Hitman->m_fHitpointsMax, static_cast<float>(settings.ihitmanhitpoints));
            EXPECT_EQ(Hitman->m_iHitmanHitpoints, settings.ihitmanhitpoints);
            EXPECT_FLOAT_EQ(Hitman->m_fFallingDamageMultiplier, settings.ffallingdamagemultiplier);
            EXPECT_FLOAT_EQ(Hitman->m_fLockPickTimeMultiplier, settings.flockpicktimemultiplier);
            EXPECT_EQ(Hitman->m_bAllowHeadShotsAgainstHitman, settings.bheadshotsagainsthitman);
            EXPECT_FLOAT_EQ(Hitman->m_fAdrenalineHitpoints, 0.0f);
            EXPECT_FLOAT_EQ(Hitman->m_fAdrenalineTimer, 0.0f);
        }

        ClassInit2Steps Steps;
        ClassInit2Movement* Movement = nullptr; // Owned by the native player.
        ClassInit2Camera* Camera = nullptr;
        ClassInit2Prim* Prim = nullptr; // Owned by Render.
        stlp::vector<ZREF> SceneRefs;
    private:
        ZRenderBaseDll* Render = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        ScopedValue<int32_t> ContactProperty{ZMovementBase::m_lContactSoundProperty,
            ZMovementBase::m_lContactSoundProperty};
        ScopedValue<ZEventBase::EStatus> EventStatus{ZEventBase::m_DefaultStatus, ZEventBase::m_DefaultStatus};
    };

    TEST_F(ZHitman3ConstructionTest, RealFactoryBindsGroundNameBaseAndNativeIdentity)
    {
        auto* producer = ZGEOM::GetFactory().Find(ZHitman3::m_TypeId);
        ASSERT_NE(producer, nullptr);
        EXPECT_NE(producer->m_pCreator, nullptr);
        EXPECT_EQ(producer->m_lSize, 0x1478u);
        EXPECT_STREQ(producer->ClassInfoName(), "ZHitman3");
        EXPECT_STREQ(producer->ParentClass(), "ZPlayer");
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        EXPECT_STREQ(Base->Name(), "Ground");
        EXPECT_EQ(Hitman->BaseGeom(), Base);
        EXPECT_EQ(Base->GetGeom(), static_cast<ZGEOM*>(Hitman));
        EXPECT_EQ(Hitman->GetOldClassInfo(), producer);
        EXPECT_EQ(producer, ZHitman3::m_OldClassInfo);
        EXPECT_EQ(&Hitman->GetProperties(), &ZHitman3::Info);
        EXPECT_EQ(Hitman->GetObjectId(), ZHitman3::m_Id);
        uint32_t id = 0, mask = 0;
        Hitman->GetObjectIdAndMask(id, mask);
        EXPECT_EQ(id, ZHitman3::m_Id);
        EXPECT_EQ(mask, ZHitman3::m_Mask);
        EXPECT_TRUE(Hitman->IsDerivedFrom<ZPlayer>());
    }

    TEST_F(ZHitman3ConstructionTest, ConstructorPublishesRealPlayerAndInitializesSixtyHitpoints)
    {
        ASSERT_EQ(Game->m_Hitman3, nullptr);
        ASSERT_EQ(Game->m_rPlayer, 0u);
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        EXPECT_EQ(g_pGameData, Game);
        EXPECT_EQ(Game->m_Hitman3, Hitman);
        EXPECT_NE(Hitman->GetRef(), 0u);
        EXPECT_EQ(Game->m_rPlayer, Hitman->GetRef());
        EXPECT_EQ(Game->GetPlayer(0), static_cast<ZPlayer*>(Hitman));
        EXPECT_EQ(ZGEOM::RefToPtr(Game->m_rPlayer), static_cast<ZGEOM*>(Hitman));
        EXPECT_FLOAT_EQ(Hitman->m_fHitpoints, 60.0f);
        EXPECT_FLOAT_EQ(Hitman->m_fHitpointsMax, 60.0f);
        EXPECT_FLOAT_EQ(Hitman->m_fAdrenalineHitpoints, 0.0f);
        EXPECT_FLOAT_EQ(Hitman->m_fAdrenalineTimer, 0.0f);
        EXPECT_FALSE(Hitman->m_bPostInit);
    }

    TEST_F(ZHitman3ConstructionTest, ConstructorCreatesThreeRealOwnedHelpersWithoutSceneInitialization)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        ASSERT_NE(Hitman->m_pTimeMultEffectControl, nullptr);
        ASSERT_NE(Hitman->m_pMovementGuideList, nullptr);
        ASSERT_NE(Hitman->m_pAutoAim, nullptr);
        EXPECT_FALSE(Hitman->m_pTimeMultEffectControl->m_bActive);
        EXPECT_EQ(Hitman->m_pMovementGuideList->m_lNrEntries, 0u);

        EXPECT_EQ(Hitman->m_pAutoAim->m_pTrackObjects, nullptr);
        EXPECT_EQ(Hitman->m_pAutoAim->GetTarget(), nullptr);
        EXPECT_EQ(Hitman->m_pAutoAim->m_vTargetScreenPosition, ZVector3(0.0f));
        EXPECT_FALSE(Hitman->m_bAutoAimEnabled);
    }

    TEST_F(ZHitman3ConstructionTest, ConstructorAllocatesAllFourNativeConcreteControlsWithCorrectOwners)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        auto* movement = static_cast<ZHM3MovementControl*>(Hitman);
        auto* mouseStrafe = dynamic_cast<ZHitman3ControlMouseStrafe*>(movement->m_pControlMouseStrafe);
        auto* mouse = dynamic_cast<ZHitman3ControlMouse*>(movement->m_pControlMouse);
        auto* consoleStrafe = dynamic_cast<ZHitman3ControlConsoleStrafe*>(movement->m_pControlConsoleStrafe);
        auto* console = dynamic_cast<ZHitman3ControlConsole*>(movement->m_pControlConsole);
        ASSERT_NE(mouseStrafe, nullptr);
        ASSERT_NE(mouse, nullptr);
        ASSERT_NE(consoleStrafe, nullptr);
        ASSERT_NE(console, nullptr);
        EXPECT_EQ(sizeof(*mouseStrafe), 0x18u);
        EXPECT_EQ(sizeof(*mouse), 0x24u);
        EXPECT_EQ(sizeof(*consoleStrafe), 0x30u);
        EXPECT_EQ(sizeof(*console), 0x28u);
        EXPECT_EQ(mouseStrafe->m_pControl, movement);
        EXPECT_EQ(mouse->m_pControl, movement);
        EXPECT_EQ(consoleStrafe->m_pControl, movement);
        EXPECT_EQ(console->m_pControl, movement);
        EXPECT_EQ(mouse->m_pHitman, Hitman);
        EXPECT_EQ(console->m_pHitman, Hitman);
        EXPECT_EQ(mouseStrafe->m_iMovementSpeedStep, 0);
        EXPECT_EQ(mouse->m_iMovementSpeedStep, 0);
        EXPECT_FLOAT_EQ(g_fHitmanControlTurnX, 0.0f);
        EXPECT_FLOAT_EQ(g_fHitmanControlTurnY, 0.0f);
        EXPECT_FLOAT_EQ(g_fHitmanControlZoomTurnFactor, 1.0f);
    }

    TEST_F(ZHitman3ConstructionTest, MovementConstructorPreservesPcDefaultsAndRealEaseObject)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        auto& movement = static_cast<ZHM3MovementControl&>(*Hitman);
        EXPECT_FLOAT_EQ(movement.m_vTurnMultiplier.x, 1.0f);
        EXPECT_FLOAT_EQ(movement.m_vTurnMultiplier.y, 1.0f);
        EXPECT_EQ(movement.m_vMoveSpeed, ZVector3(0.0f));
        EXPECT_FLOAT_EQ(movement.m_fMovementSpeedPrc, 0.0f);
        EXPECT_FALSE(movement.m_bDisableMovement);
        EXPECT_FALSE(movement.m_bStrafeModeActive);
        EXPECT_FALSE(movement.m_bNoTurnStrafeMode);
        EXPECT_FALSE(movement.m_bForceFaceCamera);
        ASSERT_NE(movement.m_pTurnEaseInOut, nullptr);
        EXPECT_FLOAT_EQ(movement.m_pTurnEaseInOut->m_fValueOn, 1.0f);
        EXPECT_FLOAT_EQ(movement.m_pTurnEaseInOut->m_fValueOff, 0.05f);
        EXPECT_FLOAT_EQ(movement.m_pTurnEaseInOut->m_fDiff, 3.5f);
        EXPECT_FLOAT_EQ(movement.m_pTurnEaseInOut->m_fValue, 0.05f);
        EXPECT_FALSE(movement.m_pTurnEaseInOut->m_bActive);
    }

    TEST_F(ZHitman3ConstructionTest, MovementInitSelectsMouseAndSwitchesToStrafeWithoutReplacingControls)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        auto& movement = static_cast<ZHM3MovementControl&>(*Hitman);
        // PC leaves m_pCurrentControl untouched in the ctor; Init owns selection.
        ASSERT_FALSE(ZHM3MovementControl::UseGameController());
        movement.Init();
        EXPECT_EQ(movement.m_pCurrentControl, movement.m_pControlMouse);
        movement.SetMovementControlType(eMovementType_Strafe);
        EXPECT_EQ(movement.m_pCurrentControl, movement.m_pControlMouseStrafe);
        movement.SetMovementControlType(eMovementType_Normal);
        EXPECT_EQ(movement.m_pCurrentControl, movement.m_pControlMouse);
    }

    TEST_F(ZHitman3ConstructionTest, ConstructorAppliesRepresentativePcGameplayAndPoseDefaults)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        EXPECT_TRUE(Hitman->m_bFootStepSoundsEnabled);
        EXPECT_TRUE(Hitman->m_bFootStepEventsEnabled);
        EXPECT_EQ(Hitman->m_lFootStepEvent, 8);
        EXPECT_EQ(Hitman->m_fPelvisUpDown, ZVector3(-35.0f, -10.0f, 4.0f));
        EXPECT_EQ(Hitman->m_lCurrentDefIndex, 3u);
        EXPECT_EQ(Hitman->m_CurrentStatusExtended, 0u);
        EXPECT_EQ(Hitman->m_BoneGrabIndex, -1);
        EXPECT_TRUE(Hitman->m_bUseItemUBAnim);
        EXPECT_TRUE(Hitman->m_bVisibleToCameraUpdate);
        EXPECT_TRUE(Hitman->m_bCameraToggleAllowed);
        EXPECT_FALSE(Hitman->m_Enabled.m_bNightVisionEnabled);
        EXPECT_FALSE(Hitman->m_Enabled.m_bBinocularsEnabled);
        EXPECT_TRUE(Hitman->m_Enabled.m_bFacingEnabled);
        EXPECT_FALSE(Hitman->m_Actions.m_bChangingClothes);
        EXPECT_FALSE(Hitman->m_ForceFlags.m_bForceCrouch);
        EXPECT_FALSE(Hitman->m_ForceFlags.m_bDragPosForced);
        EXPECT_EQ(Hitman->m_eRoomZone, ::Hitman::eZoneUNDEFINED);
        EXPECT_EQ(Hitman->m_eCustomZone, ::Hitman::eZoneUNDEFINED);
        EXPECT_TRUE(Hitman->m_bZoneClear);
        EXPECT_TRUE(Hitman->m_bRequestZoneValidate);
        EXPECT_FLOAT_EQ(Hitman->m_fLightMultiplier, 0.5f);
        EXPECT_FLOAT_EQ(Hitman->m_fVisionRangeMultiplier, 1.0f);
        EXPECT_EQ(Hitman->m_eHideState, eHideNone);
        EXPECT_EQ(Hitman->m_eHideAnimState, eHideNone);
        EXPECT_EQ(Hitman->m_vForcePos, ZVector3(0.0f));
        // PC mreset (0x436E00) uses Glacier's X/Z-swapped basis, not the
        // conventional diagonal identity matrix.
        const float forceBasis[] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f};
        for (int i = 0; i < 9; ++i)
            EXPECT_FLOAT_EQ(Hitman->m_mForceMat.data[i], forceBasis[i]);
        ZVector3 root;
        Hitman->GetRootPoint(root);
        EXPECT_EQ(Hitman->m_ActorAimPoint, root);
        EXPECT_EQ(Hitman->m_vLastValidPFPos, root);
        EXPECT_EQ(Hitman->m_pCurrentSuit, nullptr);
        EXPECT_EQ(Hitman->m_pCurrentVictim, nullptr);
        EXPECT_EQ(Hitman->m_pTie, nullptr);
        EXPECT_EQ(Hitman->m_PlantedBombs.Count(), 0u);
    }

    TEST_F(ZHitman3ConstructionTest, OwnMetadataHas105PcNodesAndOnlyCurrentRoomUsesLevelFilter)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        const auto& info = Hitman->GetProperties();
        EXPECT_EQ(&info, &ZHitman3::Info);
        ASSERT_NE(info.Super, nullptr);
        EXPECT_STREQ(info.Name, "ZHitman3");
        uint32_t count = 0, levelCount = 0, savedGameCount = 0;
        for (auto* node = info.First; node; node = node->m_Next)
        {
            ASSERT_LT(count, 105u) << "Unexpected extra node or cycle in the own chain";
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, count == CurrentRoomPropertyIndex ? 1u : 2u) << count;
            levelCount += node->m_Filter == 1u;
            savedGameCount += node->m_Filter == 2u;
            auto* property = reinterpret_cast<RTP::cProperty*>(node);
            ASSERT_NE(property->m_VirtualTable, nullptr);
            EXPECT_NE(property->m_VirtualTable->Load, nullptr);
            EXPECT_NE(property->m_VirtualTable->Save, nullptr);
            ++count;
        }
        EXPECT_EQ(count, 105u);
        EXPECT_EQ(levelCount, 1u);
        EXPECT_EQ(savedGameCount, 104u);
        EXPECT_EQ(reinterpret_cast<const char*>(&Hitman->m_pCurrentRoom)
            - reinterpret_cast<const char*>(Hitman), 0x12D0);
    }

    TEST_F(ZHitman3ConstructionTest, OwnLevelChainLoadsOnlyCurrentRoomNameInPcTaggedAndReleaseFiles)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        ASSERT_NO_FATAL_FAILURE(InstallRoomTree());
        for (const auto type : {ISerializerStream::TYPE_LevelFile, ISerializerStream::TYPE_LevelFileRelease})
        {
            ASSERT_NO_FATAL_FAILURE(LoadOwnLevelRoom(type, false));
            ASSERT_NO_FATAL_FAILURE(LoadOwnLevelRoom(type, true));
        }
    }

    TEST_F(ZHitman3ConstructionTest, RejectsInlineLevelRoomNamesAsOnPc)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        ASSERT_NO_FATAL_FAILURE(InstallRoomTree());
        auto* property = HitmanPropertyAt(CurrentRoomPropertyIndex);
        ASSERT_NE(property, nullptr);
        ASSERT_NE(property->m_VirtualTable, nullptr);
        for (const bool namedRoom : {false, true})
        {
            SCOPED_TRACE(namedRoom);
            auto bytes = ConstructionPackedHeader(ISerializerStream::TYPE_Tags, ISerializerStream::CONTENT_LevelFile);
            const char* name = namedRoom ? "CodecRoom" : "";
            const auto length = static_cast<uint32_t>(std::strlen(name));
            const auto propertyOffset = bytes.size();
            AppendPackedField(bytes, ISerializerStream::TYPE_Tags, ZPackedStream::TAG_String, length);
            bytes.insert(bytes.end(), name, name + length);
            Hitman->m_pCurrentRoom = Room;
            ConstructionPackedInputStream stream(bytes);
            ZPackedInput input(&stream);
            FinishConstructionPackedStream finish{input};
            // PC 0x4578D0 requires TYPE_StringTable even for an empty const char*.
            EXPECT_THROW(property->m_VirtualTable->Load(&property->m_Node, &input, Hitman), std::runtime_error);
            EXPECT_EQ(stream.Offset, propertyOffset + sizeof(uint8_t));
            EXPECT_EQ(Hitman->m_pCurrentRoom, Room);
            input.End();
        }
    }

    TEST_F(ZHitman3ConstructionTest, CurrentRoomPropertyLoadsNumericSavedGameRefsAndSavesPcUInt32Bytes)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        ASSERT_NO_FATAL_FAILURE(InstallRoomTree());
        auto* property = HitmanPropertyAt(CurrentRoomPropertyIndex);
        ASSERT_NE(property, nullptr);
        ASSERT_NE(property->m_VirtualTable, nullptr);
        ASSERT_EQ(property->m_Node.m_Filter, 1u);
        // The own saved-game filter skips this node; invoke its codec directly.
        for (const bool hasRoom : {false, true})
        {
            SCOPED_TRACE(hasRoom);
            const uint32_t ref = hasRoom ? Room->GetRef() : 0u;
            auto bytes = ConstructionPackedHeader(ISerializerStream::TYPE_Tags, ISerializerStream::CONTENT_SavedGame);
            // uint32 REF uses TAG_Int32, NOT TAG_Reference or TAG_String.
            AppendPackedField(bytes, ISerializerStream::TYPE_Tags, ZPackedStream::TAG_Int32, ref);
            const auto sentinelOffset = bytes.size();
            AppendPackedField(bytes, ISerializerStream::TYPE_Tags, ZPackedStream::TAG_Container, PackedSentinel);
            Hitman->m_pCurrentRoom = hasRoom ? nullptr : Room;
            ConstructionPackedInputStream stream(bytes);
            ZPackedInput input(&stream);
            FinishConstructionPackedStream finish{input};
            ASSERT_NO_THROW(property->m_VirtualTable->Load(&property->m_Node, &input, Hitman));
            EXPECT_EQ(Hitman->m_pCurrentRoom, hasRoom ? Room : nullptr);
            ASSERT_EQ(stream.Offset, sentinelOffset);
            uint32_t sentinel = 0;
            input.ExchangeContainer(ZToken::Void, &sentinel);
            EXPECT_EQ(sentinel, PackedSentinel);
            EXPECT_EQ(stream.Offset, bytes.size());
            input.End();

            ConstructionPackedOutputStream sink;
            {
                ZPackedOutput output(sink, nullptr, ISerializerStream::TYPE_Tags,
                    ISerializerStream::CONTENT_SavedGame, false);
                FinishConstructionPackedStream finishOutput{output};
                ASSERT_NO_THROW(property->m_VirtualTable->Save(&property->m_Node, &output, Hitman));
                sentinel = PackedSentinel;
                output.ExchangeContainer(ZToken::Void, &sentinel);
                output.End();
            }
            AppendPacked<uint8_t>(bytes, ZPackedStream::TAG_EndOfStream);
            EXPECT_EQ(sink.Bytes, bytes); // Independent expected wire bytes, not a round trip.
        }
    }

    TEST_F(ZHitman3ConstructionTest, CurrentRoomPropertyRejectsNonSavedGameSaveAsOnPc)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        auto* property = HitmanPropertyAt(CurrentRoomPropertyIndex);
        ASSERT_NE(property, nullptr);
        ASSERT_NE(property->m_VirtualTable, nullptr);
        for (const auto content : {ISerializerStream::CONTENT_LevelFile, ISerializerStream::CONTENT_SimpleRepack})
        {
            SCOPED_TRACE(content);
            ConstructionPackedOutputStream sink;
            ZPackedOutput output(sink, nullptr, ISerializerStream::TYPE_Tags, content, false);
            EXPECT_THROW(property->m_VirtualTable->Save(&property->m_Node, &output, Hitman), std::runtime_error);
            output.End();
        }
    }

    TEST_F(ZHitman3ConstructionTest, BothSignedCounterPropertiesLoadPcCharTagsAndSaveExactNegativeBytes)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        Hitman->m_iNumAccessoryGeoms = 0;
        Hitman->m_iOnFirstPersonModeForceThirdPersonModeCount = 0;
        struct Counter
        {
            uint32_t Index;
            int8_t ZHitman3::* Member;
            int8_t Value;
        };
        const Counter counters[] = {
            {AccessoryCountPropertyIndex, &ZHitman3::m_iNumAccessoryGeoms, -7},
            {ForceThirdPersonCountPropertyIndex, &ZHitman3::m_iOnFirstPersonModeForceThirdPersonModeCount, -128}
        };
        for (const auto& counter : counters)
        {
            SCOPED_TRACE(counter.Index);
            auto* property = HitmanPropertyAt(counter.Index);
            ASSERT_NE(property, nullptr);
            ASSERT_NE(property->m_VirtualTable, nullptr);
            EXPECT_EQ(property->m_Node.m_Name, nullptr);
            EXPECT_EQ(property->m_Node.m_Filter, 2u);
            auto bytes = ConstructionPackedHeader(ISerializerStream::TYPE_Tags, ISerializerStream::CONTENT_SavedGame);
            // PC PT_Char (1), not PT_Int8 (3); a shared broken reader/writer cannot pass.
            AppendPackedField(bytes, ISerializerStream::TYPE_Tags, ZPackedStream::TAG_Char, counter.Value);
            const auto sentinelOffset = bytes.size();
            AppendPackedField(bytes, ISerializerStream::TYPE_Tags, ZPackedStream::TAG_Container, PackedSentinel);
            ConstructionPackedInputStream stream(bytes);
            ZPackedInput input(&stream);
            FinishConstructionPackedStream finish{input};
            ASSERT_NO_THROW(property->m_VirtualTable->Load(&property->m_Node, &input, Hitman));
            EXPECT_EQ(Hitman->*counter.Member, counter.Value);
            EXPECT_EQ(Hitman->m_iNumAccessoryGeoms, -7);
            EXPECT_EQ(Hitman->m_iOnFirstPersonModeForceThirdPersonModeCount,
                counter.Index == AccessoryCountPropertyIndex ? 0 : -128);
            ASSERT_EQ(stream.Offset, sentinelOffset);
            uint32_t sentinel = 0;
            input.ExchangeContainer(ZToken::Void, &sentinel);
            EXPECT_EQ(sentinel, PackedSentinel);
            EXPECT_EQ(stream.Offset, bytes.size());
            input.End();

            ConstructionPackedOutputStream sink;
            {
                ZPackedOutput output(sink, nullptr, ISerializerStream::TYPE_Tags,
                    ISerializerStream::CONTENT_SavedGame, false);
                FinishConstructionPackedStream finishOutput{output};
                ASSERT_NO_THROW(property->m_VirtualTable->Save(&property->m_Node, &output, Hitman));
                sentinel = PackedSentinel;
                output.ExchangeContainer(ZToken::Void, &sentinel);
                output.End();
            }
            AppendPacked<uint8_t>(bytes, ZPackedStream::TAG_EndOfStream);
            EXPECT_EQ(sink.Bytes, bytes);
        }
    }

    TEST_F(ZHitman3ClassInit2Test, PublicClassInit2InitializesNativeSceneAndFollowsPcOrderWithCamera)
    {
        auto* zone = MakeSceneGeom<ZGROUP>("ZoneControl");
        auto* guides = MakeSceneGeom<ZLIST>("MovementGuideList");
        auto* weapons = MakeSceneGeom<ZGROUP>("weapon templates marker");
        auto* blood = MakeSceneGeom<ZBloodTrails>("blood marker");
        // ZFootPrints is not reversed. Only test the REF lookup with a native
        // geometry marker; ClassInit2 must not dereference this optional pointer.
        auto* footprints = MakeSceneGeom<ZGROUP>("footprints marker");
        auto* unpackSniper = MakeSceneGeom<ZGROUP>("unpack sniper marker");
        auto* packSniper = MakeSceneGeom<ZGROUP>("pack sniper marker");
        auto* packCase = MakeSceneGeom<ZGROUP>("pack case marker");
        auto* unpackCase = MakeSceneGeom<ZGROUP>("unpack case marker");
        auto* death = MakeSceneGeom<ZGROUP>("death sequence marker");
        ASSERT_NE(zone, nullptr);
        ASSERT_NE(guides, nullptr);
        ASSERT_NO_FATAL_FAILURE(Publish("WeaponsGroup", weapons));
        ASSERT_NO_FATAL_FAILURE(Publish("rBloodTrails", blood));
        ASSERT_NO_FATAL_FAILURE(Publish("rFootPrints", footprints));
        ASSERT_NO_FATAL_FAILURE(Publish("HitmanUnpackSniper", unpackSniper));
        ASSERT_NO_FATAL_FAILURE(Publish("HitmanPackSniper", packSniper));
        ASSERT_NO_FATAL_FAILURE(Publish("PackFlightCase", packCase));
        ASSERT_NO_FATAL_FAILURE(Publish("UnPackFlightCase", unpackCase));
        ASSERT_NO_FATAL_FAILURE(Publish("HeroDieSequenceIngame", death));
        Prim->ExpectedZone = zone;
        Prim->ExpectedGuide = guides;
        Camera = ZUniMemory::New<ClassInit2Camera>(Hitman, Steps);
        Hitman->m_pCameraControl = Camera;

        auto* postFilter = dynamic_cast<ZPostFilterAnimEvent*>(Hitman->AddEvent("ZGEOM_PostFilterAnim"));
        ASSERT_NE(postFilter, nullptr);
        // Non-monotonic keys and two channels distinguish FindLength from FPS,
        // key count, a cached m_lFilterFrames or a single-channel shortcut.
        PostFilterAnim_BufferData bufferFrames[4]{};
        bufferFrames[0].m_lFrames = 11;
        bufferFrames[1].m_lFrames = 37;
        bufferFrames[2].m_lFrames = 19;
        bufferFrames[3].m_lFrames = 0xFFFFFFFFu;
        PostFilterAnim_BloomData bloomFrames[2]{};
        bloomFrames[0].m_lFrames = 93;
        bloomFrames[1].m_lFrames = 0xFFFFFFFFu;
        ScopedValue<ZPostFilterAnimEvent::FilterFrames> borrowedFrames(
            postFilter->m_PostFilterFrames, ZPostFilterAnimEvent::FilterFrames{});
        postFilter->m_PostFilterFrames.pBuffer1 = bufferFrames;
        postFilter->m_PostFilterFrames.pBloom = bloomFrames;
        postFilter->m_fFPS = 24.0f;
        postFilter->m_lFilterFrames = 777;
        Game->m_LevelLinking.m_sProfile.m_iDifficulty = eEXPERT;
        auto& settings = Game->m_pDifficultySettings->aSettings[eEXPERT];
        settings.ihitmanhitpoints = 173;
        settings.ffallingdamagemultiplier = 2.25f;
        settings.flockpicktimemultiplier = 0.625f;
        settings.bheadshotsagainsthitman = true;
        Hitman->m_bAllowHeadShotsAgainstHitman = false;
        ASSERT_EQ(ZActionController::GetCurrentController(false), nullptr);
        ASSERT_EQ(Hitman->FindEvent("Inventory"), nullptr);

        ZGEOM* publicGeom = Hitman;
        publicGeom->ClassInit2();

        ASSERT_NO_FATAL_FAILURE(ExpectSteps(true));
        EXPECT_EQ(Movement->EvaluatorsAtInit, 0);
        EXPECT_EQ(Camera->FollowCalls, 1);
        EXPECT_EQ(Camera->FollowRef, Hitman->GetRef());
        EXPECT_EQ(Hitman->m_rThis, Hitman->GetRef());
        EXPECT_TRUE(Hitman->m_bPostInit);
        EXPECT_EQ(Hitman->m_pZoneControl, zone);
        EXPECT_EQ(Hitman->m_pMovementGuideList->m_pGuideList, guides);
        ExpectDifficulty(settings);
        ASSERT_NO_FATAL_FAILURE(ExpectInventory());
        EXPECT_EQ(Hitman->m_pInventory->Count(), 0u);
        EXPECT_EQ(Hitman->m_pWeaponsGroup, weapons);
        EXPECT_EQ(Hitman->m_BoneGrabIndex, 23);
        EXPECT_FLOAT_EQ(Hitman->m_GrabData.radius, 50.0f);
        EXPECT_EQ(Hitman->m_pBloodTrails, blood);
        EXPECT_EQ(static_cast<const void*>(Hitman->m_pFootPrints), static_cast<const void*>(footprints));
        EXPECT_EQ(Hitman->m_pSuitcaseUnpackSniper, unpackSniper);
        EXPECT_EQ(Hitman->m_pSuitcasePackSniper, packSniper);
        EXPECT_EQ(Hitman->m_pPackFlightCase, packCase);
        EXPECT_EQ(Hitman->m_pUnPackFlightCase, unpackCase);
        EXPECT_EQ(Hitman->m_pHitmanDeathSequenceIngame, death);
        EXPECT_EQ(Hitman->m_pPostFilterAnimDeathSequence, postFilter);
        EXPECT_FLOAT_EQ(Hitman->m_fDeathSequencePostFilterNrFrames, 93.0f);
        EXPECT_FLOAT_EQ(Hitman->m_fMapClosedTime, 0.0f);
        // borrowedFrames restores the event before the local key arrays expire.
    }

    TEST_F(ZHitman3ClassInit2Test, PublicClassInit2ReusesInventoryAndControllerThroughRealCommandHandler)
    {
        auto* controller = ZActionController::GetCurrentController(true);
        ASSERT_NE(controller, nullptr);
        controller->AddEvaluator(Room->GetRef());
        auto* inventory = dynamic_cast<CInventory*>(Hitman->AddEvent("ZGEOM_Inventory"));
        ASSERT_NE(inventory, nullptr);
        inventory->GetInventoryList()->Add(Room->GetRef());
        auto* weapons = MakeSceneGeom<ZGROUP>("existing weapon group");
        ASSERT_NO_FATAL_FAILURE(Publish("WeaponsGroup", weapons));
        const auto eventCount = ZEventBuffer::Instance().m_EventRefs->Count();
        REFTAB staleCache(1, 0);
        Hitman->m_pInventory = &staleCache;
        // Leave m_pInventoryEvent null: FindEvent must discover the attached event,
        // and SendCommand must replace the cache through CInventory::Command.
        ASSERT_EQ(Hitman->m_pInventoryEvent, nullptr);

        Hitman->ClassInit2();

        ASSERT_NO_FATAL_FAILURE(ExpectInventory());
        EXPECT_EQ(Hitman->m_pInventoryEvent, inventory);
        EXPECT_EQ(Hitman->m_pInventory, inventory->GetInventoryList());
        EXPECT_EQ(Hitman->m_pInventory->Count(), 1u);
        EXPECT_TRUE(Hitman->m_pInventory->Exists(Room->GetRef()));
        EXPECT_EQ(staleCache.Count(), 0u);
        EXPECT_EQ(Hitman->m_pWeaponsGroup, weapons);
        EXPECT_EQ(ZActionController::GetCurrentController(false), controller);
        ASSERT_EQ(controller->m_iEvaluators, 2);
        EXPECT_EQ(controller->m_apDistCheck[0]->GetOtherObj(), Room->GetRef());
        EXPECT_EQ(controller->m_apDistCheck[1]->GetOtherObj(), Hitman->GetRef());
        EXPECT_EQ(Movement->EvaluatorsAtInit, 1);
        EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), eventCount);
        ASSERT_NO_FATAL_FAILURE(ExpectSteps());
    }

    TEST_F(ZHitman3ClassInit2Test, PublicClassInit2ClearsMissingOptionalRefsWithoutOverwritingAbsentFilterLength)
    {
        auto* staleGroup = MakeSceneGeom<ZGROUP>("unrelated group");
        auto* staleGuides = MakeSceneGeom<ZLIST>("unrelated guides");
        auto* staleBlood = MakeSceneGeom<ZBloodTrails>("unrelated blood");
        ASSERT_NE(staleGroup, nullptr);
        ASSERT_NE(staleGuides, nullptr);
        ASSERT_NE(staleBlood, nullptr);
        Hitman->m_pZoneControl = staleGroup;
        Hitman->m_pWeaponsGroup = staleGroup;
        Hitman->m_pMovementGuideList->m_pGuideList = staleGuides;
        Hitman->m_pBloodTrails = staleBlood;
        Hitman->m_pFootPrints = reinterpret_cast<decltype(Hitman->m_pFootPrints)>(staleGroup);
        Hitman->m_pSuitcaseUnpackSniper = staleGroup;
        Hitman->m_pSuitcasePackSniper = staleGroup;
        Hitman->m_pPackFlightCase = staleGroup;
        Hitman->m_pUnPackFlightCase = staleGroup;
        Hitman->m_pHitmanDeathSequenceIngame = staleGroup;
        // Valid event of the right kind, but attached to another geom: the lookup
        // must be local to Hitman and clear this stale cache when it is absent.
        auto* otherFilter = dynamic_cast<ZPostFilterAnimEvent*>(staleGroup->AddEvent("ZGEOM_PostFilterAnim"));
        ASSERT_NE(otherFilter, nullptr);
        Hitman->m_pPostFilterAnimDeathSequence = otherFilter;
        ASSERT_EQ(Hitman->FindEvent("PostFilterAnim"), nullptr);

        Hitman->ClassInit2();

        EXPECT_EQ(Hitman->m_pCameraControl, nullptr);
        EXPECT_EQ(Hitman->m_pZoneControl, nullptr);
        EXPECT_EQ(Hitman->m_pMovementGuideList->m_pGuideList, nullptr);
        EXPECT_EQ(Hitman->m_pWeaponsGroup, nullptr);
        EXPECT_EQ(Hitman->m_pBloodTrails, nullptr);
        EXPECT_EQ(Hitman->m_pFootPrints, nullptr);
        EXPECT_EQ(Hitman->m_pSuitcaseUnpackSniper, nullptr);
        EXPECT_EQ(Hitman->m_pSuitcasePackSniper, nullptr);
        EXPECT_EQ(Hitman->m_pPackFlightCase, nullptr);
        EXPECT_EQ(Hitman->m_pUnPackFlightCase, nullptr);
        EXPECT_EQ(Hitman->m_pHitmanDeathSequenceIngame, nullptr);
        EXPECT_EQ(Hitman->m_pPostFilterAnimDeathSequence, nullptr);
        EXPECT_FLOAT_EQ(Hitman->m_fDeathSequencePostFilterNrFrames, -82.0f);
        EXPECT_FLOAT_EQ(Hitman->m_fMapClosedTime, 0.0f);
        EXPECT_FLOAT_EQ(Hitman->m_GrabData.radius, 50.0f);
        EXPECT_EQ(Hitman->m_BoneGrabIndex, 23);
        EXPECT_TRUE(Hitman->m_bPostInit);
        EXPECT_EQ(Hitman->m_rThis, Hitman->GetRef());
        ASSERT_NO_FATAL_FAILURE(ExpectInventory());
        ExpectDifficulty(Game->m_pDifficultySettings->aSettings[Game->GetDifficulty()]);
    }

    TEST_F(ZHitman3ClassInit2Test, PublicClassInit2KeepsMissingAndZeroSceneKeysIndependentOfPreviousRefs)
    {
        auto* blood = MakeSceneGeom<ZBloodTrails>("mixed blood marker");
        auto* sniper = MakeSceneGeom<ZGROUP>("mixed sniper marker");
        auto* flightCase = MakeSceneGeom<ZGROUP>("mixed flight case marker");
        ASSERT_NO_FATAL_FAILURE(Publish("rBloodTrails", blood));
        ASSERT_NO_FATAL_FAILURE(Publish("HitmanUnpackSniper", sniper));
        ASSERT_NO_FATAL_FAILURE(Publish("PackFlightCase", flightCase));
        EngineData().GetSceneCom()->SetVal("HitmanPackSniper", 0, CCOM_TYPE_INT32);
        ASSERT_FALSE(EngineData().GetSceneCom()->Exists("rFootPrints", 0));
        ASSERT_FALSE(EngineData().GetSceneCom()->Exists("UnPackFlightCase", 0));
        ASSERT_FALSE(EngineData().GetSceneCom()->Exists("HeroDieSequenceIngame", 0));

        Hitman->ClassInit2();

        EXPECT_EQ(Hitman->m_pBloodTrails, blood);
        EXPECT_EQ(Hitman->m_pFootPrints, nullptr);
        EXPECT_EQ(Hitman->m_pSuitcaseUnpackSniper, sniper);
        EXPECT_EQ(Hitman->m_pSuitcasePackSniper, nullptr);
        EXPECT_EQ(Hitman->m_pPackFlightCase, flightCase);
        EXPECT_EQ(Hitman->m_pUnPackFlightCase, nullptr);
        EXPECT_EQ(Hitman->m_pHitmanDeathSequenceIngame, nullptr);
        EXPECT_EQ(Hitman->m_pWeaponsGroup, nullptr);
        ASSERT_NO_FATAL_FAILURE(ExpectInventory());
    }

    TEST_F(ZHitman3ClassInit2Test, PublicClassInit2ReadsAllFourDifficultyProfilesAndBothHeadshotStates)
    {
        for (int difficulty = eeROOKIE; difficulty <= ePROFESSIONAL; ++difficulty)
        {
            SCOPED_TRACE(difficulty);
            if (difficulty != eeROOKIE)
                ASSERT_NO_FATAL_FAILURE(ConstructForClassInit2());
            Game->m_LevelLinking.m_sProfile.m_iDifficulty = difficulty;
            // All profiles differ, so accidentally reading profile zero cannot pass.
            for (int profile = eeROOKIE; profile <= ePROFESSIONAL; ++profile)
            {
                auto& settings = Game->m_pDifficultySettings->aSettings[profile];
                settings.ihitmanhitpoints = 71 + profile * 43;
                settings.ffallingdamagemultiplier = 0.25f + profile * 0.75f;
                settings.flockpicktimemultiplier = 2.5f - profile * 0.5f;
                settings.bheadshotsagainsthitman = (profile & 1) != 0;
            }
            const auto& expectedSettings = Game->m_pDifficultySettings->aSettings[difficulty];
            Hitman->m_bAllowHeadShotsAgainstHitman = !expectedSettings.bheadshotsagainsthitman;
            Steps.clear();

            Hitman->ClassInit2();

            ExpectDifficulty(expectedSettings);
            EXPECT_TRUE(Hitman->m_bPostInit);
            EXPECT_EQ(Hitman->m_rThis, Hitman->GetRef());
            EXPECT_FLOAT_EQ(Hitman->m_fMapClosedTime, 0.0f);
            ASSERT_NO_FATAL_FAILURE(ExpectInventory());
            ASSERT_NO_FATAL_FAILURE(ExpectSteps());
            auto* controller = ZActionController::GetCurrentController(false);
            ASSERT_NE(controller, nullptr);
            ASSERT_EQ(controller->m_iEvaluators, 1);
            EXPECT_EQ(controller->m_apDistCheck[0]->GetOtherObj(), Hitman->GetRef());
            controller->RemoveEvaluator(Hitman->GetRef());
            Base->m_lPrim = 0;
            DestroyHitman();
        }
    }

    TEST_F(ZHitman3ClassInit2Test, PublicClassInit2StoresNativeMissingHeadBoneSentinel)
    {
        Prim->Lookup[7] = 0xFF;

        Hitman->ClassInit2();

        EXPECT_EQ(Hitman->m_BoneGrabIndex, -1);
        EXPECT_FLOAT_EQ(Hitman->m_GrabData.radius, 50.0f);
        EXPECT_FLOAT_EQ(Hitman->m_fMapClosedTime, 0.0f);
        ASSERT_NO_FATAL_FAILURE(ExpectInventory());
    }

    TEST_F(ZHitman3ConstructionTest, RealFactoryObjectCanBeDeletedBeforeSceneClassInit)
    {
        ASSERT_NO_FATAL_FAILURE(ConstructHitman());
        const auto reference = Hitman->GetRef();
        ASSERT_NE(reference, 0u);
        ASSERT_EQ(Hitman->m_pActionDispatcher, &Hitman->m_StdActionDisplatcher);
        ASSERT_EQ(Hitman->m_pActionDispatcher->m_pCurrentAction, nullptr);
        // Exercise the pooled geometry destruction path, not ZUniMemory::Delete
        // on factory storage. Helper and movement destructors execute here too.
        DestroyHitman();
        EXPECT_EQ(Hitman, nullptr);
        EXPECT_EQ(ZGEOM::RefToPtr(reference), nullptr);
        EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
        // Initialize publishes borrowed player pointers; native teardown does not
        // promise to clear them. Game stays alive until after geometry destruction.
    }
}
