#include <BloodMoney/Game/OnLevel/HM3CheckInsideMulti.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::HM3CheckInsideMulti;

    static_assert(sizeof(HM3CheckInsideMulti) == 0x60);
    static_assert(std::is_convertible_v<HM3CheckInsideMulti*, CBaseEvent<ZGEOM>*>);
    static_assert(offsetof(HM3CheckInsideMulti, m_Objects) == 0x30);
    static_assert(offsetof(HM3CheckInsideMulti, m_rListener) == 0x4C);
    static_assert(offsetof(HM3CheckInsideMulti, m_MsgEnter) == 0x50);
    static_assert(offsetof(HM3CheckInsideMulti, m_MsgLeave) == 0x52);
    static_assert(offsetof(HM3CheckInsideMulti, m_bSerializedState) == 0x54);
    static_assert(offsetof(HM3CheckInsideMulti, m_bNotifyObjects) == 0x55);
    static_assert(offsetof(HM3CheckInsideMulti, m_lInsideMask) == 0x58);
    static_assert(offsetof(HM3CheckInsideMulti, m_bActive) == 0x5C);
    static_assert(std::is_same_v<decltype(&HM3CheckInsideMulti::PostLoad), decltype(&ZBaseConRout::PostLoad)>);
    static_assert(std::is_same_v<decltype(&HM3CheckInsideMulti::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&HM3CheckInsideMulti::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>);

    struct Notification
    {
        ZGEOM* Sender;
        ZGEOM* Target;
        ZMSGID Message;
        ZREF Owner;
        ZREF Object;
        uint32_t Mask;
        bool Active;
    };

    class MultiGeom final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;

        bool CheckPointInside(ZVector3& point, float tolerance) override
        {
            Points.push_back(point);
            Tolerances.push_back(tolerance);
            if (OnCheck) OnCheck();
            return point.x < 5.0f;
        }
        void SendCommand(ZGEOM* target, ZMSGID message, void* data) override
        {
            ASSERT_NE(Watched, nullptr);
            ASSERT_NE(Log, nullptr);
            ASSERT_NE(data, nullptr);
            ZREF owner = 0;
            std::memcpy(&owner, data, sizeof(owner));
            Log->push_back({this, target, message, owner, 0,
                Watched->m_lInsideMask, Watched->m_bActive});
            if (OnSend) OnSend();
        }
        void SendCommand(ZMSGID message, void* data, ZGEOM* caller) override
        {
            ASSERT_NE(Watched, nullptr);
            ASSERT_NE(Log, nullptr);
            ASSERT_NE(data, nullptr);
            EXPECT_EQ(caller, nullptr);
            ZREF references[2]{};
            std::memcpy(references, data, sizeof(references));
            Log->push_back({this, nullptr, message, references[0], references[1],
                Watched->m_lInsideMask, Watched->m_bActive});
            if (OnSend) OnSend();
        }
        void SendCommand(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Wrong send overload"; }
        void SendCommandRecursive(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected recursion"; }
        void SendCommandRecursive(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected recursion"; }

        HM3CheckInsideMulti* Watched = nullptr;
        std::vector<Notification>* Log = nullptr;
        std::vector<ZVector3> Points;
        std::vector<float> Tolerances;
        std::function<void()> OnSend;
        std::function<void()> OnCheck;
    };

    class MultiUpdateProbe final : public HM3CheckInsideMulti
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

    class HM3CheckInsideMultiTest : public Tests::EngineFixture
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
            Root = MakeGeom<ZGROUP>("multi root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Owner = MakeGeom<MultiGeom>("multi owner");
            Target = MakeGeom<MultiGeom>("multi target");
            Other = MakeGeom<MultiGeom>("multi other");
            Listener = MakeGeom<MultiGeom>("multi listener");
            for (auto* geom : {Owner, Target, Other, Listener})
            {
                geom->BaseGeom()->SetParent(Root->BaseGeom());
                geom->Log = &Log;
            }
            ZMessageResolver::ResolveAll();
            Activate = EngineData().RegisterZMsg("activate", 0, __FILE__, __LINE__);
            Deactivate = EngineData().RegisterZMsg("deactivate", 0, __FILE__, __LINE__);
            ASSERT_NE(Activate, 0u);
            ASSERT_NE(Deactivate, 0u);
            ASSERT_NE(Activate, Deactivate);
        }

        void TearDown() override
        {
            for (auto* event : Events)
            {
                // Unattached factory events may temporarily borrow/change the owner.
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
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
        HM3CheckInsideMulti* Create(const char* alias = "CheckInsideMulti")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            return dynamic_cast<HM3CheckInsideMulti*>(event);
        }
        MultiUpdateProbe* CreateProbe()
        {
            const auto* info = ZBaseConRout::GetFactory().Find("CheckInsideMulti");
            if (!info) return nullptr;
            auto* event = ZBaseConRout::ZRoutCreator::Create::Do<MultiUpdateProbe>(*info);
            if (event) Events.push_back(event);
            return event;
        }
        HM3CheckInsideMulti* Configure()
        {
            auto* event = Create();
            if (event)
            {
                event->m_pBaseGeom = Owner;
                event->m_rListener = Listener->GetRef();
                event->m_MsgEnter = 3101;
                event->m_MsgLeave = 3102;
                event->m_bSerializedState = false;
                event->m_bNotifyObjects = true;
                for (auto* geom : {Owner, Target, Other, Listener})
                    geom->Watched = event;
            }
            return event;
        }
        template <typename T>
        static RTP::cNode* Property(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, const HM3CheckInsideMulti* event,
            const void* member, std::ptrdiff_t offset, uint32_t filter)
        {
            if (!node)
            {
                ADD_FAILURE() << "Missing property at " << offset;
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
        void Expect(const Notification& notification, ZGEOM* sender, ZGEOM* target,
            ZMSGID message, uint32_t mask, ZREF object = 0)
        {
            EXPECT_EQ(notification.Sender, sender);
            EXPECT_EQ(notification.Target, target);
            EXPECT_EQ(notification.Message, message);
            EXPECT_EQ(notification.Owner, Owner->GetRef());
            EXPECT_EQ(notification.Object, object);
            EXPECT_EQ(notification.Mask, mask);
            EXPECT_TRUE(notification.Active);
        }

        ZGROUP* Root = nullptr;
        MultiGeom* Owner = nullptr;
        MultiGeom* Target = nullptr;
        MultiGeom* Other = nullptr;
        MultiGeom* Listener = nullptr;
        ZMSGID Activate = 0;
        ZMSGID Deactivate = 0;
        std::vector<Notification> Log;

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

    TEST_F(HM3CheckInsideMultiTest, BothRealFactoryAliasesHavePcMetadataAndEventLifetime)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_CheckInsideMulti");
        const auto* shortName = factory.Find("CheckInsideMulti");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);
        for (const char* alias : {"ZGEOM_CheckInsideMulti", "CheckInsideMulti"})
        {
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            ZEventBase* base = event;
            EXPECT_STREQ(base->EventName(), "CheckInsideMulti");
            EXPECT_EQ(base->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(base->m_lRoutCases, 40u);
            EXPECT_EQ(base->m_lEventAllocSize, 0x60u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(base->GetRef()), base);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_CheckInsideMulti");
            EXPECT_STREQ(info->RoutName(), "CheckInsideMulti");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 0x60u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 40u);
        }
    }

    TEST_F(HM3CheckInsideMultiTest, PoisonedFactoryConstructionLeavesNativeConfigurationUntouched)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->m_Objects.Count(), 0);
        EXPECT_EQ(event->m_Objects.m_lRefsPrBlk, 32);
        EXPECT_EQ(event->m_Objects.EleSize, 1);
        EXPECT_EQ(event->m_Objects.TabFirstPtr, nullptr);
        EXPECT_EQ(event->m_Objects.TabBlockPtr, nullptr);
        EXPECT_EQ(event->m_lInsideMask, 0u);
        EXPECT_TRUE(event->m_bActive);
        const auto* bytes = reinterpret_cast<const unsigned char*>(event);
        for (size_t offset = 0x4C; offset < 0x58; ++offset)
            EXPECT_EQ(bytes[offset], 0xA5u) << offset;
        for (size_t offset = 0x5D; offset < 0x60; ++offset)
            EXPECT_EQ(bytes[offset], 0xA5u) << offset;
    }

    TEST_F(HM3CheckInsideMultiTest, AllEightRealPropertiesMatchPcTypesOrderFiltersAndAddresses)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = static_cast<ZEventBase*>(event)->GetProperties();
        EXPECT_EQ(&info, &HM3CheckInsideMulti::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_REFTAB,
            event, &event->m_Objects, 0x30, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZGEOMREF, event, &event->m_rListener, 0x4C, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZMsg, event, &event->m_MsgEnter, 0x50, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZMsg, event, &event->m_MsgLeave, 0x52, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bSerializedState, 0x54, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bNotifyObjects, 0x55, 1);
        node = Property(node, &RTP::VirtualTables::Data_int, event, &event->m_lInsideMask, 0x58, 2);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bActive, 0x5C, 2);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(HM3CheckInsideMultiTest, CopyAppendsAcrossBlocksButPreservesListenerNotifyFlagBaseAndPadding)
    {
        auto* source = Configure();
        auto* destination = Create();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(destination, nullptr);
        source->m_bSerializedState = true;
        source->m_bActive = false;
        source->m_lInsideMask = 0x81234567u;
        source->m_bNotifyObjects = true;
        destination->m_rListener = Target->GetRef();
        destination->m_bNotifyObjects = false;
        destination->m_TimerInterval = 3.0f;
        destination->m_Objects.Add(123);
        const auto reference = destination->GetRef();
        const auto* classInfo = destination->GetRoutClassInfo();
        auto* bytes = reinterpret_cast<unsigned char*>(destination);
        bytes[0x56] = bytes[0x57] = bytes[0x5D] = bytes[0x5E] = bytes[0x5F] = 0x5A;
        for (uint32_t i = 0; i < 35; ++i)
            source->m_Objects.Add(i % 3 == 0 ? 0u : i % 5);
        for (int pass = 0; pass < 2; ++pass)
        {
            static_cast<ZEventBase*>(destination)->CopyData(source);
            EXPECT_EQ(destination->m_Objects.Count(), 1 + 35 * (pass + 1));
            EXPECT_EQ(destination->m_Objects[0], 123u);
            for (int i = 1; i < destination->m_Objects.Count(); ++i)
                EXPECT_EQ(destination->m_Objects[i], source->m_Objects[(i - 1) % 35]);
            EXPECT_EQ(destination->m_MsgEnter, 3101);
            EXPECT_EQ(destination->m_MsgLeave, 3102);
            EXPECT_TRUE(destination->m_bSerializedState);
            EXPECT_FALSE(destination->m_bActive);
            EXPECT_EQ(destination->m_lInsideMask, 0x81234567u);
            EXPECT_EQ(destination->m_rListener, Target->GetRef());
            EXPECT_FALSE(destination->m_bNotifyObjects);
            EXPECT_EQ(destination->GetRef(), reference);
            EXPECT_EQ(destination->GetRoutClassInfo(), classInfo);
            EXPECT_EQ(destination->m_pBaseGeom, nullptr);
            EXPECT_EQ(destination->m_pScheduleEvent, nullptr);
            EXPECT_FLOAT_EQ(destination->m_TimerInterval, 3.0f);
            for (size_t offset : {size_t{0x56}, size_t{0x57}, size_t{0x5D}, size_t{0x5E}, size_t{0x5F}})
                EXPECT_EQ(bytes[offset], 0x5Au);
        }
        source->m_Objects.Clear();
        source->m_bSerializedState = false;
        source->m_bActive = true;
        source->m_lInsideMask = 0;
        destination->CopyData(source);
        EXPECT_EQ(destination->m_Objects.Count(), 71);
        EXPECT_FALSE(destination->m_bSerializedState);
        EXPECT_TRUE(destination->m_bActive);
        EXPECT_EQ(destination->m_lInsideMask, 0u);
    }

    TEST_F(HM3CheckInsideMultiTest, InactiveNeedsNoOwnerButActiveEmptyStillRequiresOne)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        event->m_bActive = false;
        event->m_lInsideMask = 0x81234567u;
        EXPECT_NO_THROW(event->TimeUpdate());
        EXPECT_EQ(event->m_lInsideMask, 0x81234567u);
        event->m_bActive = true;
        EXPECT_THROW(event->TimeUpdate(), std::runtime_error);
        event->m_pBaseGeom = Owner;
        EXPECT_NO_THROW(event->TimeUpdate());
        EXPECT_TRUE(Owner->Points.empty());
        EXPECT_TRUE(Log.empty());
    }

    TEST_F(HM3CheckInsideMultiTest, EnterAndLeaveSendObjectThenListenerThenOwnerOnlyOnEdges)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        event->TimeUpdate();
        event->TimeUpdate();
        ASSERT_EQ(Log.size(), 3u);
        Expect(Log[0], Owner, Target, 3101, 1);
        Expect(Log[1], Listener, nullptr, 2097, 1, Target->GetRef());
        Expect(Log[2], Owner, Owner, 3101, 1);
        EXPECT_EQ(Owner->Tolerances, (std::vector<float>{-10.0f, -10.0f}));
        Target->BaseGeom()->m_vPos.x = 10.0f;
        event->TimeUpdate();
        event->TimeUpdate();
        ASSERT_EQ(Log.size(), 6u);
        Expect(Log[3], Owner, Target, 3102, 0);
        Expect(Log[4], Listener, nullptr, 2098, 0, Target->GetRef());
        Expect(Log[5], Owner, Owner, 3102, 0);
    }

    TEST_F(HM3CheckInsideMultiTest, MixedTransitionsUseLastMessageNotAnyInsideAggregate)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_lInsideMask = 2;
        event->m_Objects.Add(Target->GetRef());
        event->m_Objects.Add(Other->GetRef());
        Other->BaseGeom()->m_vPos.x = 10.0f;
        event->TimeUpdate();
        ASSERT_EQ(Log.size(), 5u);
        Expect(Log[0], Owner, Target, 3101, 3);
        Expect(Log[1], Listener, nullptr, 2097, 3, Target->GetRef());
        Expect(Log[2], Owner, Other, 3102, 1);
        Expect(Log[3], Listener, nullptr, 2098, 1, Other->GetRef());
        Expect(Log[4], Owner, Owner, 3102, 1);
    }

    TEST_F(HM3CheckInsideMultiTest, NotificationFlagsAreIndependentAndSerializedStateDoesNotGateUpdates)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        for (bool state : {false, true})
            for (bool notify : {false, true})
                for (bool listener : {false, true})
                {
                    event->m_bSerializedState = state;
                    event->m_bNotifyObjects = notify;
                    event->m_rListener = listener ? Listener->GetRef() : 0;
                    event->m_lInsideMask = 0;
                    Log.clear();
                    event->TimeUpdate();
                    ASSERT_EQ(Log.size(), 1u + unsigned(notify) + unsigned(listener));
                    EXPECT_EQ(event->m_lInsideMask, 1u);
                    size_t index = 0;
                    if (notify) Expect(Log[index++], Owner, Target, 3101, 1);
                    if (listener) Expect(Log[index++], Listener, nullptr, 2097, 1, Target->GetRef());
                    Expect(Log[index], Owner, Owner, 3101, 1);
                }
    }

    TEST_F(HM3CheckInsideMultiTest, ZeroLastMessageSuppressesOwnerButNotObjectOrListenerNotifications)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_MsgLeave = 0;
        event->m_lInsideMask = 2;
        event->m_Objects.Add(Target->GetRef());
        event->m_Objects.Add(Other->GetRef());
        Other->BaseGeom()->m_vPos.x = 10.0f;
        event->TimeUpdate();
        ASSERT_EQ(Log.size(), 4u);
        Expect(Log[0], Owner, Target, 3101, 3);
        Expect(Log[1], Listener, nullptr, 2097, 3, Target->GetRef());
        Expect(Log[2], Owner, Other, 0, 1);
        Expect(Log[3], Listener, nullptr, 2098, 1, Other->GetRef());
        event->m_MsgEnter = 0;
        event->m_lInsideMask = 0;
        Log.clear();
        event->TimeUpdate();
        ASSERT_EQ(Log.size(), 2u);
        Expect(Log[0], Owner, Target, 0, 1);
        Expect(Log[1], Listener, nullptr, 2097, 1, Target->GetRef());
    }

    TEST_F(HM3CheckInsideMultiTest, NullAndExpiredReferencesKeepTheirMaskBitsAndListPositions)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        auto* temporary = MakeGeom<MultiGeom>("expired multi object");
        const auto expired = temporary->GetRef();
        DestroyLastGeom();
        ASSERT_EQ(ZGEOM::RefToPtr(expired), nullptr);
        event->m_lInsideMask = 3;
        event->m_Objects.Add(0);
        event->m_Objects.Add(expired);
        event->m_Objects.Add(Target->GetRef());
        event->TimeUpdate();
        EXPECT_EQ(event->m_lInsideMask, 7u);
        ASSERT_EQ(Owner->Points.size(), 1u);
        ASSERT_EQ(Log.size(), 3u);
        Expect(Log[0], Owner, Target, 3101, 7);
        Expect(Log[1], Listener, nullptr, 2097, 7, Target->GetRef());
    }

    TEST_F(HM3CheckInsideMultiTest, DuplicateObjectsHaveSeparateBitsAndSingleOwnerSummary)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        event->m_Objects.Add(Target->GetRef());
        event->TimeUpdate();
        EXPECT_EQ(event->m_lInsideMask, 3u);
        ASSERT_EQ(Log.size(), 5u);
        Expect(Log[0], Owner, Target, 3101, 1);
        Expect(Log[2], Owner, Target, 3101, 3);
        Expect(Log[4], Owner, Owner, 3101, 3);
    }

    TEST_F(HM3CheckInsideMultiTest, NativeShiftWrapsAtThirtyTwoAcrossRefTabBlocks)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_bNotifyObjects = false;
        event->m_rListener = 0;
        event->m_Objects.Add(Target->GetRef());
        for (int i = 1; i < 32; ++i) event->m_Objects.Add(0);
        event->m_Objects.Add(Other->GetRef());
        Other->BaseGeom()->m_vPos.x = 10.0f;
        event->TimeUpdate();
        EXPECT_EQ(event->m_lInsideMask, 0u);
        ASSERT_EQ(Log.size(), 1u);
        Expect(Log[0], Owner, Owner, 3102, 0);
        ASSERT_EQ(Owner->Points.size(), 2u);
    }

    TEST_F(HM3CheckInsideMultiTest, ChecksTransformedCenterAndPassesExactNativeTolerance)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        Owner->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        Target->BaseGeom()->m_vPos = ZVector3(12, 23, 34);
        Target->BaseGeom()->m_vCen = ZVector3(1, 2, 3);
        event->m_Objects.Add(Target->GetRef());
        event->TimeUpdate();
        ASSERT_EQ(Owner->Points.size(), 1u);
        EXPECT_FLOAT_EQ(Owner->Points[0].x, 3.0f);
        EXPECT_FLOAT_EQ(Owner->Points[0].y, 5.0f);
        EXPECT_FLOAT_EQ(Owner->Points[0].z, 7.0f);
        EXPECT_EQ(Owner->Tolerances, (std::vector<float>{-10.0f}));
        EXPECT_EQ(event->m_lInsideMask, 1u);
    }

    TEST_F(HM3CheckInsideMultiTest, ReloadsOwnerForSummaryButKeepsOriginalOwnerReferencePayload)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        Owner->OnSend = [event, this] { event->m_pBaseGeom = Other; };
        event->TimeUpdate();
        ASSERT_EQ(Log.size(), 3u);
        Expect(Log[0], Owner, Target, 3101, 1);
        Expect(Log[1], Listener, nullptr, 2097, 1, Target->GetRef());
        Expect(Log[2], Other, Other, 3101, 1);
    }

    TEST_F(HM3CheckInsideMultiTest, ReloadsTransitionMessageAndListenerAfterObjectCallback)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        Owner->OnSend = [event]
        {
            event->m_MsgEnter = 3111;
            event->m_rListener = 0;
        };
        event->TimeUpdate();
        ASSERT_EQ(Log.size(), 2u);
        Expect(Log[0], Owner, Target, 3101, 1);
        Expect(Log[1], Owner, Owner, 3111, 1);
    }

    TEST_F(HM3CheckInsideMultiTest, ReassertsOwnerAfterVirtualContainmentAndBeforeSummary)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        Owner->OnCheck = [event] { event->m_pBaseGeom = nullptr; };
        EXPECT_THROW(event->TimeUpdate(), std::runtime_error);
        EXPECT_EQ(event->m_lInsideMask, 1u);
        EXPECT_TRUE(Log.empty());
        Owner->OnCheck = {};
        event->m_pBaseGeom = Owner;
        event->m_lInsideMask = 0;
        Listener->OnSend = [event] { event->m_pBaseGeom = nullptr; };
        EXPECT_THROW(event->TimeUpdate(), std::runtime_error);
        ASSERT_EQ(Log.size(), 2u);
    }

    TEST_F(HM3CheckInsideMultiTest, ActivateDeactivateDispatchVirtualUpdateBeforeFinalStateChanges)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        event->m_bActive = false;
        for (ZMSGID message : {Activate, Activate, Deactivate, Deactivate})
            EXPECT_EQ(static_cast<ZEventBase*>(event)->Command(message, nullptr), 0);
        EXPECT_EQ(event->ActiveAtUpdate, (std::vector<bool>{true, true, true, false}));
        EXPECT_FALSE(event->m_bActive);
        EXPECT_EQ(event->UnknownCalls, 0u);
        EXPECT_EQ(event->m_pScheduleEvent, nullptr);
    }

    TEST_F(HM3CheckInsideMultiTest, DeactivateChecksWithoutFabricatingLeaveOrClearingMask)
    {
        auto* event = Configure();
        ASSERT_NE(event, nullptr);
        event->m_Objects.Add(Target->GetRef());
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        EXPECT_FALSE(event->m_bActive);
        EXPECT_EQ(event->m_lInsideMask, 1u);
        ASSERT_EQ(Log.size(), 3u);
        EXPECT_TRUE(Log[0].Active);
        Log.clear();
        Target->BaseGeom()->m_vPos.x = 10;
        event->TimeUpdate();
        EXPECT_TRUE(Log.empty());
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        EXPECT_TRUE(event->m_bActive);
        EXPECT_EQ(event->m_lInsideMask, 0u);
        ASSERT_EQ(Log.size(), 3u);
        Expect(Log[0], Owner, Target, 3102, 0);
    }

    TEST_F(HM3CheckInsideMultiTest, CommandChecksAreIndependentAndReevaluateResolverAfterCallback)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        event->OnUpdate = [this]
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                if (resolver.m_MessageName && std::strcmp(resolver.m_MessageName, "deactivate") == 0)
                    resolver.m_MessageID = Activate;
        };
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        EXPECT_EQ(event->ActiveAtUpdate, (std::vector<bool>{true, true}));
        EXPECT_FALSE(event->m_bActive);
    }

    TEST_F(HM3CheckInsideMultiTest, UnknownCommandsDoNotDelegateOrChangeState)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        const auto unknown = EngineData().RegisterZMsg("multi unknown", 0, __FILE__, __LINE__);
        ASSERT_NE(unknown, Activate);
        ASSERT_NE(unknown, Deactivate);
        for (bool active : {false, true})
        {
            event->m_bActive = active;
            event->m_lInsideMask = 0x87654321u;
            int payload = 42;
            EXPECT_EQ(event->Command(unknown, &payload), 0);
            EXPECT_EQ(event->Command(0, nullptr), 0);
            EXPECT_EQ(event->m_bActive, active);
            EXPECT_EQ(event->m_lInsideMask, 0x87654321u);
            EXPECT_EQ(payload, 42);
        }
        EXPECT_TRUE(event->ActiveAtUpdate.empty());
        EXPECT_EQ(event->UnknownCalls, 0u);
    }
}
