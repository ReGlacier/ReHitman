#include <Glacier/EventBase/ZRelayMessage.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZRelayMessage) == 0x3C);
    static_assert(std::is_convertible_v<ZRelayMessage*, CBaseEvent<ZGEOM>*>);
    static_assert(std::is_same_v<decltype(ZRelayMessage::m_MessageID), ZMSGID>);
    static_assert(std::is_same_v<decltype(ZRelayMessage::m_Message), ZMSGID>);
    static_assert(std::is_same_v<decltype(ZRelayMessage::m_rObject), ZREF>);
    static_assert(std::is_same_v<decltype(ZRelayMessage::m_bRecursive), bool>);
    static_assert(offsetof(ZRelayMessage, m_MessageID) == 0x30);
    static_assert(offsetof(ZRelayMessage, m_Message) == 0x32);
    static_assert(offsetof(ZRelayMessage, m_rObject) == 0x34);
    static_assert(offsetof(ZRelayMessage, m_bRecursive) == 0x38);

    template <typename T>
    class RelayGeomProbe final : public T
    {
    public:
        using T::T;

        void SendCommand(ZREF target, ZMSGID message, void* data) override
        {
            ++DirectCalls;
            TargetRef = target;
            Message = message;
            Data = data;
        }

        void SendCommandRecursive(ZMSGID message, void* data, ZGEOM* caller) override
        {
            ++RecursiveCalls;
            Message = message;
            Data = data;
            Caller = caller;
        }

        void SendCommand(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected self-send overload"; }
        void SendCommand(ZGEOM*, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected pointer-send overload"; }
        void SendCommandRecursive(ZREF, ZMSGID, void*) override
        {
            ADD_FAILURE() << "Unexpected recursive reference-send overload";
        }

        uint32_t GetObjectId() const override
        {
            ++TypeQueries;
            // A type query can change the reference's resolution. The recursive
            // call must still use the target already resolved by Command.
            if (ReplacementOnTypeQuery)
                this->m_baseGeom->m_pExtraGeom = ReplacementOnTypeQuery;
            return T::GetObjectId();
        }

        int DirectCalls = 0;
        int RecursiveCalls = 0;
        ZREF TargetRef = 0;
        ZMSGID Message = 0;
        void* Data = nullptr;
        ZGEOM* Caller = nullptr;
        mutable int TypeQueries = 0;
        ZGEOM* ReplacementOnTypeQuery = nullptr;
    };

    using RelayObject = RelayGeomProbe<ZSTDOBJ>;
    using RelayGroup = RelayGeomProbe<ZGROUP>;

    class RelayMessageTest : public Tests::EngineFixture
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
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;

            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            Owner = MakeGeom<RelayObject>("relay owner");
            Target = MakeGeom<RelayObject>("relay object");
            Group = MakeGeom<RelayGroup>("relay group");
            Group->m_pGroupFirst = nullptr;
            Group->m_pGroupLast = nullptr;
            Group->m_LightList = 0;
            Group->m_NrAttachGeom = 0;
            ASSERT_FALSE(Target->IsDerivedFrom<ZGROUP>());
            ASSERT_TRUE(Group->IsDerivedFrom<ZGROUP>());
            Target->TypeQueries = 0;
            Group->TypeQueries = 0;
        }

        void TearDown() override
        {
            for (auto* event : Events)
                event->Delete();
            while (!Geoms.empty())
                DestroyLastGeom();
            EngineFixture::TearDown();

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
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }

        void DestroyLastGeom()
        {
            auto* geom = Geoms.back();
            Geoms.pop_back();
            auto* base = geom->BaseGeom();
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(geom);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }

        ZRelayMessage* CreateFromFactory(const char* alias = "RelayMessage")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event)
                return nullptr;
            Events.push_back(event);
            return dynamic_cast<ZRelayMessage*>(event);
        }

        ZRelayMessage* CreateRelay(bool attach = true)
        {
            auto* event = CreateFromFactory();
            if (event)
            {
                event->m_MessageID = 0;
                event->m_Message = 0;
                event->m_rObject = Target->GetRef();
                event->m_bRecursive = false;
                if (attach)
                    Owner->AttachEvent(*event);
            }
            return event;
        }

        template <typename T>
        static RTP::cNode* ExpectProperty(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, ZRelayMessage* event,
            const void* member, std::ptrdiff_t completeOffset)
        {
            if (!node)
            {
                ADD_FAILURE() << "Missing property at complete-object offset " << completeOffset;
                return nullptr;
            }
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
            EXPECT_EQ(property->m_Node.m_Name, nullptr);
            EXPECT_EQ(property->m_Node.m_Filter, 1u);
            EXPECT_EQ(property->m_VirtualTable, table);
            const auto* serializable = reinterpret_cast<const unsigned char*>(
                static_cast<const ZSerializableBase*>(event));
            const auto* address = serializable + reinterpret_cast<uintptr_t>(property->m_Offset);
            EXPECT_EQ(static_cast<const void*>(address), member);
            EXPECT_EQ(address - reinterpret_cast<const unsigned char*>(event), completeOffset);
            return property->m_Node.m_Next;
        }

        RelayObject* Owner = nullptr;
        RelayObject* Target = nullptr;
        RelayGroup* Group = nullptr;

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
    };

    TEST_F(RelayMessageTest, BothFactoryAliasesExposePcMetadata)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_RelayMessage");
        const auto* shortName = factory.Find("RelayMessage");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);

        for (const char* alias : {"ZGEOM_RelayMessage", "RelayMessage"})
        {
            SCOPED_TRACE(alias);
            auto* event = CreateFromFactory(alias);
            ASSERT_NE(event, nullptr);
            ZEventBase* base = event;
            EXPECT_STREQ(base->EventName(), "RelayMessage");
            EXPECT_EQ(&base->GetProperties(), &ZRelayMessage::Info);
            EXPECT_EQ(base->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(base->m_lRoutCases, 32u);
            EXPECT_EQ(base->m_lEventAllocSize, 60u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(base->GetRef()), base);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_RelayMessage");
            EXPECT_STREQ(info->RoutName(), "RelayMessage");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 60u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 32u);
        }
    }

    TEST_F(RelayMessageTest, FactoryConstructionPreservesPropertyOwnedBytes)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        // Allocation bookkeeping lives outside this currently empty arena.
        // Inspect representations, not the poisoned bool's invalid value.
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        for (const char* alias : {"ZGEOM_RelayMessage", "RelayMessage"})
        {
            SCOPED_TRACE(alias);
            auto* event = CreateFromFactory(alias);
            ASSERT_NE(event, nullptr);
            const auto* bytes = reinterpret_cast<const unsigned char*>(event);
            for (size_t offset = 0x30; offset < 0x3C; ++offset)
            {
                SCOPED_TRACE(offset);
                EXPECT_EQ(bytes[offset], 0xA5u);
            }
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(event->m_pScheduleEvent, nullptr);
            EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
            EXPECT_FLOAT_EQ(event->m_TimerInterval, 0.1f);
            EXPECT_EQ(event->m_lRoutCases, 32u);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
        }
    }

    TEST_F(RelayMessageTest, PropertiesHaveExactAnonymousPcOrderTypesAndCompleteOffsets)
    {
        auto* event = CreateRelay();
        ASSERT_NE(event, nullptr);
        const auto& info = static_cast<ZEventBase*>(event)->GetProperties();
        EXPECT_EQ(&info, &ZRelayMessage::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = ExpectProperty(info.First, &RTP::VirtualTables::Data_ZMsg,
            event, &event->m_MessageID, 0x30);
        node = ExpectProperty(node, &RTP::VirtualTables::Data_ZMsg,
            event, &event->m_Message, 0x32);
        node = ExpectProperty(node, &RTP::VirtualTables::Data_ZGEOMREF,
            event, &event->m_rObject, 0x34);
        node = ExpectProperty(node, &RTP::VirtualTables::Data_bool,
            event, &event->m_bRecursive, 0x38);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(RelayMessageTest, CopyDataCopiesOnlyMessagesAndObjectLeavingRecursiveAndBaseUntouched)
    {
        auto* source = CreateRelay(false);
        auto* destination = CreateRelay();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(destination, nullptr);
        source->m_MessageID = 0xF123;
        source->m_Message = 0x8123;
        source->m_rObject = Group->GetRef();
        source->m_TimerInterval = 7.0f;
        destination->m_TimerInterval = 3.0f;
        const auto destinationRef = destination->GetRef();
        const auto* destinationInfo = destination->GetRoutClassInfo();
        auto* bytes = reinterpret_cast<unsigned char*>(destination);
        std::memset(bytes + 0x39, 0x5A, 3);

        for (bool recursive : {false, true})
        {
            SCOPED_TRACE(recursive);
            source->m_bRecursive = recursive;
            destination->m_bRecursive = !recursive;
            destination->m_MessageID = 1;
            destination->m_Message = 2;
            destination->m_rObject = Target->GetRef();
            static_cast<ZEventBase*>(destination)->CopyData(source);
            EXPECT_EQ(destination->m_MessageID, 0xF123);
            EXPECT_EQ(destination->m_Message, 0x8123);
            EXPECT_EQ(destination->m_rObject, Group->GetRef());
            EXPECT_EQ(destination->m_bRecursive, !recursive);
            EXPECT_EQ(source->m_bRecursive, recursive);
            EXPECT_EQ(destination->GetRef(), destinationRef);
            EXPECT_EQ(destination->GetRoutClassInfo(), destinationInfo);
            EXPECT_EQ(destination->m_pBaseGeom, Owner);
            EXPECT_FLOAT_EQ(destination->m_TimerInterval, 3.0f);
            for (size_t offset = 0x39; offset < 0x3C; ++offset)
                EXPECT_EQ(bytes[offset], 0x5Au);
        }
    }

    TEST_F(RelayMessageTest, CommandMatrixMatchesRemapsPassesThroughAndIgnoresIncludingZero)
    {
        auto* event = CreateRelay();
        ASSERT_NE(event, nullptr);
        struct Case
        {
            ZMSGID Filter;
            ZMSGID Replacement;
            ZMSGID Input;
            bool Forward;
            ZMSGID Output;
        };
        const Case cases[] = {
            {0x8123, 0xF456, 0x8123, true, 0xF456},
            {0x8123, 0xF456, 0x0123, false, 0},
            {0x8123, 0xF456, 0, false, 0},
            {0x8123, 0, 0x8123, true, 0},
            {0x8123, 0, 0, false, 0},
            {0, 0xF456, 0, true, 0xF456},
            {0, 0xF456, 0x8123, false, 0},
            {0, 0, 0, true, 0},
            {0, 0, 0x8123, true, 0x8123},
            {0, 0, 0xFFFF, true, 0xFFFF},
            {0xFFFF, 0x8000, 0xFFFF, true, 0x8000},
            {0xFFFF, 0x8000, 0x7FFF, false, 0},
        };
        int payload = 37;
        for (bool recursive : {false, true})
        {
            for (const auto& entry : cases)
            {
                SCOPED_TRACE(recursive);
                SCOPED_TRACE(entry.Filter);
                SCOPED_TRACE(entry.Replacement);
                SCOPED_TRACE(entry.Input);
                event->m_MessageID = entry.Filter;
                event->m_Message = entry.Replacement;
                event->m_bRecursive = recursive;
                const int before = Owner->DirectCalls;
                EXPECT_EQ(static_cast<ZEventBase*>(event)->Command(entry.Input, &payload), 0);
                EXPECT_EQ(Owner->DirectCalls, before + (entry.Forward ? 1 : 0));
                if (entry.Forward)
                {
                    EXPECT_EQ(Owner->TargetRef, Target->GetRef());
                    EXPECT_EQ(Owner->Message, entry.Output);
                    EXPECT_EQ(Owner->Data, &payload);
                }
                EXPECT_EQ(Target->DirectCalls, 0);
                EXPECT_EQ(Target->RecursiveCalls, 0);
                EXPECT_EQ(Owner->RecursiveCalls, 0);
            }
        }
    }

    TEST_F(RelayMessageTest, MissingTargetsStillUseOwnerReferenceSendIncludingNullPayload)
    {
        auto* event = CreateRelay();
        ASSERT_NE(event, nullptr);
        auto* temporary = MakeGeom<RelayObject>("expired relay target");
        const ZREF expired = temporary->GetRef();
        ASSERT_NE(expired, 0u);
        DestroyLastGeom();
        ASSERT_EQ(ZGEOM::RefToPtr(expired), nullptr);
        event->m_MessageID = 0x8123;
        event->m_Message = 0xF456;
        int payload = 42;
        for (ZREF target : {ZREF{0}, expired})
        {
            for (bool recursive : {false, true})
            {
                for (void* data : {static_cast<void*>(&payload), static_cast<void*>(nullptr)})
                {
                    SCOPED_TRACE(target);
                    SCOPED_TRACE(recursive);
                    event->m_rObject = target;
                    event->m_bRecursive = recursive;
                    const int before = Owner->DirectCalls;
                    EXPECT_EQ(event->Command(0x8123, data), 0);
                    EXPECT_EQ(Owner->DirectCalls, before + 1);
                    EXPECT_EQ(Owner->TargetRef, target);
                    EXPECT_EQ(Owner->Message, 0xF456);
                    EXPECT_EQ(Owner->Data, data);
                    EXPECT_EQ(Owner->RecursiveCalls, 0);
                }
            }
        }
    }

    TEST_F(RelayMessageTest, NonGroupTargetFallsBackToOwnerEvenWhenRecursive)
    {
        auto* event = CreateRelay();
        ASSERT_NE(event, nullptr);
        event->m_bRecursive = true;
        event->m_MessageID = 0;
        event->m_Message = 0;
        int payload = 123;
        EXPECT_EQ(event->Command(0, &payload), 0);
        EXPECT_EQ(Owner->DirectCalls, 1);
        EXPECT_EQ(Owner->TargetRef, Target->GetRef());
        EXPECT_EQ(Owner->Message, 0);
        EXPECT_EQ(Owner->Data, &payload);
        EXPECT_EQ(Target->RecursiveCalls, 0);
        EXPECT_EQ(Target->DirectCalls, 0);
    }

    TEST_F(RelayMessageTest, NonRecursiveGroupUsesOwnerReferenceSend)
    {
        auto* event = CreateRelay();
        ASSERT_NE(event, nullptr);
        event->m_rObject = Group->GetRef();
        event->m_MessageID = 0x8123;
        event->m_Message = 0xF456;
        int payload = 99;
        EXPECT_EQ(event->Command(0x8123, &payload), 0);
        EXPECT_EQ(Owner->DirectCalls, 1);
        EXPECT_EQ(Owner->TargetRef, Group->GetRef());
        EXPECT_EQ(Owner->Message, 0xF456);
        EXPECT_EQ(Owner->Data, &payload);
        EXPECT_EQ(Group->DirectCalls, 0);
        EXPECT_EQ(Group->RecursiveCalls, 0);
    }

    TEST_F(RelayMessageTest, RecursiveGroupGetsRemappedAndPassThroughPayloadWithNullCallerWithoutOwner)
    {
        auto* event = CreateRelay(false);
        ASSERT_NE(event, nullptr);
        ASSERT_EQ(event->m_pBaseGeom, nullptr);
        event->m_rObject = Group->GetRef();
        event->m_bRecursive = true;
        int payload = 81;
        for (bool passThrough : {false, true})
        {
            event->m_MessageID = passThrough ? 0 : 0x8123;
            event->m_Message = passThrough ? 0 : 0xF456;
            for (void* data : {static_cast<void*>(&payload), static_cast<void*>(nullptr)})
            {
                SCOPED_TRACE(passThrough);
                const int before = Group->RecursiveCalls;
                Group->Caller = Owner;
                EXPECT_EQ(event->Command(0x8123, data), 0);
                EXPECT_EQ(Group->RecursiveCalls, before + 1);
                EXPECT_EQ(Group->Message, passThrough ? 0x8123 : 0xF456);
                EXPECT_EQ(Group->Data, data);
                EXPECT_EQ(Group->Caller, nullptr);
                EXPECT_EQ(Group->DirectCalls, 0);
                EXPECT_EQ(Owner->DirectCalls, 0);
                EXPECT_EQ(Owner->RecursiveCalls, 0);
            }
        }
    }

    TEST_F(RelayMessageTest, RecursiveDispatchUsesResolvedTargetWithoutReferenceRevalidation)
    {
        auto* event = CreateRelay(false);
        ASSERT_NE(event, nullptr);
        event->m_rObject = Group->GetRef();
        event->m_bRecursive = true;
        Group->ReplacementOnTypeQuery = Target;
        int payload = 17;
        const int result = event->Command(0x8123, &payload);
        Group->BaseGeom()->m_pExtraGeom = Group;
        Group->ReplacementOnTypeQuery = nullptr;
        EXPECT_EQ(result, 0);
        EXPECT_EQ(Group->TypeQueries, 1);
        EXPECT_EQ(Group->RecursiveCalls, 1);
        EXPECT_EQ(Group->Message, 0x8123);
        EXPECT_EQ(Group->Data, &payload);
        EXPECT_EQ(Group->Caller, nullptr);
        EXPECT_EQ(Target->RecursiveCalls, 0);
        EXPECT_EQ(Owner->DirectCalls, 0);
    }

    TEST_F(RelayMessageTest, IgnoredCommandDoesNotRequireOwnerOrDispatchToRecursiveTarget)
    {
        auto* event = CreateRelay(false);
        ASSERT_NE(event, nullptr);
        event->m_MessageID = 0x8123;
        event->m_Message = 0xF456;
        event->m_bRecursive = true;
        for (ZREF target : {ZREF{0}, Group->GetRef()})
        {
            event->m_rObject = target;
            EXPECT_EQ(event->Command(0, nullptr), 0);
            EXPECT_EQ(event->Command(0x0123, nullptr), 0);
        }
        EXPECT_EQ(Group->TypeQueries, 0);
        EXPECT_EQ(Group->RecursiveCalls, 0);
        EXPECT_EQ(Owner->DirectCalls, 0);
        EXPECT_EQ(Owner->RecursiveCalls, 0);
    }
}
