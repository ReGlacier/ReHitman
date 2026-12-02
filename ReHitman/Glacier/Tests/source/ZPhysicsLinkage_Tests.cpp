#include <Glacier/EventBase/ZPhysicsLinkage.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZEngineGeomControl.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZPhysicsLinkage) == 0x74);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZPhysicsLinkage>);
    static_assert(std::is_same_v<decltype(ZPhysicsLinkage::m_verify), uint32_t>);
    static_assert(std::is_same_v<decltype(ZPhysicsLinkage::m_sName), ZRTString>);
    static_assert(sizeof(ZRTString) == 4);

    struct LinkageBytesOut final : IOutputStream
    {
        std::vector<char> Bytes;
        uint32_t Write(const void* address, uint32_t size) override
        {
            const auto* bytes = static_cast<const char*>(address);
            Bytes.insert(Bytes.end(), bytes, bytes + size);
            return size;
        }
    };

    struct LinkageBytesIn final : ZInputStreamBase
    {
        explicit LinkageBytesIn(const std::vector<char>& bytes) : Bytes(bytes)
        {
            m_ChangeEndianness = false;
        }
        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const auto count = std::min(size, static_cast<uint32_t>(Bytes.size() - Offset));
            if (count) std::memcpy(address, Bytes.data() + Offset, count);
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
        const std::vector<char>& Bytes;
        size_t Offset = 0;
    };

    template <typename T> void Append(std::vector<char>& bytes, T value)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(value));
    }

    std::vector<char> PackedHeader(ISerializerStream::EType type, ISerializerStream::EContent content)
    {
        static constexpr char signature[] = "IOPacked v0.1";
        std::vector<char> bytes(signature, signature + sizeof(signature));
        Append<uint8_t>(bytes, 0);
        Append<uint32_t>(bytes, type);
        Append<uint32_t>(bytes, content);
        return bytes;
    }

    // Independent level body: exactly two strings, no matrix/position, object wrapper or geometry enum.
    // In dictionary mode null property names are Joker matches, including named wire fields.
    std::vector<char> LevelWire(const char* targetName, bool dictionary, bool named, bool empty,
        const char* linkageName = "spine_link")
    {
        auto bytes = PackedHeader(dictionary ? ISerializerStream::TYPE_LevelFileDebug
                                             : ISerializerStream::TYPE_LevelFile,
            ISerializerStream::CONTENT_LevelFile);
        if (dictionary)
        {
            Append<uint32_t>(bytes, 2); // A real packed trie containing "x" -> token 0.
            Append<char>(bytes, '\0');
            Append<char>(bytes, 'x');
            for (uint32_t value : {1u, 2u, 2u, 2u}) Append(bytes, value); // From[], To[].
            Append<int32_t>(bytes, -1);
            Append<int32_t>(bytes, 0);
        }
        const char* words[]{"", targetName, linkageName};
        uint32_t length = 0;
        for (const char* word : words) length += static_cast<uint32_t>(std::strlen(word) + 1);
        Append<uint32_t>(bytes, 2); // Largest string-table token.
        Append(bytes, length);
        for (const char* word : words)
            bytes.insert(bytes.end(), word, word + std::strlen(word) + 1);
        Append<uint32_t>(bytes, 0); // No serializer object wrappers.
        for (uint32_t token : {empty ? 0u : 1u, empty ? 0u : 2u})
        {
            Append<uint8_t>(bytes, dictionary ? ZPackedStream::TAG_NamedString : ZPackedStream::TAG_String);
            if (dictionary) Append<int32_t>(bytes, named ? 0 : static_cast<int32_t>(ZToken::Joker));
            Append(bytes, token);
        }
        return bytes;
    }

    void AppendFloatArray(std::vector<char>& bytes, const float* values, uint32_t count)
    {
        Append<uint8_t>(bytes, ZPackedStream::TAG_Array);
        Append(bytes, count);
        for (uint32_t i = 0; i < count; ++i)
        {
            Append<uint8_t>(bytes, ZPackedStream::TAG_Float32);
            Append(bytes, values[i]);
        }
        Append<uint8_t>(bytes, ZPackedStream::TAG_EndArray);
    }

    void ExpectFloats(const float* actual, const float* expected, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_FLOAT_EQ(actual[i], expected[i]);
        }
    }

    unsigned InitCalls = 0;
    unsigned PostLoadCalls = 0;
    class LinkageLoadObserver final : public ZPhysicsLinkage
    {
    public:
        void Init() override { ++InitCalls; ZPhysicsLinkage::Init(); }
        bool PostLoad(ISerializerStream& stream) override
        {
            ++PostLoadCalls;
            return ZPhysicsLinkage::PostLoad(stream);
        }
    };
    static_assert(sizeof(LinkageLoadObserver) == sizeof(ZPhysicsLinkage));

    class PhysicsLinkageTest : public Tests::EngineFixture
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
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            PreviousChangeDetection = ZEngineGeomControl::GetInstance().GetChangeDetection();
            PreviousClass = RTP::GetSerializationClassContext();
            PreviousProperty = RTP::GetSerializationPropertyContext();
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZEngineGeomControl::GetInstance().SetChangeDetection(false);
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            // ZRTString owns references through the real process-wide, lazily initialized manager.
            ASSERT_NE(ZStringMemoryManager::Instance(), nullptr);
            ASSERT_TRUE(ZStringMemoryManager::Instance()->Check());
            SysInterface().FrameTime.secs = 0;
            SysInterface().DeltaFrameTime = 0.0f;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x40000, 4096, 0x10000);
            Root = MakeGeom<ZROOM>("ROOT");
            Host = MakeGeom<ZSTDOBJ>("linkage host");
            Target = MakeGeom<ZSTDOBJ>("linkage target");
            ASSERT_NE(Root, nullptr);
            ASSERT_NE(Host, nullptr);
            ASSERT_NE(Target, nullptr);
            Link(*Root, *Host);
            Link(*Root, *Target);
            EngineData().m_pRoot = Root;
            // Names come from scene COM, but the wire REF must still use engine geometry-name lookup.
            EngineData().GetSceneCom()->SetVal("sLinkageTarget", Target->BaseGeom()->Name(), CCOM_TYPE_STRING);
            EngineData().GetSceneCom()->SetVal("rLinkageTarget", Target->GetRef(), CCOM_TYPE_GEOMREF);
        }

        void TearDown() override
        {
            for (auto* event : Events) event->Delete();
            EngineData().m_pRoot = nullptr;
            for (auto* geom : Geoms)
            {
                if (auto* group = geom_cast<ZGROUP>(geom))
                {
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
                geom->BaseGeom()->SetParent(nullptr);
                geom->BaseGeom()->SetPrev(nullptr);
                geom->BaseGeom()->SetNext(nullptr);
            }
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it) (*it)->Delete();
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
            ZEngineGeomControl::GetInstance().SetChangeDetection(PreviousChangeDetection);
            RTP::ZPropertyInfo context{};
            context.Name = PreviousClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousProperty);
        }

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, T::m_TypeId, nullptr);
            if (!base) return nullptr;
            auto* geom = static_cast<T*>(base->GetGeom());
            if (!geom) return nullptr;
            Geoms.push_back(geom);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            if (auto* group = geom_cast<ZGROUP>(geom))
            {
                group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                group->m_NrAttachGeom = 0;
            }
            return geom;
        }
        static void Link(ZGROUP& parent, ZGEOM& child)
        {
            auto* base = child.BaseGeom();
            base->SetParent(parent.BaseGeom());
            base->SetPrev(parent.m_pGroupLast);
            base->SetNext(nullptr);
            if (parent.m_pGroupLast) parent.m_pGroupLast->SetNext(base);
            else parent.m_pGroupFirst = base;
            parent.m_pGroupLast = base;
            ++parent.m_NrAttachGeom;
        }
        ZPhysicsLinkage* Event(const char* alias = "PhysicsLinkage")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event) Events.push_back(event);
            return dynamic_cast<ZPhysicsLinkage*>(event);
        }
        void DeleteEvent(ZPhysicsLinkage* event)
        {
            Events.erase(std::remove(Events.begin(), Events.end(), event), Events.end());
            event->Delete();
        }
        static void SeedRuntime(ZPhysicsLinkage& event)
        {
            event.m_nBoneLink = 0x10203040;
            event.m_Status = ZPhysicsLinkage::eVALID | ZPhysicsLinkage::eCONNECTED | ZPhysicsLinkage::eUPDATE;
            event.ZEventBase::m_Status = ZEventBase::STATUS_New;
            event.m_pRB = ZUniMemory::New<ZPhysicsLinkage::SRB>();
            for (int i = 0; i < 2; ++i)
            {
                event.m_pRB->m_LastMat[i].Reset();
                event.m_pRB->m_LastPos[i] = {10.0f + i, 20.0f + i, 30.0f + i};
            }
        }
        ZROOM* Root = nullptr;
        ZSTDOBJ* Host = nullptr;
        ZSTDOBJ* Target = nullptr;

    private:
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        bool PreviousChangeDetection = false;
        ZEventBase::EStatus PreviousStatus{};
        const char* PreviousClass = nullptr;
        const char* PreviousProperty = nullptr;
    };

    TEST_F(PhysicsLinkageTest, BothFactoryAliasesAgreeWithTheirRegisteredMetadata)
    {
        for (const char* alias : {"PhysicsLinkage", "ZGEOM_PhysicsLinkage"})
        {
            SCOPED_TRACE(alias);
            const auto* info = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_PhysicsLinkage");
            EXPECT_STREQ(info->RoutName(), "PhysicsLinkage");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            // PC registrar 0x741690.
            EXPECT_EQ(info->Size(), 116u);
            EXPECT_EQ(info->RoutCases(), 48u);
            EXPECT_EQ(info->m_lPrio, 0);
            auto* event = Event(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->GetRoutClassInfo(), info);
            EXPECT_EQ(event->m_lRoutCases, 48u);
            EXPECT_EQ(event->m_lRoutCases, info->RoutCases());
            EXPECT_EQ(event->m_lEventAllocSize, 0x74u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(&event->GetProperties(), &ZPhysicsLinkage::Info);
        }
    }

    TEST_F(PhysicsLinkageTest, FourAnonymousPcPropertiesAreRelativeToSerializableBasePlusFour)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info); // Never inherit ZGEOM's bounding-box enum.
        auto* owner = reinterpret_cast<uint8_t*>(event);
        auto* serializable = reinterpret_cast<uint8_t*>(static_cast<ZSerializableBase*>(event));
        ASSERT_EQ(serializable - owner, 4);
        EXPECT_EQ(reinterpret_cast<uint8_t*>(&event->m_nBoneLink) - owner, 0x30);
        EXPECT_EQ(reinterpret_cast<uint8_t*>(&event->m_pRB) - owner, 0x64);
        EXPECT_EQ(reinterpret_cast<uint8_t*>(&event->m_Status) - owner, 0x68);
        struct Property { uintptr_t Offset; uint32_t Filter; const void* Table; const void* Field; };
        const Property expected[]{
            {0x30, 2, &RTP::VirtualTables::Data_float_9, &event->m_Rot},
            {0x54, 2, &RTP::VirtualTables::Data_float_3, &event->m_Pos},
            {0x68, 1, &RTP::VirtualTables::Data_ZGEOMREF, &event->m_verify},
            {0x6C, 1, &RTP::VirtualTables::Data_ZFILENAME, &event->m_sName},
        };
        auto* node = info.First;
        for (const auto& item : expected)
        {
            SCOPED_TRACE(item.Offset);
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, item.Filter);
            const auto* data = reinterpret_cast<const RTP::ZDataProperty<uint8_t>*>(node);
            EXPECT_EQ(static_cast<const void*>(data->m_VirtualTable), item.Table);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(data->m_Offset), item.Offset);
            EXPECT_EQ(static_cast<const void*>(serializable + item.Offset), item.Field);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(PhysicsLinkageTest, IndependentPackedLevelLoadsOnlyRefAndNameWithoutLifecycleCalls)
    {
        auto* info = ZBaseConRout::GetFactory().Find("PhysicsLinkage");
        ASSERT_NE(info, nullptr);
        const auto previousCreator = info->m_pCreator;
        info->m_pCreator = [](const ZROUTCLASSINFO& metadata) -> ZBaseConRout*
        {
            return ZBaseConRout::ZRoutCreator::Create::Do<LinkageLoadObserver>(metadata);
        };
        auto* event = Event();
        info->m_pCreator = previousCreator;
        ASSERT_NE(event, nullptr);
        ASSERT_NE(dynamic_cast<LinkageLoadObserver*>(event), nullptr);
        Host->AttachEvent(*event);
        SeedRuntime(*event);
        event->m_Rot = ZMat3x3(1, 2, 3, 4, 5, 6, 7, 8, 9);
        event->m_Pos = {-11, 22, -33};
        const auto matrix = event->m_Rot;
        const auto position = event->m_Pos;
        auto* rigid = event->m_pRB;
        const auto rigidState = *rigid;
        const auto ref = event->GetRef();
        const auto cases = event->m_lRoutCases;
        const auto control = Host->BaseGeom()->m_lControl;
        const char* targetName = EngineData().GetSceneCom()->GetVal("sLinkageTarget");
        ASSERT_NE(targetName, nullptr);
        ASSERT_EQ(EngineData().GetREFByName(targetName), Target->GetRef());
        InitCalls = PostLoadCalls = 0;
        for (bool dictionary : {false, true})
        for (bool named : {false, true})
        for (bool empty : {false, true})
        {
            SCOPED_TRACE(dictionary);
            SCOPED_TRACE(named);
            SCOPED_TRACE(empty);
            event->m_verify = Host->GetRef();
            event->m_sName = ZRTString{};
            const auto wire = LevelWire(targetName, dictionary, named, empty);
            LinkageBytesIn memory(wire);
            ZPackedInput input(&memory);
            EXPECT_EQ(input.GetToken(nullptr), ZToken::Joker);
            if (dictionary) EXPECT_EQ(input.GetToken("x"), ZToken(0));
            EXPECT_NO_THROW(event->LoadObject(input));
            EXPECT_EQ(memory.Offset, wire.size());
            EXPECT_EQ(event->m_verify, empty ? 0u : Target->GetRef());
            EXPECT_STREQ(event->m_sName.c_str(), empty ? "" : "spine_link");
            ExpectFloats(event->m_Rot.data, matrix.data, 9);
            ExpectFloats(event->m_Pos, position, 3);
            EXPECT_EQ(event->m_nBoneLink, 0x10203040u);
            EXPECT_EQ(event->m_Status, ZPhysicsLinkage::eVALID | ZPhysicsLinkage::eCONNECTED | ZPhysicsLinkage::eUPDATE);
            EXPECT_EQ(event->ZEventBase::m_Status, ZEventBase::STATUS_New);
            EXPECT_EQ(event->m_pRB, rigid);
            EXPECT_EQ(std::memcmp(rigid, &rigidState, sizeof(rigidState)), 0);
            EXPECT_EQ(event->GetRef(), ref);
            EXPECT_EQ(event->m_lRoutCases, cases);
            EXPECT_EQ(event->m_pBaseGeom, Host);
            EXPECT_EQ(Host->BaseGeom()->m_lControl, control);
            EXPECT_EQ(InitCalls, 0u);
            EXPECT_EQ(PostLoadCalls, 0u);
            input.End();
            EXPECT_EQ(InitCalls, 0u);
            EXPECT_EQ(PostLoadCalls, 0u);
        }
    }

    TEST_F(PhysicsLinkageTest, NullConstructorAndReloadedNamesOwnReferencesBeyondPackedStreamLifetime)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->m_sName.m_StringObject, nullptr);
        EXPECT_EQ(event->m_sName.c_str(), nullptr);
        const ZRTString previous("physics_linkage_test_previous_name");
        const ZRTString first("physics_linkage_test_first_loaded_name");
        const ZRTString second("physics_linkage_test_second_loaded_name");
        const auto refs = [](const ZRTString& name)
        {
            return name.m_StringObject->m_RefOrSize.GetRefCounter();
        };
        const auto previousRefs = refs(previous);
        const auto firstRefs = refs(first);
        const auto secondRefs = refs(second);
        event->m_sName = previous;
        EXPECT_EQ(refs(previous), previousRefs + 1);
        const char* targetName = EngineData().GetSceneCom()->GetVal("sLinkageTarget");
        ASSERT_NE(targetName, nullptr);
        const auto load = [&](const ZRTString& name)
        {
            const auto wire = LevelWire(targetName, false, false, false, name.c_str());
            LinkageBytesIn memory(wire);
            ZPackedInput input(&memory);
            EXPECT_NO_THROW(event->LoadObject(input));
            EXPECT_EQ(memory.Offset, wire.size());
            input.End();
        };
        load(first); // The input, its string table and the backing wire are all destroyed on return.
        EXPECT_STREQ(event->m_sName.c_str(), first.c_str());
        EXPECT_EQ(event->m_sName.m_StringObject, first.m_StringObject);
        EXPECT_EQ(refs(previous), previousRefs);
        EXPECT_EQ(refs(first), firstRefs + 1);
        load(first);
        EXPECT_STREQ(event->m_sName.c_str(), first.c_str());
        EXPECT_EQ(refs(first), firstRefs + 1); // Reloading the same interned name must not leak a reference.
        load(second);
        EXPECT_STREQ(event->m_sName.c_str(), second.c_str());
        EXPECT_EQ(event->m_sName.m_StringObject, second.m_StringObject);
        EXPECT_EQ(refs(first), firstRefs);
        EXPECT_EQ(refs(second), secondRefs + 1);
        DeleteEvent(event);
        // Observer handles keep the objects alive while we check the event destructor released its reference.
        EXPECT_STREQ(first.c_str(), "physics_linkage_test_first_loaded_name");
        EXPECT_STREQ(second.c_str(), "physics_linkage_test_second_loaded_name");
        EXPECT_EQ(refs(previous), previousRefs);
        EXPECT_EQ(refs(first), firstRefs);
        EXPECT_EQ(refs(second), secondRefs);
        EXPECT_TRUE(ZStringMemoryManager::Instance()->Check());
    }

    TEST_F(PhysicsLinkageTest, OwnSavedGameRoundTripContainsExactlyNineMatrixAndThreePositionFloats)
    {
        auto* source = Event();
        auto* target = Event("ZGEOM_PhysicsLinkage");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        ASSERT_NE(ZPhysicsLinkage::Info.First, nullptr);
        for (int i = 0; i < 9; ++i) source->m_Rot.data[i] = (i + 1) * -1.25f;
        source->m_Pos = {10.5f, -20.25f, 30.75f};
        source->m_verify = Target->GetRef();
        source->m_sName = ZRTString("must not be serialized");
        SeedRuntime(*target);
        target->m_verify = Host->GetRef();
        auto* rigid = target->m_pRB;
        const auto rigidState = *rigid;
        const auto ref = target->GetRef();
        const auto cases = target->m_lRoutCases;
        // Isolate own properties: the full ZEventBase saved-game chain legitimately writes more.
        RTP::ZPropertyInfo own{ZPhysicsLinkage::Info.First, nullptr, nullptr};
        for (const char* name : {static_cast<const char*>(nullptr), "local runtime name"})
        {
            const ZRTString runtimeName(name);
            target->m_sName = runtimeName;
            auto* nameObject = runtimeName.m_StringObject;
            const auto nameRefs = nameObject ? nameObject->m_RefOrSize.GetRefCounter() : 0u;
            target->m_Rot.Reset();
            target->m_Pos = {101, 102, 103};
            LinkageBytesOut bytes;
            {
                ZPackedOutput output(bytes, nullptr, ISerializerStream::TYPE_Tags,
                    ISerializerStream::CONTENT_SavedGame, false);
                RTP::SaveSerializable(source, &own, output);
                output.End();
            }
            auto expected = PackedHeader(ISerializerStream::TYPE_Tags, ISerializerStream::CONTENT_SavedGame);
            Append<uint32_t>(expected, 0);
            AppendFloatArray(expected, source->m_Rot.data, 9);
            AppendFloatArray(expected, source->m_Pos, 3);
            Append<uint8_t>(expected, ZPackedStream::TAG_EndOfStream);
            EXPECT_EQ(bytes.Bytes, expected); // No ref/name/status/bone index/pRB or extra matrix nesting.
            LinkageBytesIn memory(bytes.Bytes);
            ZPackedInput input(&memory);
            EXPECT_NO_THROW(RTP::LoadSerializable(target, &own, input));
            EXPECT_TRUE(static_cast<bool>(input.CheckTag(ZPackedStream::TAG_EndOfStream)));
            input.End();
            EXPECT_EQ(memory.Offset, bytes.Bytes.size());
            ExpectFloats(target->m_Rot.data, source->m_Rot.data, 9);
            ExpectFloats(target->m_Pos, source->m_Pos, 3);
            EXPECT_EQ(target->m_verify, Host->GetRef());
            EXPECT_STREQ(target->m_sName.c_str(), name);
            EXPECT_EQ(target->m_sName.m_StringObject, nameObject);
            if (nameObject) EXPECT_EQ(nameObject->m_RefOrSize.GetRefCounter(), nameRefs);
            EXPECT_EQ(target->m_nBoneLink, 0x10203040u);
            EXPECT_EQ(target->m_Status, ZPhysicsLinkage::eVALID | ZPhysicsLinkage::eCONNECTED | ZPhysicsLinkage::eUPDATE);
            EXPECT_EQ(target->ZEventBase::m_Status, ZEventBase::STATUS_New);
            EXPECT_EQ(target->m_pRB, rigid);
            EXPECT_EQ(std::memcmp(rigid, &rigidState, sizeof(rigidState)), 0);
            EXPECT_EQ(target->GetRef(), ref);
            EXPECT_EQ(target->m_lRoutCases, cases);
        }
    }
}
