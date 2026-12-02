#include <BloodMoney/Game/ZHM3ScopeDescriptor.h>
#include <BloodMoney/Game/OnLevel/ZZoneControl.h>
#include <BloodMoney/Game/ZWheelChairLock.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3Boid.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Debug/ZDebugInt.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Animation/ZAnimVariationHandle.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Physics/CRagdoll2.h>
#include <Glacier/Locomotion/ZFollowPath.h>
#include <Glacier/Locomotion/ZMoveSets.h>
#include <Glacier/Locomotion/ZSet.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/ZSTL/CHUNKFILE.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>
#include <SI/SI_ZLink.h>
#include <SI/SI_Zhm3Boid.h>


#include <cstddef>
#include <cstring>
#include <type_traits>
#include <initializer_list>
#include <utility>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3Actor;
    using Hitman::ZHM3ScopeDescriptor;
    using Hitman::ZWheelChairLock;
    using Hitman::ZZoneControl;

    static_assert(sizeof(ZHM3ScopeDescriptor) == 0x48);
    static_assert(sizeof(ZZoneControl) == 0x50);
    static_assert(sizeof(ZWheelChairLock) == 0x3C);
    static_assert(std::is_same_v<decltype(&ZHM3ScopeDescriptor::Init), decltype(&ZBaseConRout::Init)>);
    static_assert(std::is_same_v<decltype(&ZZoneControl::FrameUpdate), decltype(&ZBaseConRout::FrameUpdate)>);
    static_assert(std::is_same_v<decltype(&ZWheelChairLock::CopyData), decltype(&ZBaseConRout::CopyData)>);
    static_assert(std::is_same_v<decltype(&ZWheelChairLock::LoadObject), decltype(&ZBaseConRout::LoadObject)>);

    class DescriptorStream final : public ISerializerStream
    {
    public:
        DescriptorStream(bool saving, EContent content) : ISerializerStream(TYPE_DataOnly, content), Saving(saving) {}
        ~DescriptorStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB* rooms) override
        {
            Rooms = rooms;
            ++RoomCalls;
        }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); ++Tokens; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int count) override { Arrays.push_back(count); }
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(EPropertyType type) override { Footers.push_back(type); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase* value, const ZEnumInfo* info) override
        {
            BitfieldAddress = value;
            EnumInfo = info;
            if (Saving) Bits = value->GetBitfield();
            else value->SetBitfield(Bits);
        }
        void ExchangeData(void* value, const ZEnumInfo* info) override
        {
            EnumInfo = info;
            ASSERT_EQ(info->GetSize(), sizeof(EnumValue));
            if (Saving) std::memcpy(&EnumValue, value, sizeof(EnumValue));
            else std::memcpy(value, &EnumValue, sizeof(EnumValue));
            ++EnumCalls;
        }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override
        {
            FloatAddresses.push_back(&value);
            if (Saving) Floats.push_back(value);
            else
            {
                ASSERT_LT(FloatIndex, Floats.size());
                value = Floats[FloatIndex++];
            }
        }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { if (Saving) Unsigned = value; else value = Unsigned; }
        void ExchangeData(int32_t& value) override
        {
            IntAddress = &value;
            if (Saving) Integer = value;
            else value = Integer;
        }
        void ExchangeData(bool& value) override
        {
            BoolAddress = &value;
            if (Saving) Boolean = value;
            else value = Boolean;
        }

        bool Saving;
        std::vector<float> Floats;
        std::vector<float*> FloatAddresses;
        std::vector<EPropertyType> Types, Footers;
        std::vector<uint32_t> Arrays;
        size_t FloatIndex = 0;
        int Tokens = 0, EnumCalls = 0, RoomCalls = 0;
        int32_t Integer = 0, EnumValue = 0;
        uint32_t Bits = 0, Unsigned = 0;
        bool Boolean = false;
        bool* BoolAddress = nullptr;
        int32_t* IntAddress = nullptr;
        ZBitfieldBase* BitfieldAddress = nullptr;
        const ZEnumInfo* EnumInfo = nullptr;
        REFTAB* Rooms = nullptr;
    };

    void ExchangeOwn(ZEventBase& event, DescriptorStream& stream)
    {
        auto properties = event.GetProperties();
        properties.Super = nullptr;
        if (stream.IsSaving()) RTP::SaveSerializable(&event, &properties, stream);
        else RTP::LoadSerializable(&event, &properties, stream);
    }

    class ActorPostLoadProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void LoadSaveActor(ZPackedInput* stream) override
        {
            ++LoadCalls;
            EXPECT_EQ(stream, ExpectedStream);
            ASSERT_EQ(m_TemplateNames.m_pBuffer, ExpectedTemplates);
            EXPECT_EQ(m_AnimVariations.GetBuffer(), ExpectedVariations);
            EXPECT_TRUE(m_AnimVariations.IsValid());
            ZAnimVariationHandle handle;
            ASSERT_TRUE(m_TemplateNames.FindAnimVariationHandle(handle, "/Movement/Die"));
            EXPECT_EQ(handle.iIndex, 5);
            EXPECT_EQ(GetAnimVariationHandle("/Movement/Die").iIndex, 5);
            handle = {};
            EXPECT_EQ(GetAnimVariationHandle(handle, "/Movement/Die"), 1);
            EXPECT_EQ(handle.iIndex, 5);
        }
        unsigned LoadCalls = 0;
        ZPackedInput* ExpectedStream = nullptr;
        const char* ExpectedTemplates = nullptr;
        const char* ExpectedVariations = nullptr;
    };

    class ActorVisibilityGateProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        bool VerifyPlayerVisible() override { ++VerificationCalls; return RecognizesPlayer; }
        bool WantToLookAt(ZGEOM* object, uint8_t type) override
        {
            ++CallbackCalls;
            CallbackObject = object;
            CallbackType = type;
            return AcceptsCandidate;
        }
        void SendCommand(ZMSGID message, void* data, ZGEOM* sender) override
        {
            LastSender = sender;
            LastObject = static_cast<ZREF*>(data)[0];
            if (message == 2056) ++VisibleMessages;
            else if (message == 2057) ++InvisibleMessages;
            else ADD_FAILURE() << "Unexpected visibility message " << message;
        }
        bool RecognizesPlayer = true;
        bool AcceptsCandidate = true;
        unsigned VerificationCalls = 0, CallbackCalls = 0;
        unsigned VisibleMessages = 0, InvisibleMessages = 0;
        ZGEOM* CallbackObject = nullptr;
        ZGEOM* LastSender = nullptr;
        ZREF LastObject = 0;
        uint8_t CallbackType = 0;
    };

    class ActorVisibilityRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI*, eGlobalTreeType, int32_t, int32_t, bool, bool) override
        {
            ++LineChecks;
            return false;
        }
        unsigned LineChecks = 0;
    };

    class ScopedActorVisibility
    {
    public:
        ScopedActorVisibility()
            : Previous(ZCheckVisible::m_pCheckVisible), PreviousMask(ZCheckVisible::m_CallbackWantedMask),
              Visibility(ZUniMemory::New<ZCheckVisible>())
        {
            Visibility->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
        }
        ~ScopedActorVisibility()
        {
            ZUniMemory::Delete(Visibility);
            ZCheckVisible::m_pCheckVisible = Previous;
            ZCheckVisible::m_CallbackWantedMask = PreviousMask;
        }
        ZCheckVisible* Previous;
        uint16_t PreviousMask;
        ZCheckVisible* Visibility;
    };

    class ActorSavedGameInput final : public ZInputStreamBase
    {
    public:
        ActorSavedGameInput()
        {
            m_ChangeEndianness = false;
            std::memcpy(Bytes, "IOPacked v0.1", sizeof("IOPacked v0.1"));
            const uint32_t header[] = {ISerializerStream::TYPE_DataOnly, ISerializerStream::CONTENT_SavedGame, 0};
            std::memcpy(Bytes + sizeof("IOPacked v0.1") + 1, header, sizeof(header));
        }
        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            if (size > sizeof(Bytes) - Offset)
            {
                ADD_FAILURE() << "Actor PostLoad must not read beyond the packed header";
                return 0;
            }
            std::memcpy(address, Bytes + Offset, size);
            Offset += size;
            return size;
        }
        uint32_t ReadChangeEndianness(char*, uint32_t, uint32_t) override
        {
            ADD_FAILURE() << "The synthetic saved game is little endian";
            return 0;
        }
        char Bytes[sizeof("IOPacked v0.1") + 1 + 3 * sizeof(uint32_t)]{};
        size_t Offset = 0;
    };

    struct ActorPackedTemplates
    {
        int32_t RootName = 0;
        int32_t RootSize = 0;
        int32_t DataOffset = 0;
        int32_t ChildCount = 1;
        int32_t ChunkName = 7;
        int32_t ChunkSize = 0;
        int32_t Count = 1;
        int32_t NameOffset = 0;
        int16_t AnimId = 5;
        int16_t Padding = 0;
        char Name[sizeof("/Movement/Die")] = "/Movement/Die";

        ActorPackedTemplates()
        {
            RootSize = static_cast<int32_t>(0x80000000u | sizeof(*this));
            DataOffset = sizeof(*this);
            ChunkSize = sizeof(*this) - offsetof(ActorPackedTemplates, ChunkName);
        }
        CHUNKFILE* Root() { return reinterpret_cast<CHUNKFILE*>(this); }
        const char* Templates() const { return reinterpret_cast<const char*>(&Count); }
    };
    static_assert(offsetof(ActorPackedTemplates, ChunkName) == 0x10);
    static_assert(offsetof(ActorPackedTemplates, Count) == 0x18);
    static_assert(offsetof(ActorPackedTemplates, Name) == 0x24);

    class ScopedActorPackedAnims
    {
    public:
        ScopedActorPackedAnims(ZEngineDataBase& engine, ZHM3Actor& actor)
            : Engine(engine), Actor(actor), PreviousPacked(engine.m_pPackedAnims),
              PreviousTemplates(actor.m_TemplateNames.m_pBuffer), PreviousVariations(actor.m_AnimVariations)
        {
            Engine.m_pPackedAnims = Packed.Root();
            Actor.m_AnimVariations.SetBuffer(reinterpret_cast<const char*>(Variations));
        }
        ~ScopedActorPackedAnims()
        {
            Actor.m_TemplateNames.SetBuffer(PreviousTemplates);
            Actor.m_AnimVariations = PreviousVariations;
            Engine.m_pPackedAnims = PreviousPacked;
        }
        ActorPackedTemplates Packed;
        // One flag/offset pair followed by a six-handle index; handle 5 selects that pair.
        int32_t Variations[11] = {1, 0, 0, 0, 6, -1, -1, -1, -1, -1, 4};
        ZEngineDataBase& Engine;
        ZHM3Actor& Actor;
        CHUNKFILE* PreviousPacked;
        const char* PreviousTemplates;
        ZAnimVariationBuffer PreviousVariations;
    };

    class ScopedFollowPathVertices
    {
    public:
        explicit ScopedFollowPathVertices(ZActor& actor, float vertexSpacing = 10.0f)
            : Actor(actor), PreviousPath(actor.m_Path)
        {
            Actor.m_Path = PF4::ZPath(Vertices, 4);
            for (int i = 0; i < 4; ++i)
            {
                const ZVector3 position(static_cast<float>(i) * vertexSpacing, 0.0f, 0.0f);
                Actor.m_Path.AddVertex(position.Get());
            }
        }
        ~ScopedFollowPathVertices() { Actor.m_Path = PreviousPath; }

    private:
        ZActor& Actor;
        PF4::ZPath PreviousPath;
        PF4::ZDataRef Vertices[4]{};
    };

    static_assert(offsetof(ZBoid, m_kPosition) == 0x1C);
    static_assert(offsetof(ZBoid, m_Tracker) == 0x28);

    class FollowPathUpdateActorProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void LoadSaveActor(ZPackedInput*) override
        {
            ADD_FAILURE() << "FollowPath update tests must not invoke actor serialization";
        }
        void GetActorRootTM(float* matrix, float* position) override
        {
            const float identity[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
            std::memcpy(matrix, UseRootMatrix ? RootMatrix.data : identity, sizeof(identity));
            std::memcpy(position, RootPosition.Get(), sizeof(RootPosition));
            if (++RootReads == 1)
            {
                FirstRootReadTarget = m_iNextPathTarget;
                if (ToggleVisibilityOnFirstRead)
                    BaseGeom()->m_lControl ^= 0x1000;
            }
        }
        void SetActorRootTM(const float* matrix, const float* position) override
        {
            std::memcpy(RootMatrix.data, matrix, sizeof(RootMatrix));
            RootPosition = position;
            ++RootWrites;
        }
        void SetActorWorldPosition(const float* position) override
        {
            RootPosition = position;
            ++WorldWrites;
        }
        void ShootIntoGroundRegularly(float* position, bool shoot, bool pickup, float) override
        {
            GroundPosition = position;
            GroundShoot = shoot;
            GroundPickup = pickup;
            ++GroundCalls;
        }
        ZMat3x3 RootMatrix;
        bool UseRootMatrix = false;
        ZVector3 RootPosition;
        ZVector3 GroundPosition;
        unsigned RootReads = 0, RootWrites = 0, WorldWrites = 0, GroundCalls = 0;
        int FirstRootReadTarget = -1;
        bool ToggleVisibilityOnFirstRead = false;
        bool GroundShoot = false, GroundPickup = false;
    };

    struct ScopedActorTurnSet
    {
        ScopedActorTurnSet()
            : Previous(Locomotion::ZMoveSets::m_pSets[14]),
              PreviousSize(Locomotion::ZMoveSets::m_iSize)
        {
            Set.m_iEntries = 0;
            Set.m_iTransitions = 0;
            Set.m_fTurnSpeed = 0.0f; // Exercise PC's minimum 2.5 rad/s clamp.
            Set.m_AccelerationFactor = 1.0f;
            Set.m_DecelerationFactor = 1.0f;
            Locomotion::ZMoveSets::Set(14, &Set);
        }
        ~ScopedActorTurnSet()
        {
            Locomotion::ZMoveSets::m_pSets[14] = Previous;
            Locomotion::ZMoveSets::m_iSize = PreviousSize;
        }
        Locomotion::ZSet Set;
        Locomotion::ZSet* Previous;
        int PreviousSize;
    };

    class WheelActorProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void LoadSaveActor(Glacier::ZPackedInput*) override
        {
            ADD_FAILURE() << "Wheelchair tests must not invoke actor serialization";
        }
        bool IsOnStairs() const override { ++StairQueries; return false; }
        void SetActorRootTM(const float* matrix, const float* position) override
        {
            std::memcpy(Matrix.data, matrix, sizeof(Matrix.data));
            Position = position;
            ++Transforms;
        }
        mutable unsigned StairQueries = 0;
        unsigned Transforms = 0;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class StairContactActorProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void LoadSaveActor(Glacier::ZPackedInput*) override
        {
            ADD_FAILURE() << "Stair-contact tests must not invoke actor serialization";
        }
        ZREF GetContactGeom() override { ++ContactQueries; return Contact; }
        unsigned ContactQueries = 0;
        ZREF Contact = 0;
    };

    class WheelParentProbe final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void SetRootTM(const ZMat3x3& matrix, const ZVector3& position) override
        {
            Matrix = matrix;
            Position = position;
            ++Transforms;
        }
        unsigned Transforms = 0;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class WheelDrawProbe final : public ZRenderDraw
    {
    public:
        const ZBone* GetBaseGeomBones(const ZBaseGeom* base) override
        {
            EXPECT_EQ(base, Owner);
            ++Queries;
            return Bones;
        }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
        const ZBaseGeom* Owner = nullptr;
        ZBone Bones[3];
        unsigned Queries = 0;
    };

    class WheelRenderProbe final : public ZRender
    {
    public:
        WheelRenderProbe() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        WheelDrawProbe* Draw = nullptr;
    };

    // Constructed, zero-backed game state, following GameEventsRTTI_Tests' profile fixture.
    class WheelGame
    {
    public:
        WheelGame() : Storage{} { znew_placement(&Data); }
        ~WheelGame()
        {
            auto* menus = static_cast<Hitman::ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menus)
            {
                if (menus->m_pHM3MenuFactory)
                    ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(menus->m_pHM3MenuFactory->m_pOnlineLevelStats));
                if (menus->m_pHM3MenuFactory) menus->m_pHM3MenuFactory->m_pOnlineLevelStats = nullptr;
                for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menus->m_apMenuFactory[i];
                    if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(Hitman::ZHM3GameData)];
            Hitman::ZHM3GameData Data;
        };
    };

    class ScopeZoneWheelTest : public Tests::EngineFixture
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
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            PreviousGame = g_pGameData;
            PreviousAnimation = Animation::instance;
            g_pGameData = nullptr;
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterials, Materials);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterials, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterials, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterials, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterials, Data);
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 24, 32768, 4096, 8192);
        }
        void TearDown() override
        {
            // These dependency events remain STATUS_New, so Delete intentionally skips End.
            for (unsigned i = 0; i < EventCount; ++i)
                if (auto* level = dynamic_cast<Hitman::ZHM3LevelControl*>(Events[i])) level->End();
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            for (const auto& saved : Actors)
            {
                saved.Actor->m_Model = saved.Model;
                saved.Actor->m_pkBoid = nullptr;
                ZUniMemory::Delete(saved.Boid);
            }
            while (EventCount)
            {
                auto* event = Events[--EventCount];
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            while (GeomCount)
            {
                auto* geom = Geoms[--GeomCount];
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lPrim = 0;
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
            Animation::instance = PreviousAnimation;
        }
        template <typename T> T* Event(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            EXPECT_NE(event, nullptr);
            if (event) Events[EventCount++] = event;
            return dynamic_cast<T*>(event);
        }
        template <typename T> T* PoisonedEvent(const ZROUTCLASSINFO& info)
        {
            auto* storage = ZEventBuffer::Instance().AllocEventRam(sizeof(T));
            std::memset(reinterpret_cast<uint8_t*>(storage) + 0x30, 0xA5, sizeof(T) - 0x30);
            auto* event = znew_placement(reinterpret_cast<T*>(storage));
            event->InitBaseConRout(&info);
            Events[EventCount++] = event;
            return event;
        }
        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[GeomCount++] = geom;
            if constexpr (std::is_base_of_v<ZHM3Actor, T>)
                Actors.push_back({geom, geom->m_Model, geom->m_pkBoid});
            return geom;
        }
        void PrepareFollowPathUpdate(FollowPathUpdateActorProbe& actor)
        {
            actor.BaseGeom()->m_lControl |= 0x1000;
            actor.m_bPositionLock = false;
            actor.m_bCancelPathWhenPossible = false;
            actor.m_bUseEndDir = false;
            actor.m_bDontStop = false;
            actor.m_iQuePos = 0;
            actor.m_iProgramQueSize = 1;
            actor.m_ProgramQue[0] = {0, 3, 0, 0};
            actor.m_iNextPathTarget = 3;
            actor.m_Action[1] = -1;
            actor.m_Locomotion.m_State = LOCOSTATE_STAND;
            actor.m_Locomotion.m_MoveSetNr = -1;
            actor.m_Locomotion.m_ActiveAnim = nullptr;
            actor.m_MoveSetBindings.m_MoveSpeed = 0.0f;
            actor.m_fMoveSpeedMultiplier = 1.0f;
            actor.m_rHero = 0;
            auto& boid = *actor.m_pkBoid;
            boid.m_kPosition = ZVector3(-50, 2, -10);
            boid.m_Tracker = ZVector3(4, 6, 8);
            actor.RootPosition = boid.m_Tracker;
            boid.m_bSkipTargets = false;
            boid.m_eState = eInActive;
            boid.m_fRemaining = 0.0f;
            boid.SetEndSpeed(17.0f);
            boid.m_vEndDir = {11.0f, 13.0f};
            Locomotion::ZFollowPath follow;
            follow.SetBoidTargets(&actor, 0);
        }
        void PrepareActorTurn(FollowPathUpdateActorProbe& actor, const ZVector3& wanted)
        {
            actor.UseRootMatrix = true;
            actor.m_Model = nullptr;
            actor.m_eActorSpecies = Hitman::eRat;
            actor.m_bPositionLock = false;
            actor.m_Locomotion.m_State = LOCOSTATE_MOVEFORWARD;
            actor.m_Locomotion.m_MoveSetNr = 14;
            actor.m_Locomotion.m_CurrentAnim = nullptr;
            actor.m_Locomotion.m_ActiveAnim = nullptr;
            actor.m_Locomotion.m_LocomotionSetEntry = -1;
            actor.m_MoveSetBindings.m_PreferredSpeed = 127.0f;
            actor.m_fMoveSpeedMultiplier = 1.0f;
            actor.m_rHero = 0;
            auto& boid = *actor.m_pkBoid;
            boid.m_Tracker.Reset();
            boid.m_kPosition = wanted * 1000.0f;
            boid.m_fSpeed = 127.0f;
            boid.m_ActualSpeed = 127.0f;
            boid.m_fSpeedMultiplier = 1.0f;
            boid.m_bFollowSubTarget = false;
            boid.m_Mask = 0;
            ZVector3 target = wanted * 2000.0f;
            ZVector3 normal;
            // PC 0x585670 shifts [1] into active [0], then fills queued [1].
            boid.SetTarget(target, normal, 10000.0f, true);
            boid.SetTarget(target, normal, 10000.0f, true);
            boid.SetMode(eFollowPath);
            ASSERT_EQ(boid.m_Targets[0].m_vPos, target);
            ASSERT_EQ(boid.m_Targets[1].m_vPos, target);
            float currentSpeed, distance, nextSpeed;
            ZVector2 currentDirection, wantedDirection, nextDirection;
            boid.GetLocomotionInfo(currentSpeed, &currentDirection.x, &wantedDirection.x,
                distance, nextSpeed, &nextDirection.x);
            ASSERT_FLOAT_EQ(wantedDirection.x, wanted.x);
            ASSERT_FLOAT_EQ(wantedDirection.y, wanted.z);
            actor.RootPosition.Reset();
        }
        void CheckFollowPathTakeControl(int16_t previousQueue, bool startReached,
            int8_t currentProgram = 3, int8_t endAction = 1)
        {
            auto* actor = Geom<WheelActorProbe>("follow-path actor");
            ScopedFollowPathVertices path(*actor);
            actor->m_iQuePos = static_cast<uint16_t>(previousQueue);
            actor->m_iProgramQueSize = 2;
            actor->m_ProgramQue[0] = {0, 2, 0, 0};
            actor->m_ProgramQue[1] = {2, 3, 0, 0};
            actor->m_iNextPathTarget = -1;
            actor->m_iEndAction = endAction;
            actor->m_Action[0] = currentProgram;
            actor->m_Action[1] = 4;
            actor->m_Locomotion.m_LocomotionSetEntry = 7;
            actor->m_Locomotion.m_LocomotionSetTransition = 8;
            actor->m_Locomotion.m_CurrentTransitionSub = 9;
            actor->m_fCurrentBaseMoveDuration = 0.75f;
            actor->m_fCurrentBaseMoveFramePrc = -1.0f;
            const int queueEntry = previousQueue + 1;
            const int start = actor->m_ProgramQue[queueEntry].m_StartIndex;
            const int end = actor->m_ProgramQue[queueEntry].m_EndIndex;
            actor->m_pkBoid->m_kPosition = ZVector3(
                static_cast<float>(start * 10) + (startReached ? 1.0f : -50.0f), 999.0f, 0.0f);
            actor->m_pkBoid->m_eState = eInActive;

            Locomotion::ZFollowPath follow;
            ASSERT_TRUE(follow.TakeControl(actor, true));

            const int first = start + (startReached ? 1 : 0);
            const int second = first < end ? first + 1 : end;
            EXPECT_EQ(actor->m_iQuePos, static_cast<uint16_t>(previousQueue));
            EXPECT_EQ(actor->m_iNextPathTarget, first);
            EXPECT_EQ(actor->m_pkBoid->m_Targets[0].m_vPos, ZVector3(static_cast<float>(first * 10), 0, 0));
            EXPECT_EQ(actor->m_pkBoid->m_Targets[1].m_vPos, ZVector3(static_cast<float>(second * 10), 0, 0));
            EXPECT_EQ(actor->m_pkBoid->m_Targets[0].m_bEndPoint, first == end);
            EXPECT_EQ(actor->m_pkBoid->m_Targets[1].m_bEndPoint, second == end);
            EXPECT_FLOAT_EQ(actor->m_pkBoid->m_Targets[0].m_fRemaining, static_cast<float>((end - first) * 10));
            EXPECT_FLOAT_EQ(actor->m_pkBoid->m_Targets[1].m_fRemaining, static_cast<float>((end - second) * 10));
            EXPECT_FLOAT_EQ(actor->m_pkBoid->m_PathRamaining, static_cast<float>((3 - end) * 10));
            EXPECT_EQ(actor->m_pkBoid->GetMode(), eFollowPath);
            EXPECT_FLOAT_EQ(actor->m_fCurrentBaseMoveFramePrc, 0.75f);
            EXPECT_EQ(actor->m_Action[0], currentProgram);
            EXPECT_EQ(actor->m_Action[1], 4);
            EXPECT_EQ(actor->m_iEndAction, endAction);
            const bool resetBindings = currentProgram != 0 && currentProgram != 5;
            EXPECT_EQ(actor->m_Locomotion.m_LocomotionSetEntry, resetBindings ? -1 : 7);
            EXPECT_EQ(actor->m_Locomotion.m_LocomotionSetTransition, resetBindings ? -1 : 8);
            EXPECT_EQ(actor->m_Locomotion.m_CurrentTransitionSub, 9);
        }
        WheelGame& GroundGame()
        {
            const bool initialize = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initialize;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<WheelGame>();
            return *Game;
        }
        void ExpectChain(const RTP::ZPropertyInfo& info, std::initializer_list<uint32_t> filters)
        {
            EXPECT_EQ(info.Super, &ZEventBase::Info);
            EXPECT_EQ(info.Name, nullptr);
            auto* node = info.First;
            for (auto filter : filters)
            {
                ASSERT_NE(node, nullptr);
                EXPECT_EQ(node->m_Name, nullptr);
                EXPECT_EQ(node->m_Filter, filter);
                auto* property = reinterpret_cast<RTP::cProperty*>(node);
                ASSERT_NE(property->m_VirtualTable, nullptr);
                EXPECT_NE(property->m_VirtualTable->Load, nullptr);
                EXPECT_NE(property->m_VirtualTable->Save, nullptr);
                node = node->m_Next;
            }
            EXPECT_EQ(node, nullptr);
        }
        struct EmptyMaterials
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZStream Data{};
        } MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZBaseConRout* Events[12]{};
        ZGEOM* Geoms[24]{};
        unsigned EventCount = 0, GeomCount = 0;
        struct ActorResources
        {
            ZHM3Actor* Actor;
            Animation::Model* Model;
            ZHumanBoid* Boid;
        };
        std::vector<ActorResources> Actors;
        Animation::Manager* PreviousAnimation = nullptr;
        WheelGame* Game = nullptr;
        CConfiguration* Configuration = nullptr;
    };

    class ActorPoseProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        bool IsDead() const override { ++DeadQueries; return Dead; }
        bool Dead = false;
        mutable unsigned DeadQueries = 0;
    };

    class ActorPoseIKTest : public ScopeZoneWheelTest
    {
    protected:
        void SetUp() override
        {
            // PC 0x63C2F0 calls Initialize; 0x6322A0 resets the shared animation flag.
            // Save before construction and restore only after the actor has been destroyed.
            PreviousInitialized = ZHM3Actor::bInitializedStaticAnimsZHM3Actor;
            PreviousSpeechTime = ZHM3Actor::m_TimeOfLastAnyActorSpeech;
            std::memcpy(PreviousMoodIds, ZHM3Actor::m_MoodPoseIds, sizeof(PreviousMoodIds));
            PreviousDecalLookup = lDecalLookup;
            ScopeZoneWheelTest::SetUp();
            SysInterface().SRand(0, __FILE__, __LINE__);
            Actor = Geom<ActorPoseProbe>("PC actor pose probe");
            OriginalModifier = Actor->m_pBoneModify;
            Actor->m_Model = &Model;
            Actor->m_pBoneModify = nullptr;
            Actor->m_pPoseAnim = nullptr;
            Actor->m_LoadSaveMask = 0;
            Actor->m_Mood = 0;
            Actor->m_MoodScale = 0.0f;
            Actor->m_BlinkCycle = 1.0f;
            Actor->m_bBlinkingDisabled = true;
            Model.m_State = &State;
            Model.m_Animated = true;
            Model.m_FaceAnimated = false;
            SysInterface().DeltaFrameTime = 0.0f;
            // Initialize consumes random numbers; restart the expected test sequence afterward.
            SysInterface().SRand(0, __FILE__, __LINE__);
            for (auto& index : Lookup) index = 127;
            for (int i = 0; i < 23; ++i)
            {
                ZHM3Actor::m_MoodPoseIds[i] = 30 + i;
                Lookup[30 + i] = static_cast<int16_t>(1 + (i * 7) % 23);
            }
            ResetWeights();
        }
        void TearDown() override
        {
            Actor->m_pBoneModify = OriginalModifier;
            if (Modifier) Modifier->m_pRagdoll = nullptr;
            ZUniMemory::Delete(Ragdoll);
            ZUniMemory::Delete(Modifier);
            ScopeZoneWheelTest::TearDown();
            std::memcpy(ZHM3Actor::m_MoodPoseIds, PreviousMoodIds, sizeof(PreviousMoodIds));
            ZHM3Actor::m_TimeOfLastAnyActorSpeech = PreviousSpeechTime;
            ZHM3Actor::bInitializedStaticAnimsZHM3Actor = PreviousInitialized;
            lDecalLookup = PreviousDecalLookup;
        }
        void ResetWeights()
        {
            for (float& weight : Weights) weight = -1.25f;
        }
        int Slot(int moodPose) const { return Lookup[ZHM3Actor::m_MoodPoseIds[moodPose]]; }
        void ExpectWeights(std::initializer_list<std::pair<int, float>> changed)
        {
            float expected[128];
            for (float& weight : expected) weight = -1.25f;
            for (const auto& pose : changed) expected[Slot(pose.first)] = pose.second;
            for (int i = 0; i < 128; ++i)
                EXPECT_NEAR(Weights[i], expected[i], 0.000001f) << "pose slot " << i;
        }
        void AttachRagdoll()
        {
            Modifier = ZUniMemory::New<ZBoneModifyBase>(1);
            Ragdoll = ZUniMemory::New<CRagdoll2>(true);
            Ragdoll->m_bActive = true;
            Modifier->m_pRagdoll = Ragdoll;
            Actor->m_pBoneModify = Modifier;
        }
        ActorPoseProbe* Actor = nullptr;
        Animation::Model Model;
        ZHumanState State;
        float Weights[128];
        int16_t Lookup[128];
        ZBoneModifyBase* OriginalModifier = nullptr;
        ZBoneModifyBase* Modifier = nullptr;
        CRagdoll2* Ragdoll = nullptr;
        int32_t PreviousMoodIds[23];
        int32_t PreviousDecalLookup = 0;
        float PreviousSpeechTime = 0.0f;
        bool PreviousInitialized = false;
    };
}

TEST_F(ActorPoseIKTest, InactiveLocalStateIKWritesOnlyPCSentinelsAndClearsShieldWeight)
{
    ASSERT_EQ(g_pGameData, nullptr); // The inactive PC branch must not consult the player.
    Model.m_PelvisPlacement.m_Quat = {0.125f, 0.25f, 0.375f, 0.5f};
    Model.m_PelvisPlacement.m_Pos = {11.0f, 13.0f, 17.0f};
    Model.m_PelvisPlacementWeight = 0.75f;
    Actor->m_HumanShieldWeight = 0.625f;
    Actor->m_LoadSaveMask = 0xA3FFu; // Adjacent bits set, but human-shield bit 0x400 clear.
    const ZHumanState before = State;

    Actor->LocalStateIK();

    // PC 0x63BCD2..0x63BCE9: writes Model+0x260, Model+0x270 and actor+0x9E0 only.
    EXPECT_FLOAT_EQ(Model.m_PelvisPlacement.m_Quat.i, -2.0f);
    EXPECT_FLOAT_EQ(Model.m_PelvisPlacement.m_Quat.j, 0.25f);
    EXPECT_FLOAT_EQ(Model.m_PelvisPlacement.m_Quat.k, 0.375f);
    EXPECT_FLOAT_EQ(Model.m_PelvisPlacement.m_Quat.w, 0.5f);
    EXPECT_EQ(Model.m_PelvisPlacement.m_Pos, ZVector3(-2.0f, 13.0f, 17.0f));
    EXPECT_FLOAT_EQ(Model.m_PelvisPlacementWeight, 0.75f);
    EXPECT_FLOAT_EQ(Actor->m_HumanShieldWeight, 0.0f);
    EXPECT_EQ(Actor->m_LoadSaveMask, 0xA3FFu);
    EXPECT_EQ(std::memcmp(&State, &before, sizeof(State)), 0);
}

TEST_F(ActorPoseIKTest, FixedMoodPalettesUsePCWeightsAndNonIdentityPoseLookup)
{
    // PC jump table 0x637044: moods 2/7 differ from the corroborating iOS body.
    Actor->m_Mood = 2;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{9, 0.3f}, {10, 0.4f}, {15, 0.35f}});
    ResetWeights();
    Actor->m_Mood = 7;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{9, 0.35f}, {21, 0.25f}, {10, 0.35f}});
    ResetWeights();
    Actor->m_Mood = 15;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{17, 0.5f}, {16, 0.25f}, {18, 0.5f}});
}

TEST_F(ActorPoseIKTest, FixedPaletteSkipsBoth127SentinelsButWritesSlotZero)
{
    Actor->m_Mood = 2;
    ZHM3Actor::m_MoodPoseIds[9] = 127;
    Lookup[ZHM3Actor::m_MoodPoseIds[10]] = 127;
    Lookup[ZHM3Actor::m_MoodPoseIds[15]] = 0;

    Actor->GetPoseEffects(Weights, Lookup);

    // PC 0x636D60 checks equality with 127, not index > 0 or index != -1.
    ExpectWeights({{15, 0.35f}});
}

TEST_F(ActorPoseIKTest, ScaledMoodsRampAtHalfDeltaClampAtPointThreeAndDoNotWriteSlotZero)
{
    Actor->m_Mood = 3;
    Actor->m_MoodScale = 0.25f;
    SysInterface().DeltaFrameTime = 0.0625f;
    Actor->GetPoseEffects(Weights, Lookup);
    EXPECT_FLOAT_EQ(Actor->m_MoodScale, 0.28125f);
    ExpectWeights({{5, 0.28125f}});

    ResetWeights();
    Actor->GetPoseEffects(Weights, Lookup);
    EXPECT_FLOAT_EQ(Actor->m_MoodScale, 0.3f);
    ExpectWeights({{5, 0.3f}});

    ResetWeights();
    Lookup[ZHM3Actor::m_MoodPoseIds[5]] = 0;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({}); // PC 0x636CA9 requires >0 for the scaled assignment.
}

TEST_F(ActorPoseIKTest, BlinkTraversesPCOpenPlateauAndClosingSegments)
{
    Actor->m_bBlinkingDisabled = false;
    // PC 0x636BA8..0x636C17: .3/.2/.1 breakpoints, gain 10, final amplitude .4.
    const float cycles[] = {0.35f, 0.25f, 0.15f, 0.05f};
    const float golden[] = {0.0f, 0.2f, 0.4f, 0.2f};
    for (int i = 0; i < 4; ++i)
    {
        SCOPED_TRACE(cycles[i]);
        ResetWeights();
        Actor->m_BlinkCycle = cycles[i];
        Actor->GetPoseEffects(Weights, Lookup);
        EXPECT_FLOAT_EQ(Actor->m_BlinkCycle, cycles[i]);
        ExpectWeights({{0, golden[i]}});
    }
    ResetWeights();
    Actor->m_BlinkCycle = 0.28125f;
    SysInterface().DeltaFrameTime = 0.03125f;
    Actor->GetPoseEffects(Weights, Lookup);
    EXPECT_FLOAT_EQ(Actor->m_BlinkCycle, 0.25f);
    ExpectWeights({{0, 0.2f}});
}

TEST_F(ActorPoseIKTest, ExpiredBlinkReseedsOnlyAfterConstructionAndStartsOpen)
{
    Actor->m_bBlinkingDisabled = false;
    Actor->m_BlinkCycle = 0.0f;
    SysInterface().DeltaFrameTime = 0.125f;
    SysInterface().SRand(0, __FILE__, __LINE__);

    Actor->GetPoseEffects(Weights, Lookup);

    // PC 0x636B7B..0x636BA6: FRand*4 + .7; seed 0's first Rand is zero.
    EXPECT_FLOAT_EQ(Actor->m_BlinkCycle, 0.7f);
    ExpectWeights({{0, 0.0f}});
}

TEST_F(ActorPoseIKTest, AnimationDeathDisableAndMissingBlinkGatesRetainUntouchedState)
{
    SysInterface().DeltaFrameTime = 0.125f;
    for (int gate = 0; gate < 6; ++gate)
    {
        SCOPED_TRACE(gate);
        ResetWeights();
        Model.m_Animated = gate != 0;
        Model.m_FaceAnimated = gate == 1;
        Actor->Dead = gate == 2;
        Actor->DeadQueries = 0;
        Actor->m_bBlinkingDisabled = gate == 3;
        Actor->m_BlinkCycle = 0.25f;
        Actor->m_MoodScale = 0.125f;
        ZHM3Actor::m_MoodPoseIds[0] = gate == 5 ? 127 : 30;
        Lookup[30] = gate == 4 ? 0 : 1;

        Actor->GetPoseEffects(Weights, Lookup);

        ExpectWeights({});
        EXPECT_FLOAT_EQ(Actor->m_BlinkCycle, 0.25f);
        EXPECT_FLOAT_EQ(Actor->m_MoodScale, gate < 2 ? 0.125f : 0.1875f);
        EXPECT_EQ(Actor->DeadQueries, gate < 2 ? 0u : 1u);
    }
}

TEST_F(ActorPoseIKTest, PoseAnimationSuppressesMoodOverlayButNotBlink)
{
    Actor->m_pPoseAnim = ZUniMemory::New<ZPoseAnim>();
    Actor->m_pPoseAnim->SetCount(0);
    Actor->m_pPoseAnim->SetStartCount(0);
    Actor->m_bBlinkingDisabled = false;
    Actor->m_BlinkCycle = 0.15f;
    Actor->m_Mood = 7;

    Actor->GetPoseEffects(Weights, Lookup);

    // PC 0x636C1A tests the pose-animation pointer only after blink processing.
    ExpectWeights({{0, 0.4f}});
}

TEST_F(ActorPoseIKTest, ActiveRagdollUsesAllFourPCPalettesWithoutNormalAnimationGates)
{
    AttachRagdoll();
    Model.m_Animated = false;
    Model.m_FaceAnimated = true;
    SysInterface().DeltaFrameTime = 0.5f;
    Actor->m_MoodScale = 0.125f;
    Actor->m_BlinkCycle = 0.625f;
    Actor->m_Mood = 16;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{9, 0.2f}, {0, 0.3f}, {10, 0.2f}});
    ResetWeights();
    Actor->m_Mood = 17;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{0, 0.4f}, {11, 0.25f}});
    ResetWeights();
    Actor->m_Mood = 18;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{9, 0.15f}, {12, 0.3f}, {13, 0.2f}});
    ResetWeights();
    Actor->m_Mood = 19;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{12, 0.3f}, {13, 0.2f}, {11, 0.25f}, {14, 0.25f}, {15, 0.15f}});
    EXPECT_FLOAT_EQ(Actor->m_MoodScale, 0.125f);
    EXPECT_FLOAT_EQ(Actor->m_BlinkCycle, 0.625f);
    EXPECT_EQ(Actor->DeadQueries, 0u);
}

TEST_F(ActorPoseIKTest, RagdollChoosesPersistentMoodOnceAndInactiveRagdollReturnsToNormalPath)
{
    AttachRagdoll();
    Actor->m_Mood = 2;
    SysInterface().SRand(0, __FILE__, __LINE__);
    Actor->GetPoseEffects(Weights, Lookup);
    EXPECT_EQ(Actor->m_Mood, 16);
    ExpectWeights({{9, 0.2f}, {0, 0.3f}, {10, 0.2f}});
    const auto randomAfterChoice = SysInterface().m_lRandSeed;
    ResetWeights();
    Actor->GetPoseEffects(Weights, Lookup);
    EXPECT_EQ(Actor->m_Mood, 16);
    EXPECT_EQ(SysInterface().m_lRandSeed, randomAfterChoice);
    ExpectWeights({{9, 0.2f}, {0, 0.3f}, {10, 0.2f}});

    ResetWeights();
    Ragdoll->m_bActive = false;
    Actor->m_Mood = 2;
    Actor->GetPoseEffects(Weights, Lookup);
    ExpectWeights({{9, 0.3f}, {10, 0.4f}, {15, 0.35f}});
    EXPECT_EQ(Actor->DeadQueries, 1u);
}

TEST_F(ScopeZoneWheelTest, ActorPostLoadInitializesPackedTemplateNamesBeforeSavedGameDeserialization)
{
    auto* actor = Geom<ActorPostLoadProbe>("saved E5 rat");
    ASSERT_EQ(actor->m_TemplateNames.m_pBuffer, nullptr);
    ScopedActorPackedAnims packed(EngineData(), *actor);
    ASSERT_TRUE(actor->m_AnimVariations.IsValid());
    ZAnimVariationHandle missing;
    EXPECT_FALSE(actor->m_TemplateNames.FindAnimVariationHandle(missing, "/Movement/Die"));
    EXPECT_FALSE(actor->GetAnimVariationHandle("/Movement/Die").IsValid());

    ActorSavedGameInput memory;
    ZPackedInput input(&memory);
    actor->ExpectedStream = &input;
    actor->ExpectedTemplates = packed.Packed.Templates();
    actor->ExpectedVariations = actor->m_AnimVariations.GetBuffer();
    // PC 0x632220 -> ZLNKOBJ::PostLoad 0x515AD0 -> template Init 0x430F30.
    EXPECT_TRUE(actor->PostLoad(input));
    input.End();

    EXPECT_EQ(actor->LoadCalls, 1u);
    EXPECT_EQ(actor->m_TemplateNames.m_pBuffer, packed.Packed.Templates());
    EXPECT_EQ(actor->GetAnimVariationHandle("/Movement/Die").iIndex, 5);
    EXPECT_EQ(memory.Offset, sizeof(memory.Bytes));
}

TEST_F(ScopeZoneWheelTest, ActorPostLoadInitializesPackedTemplateNamesWithoutSceneDeserialization)
{
    auto* actor = Geom<ActorPostLoadProbe>("scene E5 rat");
    ASSERT_EQ(actor->m_TemplateNames.m_pBuffer, nullptr);
    ScopedActorPackedAnims packed(EngineData(), *actor);
    const auto* variations = actor->m_AnimVariations.GetBuffer();
    DescriptorStream input(false, ISerializerStream::CONTENT_LevelFile);

    EXPECT_TRUE(actor->PostLoad(input));

    EXPECT_EQ(actor->LoadCalls, 0u);
    EXPECT_EQ(actor->m_TemplateNames.m_pBuffer, packed.Packed.Templates());
    EXPECT_EQ(actor->m_AnimVariations.GetBuffer(), variations);
    EXPECT_TRUE(actor->m_AnimVariations.IsValid());
    ZAnimVariationHandle handle;
    ASSERT_TRUE(actor->m_TemplateNames.FindAnimVariationHandle(handle, "/Movement/Die"));
    EXPECT_EQ(handle.iIndex, 5);
    EXPECT_EQ(actor->GetAnimVariationHandle("/Movement/Die").iIndex, 5);
    EXPECT_EQ(actor->GetAnimVariationHandle(handle, "/Movement/Die"), 1);
    EXPECT_EQ(handle.iIndex, 5);
    EXPECT_EQ(input.Tokens, 0);
    EXPECT_TRUE(input.Types.empty());
}

TEST_F(ScopeZoneWheelTest, ActorPlayerRecognitionControlsVisibleBitAndForcedNotifications)
{
    ScopedActorVisibility scope;
    auto* room = Geom<ZROOM>("recognition room");
    room->AttachEvent(*scope.Visibility);
    auto* actor = Geom<ActorVisibilityGateProbe>("recognition actor");
    auto* player = Geom<ZGROUP>("recognition target");
    ZVector3 position(0.0f);
    const auto id = scope.Visibility->AddSeeable(player, position, Vision::PLAYER);
    const auto index = scope.Visibility->AddSeer(actor, Vision::PLAYER);
    const int32_t previousInvisible = g_lInvisible.m_iValue;
    g_lInvisible.m_iValue = 0;
    auto& state = scope.Visibility->m_Seers[index].Objects[id];
    state.SetDeltaTime(37);
    actor->RecognizesPlayer = false;

    scope.Visibility->UpdateVisible(index, id, true, false);
    EXPECT_EQ(actor->VerificationCalls, 1u);
    EXPECT_FALSE(state.GetVisible());
    EXPECT_EQ(actor->VisibleMessages, 0u);
    EXPECT_EQ(state.GetDeltaTime(), 37);

    // Force sends the packet even if recognition fails, without forcing the stored bit.
    scope.Visibility->UpdateVisible(index, id, true, true);
    EXPECT_EQ(actor->VerificationCalls, 2u);
    EXPECT_FALSE(state.GetVisible());
    EXPECT_EQ(actor->VisibleMessages, 1u);
    EXPECT_EQ(actor->LastObject, player->GetRef());
    EXPECT_EQ(actor->LastSender, room);

    actor->RecognizesPlayer = true;
    scope.Visibility->UpdateVisible(index, id, true, false);
    EXPECT_TRUE(state.GetVisible());
    EXPECT_EQ(actor->VisibleMessages, 2u);
    scope.Visibility->UpdateVisible(index, id, true, false);
    EXPECT_EQ(actor->VerificationCalls, 4u);
    EXPECT_EQ(actor->VisibleMessages, 2u);

    actor->RecognizesPlayer = false;
    scope.Visibility->UpdateVisible(index, id, true, false);
    EXPECT_FALSE(state.GetVisible());
    EXPECT_EQ(actor->InvisibleMessages, 0u);
    EXPECT_EQ(actor->VisibleMessages, 2u);
    state.SetVisible(true);
    scope.Visibility->UpdateVisible(index, id, false, false);
    EXPECT_EQ(actor->VerificationCalls, 5u);
    EXPECT_EQ(actor->InvisibleMessages, 1u);
    EXPECT_EQ(state.GetDeltaTime(), 37);

    scope.Visibility->m_Seeables[id].type = Vision::ITEM;
    scope.Visibility->UpdateVisible(index, id, true, false);
    EXPECT_TRUE(state.GetVisible());
    EXPECT_EQ(actor->VerificationCalls, 5u);
    EXPECT_EQ(actor->VisibleMessages, 3u);
    g_lInvisible.m_iValue = previousInvisible;
}

TEST_F(ScopeZoneWheelTest, ActorCandidateCallbackRunsOnlyForRequestedNonDecalTypes)
{
    ScopedActorVisibility scope;
    auto& check = *scope.Visibility;
    auto* room = Geom<ActorVisibilityRoom>("candidate room");
    room->AttachEvent(check);
    EngineData().m_pRoot = room;
    check.m_Space.m_vLow = ZVector3(-8000, -4000, -8000);
    check.m_Space.m_vHigh = ZVector3(8000, 4000, 8000);
    check.m_Space.m_vCellSize = ZVector3(1000, 8000, 1000);
    check.m_Space.m_vCellSizeInv = ZVector3(0.001f, 0.000125f, 0.001f);
    auto* actor = Geom<ActorVisibilityGateProbe>("candidate actor");
    actor->BaseGeom()->m_mMat.Reset();
    actor->BaseGeom()->m_vPos = ZVector3(500, 0, 500);
    auto* target = Geom<ZGROUP>("candidate target");
    ZVector3 position(500, 0, 400);
    const auto id = check.AddSeeable(target, position, Vision::ITEM);
    SysInterface().m_fRealTime = TIMETYPE(0);
    const auto index = check.AddSeer(actor, Vision::ALL);
    auto& seer = check.m_Seers[index];
    struct Case { uint32_t Flags; uint16_t Mask, Type; bool Accept; unsigned Calls, Rays; };
    const Case cases[] = {
        {2, Vision::ITEM, Vision::ITEM, false, 1, 0},
        {2, Vision::ITEM, Vision::ITEM, true, 1, 1},
        {2, Vision::ITEM, Vision::ITEM, false, 1, 0},
        {2, Vision::PLAYER, Vision::ITEM, false, 0, 1},
        {0, Vision::ITEM, Vision::ITEM, false, 0, 1},
        {2, Vision::DECAL, Vision::GROUNDDECAL, false, 0, 1},
    };
    unsigned tick = 0;
    for (const auto& test : cases)
    {
        SCOPED_TRACE(tick);
        seer.lFlag = test.Flags; // Use the root transform, not the skeleton-dependent position helper.
        check.m_Seeables[id].type = test.Type;
        ZCheckVisible::m_CallbackWantedMask = test.Mask;
        seer.Objects[id].SetDeltaTime(0);
        actor->AcceptsCandidate = test.Accept;
        actor->CallbackCalls = 0;
        room->LineChecks = 0;
        const bool wasVisible = seer.Objects[id].GetVisible();
        const unsigned invisibleMessages = actor->InvisibleMessages;
        SysInterface().m_fRealTime = TIMETYPE(static_cast<float>(++tick));
        SysInterface().m_lFrameCount = 1;
        check.FrameUpdate();
        EXPECT_EQ(actor->CallbackCalls, test.Calls);
        EXPECT_EQ(room->LineChecks, test.Rays);
        if (test.Calls)
        {
            EXPECT_EQ(actor->CallbackObject, target);
            EXPECT_EQ(actor->CallbackType, test.Type);
        }
        if (!test.Rays)
        {
            EXPECT_EQ(seer.Objects[id].GetVisible(), wasVisible);
            EXPECT_EQ(actor->InvisibleMessages, invisibleMessages);
        }
    }
    // Restore a geometry-backed type before the visibility event is destroyed.
    check.m_Seeables[id].type = Vision::ITEM;
    EngineData().m_pRoot = nullptr;
}

TEST_F(ScopeZoneWheelTest, ActorScenePostClassInitRegistersGroundSeerBeforeVisionSettings)
{
    ScopedActorVisibility visibility;
    auto& check = *visibility.Visibility;
    auto* actor = Geom<ZHM3Actor>("Ground");
    ScopedActorPackedAnims packed(EngineData(), *actor);
    DescriptorStream input(false, ISerializerStream::CONTENT_LevelFile);
    ASSERT_TRUE(actor->PostLoad(input));
    EXPECT_EQ(check.GetSeerIndex(actor), UINT32_MAX);

    // PC vtable slot 84 (0x796484 -> 0x632440) registers the actor, not its parent or m_pkBoid.
    actor->PostClassInit();
    ASSERT_EQ(check.m_iNumSeers, 1u);
    ASSERT_EQ(check.GetSeerIndex(actor), 0u);
    auto& seer = check.m_Seers[0];
    EXPECT_EQ(seer.pSeer, actor);
    EXPECT_EQ(seer.lVisibleTypes, 0xFFFFu);
    EXPECT_EQ(seer.lFlag, 3u); // ZCTRLIKLNKOBJ | ZActor, PC 0x52E390.
    EXPECT_FLOAT_EQ(seer.fVisionRange, 3000.0f);

    actor->SetVisionRangeAndFOV(1250.0f, 120.0f);
    EXPECT_FLOAT_EQ(seer.fVisionRange, 1250.0f);
    EXPECT_NEAR(seer.fVisionCone, 0.5f, 0.00001f);
    seer.Objects[0].SetVisible(true);
    actor->PostClassInit();
    EXPECT_EQ(check.m_iNumSeers, 1u);
    EXPECT_FLOAT_EQ(seer.fVisionRange, 1250.0f);
    EXPECT_TRUE(seer.Objects[0].GetVisible());
}

TEST_F(ScopeZoneWheelTest, ActorSavedGamePostClassInitSkipsFreshRegistrationAndSceneLoadResetsGuard)
{
    ScopedActorVisibility visibility;
    auto& check = *visibility.Visibility;
    auto* actor = Geom<ActorPostLoadProbe>("Ground");
    ScopedActorPackedAnims packed(EngineData(), *actor);
    ActorSavedGameInput memory;
    ZPackedInput saved(&memory);
    actor->ExpectedStream = &saved;
    actor->ExpectedTemplates = packed.Packed.Templates();
    actor->ExpectedVariations = actor->m_AnimVariations.GetBuffer();
    EXPECT_TRUE(actor->PostLoad(saved));
    saved.End();
    actor->PostClassInit();
    EXPECT_EQ(check.m_iNumSeers, 0u);
    EXPECT_EQ(check.GetSeerIndex(actor), UINT32_MAX);
    EXPECT_EQ(actor->LoadCalls, 1u);

    DescriptorStream scene(false, ISerializerStream::CONTENT_LevelFile);
    EXPECT_TRUE(actor->PostLoad(scene));
    actor->PostClassInit();
    EXPECT_EQ(check.m_iNumSeers, 1u);
    EXPECT_EQ(check.GetSeerIndex(actor), 0u);
    EXPECT_EQ(actor->LoadCalls, 1u);
}

TEST_F(ScopeZoneWheelTest, BoidScriptInterfacesSilentlyRejectLinkOnlyCanaryWithoutMutation)
{
    auto* parent = Geom<ZGROUP>("Characters!Canary!canary");
    auto* canary = Geom<ZLNKOBJ>("Ground");
    canary->BaseGeom()->SetParent(parent->BaseGeom());
    const ZREF ref = canary->GetRef();
    ASSERT_EQ(ZGEOM::RefToPtr(ref), canary);
    ASSERT_FALSE(canary->IsDerivedFrom<Hitman::ZHM3Boid>());
    uint8_t original[sizeof(ZLNKOBJ)];
    uint8_t originalBase[sizeof(ZBaseGeom)];
    std::memcpy(original, static_cast<const void*>(canary), sizeof(original));
    std::memcpy(originalBase, canary->BaseGeom(), sizeof(originalBase));
    const ZVector3 position{1.0f, 2.0f, 3.0f};

    testing::internal::CaptureStdout();
    // Bird ENTER calls slot 501 even for the link-only Canary (PC Hideout +0xA7EB).
    Zhm3Boid__Setvisionrangeandangle(ref, 1250.0f, 120.0f);
    Zhm3Boid__Die(ref);
    const float distance = Zhm3Boid__Getdistancefrombonetoobject(ref, 0, 0);
    const v3 facing = Zhm3Boid__Getfacing(ref);
    Zhm3Boid__Disableboid(ref);
    Zhm3Boid__Shootintoground(ref);
    Zhm3Boid__Disableallbehaviors(ref);
    Zhm3Boid__Updatelocalspace(ref, 1);
    Zhm3Boid__Setminmaxspeed(ref, 10.0f, 20.0f);
    Zhm3Boid__Resetspeed(ref);
    Zhm3Boid__Setminmaxforce(ref, 1.0f, 2.0f);
    Zhm3Boid__Applyconstantforce(ref, 1.0f, 2.0f, 3.0f, 1);
    Zhm3Boid__Enablebanking(ref, 1);
    Zhm3Boid__Setforceconstraint(ref, 1.0f, 2.0f, 3.0f);
    Zhm3Boid__Enableseparation(ref, 1.0f, 1);
    Zhm3Boid__Enablecohesion(ref, 1);
    Zhm3Boid__Enableallignment(ref, 1);
    Zhm3Boid__Enableflee(ref, 0, 100.0f, 1);
    Zhm3Boid__Enablefall(ref, 1.0f, 2.0f, 3.0f, 1);
    Zhm3Boid__Enablestayinbox(ref, 0, 1);
    Zhm3Boid__Enablestayinspherepos(ref, position, 100.0f, 1);
    Zhm3Boid__Enablestayinsphere(ref, 0, 100.0f, 1);
    Zhm3Boid__Enablefollowwaypoints(ref, 0, 100.0f, 1, 1);
    Zhm3Boid__Enablewander2D(ref, 1.0f, 2.0f, 3.0f, 4.0f, 1);
    Zhm3Boid__Enableseekref(ref, 0, 1);
    Zhm3Boid__Enableseekpos(ref, position, 1);
    Zhm3Boid__Enablefallbehavior(ref, 1.0f, 2.0f, 3.0f, 1);
    Zhm3Boid__Setdragtarget(ref, 0, 0, position);
    Zhm3Boid__Releasedragtarget(ref, 1);
    Zhm3Boid__Setpos(ref, 1.0f, 2.0f, 3.0f);
    Zhm3Boid__Setglobalbonescale(ref, 2.0f);
    const auto output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(output.empty()) << output;
    EXPECT_FLOAT_EQ(distance, -1.0f);
    EXPECT_EQ(facing, ZVector3(0.0f, 0.0f, 0.0f));
    EXPECT_EQ(std::memcmp(original, static_cast<const void*>(canary), sizeof(original)), 0);
    EXPECT_EQ(std::memcmp(originalBase, canary->BaseGeom(), sizeof(originalBase)), 0);
}

TEST_F(ScopeZoneWheelTest, BoidScriptInterfacesPreserveValidBoidDispatch)
{
    auto* boid = Geom<Hitman::ZHM3Boid>("valid boid");
    const ZREF ref = boid->GetRef();
    ASSERT_EQ(ref_cast<Hitman::ZHM3Boid>(ref), boid);
    boid->m_vFacing = ZVector3(1.0f, 2.0f, 3.0f);
    boid->SetBoidState(Hitman::ZHM3Boid::ALIVE);

    testing::internal::CaptureStdout();
    Zhm3Boid__Setvisionrangeandangle(ref, 1250.0f, 120.0f);
    Zhm3Boid__Setminmaxspeed(ref, 10.0f, 20.0f);
    const v3 facing = Zhm3Boid__Getfacing(ref);
    Zhm3Boid__Die(ref);
    const auto output = testing::internal::GetCapturedStdout();

    EXPECT_TRUE(output.empty()) << output;
    EXPECT_FLOAT_EQ(boid->m_fVisionRange, 1250.0f);
    EXPECT_FLOAT_EQ(boid->m_fVisionAngle, 120.0f);
    EXPECT_NEAR(boid->m_fCosVisionAngle, 0.5f, 0.00001f);
    EXPECT_FLOAT_EQ(boid->m_fMinSpeed, 10.0f);
    EXPECT_FLOAT_EQ(boid->m_fMaxSpeed, 20.0f);
    EXPECT_EQ(facing, boid->m_vFacing);
    EXPECT_EQ(boid->GetBoidState(), Hitman::ZHM3Boid::DEAD);
}

TEST_F(ScopeZoneWheelTest, BoidScriptInterfacesRetainNullReferenceDiagnostic)
{
    ASSERT_EQ(ZGEOM::RefToPtr(0), nullptr);
    testing::internal::CaptureStdout();
    Zhm3Boid__Setvisionrangeandangle(0, 1250.0f, 120.0f);
    const auto output = testing::internal::GetCapturedStdout();
    EXPECT_EQ(output, "ERROR: couldn't convert ref to pointer, in ZHM3Boid.si, shouldn't happen, jmw\n");
}

TEST_F(ScopeZoneWheelTest, BoidScriptInterfacesRetainMissingTargetDiagnosticsForValidBoid)
{
    auto* boid = Geom<Hitman::ZHM3Boid>("valid boid missing targets");
    const ZREF ref = boid->GetRef();
    ASSERT_EQ(ref_cast<Hitman::ZHM3Boid>(ref), boid);
    const uint32_t behavior = boid->m_BehaviorMask;

    testing::internal::CaptureStdout();
    Zhm3Boid__Enableflee(ref, 0, 100.0f, 1);
    Zhm3Boid__Enablestayinbox(ref, 0, 1);
    Zhm3Boid__Enablefollowwaypoints(ref, 0, 100.0f, 1, 1);
    const auto output = testing::internal::GetCapturedStdout();

    EXPECT_EQ(output,
        "ERROR: trying to EnableFlee, but rFlee NOT set!\n"
        "ERROR: trying to enableStayInBox, but no box set!\n"
        "ERROR: trying to EnableFollowWaypoints, but no list set\n");
    EXPECT_EQ(boid->m_BehaviorMask, behavior);
}

TEST_F(ScopeZoneWheelTest, ActorGroundReferenceIsNotAnHM3BoidEvenWithAnEngineFlockingBoid)
{
    auto* parent = Geom<ZGROUP>("Characters!Rat_Room2_#04!Rat");
    auto* actor = Geom<ZHM3Actor>("Ground");
    actor->BaseGeom()->SetParent(parent->BaseGeom());
    ASSERT_NE(actor->m_pkBoid, nullptr);
    EXPECT_EQ(ZGEOM::RefToPtr(actor->GetRef()), actor);
    EXPECT_STREQ(actor->Name(), "Ground");
    EXPECT_TRUE(actor->IsDerivedFrom<ZActor>());
    EXPECT_FALSE(actor->IsDerivedFrom<Hitman::ZHM3Boid>());
    static_assert(!std::is_base_of_v<ZGEOM, ZHumanBoid>);

    // Seer registration cannot make the checked SI conversion to HM3Boid succeed.
    EXPECT_EQ(ref_cast<Hitman::ZHM3Boid>(actor->GetRef()), nullptr);
    actor->BaseGeom()->SetParent(nullptr);
}

TEST_F(ScopeZoneWheelTest, FollowPathTakesFirstEntryFromSignedMinusOneQueue)
{
    CheckFollowPathTakeControl(-1, false);
}

TEST_F(ScopeZoneWheelTest, FollowPathSkipsReachedFirstPointAtHorizontalDistanceOne)
{
    CheckFollowPathTakeControl(-1, true);
}

TEST_F(ScopeZoneWheelTest, FollowPathReadsNextEntryRatherThanCurrentEntry)
{
    CheckFollowPathTakeControl(0, false);
}

TEST_F(ScopeZoneWheelTest, FollowPathDuplicatesReachedEndpointOfNextEntry)
{
    CheckFollowPathTakeControl(0, true);
}

TEST_F(ScopeZoneWheelTest, FollowPathPreservesBindingsForCurrentFollowProgram)
{
    CheckFollowPathTakeControl(-1, false, 0, 1);
}

TEST_F(ScopeZoneWheelTest, FollowPathPreservesBindingsForCurrentIdleProgram)
{
    CheckFollowPathTakeControl(-1, false, 5, 1);
}

TEST_F(ScopeZoneWheelTest, FollowPathResetsBindingsIndependentlyOfZeroEndAction)
{
    CheckFollowPathTakeControl(-1, false, 3, 0);
}

TEST_F(ScopeZoneWheelTest, FollowPathResetsBindingsIndependentlyOfIdleEndAction)
{
    CheckFollowPathTakeControl(-1, false, 3, 5);
}

TEST_F(ScopeZoneWheelTest, FollowPathHandoffPreservesPathDuringProgramQueueUpdate)
{
    static_assert(offsetof(ZActor, m_Action) == 0x57C);
    static_assert(offsetof(ZActor, m_iEndAction) == 0x57E);
    static_assert(offsetof(ZActor, m_Locomotion) + offsetof(ZLocomotionState, m_LocomotionSetEntry) == 0x484);
    static_assert(offsetof(ZActor, m_Locomotion) + offsetof(ZLocomotionState, m_LocomotionSetTransition) == 0x485);

    auto* actor = Geom<WheelActorProbe>("moving rat");
    ScopedFollowPathVertices path(*actor);
    actor->m_iQuePos = 0xFFFF;
    actor->m_iProgramQueSize = 2;
    actor->m_ProgramQue[0] = {0, 3, 0, 0};
    actor->m_ProgramQue[1] = {0, 0, 5, -1};
    actor->m_iEndAction = 1;
    actor->m_Action[0] = 0;
    actor->m_Action[1] = 5;
    actor->m_pkBoid->m_kPosition = ZVector3(-50, 0, 0);
    actor->m_pkBoid->m_fRemaining = 100.0f;
    const auto* buffer = actor->m_Path.m_pathIdx;

    Locomotion::ZFollowPath follow;
    ASSERT_TRUE(follow.TakeControl(actor, true));
    ASSERT_EQ(actor->m_Action[0], 0);
    ++actor->m_iQuePos; // PC MoveToPosition advances after TakeControl returns.
    actor->UpdateProgramQueue();

    EXPECT_EQ(actor->m_Action[0], 0);
    EXPECT_EQ(actor->m_Action[1], 5);
    EXPECT_EQ(actor->m_iQuePos, 0);
    EXPECT_EQ(actor->m_iProgramQueSize, 2);
    EXPECT_EQ(actor->m_Path.m_Size, 4);
    EXPECT_EQ(actor->m_Path.m_pathIdx, buffer);
    EXPECT_EQ(actor->m_iEndAction, 1);
}

TEST_F(ScopeZoneWheelTest, FollowPathRejectsNonNewControlWithoutAccessingActor)
{
    Locomotion::ZFollowPath follow;
    EXPECT_FALSE(follow.TakeControl(nullptr, false));
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateObstacleBitCancelsWithoutUpdatingLocomotion)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow obstacle");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    auto& boid = *actor->m_pkBoid;
    boid.m_PathEndsInObstacle = true;
    ASSERT_EQ(reinterpret_cast<const uint8_t*>(&boid)[0xE8] & 7, 4);

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_TRUE(actor->m_bCancelPathWhenPossible);
    EXPECT_EQ(actor->RootReads, 0u);
    EXPECT_EQ(actor->RootWrites, 0u);
    EXPECT_EQ(actor->GroundCalls, 0u);
    EXPECT_EQ(boid.GetMode(), eInActive);
    EXPECT_FLOAT_EQ(boid.GetEndSpeed(), 17.0f);
    EXPECT_EQ(boid.m_vEndDir, (ZVector2{11.0f, 13.0f}));
    EXPECT_EQ(actor->m_iNextPathTarget, 3);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdatePositionLockPrecedesObstacleCancellation)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow locked");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->m_bPositionLock = true;
    actor->m_pkBoid->m_PathEndsInObstacle = true;

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_FALSE(actor->m_bCancelPathWhenPossible);
    EXPECT_EQ(actor->RootReads, 0u);
    EXPECT_EQ(actor->m_pkBoid->GetMode(), eInActive);
    EXPECT_FLOAT_EQ(actor->m_pkBoid->GetEndSpeed(), 17.0f);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateEmptyPathPrecedesObstacleCancellation)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow empty");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->m_Path.m_Size = 0;
    actor->m_pkBoid->m_PathEndsInObstacle = true;

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_FALSE(actor->m_bCancelPathWhenPossible);
    EXPECT_EQ(actor->RootReads, 0u);
    EXPECT_EQ(actor->m_pkBoid->GetMode(), eInActive);
    EXPECT_FLOAT_EQ(actor->m_pkBoid->GetEndSpeed(), 17.0f);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateSubTargetBitDoesNotCancel)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow subtarget");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    auto& boid = *actor->m_pkBoid;
    boid.m_bFollowSubTarget = true;
    ASSERT_EQ(reinterpret_cast<const uint8_t*>(&boid)[0xE8] & 7, 1);

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_FALSE(actor->m_bCancelPathWhenPossible);
    EXPECT_EQ(actor->RootWrites, 1u);
    EXPECT_EQ(boid.GetMode(), eFollowPath);
    EXPECT_FLOAT_EQ(boid.GetEndSpeed(), 0.0f);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateUsesTrackerRatherThanPhysicalBoidPosition)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow tracker");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    const ZVector3 tracker = actor->m_pkBoid->m_Tracker;
    const ZVector3 physical = actor->m_pkBoid->m_kPosition;
    ASSERT_FALSE(tracker == physical);

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_EQ(actor->GroundCalls, 1u);
    EXPECT_TRUE(actor->GroundShoot);
    EXPECT_TRUE(actor->GroundPickup);
    EXPECT_EQ(actor->GroundPosition, tracker);
    EXPECT_EQ(actor->RootWrites, 1u);
    EXPECT_EQ(actor->RootPosition, tracker);
    EXPECT_EQ(actor->m_pkBoid->m_kPosition, physical);
    EXPECT_EQ(actor->m_pkBoid->m_Tracker, tracker);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateRetriesAllSkippedTargetsBeforeReadingTransform)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow consecutive skips");
    ScopedFollowPathVertices path(*actor, 0.25f);
    PrepareFollowPathUpdate(*actor);
    actor->m_iNextPathTarget = 0;
    actor->m_pkBoid->m_kPosition = ZVector3(0, 0, 0);
    actor->m_pkBoid->m_Tracker = ZVector3(0, 0, 0);
    actor->RootPosition = ZVector3(0, 0, 0);
    Locomotion::ZFollowPath follow;
    follow.SetBoidTargets(actor, 0);
    ASSERT_EQ(actor->m_pkBoid->TargetState(), eSkipped);

    follow.UpdatePosition(actor, 0.25f);

    EXPECT_EQ(actor->m_iNextPathTarget, 3);
    EXPECT_EQ(actor->FirstRootReadTarget, 3);
    EXPECT_EQ(actor->m_pkBoid->TargetState(), eReached);
    EXPECT_EQ(actor->m_pkBoid->m_Targets[0].m_vPos, ZVector3(0.75f, 0, 0));
    EXPECT_EQ(actor->m_pkBoid->m_Targets[1].m_vPos, ZVector3(0.75f, 0, 0));
    EXPECT_TRUE(actor->m_pkBoid->m_Targets[0].m_bEndPoint);
    EXPECT_TRUE(actor->m_pkBoid->m_Targets[1].m_bEndPoint);
    EXPECT_EQ(actor->RootWrites, 1u);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateStopsRetryingWhenNewTargetIsInRoute)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow single skip");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->m_iNextPathTarget = 0;
    actor->m_pkBoid->m_kPosition = ZVector3(0, 0, 0);
    actor->m_pkBoid->m_Tracker = ZVector3(0, 0, 0);
    actor->RootPosition = ZVector3(0, 0, 0);
    Locomotion::ZFollowPath follow;
    follow.SetBoidTargets(actor, 0);
    ASSERT_EQ(actor->m_pkBoid->TargetState(), eSkipped);

    follow.UpdatePosition(actor, 0.25f);

    EXPECT_EQ(actor->m_iNextPathTarget, 1);
    EXPECT_EQ(actor->FirstRootReadTarget, 1);
    EXPECT_EQ(actor->m_pkBoid->TargetState(), eInRoute);
    EXPECT_EQ(actor->m_pkBoid->m_Targets[0].m_vPos, ZVector3(10, 0, 0));
    EXPECT_EQ(actor->m_pkBoid->m_Targets[1].m_vPos, ZVector3(20, 0, 0));
    EXPECT_FLOAT_EQ(actor->m_pkBoid->m_Targets[0].m_fRemaining, 20.0f);
    EXPECT_FLOAT_EQ(actor->m_pkBoid->m_Targets[1].m_fRemaining, 10.0f);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateClearsEndDirectionWhenNotRequested)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow no end direction");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->m_vEndDir = ZVector3(2, 99, -3);

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_EQ(actor->m_pkBoid->m_vEndDir, (ZVector2{0, 0}));
    EXPECT_FLOAT_EQ(actor->m_pkBoid->GetEndSpeed(), 0.0f);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateClearsEndDirectionBeforeFinalQueueSegment)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow intermediate end direction");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->m_bUseEndDir = true;
    actor->m_vEndDir = ZVector3(2, 99, -3);
    actor->m_ProgramQue[0].m_EndIndex = 2;
    actor->m_iNextPathTarget = 2;
    Locomotion::ZFollowPath follow;
    follow.SetBoidTargets(actor, 0);

    follow.UpdatePosition(actor, 0.25f);

    EXPECT_EQ(actor->m_pkBoid->m_vEndDir, (ZVector2{0, 0}));
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateUsesOnlyXZEndDirectionOnFinalQueueSegment)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow final end direction");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->m_bUseEndDir = true;
    actor->m_vEndDir = ZVector3(2, 99, -3);

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_EQ(actor->m_pkBoid->m_vEndDir, (ZVector2{2, -3}));
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateDontStopUsesScaledBoundMoveSpeed)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow end speed");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->m_bDontStop = true;
    actor->m_MoveSetBindings.m_MoveSpeed = 12.0f;
    actor->m_fMoveSpeedMultiplier = 1.5f;

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_FLOAT_EQ(actor->m_pkBoid->GetEndSpeed(), 18.0f);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateKeepsOnscreenBranchSampledBeforeTransformCallback)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow visible snapshot");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->ToggleVisibilityOnFirstRead = true;

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_EQ(actor->BaseGeom()->m_lControl & 0x1000, 0u);
    EXPECT_EQ(actor->RootReads, 2u);
    EXPECT_EQ(actor->GroundCalls, 1u);
    EXPECT_EQ(static_cast<ELocomotionState>(actor->m_Locomotion.m_State), LOCOSTATE_STAND);
}

TEST_F(ScopeZoneWheelTest, FollowPathUpdateKeepsOffscreenBranchSampledBeforeTransformCallback)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("follow hidden snapshot");
    ScopedFollowPathVertices path(*actor);
    PrepareFollowPathUpdate(*actor);
    actor->BaseGeom()->m_lControl &= ~0x1000u;
    actor->ToggleVisibilityOnFirstRead = true;

    Locomotion::ZFollowPath follow;
    follow.UpdatePosition(actor, 0.25f);

    EXPECT_NE(actor->BaseGeom()->m_lControl & 0x1000, 0u);
    EXPECT_EQ(actor->RootReads, 1u);
    EXPECT_EQ(actor->GroundCalls, 0u);
    EXPECT_EQ(actor->RootWrites, 1u);
    EXPECT_EQ(static_cast<ELocomotionState>(actor->m_Locomotion.m_State), LOCOSTATE_DISABLED);
    EXPECT_TRUE(actor->m_Locomotion.m_InControlThisFrame);
}

TEST_F(ScopeZoneWheelTest, ActorTurnMatchesPCSignedAngleAndHalfTurnTie)
{
    ScopedActorTurnSet set;
    auto* actor = Geom<FollowPathUpdateActorProbe>("rat signed turn");
    struct TurnCase { ZVector3 Facing, Wanted, Expected; };
    // PC 0x5020B0 -> 0x506B60: 2.5 rad/s * 0.05 s = 0.125 rad.
    const TurnCase cases[] = {
        {{0, 0, -1}, {1, 0, 0}, {0.12467473f, 0, -0.99219767f}},
        {{0, 0, -1}, {-1, 0, 0}, {-0.12467473f, 0, -0.99219767f}},
        {{1, 0, 0}, {0, 0, 1}, {0.99219767f, 0, 0.12467473f}},
        {{0, 0, 1}, {1, 0, 0}, {0.12467473f, 0, 0.99219767f}},
        {{0, 0, -1}, {0, 0, 1}, {-0.12467473f, 0, -0.99219767f}},
        {{0, 0, -1}, {0, 0, -1}, {0, 0, -1}},
    };
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.Wanted.x);
        PrepareActorTurn(*actor, test.Wanted);
        actor->SetActorPosDir(actor->RootPosition, test.Facing);
        ZVector3 position = actor->RootPosition;
        ZVector3 facing = test.Facing;
        actor->LocoFromMotion(actor->RootPosition, facing, position, facing, false, 0.05f);
        EXPECT_NEAR(-actor->RootMatrix.data[0], test.Expected.x, 0.00001f);
        EXPECT_NEAR(-actor->RootMatrix.data[2], test.Expected.z, 0.00001f);
        EXPECT_NEAR(actor->RootMatrix.data[1], 0.0f, 0.00001f);
        EXPECT_NEAR(position.x, test.Wanted.x * 6.35f, 0.0001f);
        EXPECT_NEAR(position.z, test.Wanted.z * 6.35f, 0.0001f);
        EXPECT_EQ(position, actor->m_pkBoid->m_Tracker);
    }
}

TEST_F(ScopeZoneWheelTest, ActorTurnConvergesToTravelInsteadOfRunningBackwards)
{
    ScopedActorTurnSet set;
    auto* actor = Geom<FollowPathUpdateActorProbe>("rat turn convergence");
    const ZVector3 wanted(1, 0, 0);
    PrepareActorTurn(*actor, wanted);
    ZVector3 facing(0, 0, -1);
    actor->SetActorPosDir(actor->RootPosition, facing);
    float lastAlignment = 0.0f;
    for (unsigned tick = 0; tick < 48; ++tick)
    {
        SCOPED_TRACE(tick);
        ZVector3 position = actor->m_pkBoid->m_Tracker;
        actor->LocoFromMotion(actor->RootPosition, facing, position, facing, false, 0.05f);
        facing = ZVector3(-actor->RootMatrix.data[0], 0, -actor->RootMatrix.data[2]);
        EXPECT_GE(facing.x + 0.00001f, lastAlignment);
        lastAlignment = facing.x;
        EXPECT_GT(actor->m_pkBoid->m_ActualSpeed, 0.0f);
    }
    EXPECT_GT(lastAlignment, 0.9999f);
    EXPECT_NEAR(facing.z, 0.0f, 0.001f);
    EXPECT_GT(actor->RootPosition.x, 300.0f);
    EXPECT_FLOAT_EQ(actor->RootPosition.z, 0.0f);
}

TEST_F(ScopeZoneWheelTest, ActorDirectionSetterAndOffscreenMotionUseNegativeFirstRow)
{
    auto* actor = Geom<FollowPathUpdateActorProbe>("rat forward convention");
    const ZVector3 directions[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    for (const auto& direction : directions)
    {
        PrepareActorTurn(*actor, direction);
        actor->SetActorPosDir(actor->RootPosition, direction);
        EXPECT_FLOAT_EQ(-actor->RootMatrix.data[0], direction.x);
        EXPECT_FLOAT_EQ(-actor->RootMatrix.data[2], direction.z);
        actor->m_MoveSetBindings.m_MoveSpeed = 127.0f;
        actor->LocoFromMotionOffScreen(0.05f);
        EXPECT_FLOAT_EQ(-actor->RootMatrix.data[0], direction.x);
        EXPECT_FLOAT_EQ(-actor->RootMatrix.data[2], direction.z);
        EXPECT_GT(actor->RootPosition.x * direction.x + actor->RootPosition.z * direction.z, 0.0f);
    }
}

TEST_F(ScopeZoneWheelTest, ScriptGetAnimReturnsInvalidForMissingOptionalCanaryAnimations)
{
    GroundGame();
    auto* link = Geom<ZLNKOBJ>("canary");
    ActorPackedTemplates packed;
    link->m_TemplateNames.SetBuffer(packed.Templates());
    const char* const optionalNames[] = {
        "/Movement/Fly_Flap", "/Movement/Fly_Glide", "/Movement/Fly_Flap_BeforeLanding"
    };
    for (const char* name : optionalNames)
    {
        ZAnimVariationHandle handle;
        ASSERT_EQ(link->GetAnimVariationHandle(handle, name), 0);
        EXPECT_EQ(Zlink__Getanim(link->GetRef(), name), static_cast<anim>(-1));
    }
    EXPECT_EQ(Zlink__Getanim(link->GetRef(), "/Movement/Die"), 5);
}

TEST_F(ScopeZoneWheelTest, ScriptGetAnimReturnsInvalidForExcludedAnimation)
{
    auto& game = GroundGame().Data;
    auto* link = Geom<ZLNKOBJ>("excluded animation");
    ActorPackedTemplates packed;
    link->m_TemplateNames.SetBuffer(packed.Templates());
    game.m_aExcluded[2].insert(zstring("/Movement/Fly_Flap"));
    ZAnimVariationHandle handle;
    ASSERT_EQ(link->GetAnimVariationHandle(handle, "/Movement/Fly_Flap"), -1);
    EXPECT_EQ(Zlink__Getanim(link->GetRef(), "/Movement/Fly_Flap"), static_cast<anim>(-1));
}

TEST_F(ScopeZoneWheelTest, ScriptGetAnimReturnsResolvedHandleWithoutGameState)
{
    ASSERT_EQ(g_pGameData, nullptr);
    auto* link = Geom<ZLNKOBJ>("resolved animation");
    ActorPackedTemplates packed;
    packed.AnimId = 173;
    link->m_TemplateNames.SetBuffer(packed.Templates());
    EXPECT_EQ(Zlink__Getanim(link->GetRef(), "/Movement/Die"), 173);
}

TEST_F(ScopeZoneWheelTest, ActorIsOnStairsUsesVirtualContactAndReturnsFalseWithoutContact)
{
    static_assert(std::is_same_v<decltype(&ZHM3Actor::IsOnStairs), bool (ZHM3Actor::*)() const>);
    static_assert(sizeof(ZHM3Actor) == 0xB60);
    auto* actor = Geom<StairContactActorProbe>("stair actor");
    const ZActor* base = actor;
    EXPECT_FALSE(base->IsOnStairs());
    EXPECT_EQ(actor->ContactQueries, 1u);
}

TEST_F(ScopeZoneWheelTest, ActorIsOnStairsTestsOnlyContactControlBitEight)
{
    auto* actor = Geom<StairContactActorProbe>("stair actor");
    auto* contact = Geom<ZSTDOBJ>("stairs contact");
    actor->Contact = contact->GetRef();
    const ZActor* base = actor;
    for (uint32_t mask : {0u, 1u, 0x80u, 0x200u, 0x80000000u, 0xFFFFFEFFu})
    {
        contact->BaseGeom()->m_lControl = mask;
        EXPECT_FALSE(base->IsOnStairs()) << mask;
    }
    for (uint32_t mask : {0x100u, 0x101u, 0x80000100u, 0xFFFFFFFFu})
    {
        contact->BaseGeom()->m_lControl = mask;
        EXPECT_TRUE(base->IsOnStairs()) << mask;
    }
    actor->Contact = 0;
    EXPECT_FALSE(base->IsOnStairs());
    EXPECT_EQ(actor->ContactQueries, 11u);
    contact->BaseGeom()->m_lControl = 0;
}

TEST_F(ScopeZoneWheelTest, FactoryAliasesHavePcNamesSizesAndRoutCases)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    auto* scopeAlias = Event<ZHM3ScopeDescriptor>("ZGEOM_ZHM3ScopeDescriptor");
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* zoneAlias = Event<ZZoneControl>("ZGEOM_ZoneControl");
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* lockAlias = Event<ZWheelChairLock>("ZGEOM_WheelChairLock");
    ASSERT_NE(scope, nullptr); ASSERT_NE(scopeAlias, nullptr);
    ASSERT_NE(zone, nullptr); ASSERT_NE(zoneAlias, nullptr);
    ASSERT_NE(lock, nullptr); ASSERT_NE(lockAlias, nullptr);
    EXPECT_EQ(scope->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZHM3ScopeDescriptor::ZHM3ScopeDescriptor_Producer2.m_Data));
    EXPECT_EQ(scopeAlias->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZHM3ScopeDescriptor::ZHM3ScopeDescriptor_Producer.m_Data));
    EXPECT_EQ(zone->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZZoneControl::ZZoneControl_Producer2.m_Data));
    EXPECT_EQ(zoneAlias->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZZoneControl::ZZoneControl_Producer.m_Data));
    EXPECT_EQ(lock->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZWheelChairLock::ZWheelChairLock_Producer2.m_Data));
    EXPECT_EQ(lockAlias->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZWheelChairLock::ZWheelChairLock_Producer.m_Data));
    EXPECT_STREQ(scope->EventName(), "ZHM3ScopeDescriptor");
    EXPECT_STREQ(zone->EventName(), "ZoneControl");
    EXPECT_STREQ(lock->EventName(), "WheelChairLock");
    EXPECT_EQ(scope->m_lRoutCases, 32u);
    EXPECT_EQ(zone->m_lRoutCases, 0u);
    EXPECT_EQ(lock->m_lRoutCases, 48u);
    EXPECT_EQ(&scope->GetProperties(), &ZHM3ScopeDescriptor::Info);
    EXPECT_EQ(&zone->GetProperties(), &ZZoneControl::Info);
    EXPECT_EQ(&lock->GetProperties(), &ZWheelChairLock::Info);
}

TEST_F(ScopeZoneWheelTest, ScopeConstructorDoesNotInventSceneDefaults)
{
    auto* scope = PoisonedEvent<ZHM3ScopeDescriptor>(ZHM3ScopeDescriptor::ZHM3ScopeDescriptor_Producer.m_Data);
    const auto* bytes = reinterpret_cast<const uint8_t*>(scope);
    for (size_t i = 0x30; i < sizeof(*scope); ++i) EXPECT_EQ(bytes[i], 0xA5);
}

TEST_F(ScopeZoneWheelTest, ScopeInfoUsesFourFloatsBoolAndSignedIntWithSceneOnlyFlags)
{
    ExpectChain(ZHM3ScopeDescriptor::Info, {1, 1, 1, 1, 1, 1});
    auto* node = ZHM3ScopeDescriptor::Info.First;
    const size_t offsets[] = {0x30, 0x34, 0x38, 0x3C};
    for (auto offset : offsets)
    {
        auto* property = reinterpret_cast<RTP::ZDataProperty<float>*>(node);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_float);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset) + RTP::SerializableSubobjectDelta<ZHM3ScopeDescriptor>(), offset);
        node = node->m_Next;
    }
    auto* center = reinterpret_cast<RTP::ZDataProperty<bool>*>(node);
    EXPECT_EQ(center->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(center->m_Offset, CLASS_PROPERTY(ZHM3ScopeDescriptor, m_bUseCenter));
    auto* zoom = reinterpret_cast<RTP::ZDataProperty<int>*>(node->m_Next);
    EXPECT_EQ(zoom->m_VirtualTable, &RTP::VirtualTables::Data_int);
    EXPECT_EQ(zoom->m_Offset, CLASS_PROPERTY(ZHM3ScopeDescriptor, m_iNumZoomLevels));
}

TEST_F(ScopeZoneWheelTest, ScopeSceneRoundTripUsesCorrectFieldAddressesAndDoesNotClamp)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    ASSERT_NE(scope, nullptr);
    DescriptorStream input(false, ISerializerStream::CONTENT_LevelFile);
    input.Floats = {-0.2f, 0.3f, 1.5f, -0.7f};
    input.Boolean = true;
    input.Integer = -17;
    ExchangeOwn(*scope, input);
    EXPECT_EQ(input.FloatAddresses, (std::vector<float*>{&scope->m_fViewX, &scope->m_fViewY, &scope->m_fViewWidth, &scope->m_fViewHeight}));
    EXPECT_EQ(input.BoolAddress, &scope->m_bUseCenter);
    EXPECT_EQ(input.IntAddress, &scope->m_iNumZoomLevels);
    EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Float32, ISerializerStream::PT_Float32,
        ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Bool, ISerializerStream::PT_Int32}));
    EXPECT_EQ(input.Types, input.Footers);
    DescriptorStream output(true, ISerializerStream::CONTENT_LevelFile);
    ExchangeOwn(*scope, output);
    EXPECT_EQ(output.Floats, input.Floats);
    EXPECT_TRUE(output.Boolean);
    EXPECT_EQ(output.Integer, -17);
    EXPECT_EQ(output.Types, input.Types);
}

TEST_F(ScopeZoneWheelTest, ScopeViewRectCopiesFourValuesOnly)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    ASSERT_NE(scope, nullptr);
    scope->m_fViewX = 0.1f; scope->m_fViewY = 0.2f;
    scope->m_fViewWidth = 0.7f; scope->m_fViewHeight = 0.6f;
    float rectangle[6] = {-99, -99, -99, -99, -99, -99};
    scope->GetViewRect(&rectangle[1]);
    EXPECT_FLOAT_EQ(rectangle[0], -99); EXPECT_FLOAT_EQ(rectangle[5], -99);
    EXPECT_FLOAT_EQ(rectangle[1], 0.1f); EXPECT_FLOAT_EQ(rectangle[2], 0.2f);
    EXPECT_FLOAT_EQ(rectangle[3], 0.7f); EXPECT_FLOAT_EQ(rectangle[4], 0.6f);
}

TEST_F(ScopeZoneWheelTest, ScopeSavedGameFilterSkipsAllOwnProperties)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    ASSERT_NE(scope, nullptr);
    DescriptorStream stream(true, ISerializerStream::CONTENT_SavedGame);
    ExchangeOwn(*scope, stream);
    EXPECT_EQ(stream.Tokens, 0);
    EXPECT_TRUE(stream.Types.empty());
}

TEST_F(ScopeZoneWheelTest, ZoneConstructorInitializesZeroMaskAndTwoEntryRoomBlocks)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(zone, nullptr);
    EXPECT_EQ(zone->m_eZone.GetBitfield(), 0u);
    EXPECT_EQ(zone->m_Rooms.PoolSize(), 2u);
    EXPECT_EQ(zone->m_Rooms.GetEleSize(), 1u);
    EXPECT_EQ(zone->m_Rooms.Count(), 0);
    EXPECT_EQ(zone->m_Rooms.TabFirstPtr, nullptr);
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 0);
}

TEST_F(ScopeZoneWheelTest, ZoneInfoIncludesLegacyPatchBetweenBitfieldAndRooms)
{
    ExpectChain(ZZoneControl::Info, {2, 1, 1});
    auto* bits = reinterpret_cast<RTP::ZDataProperty<ZBitfield<Hitman::ESecurityZone>>*>(ZZoneControl::Info.First);
    ASSERT_NE(bits->m_VirtualTable, nullptr);
    EXPECT_EQ(bits->m_VirtualTable->Load, bits->m_VirtualTable->Save);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(bits->m_Offset) + RTP::SerializableSubobjectDelta<ZZoneControl>(), 0x30u);
    auto* patch = reinterpret_cast<RTP::ZVirtualEnumProperty<int>*>(bits->m_Node.m_Next);
    ASSERT_NE(patch->m_Info, nullptr);
    EXPECT_STREQ(patch->m_Info->m_Name, "ESecurityZone_PATCH");
    EXPECT_EQ(patch->m_Info->GetSize(), 4u);
    const RTP::ZVirtualEnumProperty<int>::SetPMF setter = &ZZoneControl::SetSecurityZonePatch;
    const RTP::ZVirtualEnumProperty<int>::GetPMF getter = &ZZoneControl::GetSecurityZonePatch;
    EXPECT_EQ(patch->m_Set.__pfn, setter.__pfn); EXPECT_EQ(patch->m_Set.__delta, setter.__delta);
    EXPECT_EQ(patch->m_Get.__pfn, getter.__pfn); EXPECT_EQ(patch->m_Get.__delta, getter.__delta);
    auto* rooms = reinterpret_cast<RTP::ZDataProperty<REFTAB>*>(patch->m_Node.m_Next);
    EXPECT_EQ(rooms->m_VirtualTable, &RTP::VirtualTables::Data_REFTAB);
    EXPECT_EQ(rooms->m_Offset, CLASS_PROPERTY(ZZoneControl, m_Rooms));
}

TEST_F(ScopeZoneWheelTest, ZoneLegacyEnumLoadsAllNineOrdinalsIntoNativeMasks)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(zone, nullptr);
    const char* names[] = {"eZoneUNDEFINED_PATCH", "eZone1_PATCH", "eZone2_PATCH", "eZone2A_PATCH", "eZone2B_PATCH",
        "eZone3_PATCH", "eZone3A_PATCH", "eZone3B_PATCH", "eZoneMegaForbidden_PATCH"};
    const uint32_t masks[] = {0, 1, 2, 4, 8, 16, 32, 64, 128};
    for (int ordinal = 0; ordinal < 9; ++ordinal)
    {
        zone->m_eZone.SetBitfield(0xFFFFFFFFu);
        DescriptorStream input(false, ISerializerStream::CONTENT_LevelFile);
        input.EnumValue = ordinal;
        ExchangeOwn(*zone, input);
        EXPECT_EQ(zone->m_eZone.GetBitfield(), masks[ordinal]);
        EXPECT_EQ(input.EnumCalls, 1);
        ASSERT_NE(input.EnumInfo, nullptr);
        EXPECT_STREQ(input.EnumInfo->FindItem(static_cast<uint32_t>(ordinal)), names[ordinal]);
        EXPECT_EQ(input.RoomCalls, 1);
        EXPECT_EQ(input.Rooms, &zone->m_Rooms);
    }
}

TEST_F(ScopeZoneWheelTest, ZoneSavedGameUsesBitfieldOnlyAndPreservesCombinedMasks)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(zone, nullptr);
    DescriptorStream input(false, ISerializerStream::CONTENT_SavedGame);
    input.Bits = 0x92;
    ExchangeOwn(*zone, input);
    EXPECT_EQ(zone->m_eZone.GetBitfield(), 0x92u);
    EXPECT_EQ(input.BitfieldAddress, static_cast<ZBitfieldBase*>(&zone->m_eZone));
    ASSERT_NE(input.EnumInfo, nullptr);
    EXPECT_STREQ(input.EnumInfo->m_Name, "ESecurityZone");
    EXPECT_STREQ(input.EnumInfo->FindItem(128u), "eZoneMegaForbidden");
    EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Bitfield}));
    EXPECT_EQ(input.EnumCalls, 0); EXPECT_EQ(input.RoomCalls, 0);
    DescriptorStream output(true, ISerializerStream::CONTENT_SavedGame);
    ExchangeOwn(*zone, output);
    EXPECT_EQ(output.Bits, 0x92u);
    EXPECT_EQ(output.Types, input.Types);
}

TEST_F(ScopeZoneWheelTest, ZoneInitRemovesUnresolvedAndNonGroupGeometries)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* nonRoom = Geom<ZSTDOBJ>("not a room");
    ASSERT_NE(zone, nullptr);
    zone->m_Rooms.Add(0);
    zone->m_Rooms.Add(nonRoom->GetRef());
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 0);
}

TEST_F(ScopeZoneWheelTest, ZoneInitRetainsExplicitRoomsAndTheirDuplicates)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* room = Geom<ZROOM>("room");
    ASSERT_NE(zone, nullptr);
    zone->m_Rooms.Add(room->GetRef()); zone->m_Rooms.Add(room->GetRef());
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 2);
    EXPECT_EQ(zone->m_Rooms.GetRefNr(0), room->GetRef());
    EXPECT_EQ(zone->m_Rooms.GetRefNr(1), room->GetRef());
}

TEST_F(ScopeZoneWheelTest, ZoneInitExpandsNestedGroupRoomsAndIsIdempotent)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* group = Geom<ZGROUP>("group");
    auto* nested = Geom<ZGROUP>("nested");
    auto* first = Geom<ZROOM>("first room");
    auto* second = Geom<ZROOM>("nested room");
    auto* leaf = Geom<ZSTDOBJ>("leaf");
    ASSERT_NE(zone, nullptr);
    group->AttachGeom(first, false); group->AttachGeom(nested, false);
    nested->AttachGeom(second, false); nested->AttachGeom(leaf, false);
    zone->m_Rooms.Add(group->GetRef());
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 2);
    EXPECT_TRUE(zone->m_Rooms.Exists(first->GetRef()));
    EXPECT_TRUE(zone->m_Rooms.Exists(second->GetRef()));
    EXPECT_FALSE(zone->m_Rooms.Exists(group->GetRef()));
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 2);
    group->DetachGeom(first->BaseGeom(), false); group->DetachGeom(nested->BaseGeom(), false);
    nested->DetachGeom(second->BaseGeom(), false); nested->DetachGeom(leaf->BaseGeom(), false);
}

TEST_F(ScopeZoneWheelTest, ZoneCopyDataDoesNotCopyMaskOrRoomOwnership)
{
    auto* source = Event<ZZoneControl>("ZoneControl");
    auto* destination = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(source, nullptr); ASSERT_NE(destination, nullptr);
    source->m_eZone.SetBitfield(128); source->m_Rooms.Add(17);
    destination->m_eZone.SetBitfield(4); destination->m_Rooms.Add(23);
    auto* block = destination->m_Rooms.TabFirstPtr;
    destination->CopyData(source);
    EXPECT_EQ(destination->m_eZone.GetBitfield(), 4u);
    EXPECT_EQ(destination->m_Rooms.TabFirstPtr, block);
    EXPECT_EQ(destination->m_Rooms.GetRefNr(0), 23u);
    EXPECT_EQ(source->m_Rooms.GetRefNr(0), 17u);
}

TEST_F(ScopeZoneWheelTest, WheelConstructorClearsOnlyTargetReference)
{
    auto* lock = PoisonedEvent<ZWheelChairLock>(ZWheelChairLock::ZWheelChairLock_Producer.m_Data);
    EXPECT_EQ(lock->m_rActor.GetRef(), 0u);
    const auto* bytes = reinterpret_cast<const uint8_t*>(lock);
    for (size_t i = 0x34; i < sizeof(*lock); ++i) EXPECT_EQ(bytes[i], 0xA5);
}

TEST_F(ScopeZoneWheelTest, WheelInfoHasOneSceneOnlyGeomReferenceAndNoRuntimeCacheProperties)
{
    ExpectChain(ZWheelChairLock::Info, {1});
    auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(ZWheelChairLock::Info.First);
    EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(property->m_Offset, CLASS_PROPERTY(ZWheelChairLock, m_rActor));
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    ASSERT_NE(lock, nullptr);
    DescriptorStream output(true, ISerializerStream::CONTENT_SavedGame);
    ExchangeOwn(*lock, output);
    EXPECT_EQ(output.Tokens, 0);
}

TEST_F(ScopeZoneWheelTest, WheelInitResolvesRockingBoneAndSetsOnlyRelayFlag)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* actor = Geom<WheelActorProbe>("wheel target");
    ASSERT_NE(lock, nullptr);
    Animation::Manager manager;
    auto* previous = EngineData().m_AnimationManager;
    char names[] = "root\0ROCKING\0";
    manager.m_BoneNames.m_Names = names;
        manager.m_BoneNames.m_Size = sizeof(names);
        manager.m_BoneNames.m_Count = 2;
    EngineData().m_AnimationManager = &manager;
    lock->m_rActor.m_Value = actor->GetRef();
    actor->m_Flags.m_LoadSaveMask = 0x81000001u;
    lock->Init();
    EXPECT_EQ(lock->m_pActor, actor);
    EXPECT_EQ(lock->m_iBoneId, 1);
    EXPECT_EQ(actor->m_Flags.m_LoadSaveMask, 0x81004001u);
    manager.m_BoneNames = {};
    lock->Init();
    EXPECT_EQ(lock->m_iBoneId, 1023);
    EngineData().m_AnimationManager = previous;
}

TEST_F(ScopeZoneWheelTest, WheelCommandIgnoresOtherMessagesAndDeactivatesWithoutForwarding)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    ASSERT_NE(lock, nullptr);
    EXPECT_EQ(lock->Command(0x914, nullptr), 0);
    EXPECT_EQ(lock->m_lRoutCases, 48u);
    EXPECT_EQ(lock->Command(ZWheelChairLock::kDeactivateFrameUpdate, nullptr), 0);
    EXPECT_EQ(lock->m_lRoutCases, 32u);
    EXPECT_EQ(lock->Command(ZWheelChairLock::kDeactivateFrameUpdate, nullptr), 0);
    EXPECT_EQ(lock->m_lRoutCases, 32u);
}

TEST_F(ScopeZoneWheelTest, WheelReferenceCallbackWritesOnlyReferenceNotRuntimeCache)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* actor = Geom<WheelActorProbe>("cached target");
    ASSERT_NE(lock, nullptr);
    lock->m_pActor = actor;
    lock->m_iBoneId = 731;
    auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(ZWheelChairLock::Info.First);
    DescriptorStream input(false, ISerializerStream::CONTENT_SavedGame);
    input.Unsigned = actor->GetRef();
    property->m_VirtualTable->Load(property, input, *lock);
    EXPECT_EQ(lock->m_rActor.GetRef(), actor->GetRef());
    EXPECT_EQ(lock->m_pActor, actor);
    EXPECT_EQ(lock->m_iBoneId, 731);
    DescriptorStream output(true, ISerializerStream::CONTENT_SavedGame);
    property->m_VirtualTable->Save(property, output, *lock);
    EXPECT_EQ(output.Unsigned, actor->GetRef());
    EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_UInt32}));
}

TEST_F(ScopeZoneWheelTest, WheelFrameUpdateSkipsMissingModelAndLookupWithoutTouchingHost)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* actor = Geom<WheelActorProbe>("wheel target");
    ASSERT_NE(lock, nullptr);
    lock->m_pActor = actor;
    actor->m_Model = nullptr;
    lock->FrameUpdate();
    Animation::Model model;
    model.m_BoneIdToIndexLookup = nullptr;
    actor->m_Model = &model;
    lock->FrameUpdate();
    EXPECT_EQ(actor->StairQueries, 0u);
    EXPECT_EQ(actor->Transforms, 0u);
    actor->m_Model = nullptr;
}

TEST_F(ScopeZoneWheelTest, WheelFrameUpdateMapsBoneAndTransformsHostAndBoidTracker)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* target = Geom<WheelActorProbe>("wheel target");
    auto* host = Geom<WheelActorProbe>("wheel passenger");
    ASSERT_NE(lock, nullptr);
    WheelDrawProbe draw;
    WheelRenderProbe render;
    render.Draw = &draw;
    Animation::Model model;
    uint8_t lookup[] = {0, 2};
    model.m_BoneIdToIndexLookup = lookup;
    model.m_Valid = true;
    target->m_Model = &model;
    target->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(3);
    target->m_ActorState = ZActor::ACTORSTATE_UNCONSCIOUS;
    auto* parent = Geom<WheelParentProbe>("wheel target parent");
    parent->BaseGeom()->m_mMat.Reset();
    parent->BaseGeom()->m_vPos = ZVector3(0.0f);
    target->BaseGeom()->m_pParent = parent->BaseGeom();
    target->BaseGeom()->m_mMat.Reset();
    target->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
    draw.Owner = target->BaseGeom();
    draw.Bones[2]._Mat.Reset();
    draw.Bones[2]._Pos = ZVector3(1, 2, 3);
    ZHumanBoid boid(1, nullptr, nullptr, host);
    host->m_pkBoid = &boid;
    boid.m_kPosition = ZVector3(-7, -8, -9);
    lock->m_pActor = target;
    lock->m_iBoneId = 1;
    lock->m_pBaseGeom = host;
    lock->FrameUpdate();
    EXPECT_EQ(draw.Queries, 1u);
    EXPECT_EQ(host->Transforms, 1u);
    EXPECT_EQ(host->Position, ZVector3(11, 22, 33));
    EXPECT_EQ(boid.m_Tracker, host->Position);
    EXPECT_EQ(boid.m_kPosition, ZVector3(-7, -8, -9));
    EXPECT_EQ(target->StairQueries, 1u);
    for (unsigned i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(host->Matrix.data[i], draw.Bones[2]._Mat.data[i]);
    target->m_Model = nullptr;
    host->m_pkBoid = nullptr;
    lock->m_pBaseGeom = nullptr;
}

TEST_F(ScopeZoneWheelTest, WheelOrientationProjectsForwardOntoGroundAndPreservesPosition)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* target = Geom<WheelActorProbe>("wheel target");
    auto* parent = Geom<WheelParentProbe>("wheel parent");
    ASSERT_NE(lock, nullptr);
    auto& game = GroundGame().Data;
    auto* level = Event<Hitman::ZHM3LevelControl>("LevelControlHideout");
    ASSERT_NE(level, nullptr);
    game.m_LevelControl = level;
    level->m_vN = ZVector3(0, 0.8f, 0.6f);
    parent->BaseGeom()->m_mMat.Reset();
    parent->BaseGeom()->m_vPos = ZVector3(17, 19, 23);
    target->BaseGeom()->SetParent(parent->BaseGeom());
    lock->m_pActor = target;
    lock->SetWheelChairOrientation();
    EXPECT_EQ(parent->Transforms, 1u);
    EXPECT_EQ(parent->Position, ZVector3(17, 19, 23));
    EXPECT_FLOAT_EQ(parent->Matrix.data[3], 0);
    EXPECT_FLOAT_EQ(parent->Matrix.data[4], 0.8f);
    EXPECT_FLOAT_EQ(parent->Matrix.data[5], 0.6f);
    EXPECT_NEAR(vdot(parent->Matrix.data, &parent->Matrix.data[3]), 0.0f, 1e-6f);
    EXPECT_NEAR(vdot(&parent->Matrix.data[6], &parent->Matrix.data[3]), 0.0f, 1e-6f);
    EXPECT_NEAR(vdot(parent->Matrix.data, parent->Matrix.data), 1.0f, 1e-6f);
    EXPECT_NEAR(vdot(&parent->Matrix.data[6], &parent->Matrix.data[6]), 1.0f, 1e-6f);
    level->m_vN = ZVector3(0, 2, 0);
    lock->SetWheelChairOrientation();
    EXPECT_FLOAT_EQ(parent->Matrix.data[4], 2.0f);
    EXPECT_FLOAT_EQ(vdot(parent->Matrix.data, parent->Matrix.data), 1.0f);
    EXPECT_FLOAT_EQ(vdot(&parent->Matrix.data[6], &parent->Matrix.data[6]), 1.0f);
    level->m_vN = ZVector3(0, 0, 0);
    lock->SetWheelChairOrientation();
    for (float component : parent->Matrix.data) EXPECT_FLOAT_EQ(component, 0.0f);
    EXPECT_EQ(parent->Position, ZVector3(17, 19, 23));
    target->BaseGeom()->SetParent(nullptr);
}

TEST_F(ScopeZoneWheelTest, WheelFrameUpdateOrientsAwakeTargetOnlyAfterLookupValidation)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* target = Geom<WheelActorProbe>("wheel target");
    auto* host = Geom<WheelActorProbe>("wheel passenger");
    auto* parent = Geom<WheelParentProbe>("wheel parent");
    ASSERT_NE(lock, nullptr);
    GroundGame();
    auto* level = Event<Hitman::ZHM3LevelControl>("LevelControlHideout");
    ASSERT_NE(level, nullptr);
    level->m_vN = ZVector3(0, 1, 0);
    WheelDrawProbe draw;
    WheelRenderProbe render;
    render.Draw = &draw;
    draw.Owner = target->BaseGeom();
    draw.Bones[0]._Mat.Reset();
    draw.Bones[0]._Pos = ZVector3(3, 4, 5);
    Animation::Model model;
    model.m_Valid = true;
    model.m_BoneIdToIndexLookup = nullptr;
    target->m_Model = &model;
    target->m_ActorState = ZActor::ACTORSTATE_AWAKE;
    target->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(1);
    target->BaseGeom()->SetParent(parent->BaseGeom());
    lock->m_pActor = target;
    lock->m_iBoneId = 0;
    lock->m_pBaseGeom = host;
    lock->FrameUpdate();
    EXPECT_EQ(parent->Transforms, 0u);
    uint8_t lookup[] = {0};
    model.m_BoneIdToIndexLookup = lookup;
    lock->FrameUpdate();
    EXPECT_EQ(parent->Transforms, 1u);
    EXPECT_EQ(host->Transforms, 1u);
    EXPECT_EQ(host->m_pkBoid->m_Tracker, host->Position);
    target->m_ActorState = ZActor::ACTORSTATE_UNCONSCIOUS;
    lock->FrameUpdate();
    EXPECT_EQ(parent->Transforms, 1u);
    EXPECT_EQ(host->Transforms, 2u);
    target->BaseGeom()->SetParent(nullptr);
    target->m_Model = nullptr;
    lock->m_pBaseGeom = nullptr;
}
