#include <Glacier/EventBase/ZMsgForward.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZMsgForward) == 0x38);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZMsgForward>);
    static_assert(std::is_same_v<decltype(&ZMsgForward::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&ZMsgForward::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&ZMsgForward::SaveObject), decltype(&ZBaseConRout::SaveObject)>);

    class ForwardGeom final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            ++Commands;
            Message = message;
            Data = data;
            return 123;
        }
        int32_t CallEvents(int type, void* data, int16_t message, ZGEOM* caller) override
        {
            ++EventCalls;
            Caller = caller;
            return ZSTDOBJ::CallEvents(type, data, message, caller);
        }
        int Commands = 0;
        int EventCalls = 0;
        ZMSGID Message = 0;
        void* Data = nullptr;
        ZGEOM* Caller = nullptr;
    };

    class ForwardInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return true; }
    };

    // Only the wire transport is recorded: LoadObject/SaveObject use the actual RTP chain/callbacks.
    template <bool Saving>
    class ForwardStream final : public std::conditional_t<Saving, IOutputSerializerStream, ForwardInput>
    {
    public:
        explicit ForwardStream(ISerializerStream::EContent content)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~ForwardStream() override { this->End(); }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            Names.emplace_back(name ? name : "<anonymous>");
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, ISerializerStream::EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(ISerializerStream::EPropertyType type) override { Footers.push_back(type); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override
        {
            if constexpr (Saving) Strings.push_back(value);
            else
            {
                ASSERT_LT(StringCursor, Strings.size());
                value = Strings[StringCursor++];
            }
        }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override { Number(value); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t& value) override { Number(value); }
        void ExchangeData(int16_t& value) override { Number(value); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            if constexpr (Saving) Numbers.push_back(static_cast<double>(value));
            else
            {
                ASSERT_LT(NumberCursor, Numbers.size());
                value = static_cast<T>(Numbers[NumberCursor++]);
            }
        }
        std::vector<double> Numbers;
        std::vector<const char*> Strings;
        std::vector<std::string> Names;
        std::vector<ISerializerStream::EPropertyType> Types;
        std::vector<ISerializerStream::EPropertyType> Footers;
        size_t NumberCursor = 0;
        size_t StringCursor = 0;
    };

    class MsgForwardTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            PreviousSerializationClass = RTP::GetSerializationClassContext();
            PreviousSerializationProperty = RTP::GetSerializationPropertyContext();
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 16384, 4096, 8192);
            Root = MakeGeom<ZROOM>("forward root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Host = MakeGeom<ForwardGeom>("forward host");
            Target = MakeGeom<ForwardGeom>("forward target");
            // AttachGeom also registers room draw lists and dereferences WindowFirst.
            // These headless tests need the real hierarchy, not renderer registration.
            Link(Root, Host);
            Link(Root, Target);
            ASSERT_EQ(Root->FindGeom("forward host", nullptr), Host);
            ASSERT_EQ(Root->FindGeom("forward target", nullptr), Target);
        }
        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            for (auto* event : Events)
                event->Delete();
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* geom = *it;
                auto* base = geom->BaseGeom();
                if (auto* parent = base->ParentGroup())
                {
                    if (base->GetPrev()) base->GetPrev()->SetNext(base->Next());
                    else parent->m_pGroupFirst = base->Next();
                    if (base->Next()) base->Next()->SetPrev(base->GetPrev());
                    else parent->m_pGroupLast = base->GetPrev();
                    --parent->m_NrAttachGeom;
                }
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            // Engine destruction clears resolver IDs even though this fixture does not resolve them.
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
            RTP::ZPropertyInfo context{};
            context.Name = PreviousSerializationClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousSerializationProperty);
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }
        static void Link(ZGROUP* parent, ZGEOM* child)
        {
            auto* base = child->BaseGeom();
            base->SetParent(parent->BaseGeom());
            base->SetPrev(parent->m_pGroupLast);
            base->SetNext(nullptr);
            if (parent->m_pGroupLast) parent->m_pGroupLast->SetNext(base);
            else parent->m_pGroupFirst = base;
            parent->m_pGroupLast = base;
            ++parent->m_NrAttachGeom;
        }
        ZMsgForward* CreateForward(const char* name = "MsgForward")
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events.push_back(event);
            return dynamic_cast<ZMsgForward*>(event);
        }
        ZMsgForward* AttachForward()
        {
            auto* event = CreateForward();
            if (event)
            {
                Host->AttachEvent(*event);
                event->m_rTarget = Target->GetRef();
                event->ChangeStatus(ZEventBase::STATUS_Init, false);
            }
            return event;
        }
        ZROOM* Root = nullptr;
        ForwardGeom* Host = nullptr;
        ForwardGeom* Target = nullptr;

    private:
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
        const char* PreviousSerializationClass = nullptr;
        const char* PreviousSerializationProperty = nullptr;
    };

    TEST_F(MsgForwardTest, BothFactoryAliasesHaveNativeRegistrationAndZeroDefaults)
    {
        for (const char* alias : {"MsgForward", "ZGEOM_MsgForward"})
        {
            auto* event = CreateForward(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->m_rTarget, 0u);
            EXPECT_EQ(event->m_msgFilter, 0u);
            EXPECT_EQ(event->m_lEventAllocSize, 0x38u / 4);
            EXPECT_EQ(event->m_lRoutCases, 0x220u);
            EXPECT_STREQ(event->EventName(), "MsgForward");
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_MsgForward");
            EXPECT_EQ(info->m_lSize, 0x38u);
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lPrio, 0);
        }
    }

    TEST_F(MsgForwardTest, PropertiesPreserveAnonymousPcChainAndSerializableRelativeOffsets)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZMsgForward::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* target = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(info.First);
        ASSERT_NE(target, nullptr);
        EXPECT_EQ(target->m_Node.m_Name, nullptr);
        EXPECT_EQ(target->m_Node.m_Filter, 1u);
        EXPECT_EQ(target->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
        EXPECT_EQ(target->m_Offset, reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZMsgForward, m_rTarget)));
        auto* filter = reinterpret_cast<RTP::ZDataProperty<ZMsg>*>(target->m_Node.m_Next);
        ASSERT_NE(filter, nullptr);
        EXPECT_EQ(filter->m_Node.m_Name, nullptr);
        EXPECT_EQ(filter->m_Node.m_Filter, 1u);
        EXPECT_EQ(filter->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
        EXPECT_EQ(filter->m_Offset, reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZMsgForward, m_msgFilter)));
        EXPECT_EQ(filter->m_Node.m_Next, nullptr);
        auto* serializable = reinterpret_cast<unsigned char*>(static_cast<ZSerializableBase*>(event));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(target->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_rTarget));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(filter->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_msgFilter));
    }

    TEST_F(MsgForwardTest, InitDefaultsOnlyNullTargetToImmediateParentGroup)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        Host->AttachEvent(*event);
        event->m_msgFilter = 0x8001;
        event->Init();
        EXPECT_EQ(event->m_rTarget, Root->GetRef());
        EXPECT_EQ(event->m_msgFilter, 0x8001);
        event->m_rTarget = Target->GetRef();
        event->Init();
        EXPECT_EQ(event->m_rTarget, Target->GetRef());
    }

    TEST_F(MsgForwardTest, ExplicitTargetInitDoesNotRequireHostOrResolveReference)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        event->m_rTarget = 0x12345678;
        event->Init();
        EXPECT_EQ(event->m_rTarget, 0x12345678u);
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
    }

    TEST_F(MsgForwardTest, MissingParentPreservesNativeNullGetRefResult)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        Root->AttachEvent(*event);
        event->Init();
        EXPECT_EQ(event->m_rTarget, 0u);
    }

    TEST_F(MsgForwardTest, GeometryDispatchForwardsOriginalMessagePayloadAndCaller)
    {
        auto* event = AttachForward();
        ASSERT_NE(event, nullptr);
        int payload = 37;
        Host->SendCommand(static_cast<ZMSGID>(0x8123), &payload, nullptr);
        EXPECT_EQ(Host->Commands, 1);
        EXPECT_EQ(Target->Commands, 1);
        EXPECT_EQ(Target->Message, 0x8123);
        EXPECT_EQ(Target->Data, &payload);
        EXPECT_EQ(Target->EventCalls, 1);
        EXPECT_EQ(Target->Caller, Host);
    }

    TEST_F(MsgForwardTest, FilterAcceptsExactUnsignedMessageAndRejectsOthersWithoutFallback)
    {
        auto* event = AttachForward();
        ASSERT_NE(event, nullptr);
        event->m_msgFilter = 0xF123;
        EXPECT_EQ(event->DoEvent(0x20, 0x7123, nullptr), 0);
        EXPECT_EQ(Target->Commands, 0);
        EXPECT_EQ(event->DoEvent(0x20, 0xF123, nullptr), 0);
        EXPECT_EQ(Target->Commands, 1);
        EXPECT_EQ(Target->Message, 0xF123);
        EXPECT_EQ(Target->Data, nullptr);
        EXPECT_EQ(event->UnknownCommand(0xF123, nullptr), 0);
        EXPECT_EQ(Target->Commands, 1);
    }

    TEST_F(MsgForwardTest, ZeroFilterAlsoForwardsMessageZero)
    {
        auto* event = AttachForward();
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->Command(0, nullptr), 0);
        EXPECT_EQ(Target->Commands, 1);
        EXPECT_EQ(Target->Message, 0);
    }

    TEST_F(MsgForwardTest, NativeCommandStatusGateIncludesNewThroughOkAndRejectsRemovedOrHigher)
    {
        auto* event = AttachForward();
        ASSERT_NE(event, nullptr);
        for (uint8_t status = 0; status <= 8; ++status)
        {
            event->m_Status = static_cast<ZEventBase::EStatus>(status);
            const int before = Target->Commands;
            EXPECT_EQ(event->Command(11, nullptr), 0);
            EXPECT_EQ(Target->Commands, before + (status <= ZEventBase::STATUS_OK ? 1 : 0));
        }
        event->m_Status = static_cast<ZEventBase::EStatus>(0xFF);
        const int before = Target->Commands;
        EXPECT_EQ(event->Command(11, nullptr), 0);
        EXPECT_EQ(Target->Commands, before);
        event->m_Status = ZEventBase::STATUS_Init;
    }

    TEST_F(MsgForwardTest, NullTargetAndSelfTargetDoNotForward)
    {
        auto* event = AttachForward();
        ASSERT_NE(event, nullptr);
        event->m_rTarget = 0;
        EXPECT_EQ(event->Command(12, nullptr), 0);
        event->m_rTarget = Host->GetRef();
        EXPECT_EQ(event->Command(12, nullptr), 0);
        EXPECT_EQ(Host->Commands, 0);
        EXPECT_EQ(Target->Commands, 0);
    }

    TEST_F(MsgForwardTest, RemovedStatusAndNullTargetShortCircuitBeforeHostAssertion)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->Command(12, nullptr), 0);
        event->m_rTarget = Target->GetRef();
        event->m_Status = ZEventBase::STATUS_Remove;
        EXPECT_EQ(event->Command(12, nullptr), 0);
        EXPECT_EQ(Target->Commands, 0);
        event->m_Status = ZEventBase::STATUS_New;
    }

    TEST_F(MsgForwardTest, VirtualLevelLoadResolvesTargetAndRegistersMessageInNativeOrder)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        EngineData().m_pRoot = Root;
        ForwardStream<false> stream(ISerializerStream::CONTENT_LevelFile);
        stream.Strings = {"forward target", "MsgForwardTest_Filter"};
        static_cast<ZSerializable*>(event)->LoadObject(stream);
        EngineData().m_pRoot = nullptr;
        EXPECT_EQ(event->m_rTarget, Target->GetRef());
        EXPECT_EQ(event->m_msgFilter,
            EngineData().RegisterZMsg("MsgForwardTest_Filter", 0, __FILE__, __LINE__));
        EXPECT_EQ(stream.StringCursor, 2u);
        EXPECT_EQ(stream.NumberCursor, 0u);
        EXPECT_EQ(stream.Names, (std::vector<std::string>{"<anonymous>", "<anonymous>"}));
        EXPECT_EQ(stream.Types, (std::vector<ISerializerStream::EPropertyType>{
            ISerializerStream::PT_String, ISerializerStream::PT_String}));
        EXPECT_EQ(stream.Footers, stream.Types);
    }

    TEST_F(MsgForwardTest, EmptyLevelPropertiesClearBothFieldsAndInitThenDefaultsTarget)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        event->m_rTarget = Target->GetRef();
        event->m_msgFilter = 99;
        ForwardStream<false> stream(ISerializerStream::CONTENT_LevelFile);
        stream.Strings = {"", ""};
        event->LoadObject(stream);
        EXPECT_EQ(event->m_rTarget, 0u);
        EXPECT_EQ(event->m_msgFilter, 0);
        Host->AttachEvent(*event);
        event->Init();
        EXPECT_EQ(event->m_rTarget, Root->GetRef());
    }

    TEST_F(MsgForwardTest, SavedGameRoundTripUsesInheritedPropertiesButLeavesOwnFieldsAlone)
    {
        auto* source = CreateForward();
        auto* target = CreateForward("ZGEOM_MsgForward");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_rTarget = Target->GetRef();
        source->m_msgFilter = 0x8123;
        source->m_TimerInterval = 0.75f;
        source->m_fTimePassed.secs = 1234;
        source->m_lRoutCases = 0x220;
        source->m_ClassCall = 0;
        target->m_rTarget = Host->GetRef();
        target->m_msgFilter = 0xF123;
        ForwardStream<true> output(ISerializerStream::CONTENT_SavedGame);
        static_cast<ZSerializable*>(source)->SaveObject(output);
        EXPECT_EQ(output.Numbers.size(), 4u);
        EXPECT_TRUE(output.Strings.empty());
        EXPECT_EQ(output.Names, (std::vector<std::string>{
            "m_TimeInterval", "m_fTimePassed", "m_lRoutCases", "m_ClassCall"}));
        EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{
            ISerializerStream::PT_Float32, ISerializerStream::PT_Int32,
            ISerializerStream::PT_UInt32, ISerializerStream::PT_UInt8}));
        EXPECT_EQ(output.Footers, output.Types);
        ForwardStream<false> input(ISerializerStream::CONTENT_SavedGame);
        input.Numbers = output.Numbers;
        static_cast<ZSerializable*>(target)->LoadObject(input);
        EXPECT_EQ(input.NumberCursor, 4u);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, source->m_TimerInterval);
        EXPECT_EQ(target->m_fTimePassed.secs, source->m_fTimePassed.secs);
        EXPECT_EQ(target->m_lRoutCases, source->m_lRoutCases);
        EXPECT_EQ(target->m_ClassCall, source->m_ClassCall);
        EXPECT_EQ(target->m_rTarget, Host->GetRef());
        EXPECT_EQ(target->m_msgFilter, 0xF123);
    }

    TEST_F(MsgForwardTest, SimpleRepackSkipsWholePropertyChainInBothDirections)
    {
        auto* event = CreateForward();
        ASSERT_NE(event, nullptr);
        event->m_rTarget = Target->GetRef();
        event->m_msgFilter = 0x8123;
        ForwardStream<true> output(ISerializerStream::CONTENT_SimpleRepack);
        ForwardStream<false> input(ISerializerStream::CONTENT_SimpleRepack);
        event->SaveObject(output);
        event->LoadObject(input);
        EXPECT_TRUE(output.Names.empty());
        EXPECT_TRUE(input.Names.empty());
        EXPECT_EQ(event->m_rTarget, Target->GetRef());
        EXPECT_EQ(event->m_msgFilter, 0x8123);
    }
}
