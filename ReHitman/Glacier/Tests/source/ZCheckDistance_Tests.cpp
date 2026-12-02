#include <BloodMoney/Game/OnLevel/ZCheckDistance.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZCheckDistance;

    // PC contract only: CopyData 0x5C6D10, TimeUpdate 0x5C6DF0,
    // activate/deactivate resolvers 0x743B30/0x743B50.
    static_assert(sizeof(ZCheckDistance) == 0x5C);
    static_assert(std::is_convertible_v<ZCheckDistance*, CBaseEvent<ZGEOM>*>);
    static_assert(std::is_same_v<decltype(ZCheckDistance::m_Objects), REFTAB>);
    static_assert(std::is_same_v<decltype(ZCheckDistance::m_fRadius), float>);
    static_assert(std::is_same_v<decltype(ZCheckDistance::m_fHeight), float>);
    static_assert(std::is_same_v<decltype(ZCheckDistance::m_lInsideMask), uint32_t>);
    static_assert(std::is_same_v<decltype(ZCheckDistance::m_bActive), bool>);
    static_assert(offsetof(ZCheckDistance, m_Objects) == 0x30);
    static_assert(offsetof(ZCheckDistance, m_fRadius) == 0x4C);
    static_assert(offsetof(ZCheckDistance, m_fHeight) == 0x50);
    static_assert(offsetof(ZCheckDistance, m_lInsideMask) == 0x54);
    static_assert(offsetof(ZCheckDistance, m_bActive) == 0x58);
    static_assert(std::is_same_v<decltype(&ZCheckDistance::PostLoad), decltype(&ZBaseConRout::PostLoad)>);
    static_assert(std::is_same_v<decltype(&ZCheckDistance::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&ZCheckDistance::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>);

    struct DistanceNotification
    {
        ZMSGID Message;
        ZREF Reference;
        uint32_t Mask;
        bool Active;
        ZGEOM* Owner;
    };

    class DistanceGeom final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;

        void SendCommand(ZMSGID message, void* data, ZGEOM* caller) override
        {
            ASSERT_NE(Watched, nullptr);
            EXPECT_EQ(caller, nullptr);
            ASSERT_NE(data, nullptr);
            // Reject a scalar masquerading as a pointer before touching the payload.
            for (int i = 0; i < Watched->m_Objects.Count(); ++i)
            {
                EXPECT_NE(data, Watched->m_Objects.GetRefPtrNr(i));
                ASSERT_NE(reinterpret_cast<uintptr_t>(data),
                    static_cast<uintptr_t>(Watched->m_Objects[i]));
            }
            ZREF reference = 0;
            std::memcpy(&reference, data, sizeof(reference));
            Notifications.push_back({message, reference, Watched->m_lInsideMask,
                Watched->m_bActive, Watched->m_pBaseGeom});
            if (OnSend) OnSend();
        }
        void SendCommand(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected reference-send overload"; }
        void SendCommand(ZGEOM*, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected pointer-send overload"; }
        void SendCommandRecursive(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected recursive send"; }
        void SendCommandRecursive(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected recursive send"; }

        ZCheckDistance* Watched = nullptr;
        std::vector<DistanceNotification> Notifications;
        std::function<void()> OnSend;
    };

    class DistanceUpdateProbe final : public ZCheckDistance
    {
    public:
        void TimeUpdate() override
        {
            ActiveAtUpdate.push_back(m_bActive);
            if (OnUpdate) OnUpdate();
        }
        int32_t UnknownCommand(ZMSGID, ZDATA) override
        {
            ++UnknownCalls;
            return 123;
        }

        std::vector<bool> ActiveAtUpdate;
        std::function<void()> OnUpdate;
        unsigned UnknownCalls = 0;
    };

    class ZCheckDistanceTest : public Tests::EngineFixture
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
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Root = MakeGeom<ZGROUP>("distance root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Owner = MakeGeom<DistanceGeom>("distance owner");
            Target = MakeGeom<DistanceGeom>("distance target");
            Other = MakeGeom<DistanceGeom>("distance other");
            // GetLocalPoint deliberately skips parentless roots. Use placed children,
            // without AttachGeom's unrelated renderer/room registration.
            Owner->BaseGeom()->SetParent(Root->BaseGeom());
            Target->BaseGeom()->SetParent(Root->BaseGeom());
            Other->BaseGeom()->SetParent(Root->BaseGeom());
            ZMessageResolver::ResolveAll();
            Activate = EngineData().RegisterZMsg("activate", 0, __FILE__, __LINE__);
            Deactivate = EngineData().RegisterZMsg("deactivate", 0, __FILE__, __LINE__);
            ASSERT_NE(Activate, 0u);
            ASSERT_NE(Deactivate, 0u);
            ASSERT_NE(Activate, Deactivate);
        }

        void TearDown() override
        {
            // Callback probes mutate only the owner pointer, not the actual event list.
            // Restore it even when an assertion or exception interrupted the test.
            for (auto* event : AttachedEvents)
                event->m_pBaseGeom = Owner;
            for (auto* event : Events)
                event->Delete();
            while (!Geoms.empty())
                DestroyLastGeom();
            EngineFixture::TearDown();
            // Engine destruction clears every static resolver, not just this class's.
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
            base->m_vPos.Reset();
            base->m_vCen.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }

        void DestroyLastGeom()
        {
            auto* geom = Geoms.back();
            Geoms.pop_back();
            auto* base = geom->BaseGeom();
            base->SetParent(nullptr);
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(geom);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }

        ZCheckDistance* Create(const char* alias = "CheckDistance")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            return dynamic_cast<ZCheckDistance*>(event);
        }

        DistanceUpdateProbe* CreateProbe()
        {
            const auto* info = ZBaseConRout::GetFactory().Find("CheckDistance");
            if (!info) return nullptr;
            auto* event = ZBaseConRout::ZRoutCreator::Create::Do<DistanceUpdateProbe>(*info);
            if (event) Events.push_back(event);
            return event;
        }

        ZCheckDistance* Attach()
        {
            auto* event = Create();
            if (event)
            {
                Owner->AttachEvent(*event);
                AttachedEvents.push_back(event);
                Owner->Watched = event;
                Other->Watched = event;
                event->m_fRadius = 1.0f;
                event->m_fHeight = 1.0f;
                event->m_lInsideMask = 0;
                event->m_bActive = true;
            }
            return event;
        }

        template <typename T>
        static RTP::cNode* Property(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, const ZCheckDistance* event,
            const void* member, std::ptrdiff_t offset, uint32_t filter)
        {
            if (!node)
            {
                ADD_FAILURE() << "Missing property at offset " << offset;
                return nullptr;
            }
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
            EXPECT_EQ(property->m_Node.m_Name, nullptr);
            EXPECT_EQ(property->m_Node.m_Filter, filter);
            EXPECT_EQ(property->m_VirtualTable, table);
            const auto* serializable = reinterpret_cast<const unsigned char*>(
                static_cast<const ZSerializableBase*>(event));
            const auto* address = serializable + reinterpret_cast<uintptr_t>(property->m_Offset);
            EXPECT_EQ(static_cast<const void*>(address), member);
            EXPECT_EQ(address - reinterpret_cast<const unsigned char*>(event), offset);
            return property->m_Node.m_Next;
        }

        static void ExpectNotification(const DistanceNotification& notification, ZMSGID message,
            ZREF reference, uint32_t mask, bool active, ZGEOM* owner)
        {
            EXPECT_EQ(notification.Message, message);
            EXPECT_EQ(notification.Reference, reference);
            EXPECT_EQ(notification.Mask, mask);
            EXPECT_EQ(notification.Active, active);
            EXPECT_EQ(notification.Owner, owner);
        }

        ZGROUP* Root = nullptr;
        DistanceGeom* Owner = nullptr;
        DistanceGeom* Target = nullptr;
        DistanceGeom* Other = nullptr;
        ZMSGID Activate = 0;
        ZMSGID Deactivate = 0;

    private:
        std::vector<ZBaseConRout*> Events;
        std::vector<ZCheckDistance*> AttachedEvents;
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

    TEST_F(ZCheckDistanceTest, BothRealAliasesExposePcMetadata)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_CheckDistance");
        const auto* shortName = factory.Find("CheckDistance");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);
        for (const char* alias : {"ZGEOM_CheckDistance", "CheckDistance"})
        {
            SCOPED_TRACE(alias);
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            ZEventBase* base = event;
            EXPECT_STREQ(base->EventName(), "CheckDistance");
            EXPECT_EQ(base->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(base->m_lRoutCases, 40u);
            EXPECT_EQ(base->m_lEventAllocSize, 92u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(base->GetRef()), base);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_CheckDistance");
            EXPECT_STREQ(info->RoutName(), "CheckDistance");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 92u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 40u);
        }
    }

    TEST_F(ZCheckDistanceTest, PoisonedFactoryConstructionInitializesOnlyNativeFields)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        for (const char* alias : {"ZGEOM_CheckDistance", "CheckDistance"})
        {
            SCOPED_TRACE(alias);
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->m_Objects.Count(), 0);
            EXPECT_EQ(event->m_Objects.m_lRefsPrBlk, 32);
            EXPECT_EQ(event->m_Objects.EleSize, 1);
            EXPECT_EQ(event->m_Objects.TabFirstPtr, nullptr);
            EXPECT_EQ(event->m_Objects.TabBlockPtr, nullptr);
            EXPECT_FLOAT_EQ(event->m_fRadius, 1.0f);
            EXPECT_TRUE(event->m_bActive);
            EXPECT_EQ(event->m_lInsideMask, 0u);
            const auto* bytes = reinterpret_cast<const unsigned char*>(event);
            for (size_t offset : {size_t{0x50}, size_t{0x51}, size_t{0x52}, size_t{0x53},
                size_t{0x59}, size_t{0x5A}, size_t{0x5B}})
            {
                SCOPED_TRACE(offset);
                EXPECT_EQ(bytes[offset], 0xA5u);
            }
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(event->m_pScheduleEvent, nullptr);
        }
    }

    TEST_F(ZCheckDistanceTest, AnonymousPropertiesHaveExactOrderTypesFiltersAndOffsets)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = static_cast<ZEventBase*>(event)->GetProperties();
        EXPECT_EQ(&info, &ZCheckDistance::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_REFTAB,
            event, &event->m_Objects, 0x30, 1);
        node = Property(node, &RTP::VirtualTables::Data_float, event, &event->m_fRadius, 0x4C, 1);
        node = Property(node, &RTP::VirtualTables::Data_float, event, &event->m_fHeight, 0x50, 1);
        // PC describes the unsigned mask through the signed integer descriptor.
        node = Property(node, &RTP::VirtualTables::Data_int, event, &event->m_lInsideMask, 0x54, 2);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bActive, 0x58, 2);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZCheckDistanceTest, CopyDataAppendsAcrossBlocksAndLeavesBaseAndPaddingUntouched)
    {
        auto* source = Create();
        auto* destination = Attach();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(destination, nullptr);
        source->m_fRadius = 7.25f;
        source->m_fHeight = -3.5f;
        source->m_bActive = false;
        source->m_lInsideMask = 0xF1234567u;
        source->m_TimerInterval = 9.0f;
        destination->m_TimerInterval = 3.0f;
        destination->m_Objects.Add(0xDEADBEEFu);
        std::vector<uint32_t> expected{0xDEADBEEFu};
        std::vector<uint32_t> values;
        for (uint32_t i = 0; i < 35; ++i)
        {
            const uint32_t value = i % 3 == 0 ? 0u : 0x80000000u + i % 5;
            source->m_Objects.Add(value);
            values.push_back(value);
        }
        const auto reference = destination->GetRef();
        const auto* classInfo = destination->GetRoutClassInfo();
        const auto cases = destination->m_lRoutCases;
        auto* bytes = reinterpret_cast<unsigned char*>(destination);
        std::memset(bytes + 0x59, 0x5A, 3);
        for (int pass = 0; pass < 2; ++pass)
        {
            SCOPED_TRACE(pass);
            static_cast<ZEventBase*>(destination)->CopyData(source);
            expected.insert(expected.end(), values.begin(), values.end());
            ASSERT_EQ(destination->m_Objects.Count(), static_cast<int>(expected.size()));
            for (size_t i = 0; i < expected.size(); ++i)
                EXPECT_EQ(destination->m_Objects[static_cast<int>(i)], expected[i]);
            EXPECT_FLOAT_EQ(destination->m_fRadius, 7.25f);
            EXPECT_FLOAT_EQ(destination->m_fHeight, -3.5f);
            EXPECT_FALSE(destination->m_bActive);
            EXPECT_EQ(destination->m_lInsideMask, 0xF1234567u);
            EXPECT_EQ(destination->GetRef(), reference);
            EXPECT_EQ(destination->GetRoutClassInfo(), classInfo);
            EXPECT_EQ(destination->m_pBaseGeom, Owner);
            EXPECT_EQ(destination->m_lRoutCases, cases);
            EXPECT_EQ(destination->m_pScheduleEvent, nullptr);
            EXPECT_FLOAT_EQ(destination->m_TimerInterval, 3.0f);
            for (size_t offset = 0x59; offset < 0x5C; ++offset)
                EXPECT_EQ(bytes[offset], 0x5Au);
            ASSERT_EQ(source->m_Objects.Count(), 35);
            for (int i = 0; i < 35; ++i)
                EXPECT_EQ(source->m_Objects[i], values[i]);
        }
        source->m_Objects.Clear();
        source->m_bActive = true;
        source->m_lInsideMask = 0;
        destination->CopyData(source);
        EXPECT_EQ(destination->m_Objects.Count(), 71);
        EXPECT_TRUE(destination->m_bActive);
        EXPECT_EQ(destination->m_lInsideMask, 0u);
    }

    TEST_F(ZCheckDistanceTest, InactiveUpdateNeedsNoOwnerAndPreservesAllState)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        event->m_bActive = false;
        event->m_lInsideMask = 0x81234567u;
        event->m_Objects.Add(Target->GetRef());
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_NO_THROW(static_cast<ZEventBase*>(event)->TimeUpdate());
        EXPECT_EQ(event->m_lInsideMask, 0x81234567u);
        EXPECT_EQ(event->m_Objects.Count(), 1);
        EXPECT_TRUE(Owner->Notifications.empty());
    }

    TEST_F(ZCheckDistanceTest, ActiveEmptyUpdateStillRequiresOwner)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        event->m_bActive = true;
        EXPECT_THROW(event->TimeUpdate(), std::runtime_error);
        Owner->AttachEvent(*event);
        EXPECT_NO_THROW(event->TimeUpdate());
        EXPECT_EQ(event->m_lInsideMask, 0u);
        EXPECT_TRUE(Owner->Notifications.empty());
    }

    TEST_F(ZCheckDistanceTest, EnterLeaveOnlyOnEdgesWithPointerPayloadAndMaskUpdatedBeforeSend)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        const auto reference = Target->GetRef();
        event->m_Objects.Add(reference);
        event->m_lInsideMask = 0x80000000u;
        event->TimeUpdate();
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectNotification(Owner->Notifications[0], 2103, reference, 0x80000001u, true, Owner);
        Target->BaseGeom()->m_vPos = ZVector3(1.0f, 0.0f, 0.0f);
        event->TimeUpdate();
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectNotification(Owner->Notifications[1], 2104, reference, 0x80000000u, true, Owner);
        Target->BaseGeom()->m_vPos.Reset();
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 3u);
        ExpectNotification(Owner->Notifications[2], 2103, reference, 0x80000001u, true, Owner);
        EXPECT_EQ(event->m_Objects.Count(), 1);
    }

    TEST_F(ZCheckDistanceTest, StrictCylinderThresholdsUseAbsoluteHeightAndDoubleRadialMath)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        struct Case { float X, Y, Z, Radius, Height; bool Inside; };
        const Case cases[] = {
            {0, 0, 0, 1, 1, true},
            {0.5f, 0.5f, 0.5f, 1, 1, true},
            {0, 1, 0, 1, 1, false},
            {0, -1, 0, 1, 1, false},
            {0, 0.999f, 0, 1, 1, true},
            {0, -0.999f, 0, 1, 1, true},
            {1, 0, 0, 1, 1, false},
            {-1, 0, 0, 1, 1, false},
            {0, 0, 1, 1, 1, false},
            {0, 0, -1, 1, 1, false},
            {3, 0, 4, 5, 1, false},
            {3, 0, 4, 5.001f, 1, true},
            {0.8f, 0, 0.8f, 1, 1, false},
            {0, 0, 0, 0, 1, false},
            {0, 0, 0, -1, 1, false},
            {0, 0, 0, 1, 0, false},
            {0, 0, 0, 1, -1, false},
            {1.0e20f, 0, 1.0e20f, 2.0e20f, 1, true},
            {1.0e-30f, 0, 0, 5.0e-31f, 1, false},
        };
        for (const auto& entry : cases)
        {
            SCOPED_TRACE(::testing::Message() << entry.X << ',' << entry.Y << ',' << entry.Z
                << " radius=" << entry.Radius << " height=" << entry.Height);
            Target->BaseGeom()->m_vPos = ZVector3(entry.X, entry.Y, entry.Z);
            event->m_fRadius = entry.Radius;
            event->m_fHeight = entry.Height;
            for (bool previouslyInside : {false, true})
            {
                SCOPED_TRACE(previouslyInside);
                Owner->Notifications.clear();
                event->m_lInsideMask = previouslyInside ? 1u : 0u;
                event->TimeUpdate();
                EXPECT_EQ(event->m_lInsideMask, entry.Inside ? 1u : 0u);
                ASSERT_EQ(Owner->Notifications.size(), previouslyInside != entry.Inside ? 1u : 0u);
                if (!Owner->Notifications.empty())
                    ExpectNotification(Owner->Notifications[0], entry.Inside ? 2103 : 2104,
                        Target->GetRef(), entry.Inside ? 1u : 0u, true, Owner);
            }
        }
    }

    TEST_F(ZCheckDistanceTest, UnorderedNaNComparisonsAreOutsideForBothHeightAndRadius)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float infinity = std::numeric_limits<float>::infinity();
        struct Case { float X, Y, Radius, Height; bool Inside; };
        // PC 0x5C6DF0: fcomp; fnstsw; test ah,5; JP outside for both
        // height (f6c4057a4c) and radius (f6c4057a2e), including unordered.
        const Case cases[] = {
            {0, 0, nan, 1, false},
            {0, 0, 1, nan, false},
            {0, 0, nan, nan, false},
            {2, 0, 1, nan, false},
            {0, 2, nan, 1, false},
            {2, 2, infinity, infinity, true},
            {0, 0, -infinity, 1, false},
            {0, 0, 1, -infinity, false},
            {nan, 0, 1, 1, false},
        };
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        {
            SCOPED_TRACE(i);
            const auto& entry = cases[i];
            Target->BaseGeom()->m_vPos = ZVector3(entry.X, entry.Y, 0);
            event->m_fRadius = entry.Radius;
            event->m_fHeight = entry.Height;
            Owner->Notifications.clear();
            event->m_lInsideMask = entry.Inside ? 0u : 1u;
            event->TimeUpdate();
            EXPECT_EQ(event->m_lInsideMask, entry.Inside ? 1u : 0u);
            ASSERT_EQ(Owner->Notifications.size(), 1u);
            ExpectNotification(Owner->Notifications[0], entry.Inside ? 2103 : 2104,
                Target->GetRef(), entry.Inside ? 1u : 0u, true, Owner);
        }
    }

    TEST_F(ZCheckDistanceTest, UnresolvedReferencesKeepTheirBitsAndStillAdvanceTheIndex)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        auto* temporary = MakeGeom<DistanceGeom>("expired distance target");
        const auto expired = temporary->GetRef();
        DestroyLastGeom();
        ASSERT_NE(expired, 0u);
        ASSERT_EQ(ZGEOM::RefToPtr(expired), nullptr);
        event->m_Objects.Add(0);
        event->m_Objects.Add(expired);
        event->m_Objects.Add(Target->GetRef());
        event->m_lInsideMask = 3u;
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectNotification(Owner->Notifications[0], 2103, Target->GetRef(), 7u, true, Owner);
        Target->BaseGeom()->m_vPos = ZVector3(2, 0, 0);
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectNotification(Owner->Notifications[1], 2104, Target->GetRef(), 3u, true, Owner);
        EXPECT_EQ(event->m_lInsideMask, 3u);
    }

    TEST_F(ZCheckDistanceTest, MoreThan32ObjectsWrapMaskBitsAndProcessAliasesInListOrder)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Other->BaseGeom()->m_vPos = ZVector3(10, 0, 0);
        event->m_Objects.Add(Target->GetRef());
        for (int i = 1; i < 31; ++i) event->m_Objects.Add(0);
        event->m_Objects.Add(Target->GetRef());
        event->m_Objects.Add(Other->GetRef());
        event->m_Objects.Add(Target->GetRef());
        event->m_lInsideMask = 4u;
        ASSERT_EQ(event->m_Objects.Count(), 34);
        EXPECT_NO_THROW(event->TimeUpdate());
        ASSERT_EQ(Owner->Notifications.size(), 4u);
        ExpectNotification(Owner->Notifications[0], 2103, Target->GetRef(), 5u, true, Owner);
        ExpectNotification(Owner->Notifications[1], 2103, Target->GetRef(), 0x80000005u, true, Owner);
        ExpectNotification(Owner->Notifications[2], 2104, Other->GetRef(), 0x80000004u, true, Owner);
        ExpectNotification(Owner->Notifications[3], 2103, Target->GetRef(), 0x80000006u, true, Owner);
        EXPECT_EQ(event->m_lInsideMask, 0x80000006u);
        Owner->Notifications.clear();
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectNotification(Owner->Notifications[0], 2103, Target->GetRef(), 0x80000007u, true, Owner);
        ExpectNotification(Owner->Notifications[1], 2104, Other->GetRef(), 0x80000006u, true, Owner);
    }

    TEST_F(ZCheckDistanceTest, UsesTargetCenterThenRootTransformThenParentedOwnerLocalTransform)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        // Owner's local X becomes world Y: height must be tested in owner space.
        auto& ownerMat = Owner->BaseGeom()->m_mMat;
        const float basis[9] = {0, 1, 0, -1, 0, 0, 0, 0, 1};
        std::memcpy(ownerMat.data, basis, sizeof(basis));
        std::memcpy(Target->BaseGeom()->m_mMat.data, basis, sizeof(basis));
        Owner->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        Target->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        event->m_fRadius = 2.0f;
        event->m_fHeight = 0.5f;
        Target->BaseGeom()->m_vCen = ZVector3(1, 0, 0);
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectNotification(Owner->Notifications[0], 2103, Target->GetRef(), 1u, true, Owner);
        Target->BaseGeom()->m_vCen = ZVector3(0, 1, 0);
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectNotification(Owner->Notifications[1], 2104, Target->GetRef(), 0u, true, Owner);
    }

    TEST_F(ZCheckDistanceTest, ReReadsCurrentOwnerForEachTargetAfterSynchronousNotification)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        auto* nextTarget = MakeGeom<DistanceGeom>("distance next target");
        nextTarget->BaseGeom()->SetParent(Root->BaseGeom());
        nextTarget->BaseGeom()->m_vPos = ZVector3(10, 0, 0);
        Other->BaseGeom()->m_vPos = ZVector3(10, 0, 0);
        event->m_Objects.Add(Target->GetRef());
        event->m_Objects.Add(nextTarget->GetRef());
        Owner->OnSend = [event, this] { event->m_pBaseGeom = Other; };
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ASSERT_EQ(Other->Notifications.size(), 1u);
        ExpectNotification(Owner->Notifications[0], 2103, Target->GetRef(), 1u, true, Owner);
        ExpectNotification(Other->Notifications[0], 2103, nextTarget->GetRef(), 3u, true, Other);
    }

    TEST_F(ZCheckDistanceTest, LosingOwnerDuringScanAssertsAtTheNextResolvedTarget)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        event->m_Objects.Add(Other->GetRef());
        Owner->OnSend = [event] { event->m_pBaseGeom = nullptr; };
        EXPECT_THROW(event->TimeUpdate(), std::runtime_error);
        EXPECT_EQ(event->m_lInsideMask, 1u);
        EXPECT_EQ(Owner->Notifications.size(), 1u);
        event->m_pBaseGeom = Owner;
    }

    TEST_F(ZCheckDistanceTest, ActivateEnablesBeforeUpdateAndDeactivateUpdatesBeforeDisabling)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        event->m_bActive = false;
        const auto cases = event->m_lRoutCases;
        const auto lists = event->m_lEventLists;
        const auto interval = event->m_TimerInterval;
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectNotification(Owner->Notifications[0], 2103, Target->GetRef(), 1u, true, Owner);
        EXPECT_TRUE(event->m_bActive);
        Target->BaseGeom()->m_vPos = ZVector3(2, 0, 0);
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectNotification(Owner->Notifications[1], 2104, Target->GetRef(), 0u, true, Owner);
        EXPECT_FALSE(event->m_bActive);
        EXPECT_EQ(event->m_lRoutCases, cases);
        EXPECT_EQ(event->m_lEventLists, lists);
        EXPECT_FLOAT_EQ(event->m_TimerInterval, interval);
        EXPECT_EQ(event->m_pScheduleEvent, nullptr);
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        EXPECT_EQ(Owner->Notifications.size(), 2u);
    }

    TEST_F(ZCheckDistanceTest, DeactivateDoesNotFabricateLeaveNotificationsOrClearInsideState)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        event->TimeUpdate();
        Owner->Notifications.clear();
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        EXPECT_FALSE(event->m_bActive);
        EXPECT_EQ(event->m_lInsideMask, 1u);
        EXPECT_TRUE(Owner->Notifications.empty());
        Target->BaseGeom()->m_vPos = ZVector3(2, 0, 0);
        event->TimeUpdate();
        EXPECT_EQ(event->m_lInsideMask, 1u);
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectNotification(Owner->Notifications[0], 2104, Target->GetRef(), 0u, true, Owner);
    }

    TEST_F(ZCheckDistanceTest, CommandsDispatchVirtualUpdateEvenWhenAlreadyInRequestedState)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        // No owner: only the override may run, not a qualified base TimeUpdate.
        event->m_bActive = false;
        for (ZMSGID message : {Activate, Activate, Deactivate, Deactivate})
            EXPECT_EQ(static_cast<ZEventBase*>(event)->Command(message, nullptr), 0);
        EXPECT_EQ(event->ActiveAtUpdate, (std::vector<bool>{true, true, true, false}));
        EXPECT_FALSE(event->m_bActive);
        EXPECT_EQ(event->UnknownCalls, 0u);
        EXPECT_EQ(event->m_pScheduleEvent, nullptr);
    }

    TEST_F(ZCheckDistanceTest, ActivateAndDeactivateAreIndependentChecksAfterVirtualCallback)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        unsigned changed = 0;
        event->OnUpdate = [this, &changed]
        {
            // Keep real static resolvers; change their IDs only during the callback.
            // This distinguishes the second independent if from else-if or cached matching.
            for (auto& resolver : ZMessageResolver::GetResolvers())
            {
                if (resolver.m_MessageName && std::strcmp(resolver.m_MessageName, "deactivate") == 0)
                {
                    resolver.m_MessageID = Activate;
                    ++changed;
                }
            }
        };
        event->m_bActive = false;
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        EXPECT_GT(changed, 0u);
        EXPECT_EQ(event->ActiveAtUpdate, (std::vector<bool>{true, true}));
        EXPECT_FALSE(event->m_bActive);
    }

    TEST_F(ZCheckDistanceTest, UnknownCommandsAreIgnoredWithoutBaseDelegationOrScheduling)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        const auto unknown = EngineData().RegisterZMsg("check distance unknown", 0, __FILE__, __LINE__);
        ASSERT_NE(unknown, Activate);
        ASSERT_NE(unknown, Deactivate);
        const auto cases = event->m_lRoutCases;
        const auto lists = event->m_lEventLists;
        int payload = 42;
        for (bool active : {false, true})
        {
            event->m_bActive = active;
            event->m_lInsideMask = 0x87654321u;
            for (ZMSGID message : {ZMSGID{0}, unknown})
            {
                EXPECT_EQ(static_cast<ZEventBase*>(event)->Command(message, &payload), 0);
                EXPECT_EQ(event->m_bActive, active);
                EXPECT_EQ(event->m_lInsideMask, 0x87654321u);
                EXPECT_EQ(event->m_lRoutCases, cases);
                EXPECT_EQ(event->m_lEventLists, lists);
                EXPECT_EQ(event->m_pScheduleEvent, nullptr);
            }
        }
        EXPECT_TRUE(event->ActiveAtUpdate.empty());
        EXPECT_EQ(event->UnknownCalls, 0u);
    }
}
