#include <BloodMoney/Game/OnLevel/ZCheckInsideRoom.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZCheckInsideRoom;
    using Hitman::ZHM3Actor;

    static_assert(sizeof(ZCheckInsideRoom) == 0x80);
    static_assert(std::is_convertible_v<ZCheckInsideRoom*, CBaseEvent<ZGEOM>*>);
    static_assert(offsetof(ZCheckInsideRoom, m_Rooms) == 0x30);
    static_assert(offsetof(ZCheckInsideRoom, m_rWatchedObject) == 0x4C);
    static_assert(offsetof(ZCheckInsideRoom, m_Recipients) == 0x50);
    static_assert(offsetof(ZCheckInsideRoom, m_msgEnter) == 0x6C);
    static_assert(offsetof(ZCheckInsideRoom, m_msgLeave) == 0x6E);
    static_assert(offsetof(ZCheckInsideRoom, m_pHitman) == 0x70);
    static_assert(offsetof(ZCheckInsideRoom, m_pActor) == 0x74);
    static_assert(offsetof(ZCheckInsideRoom, m_pLastRoom) == 0x78);
    static_assert(offsetof(ZCheckInsideRoom, m_bInside) == 0x7C);
    static_assert(std::is_same_v<decltype(&ZCheckInsideRoom::CopyData), decltype(&ZBaseConRout::CopyData)>);
    static_assert(std::is_same_v<decltype(&ZCheckInsideRoom::Command), decltype(&ZBaseConRout::Command)>);
    static_assert(std::is_same_v<decltype(&ZCheckInsideRoom::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&ZCheckInsideRoom::Init2), decltype(&ZBaseConRout::Init2)>);

    // Real actors query material-property IDs in their inherited constructors.
    // Match the empty packed database used by the other actor fixtures.
    struct RoomMaterialData
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        RoomMaterialData()
        {
            Root.m_MaterialDefinition.Offset = offsetof(RoomMaterialData, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(RoomMaterialData, Properties);
            Root.m_EnumDefinition.Offset = offsetof(RoomMaterialData, Enums);
            Root.m_StringDB.Offset = offsetof(RoomMaterialData, Strings);
            Root.m_MaterialData.Offset = offsetof(RoomMaterialData, Data);
        }
    };

    struct RoomNotification
    {
        ZREF Recipient;
        ZMSGID Message;
        ZGEOM* Room;
        bool Inside;
    };

    class RoomOwner final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        void SendCommand(ZREF recipient, ZMSGID message, void* data) override
        {
            EXPECT_EQ(data, nullptr);
            ASSERT_NE(Watched, nullptr);
            Notifications.push_back({recipient, message, Watched->m_pLastRoom, Watched->m_bInside});
            if (OnSend) OnSend();
        }
        void SendCommand(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected local send"; }
        void SendCommand(ZGEOM*, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected pointer send"; }
        void SendCommandRecursive(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected recursive send"; }
        void SendCommandRecursive(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected recursive send"; }

        ZCheckInsideRoom* Watched = nullptr;
        std::vector<RoomNotification> Notifications;
        std::function<void()> OnSend;
    };

    class RoomRemovalProbe final : public ZCheckInsideRoom
    {
    public:
        void Remove() override { ++Removals; }
        unsigned Removals = 0;
    };

    class ZCheckInsideRoomTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            PreviousContactSound = ZLNKWHANDS::m_MaterialProperty_SoundContact;
            PreviousSoundMaterial = ZLNKWHANDS::m_MaterialProperty_SoundMaterial;
            PreviousActorId = ZHM3Actor::m_Id;
            PreviousActorMask = ZHM3Actor::m_Mask;
            PreviousHitmanId = Hitman::ZHitman3::m_Id;
            PreviousHitmanMask = Hitman::ZHitman3::m_Mask;
            // EngineFixture does not run the scene's hierarchy validation. Give
            // the real character classes distinct test identities and restore
            // them afterward; zero ID/mask pairs accept every geometry type.
            ZHM3Actor::m_Id = ZHM3Actor::m_TypeId;
            ZHM3Actor::m_Mask = 0xFFFFFFFFu;
            Hitman::ZHitman3::m_Id = Hitman::ZHitman3::m_TypeId;
            Hitman::ZHitman3::m_Mask = 0xFFFFFFFFu;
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
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialData));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
        }

        void TearDown() override
        {
            for (auto* event : Events)
            {
                // The send probes deliberately install an owner without attaching
                // to its event list. Do not let destruction unlink a nonexistent entry.
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            while (!Geoms.empty())
            {
                auto* geom = Geoms.back();
                Geoms.pop_back();
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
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
            ZHM3Actor::m_Id = PreviousActorId;
            ZHM3Actor::m_Mask = PreviousActorMask;
            Hitman::ZHitman3::m_Id = PreviousHitmanId;
            Hitman::ZHitman3::m_Mask = PreviousHitmanMask;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
            ZLNKWHANDS::m_MaterialProperty_SoundContact = PreviousContactSound;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_vCen.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                // These group fields normally come from level loading.
                geom->m_pGroupFirst = nullptr;
                geom->m_pGroupLast = nullptr;
                geom->m_LightList = 0;
                geom->m_NrAttachGeom = 0;
            }
            Geoms.push_back(geom);
            return geom;
        }

        ZCheckInsideRoom* Create(const char* alias = "CheckInsideRoom")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            return dynamic_cast<ZCheckInsideRoom*>(event);
        }

        RoomRemovalProbe* CreateProbe()
        {
            const auto* info = ZBaseConRout::GetFactory().Find("CheckInsideRoom");
            if (!info) return nullptr;
            auto* event = ZBaseConRout::ZRoutCreator::Create::Do<RoomRemovalProbe>(*info);
            if (event) Events.push_back(event);
            return event;
        }

        template <typename T>
        static RTP::cNode* Property(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, const ZCheckInsideRoom* event,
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

        static void ExpectNotification(const RoomNotification& value, ZREF recipient,
            ZMSGID message, ZGEOM* room, bool inside)
        {
            EXPECT_EQ(value.Recipient, recipient);
            EXPECT_EQ(value.Message, message);
            EXPECT_EQ(value.Room, room);
            EXPECT_EQ(value.Inside, inside);
        }

    private:
        RoomMaterialData MaterialData;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        TAudioPropertyID PreviousContactSound{};
        TAudioPropertyID PreviousSoundMaterial{};
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        uint32_t PreviousActorId = 0;
        uint32_t PreviousActorMask = 0;
        uint32_t PreviousHitmanId = 0;
        uint32_t PreviousHitmanMask = 0;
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

    TEST_F(ZCheckInsideRoomTest, BothRealAliasesExposePcMetadata)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_CheckInsideRoom");
        const auto* shortName = factory.Find("CheckInsideRoom");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);
        for (const char* alias : {"ZGEOM_CheckInsideRoom", "CheckInsideRoom"})
        {
            SCOPED_TRACE(alias);
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "CheckInsideRoom");
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->m_lRoutCases, 8u);
            EXPECT_EQ(event->m_lEventAllocSize, 0x80u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_CheckInsideRoom");
            EXPECT_STREQ(info->RoutName(), "CheckInsideRoom");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 0x80u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 8u);
        }
    }

    TEST_F(ZCheckInsideRoomTest, PoisonedConstructionWritesOnlyNativeFields)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        for (const auto* table : {&event->m_Rooms, &event->m_Recipients})
        {
            EXPECT_EQ(table->Count(), 0);
            EXPECT_EQ(table->m_lRefsPrBlk, 1);
            EXPECT_EQ(table->EleSize, 1);
            EXPECT_EQ(table->TabFirstPtr, nullptr);
            EXPECT_EQ(table->TabBlockPtr, nullptr);
        }
        EXPECT_EQ(event->m_rWatchedObject, 0u);
        EXPECT_EQ(event->m_pHitman, nullptr);
        EXPECT_EQ(event->m_pActor, nullptr);
        EXPECT_EQ(event->m_pLastRoom, nullptr);
        EXPECT_FALSE(event->m_bInside);
        const auto* bytes = reinterpret_cast<const unsigned char*>(event);
        for (size_t offset : {size_t{0x6C}, size_t{0x6D}, size_t{0x6E}, size_t{0x6F},
            size_t{0x7D}, size_t{0x7E}, size_t{0x7F}})
            EXPECT_EQ(bytes[offset], 0xA5u) << offset;
    }

    TEST_F(ZCheckInsideRoomTest, AnonymousPropertiesMatchNativeOrderTypesFiltersAndOffsets)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = static_cast<ZEventBase*>(event)->GetProperties();
        EXPECT_EQ(&info, &ZCheckInsideRoom::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_REFTAB,
            event, &event->m_Rooms, 0x30, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZGEOMREF, event, &event->m_rWatchedObject, 0x4C, 1);
        node = Property(node, &RTP::VirtualTables::Data_REFTAB, event, &event->m_Recipients, 0x50, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZMsg, event, &event->m_msgEnter, 0x6C, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZMsg, event, &event->m_msgLeave, 0x6E, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZGEOM_ptr, event, &event->m_pLastRoom, 0x78, 2);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bInside, 0x7C, 2);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZCheckInsideRoomTest, PostInitResolvesRealActorWithoutResettingSavedState)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        auto* actor = MakeGeom<ZHM3Actor>("room actor");
        auto* room = MakeGeom<ZROOM>("saved room");
        event->m_rWatchedObject = actor->GetRef();
        event->m_pLastRoom = room;
        event->m_bInside = true;
        event->PostInit();
        EXPECT_EQ(event->m_pActor, actor);
        EXPECT_EQ(event->m_pHitman, nullptr);
        EXPECT_EQ(event->m_pLastRoom, room);
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(event->Removals, 0u);
    }

    TEST_F(ZCheckInsideRoomTest, PostInitRemovesMissingOrNonCharacterTarget)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        event->PostInit();
        EXPECT_EQ(event->Removals, 1u);
        auto* object = MakeGeom<ZSTDOBJ>("not a character");
        event->m_rWatchedObject = object->GetRef();
        event->PostInit();
        EXPECT_EQ(event->Removals, 2u);
        EXPECT_EQ(event->m_pActor, nullptr);
        EXPECT_EQ(event->m_pHitman, nullptr);
    }

    TEST_F(ZCheckInsideRoomTest, RoomChangesSendOnlyMembershipTransitionsInRecipientOrder)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        auto* owner = MakeGeom<RoomOwner>("room owner");
        auto* actor = MakeGeom<ZHM3Actor>("room actor");
        auto* first = MakeGeom<ZROOM>("inside one");
        auto* second = MakeGeom<ZROOM>("inside two");
        auto* outside = MakeGeom<ZROOM>("outside");
        owner->Watched = event;
        event->m_pBaseGeom = owner;
        event->m_rWatchedObject = actor->GetRef();
        event->PostInit();
        event->m_msgEnter = 0xF123;
        event->m_msgLeave = 0xE456;
        event->m_Rooms.Add(first->GetRef());
        event->m_Rooms.Add(second->GetRef());
        event->m_Recipients.Add(0x12345678);
        event->m_Recipients.Add(0x87654321);
        event->m_Recipients.Add(0x12345678);
        actor->m_pCurrentRoom = first;
        // Native ZBaseConRout::DoEvent 0x4E1160 dispatches case 8 to
        // virtual slot 26 (TimeUpdate), despite the historical frame/time names.
        EXPECT_EQ(event->DoEvent(8, 0, nullptr), 0);
        ASSERT_EQ(owner->Notifications.size(), 3u);
        ExpectNotification(owner->Notifications[0], 0x12345678, 0xF123, first, true);
        ExpectNotification(owner->Notifications[1], 0x87654321, 0xF123, first, true);
        ExpectNotification(owner->Notifications[2], 0x12345678, 0xF123, first, true);
        event->TimeUpdate();
        EXPECT_EQ(owner->Notifications.size(), 3u);
        actor->m_pCurrentRoom = second;
        event->TimeUpdate();
        EXPECT_EQ(event->m_pLastRoom, second);
        EXPECT_EQ(owner->Notifications.size(), 3u);
        actor->m_pCurrentRoom = outside;
        event->TimeUpdate();
        ASSERT_EQ(owner->Notifications.size(), 6u);
        ExpectNotification(owner->Notifications[3], 0x12345678, 0xE456, outside, false);
        ExpectNotification(owner->Notifications[4], 0x87654321, 0xE456, outside, false);
        ExpectNotification(owner->Notifications[5], 0x12345678, 0xE456, outside, false);
        event->TimeUpdate();
        EXPECT_EQ(owner->Notifications.size(), 6u);
    }

    TEST_F(ZCheckInsideRoomTest, SameRoomSkipsEvenChangedRoomListAndRestoredInsideFlag)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        auto* actor = MakeGeom<ZHM3Actor>("room actor");
        auto* room = MakeGeom<ZROOM>("unchanged room");
        event->m_pActor = actor;
        actor->m_pCurrentRoom = room;
        event->m_pLastRoom = room;
        event->m_bInside = false;
        event->m_Rooms.Add(room->GetRef());
        event->TimeUpdate();
        EXPECT_FALSE(event->m_bInside);
        event->m_Rooms.Clear();
        event->m_bInside = true;
        event->TimeUpdate();
        EXPECT_TRUE(event->m_bInside);
    }

    TEST_F(ZCheckInsideRoomTest, EmptyRoomListLeavesAndEmptyRecipientListStillUpdatesState)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        auto* actor = MakeGeom<ZHM3Actor>("room actor");
        auto* first = MakeGeom<ZROOM>("first room");
        auto* second = MakeGeom<ZROOM>("second room");
        event->m_pActor = actor;
        event->m_msgEnter = 0;
        event->m_msgLeave = 0;
        event->m_bInside = true;
        actor->m_pCurrentRoom = first;
        event->TimeUpdate();
        EXPECT_FALSE(event->m_bInside);
        EXPECT_EQ(event->m_pLastRoom, first);
        event->m_Rooms.Add(second->GetRef());
        actor->m_pCurrentRoom = second;
        event->TimeUpdate();
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(event->m_pLastRoom, second);
    }

    TEST_F(ZCheckInsideRoomTest, SendReloadsOwnerAndKeepsCapturedMessageDuringCallbacks)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        auto* firstOwner = MakeGeom<RoomOwner>("first owner");
        auto* secondOwner = MakeGeom<RoomOwner>("second owner");
        firstOwner->Watched = secondOwner->Watched = event;
        event->m_pBaseGeom = firstOwner;
        event->m_Recipients.Add(11);
        event->m_Recipients.Add(22);
        event->m_Recipients.Add(33);
        firstOwner->OnSend = [&] { event->m_pBaseGeom = secondOwner; event->m_msgEnter = 99; };
        event->m_msgEnter = 0;
        event->SendRoomMessage(event->m_msgEnter);
        ASSERT_EQ(firstOwner->Notifications.size(), 1u);
        ASSERT_EQ(secondOwner->Notifications.size(), 2u);
        ExpectNotification(firstOwner->Notifications[0], 11, 0, nullptr, false);
        ExpectNotification(secondOwner->Notifications[0], 22, 0, nullptr, false);
        ExpectNotification(secondOwner->Notifications[1], 33, 0, nullptr, false);
    }
}
