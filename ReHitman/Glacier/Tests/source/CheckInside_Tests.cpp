#include <Glacier/EventBase/CCheckInside.h>
#include <BloodMoney/Game/OnLevel/ZMirrorIntact.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZCubeGrid.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZMirrorIntact;

    static_assert(sizeof(CCheckInside) == 0x4C);
    static_assert(std::is_convertible_v<CCheckInside*, CBaseEvent<ZGEOM>*>);
    static_assert(offsetof(CCheckInside, m_rObject) == 0x30);
    static_assert(offsetof(CCheckInside, m_rReceiver) == 0x34);
    static_assert(offsetof(CCheckInside, m_msgEnter) == 0x38);
    static_assert(offsetof(CCheckInside, m_msgLeave) == 0x3A);
    static_assert(offsetof(CCheckInside, m_bHideOwner) == 0x3C);
    static_assert(offsetof(CCheckInside, m_bUseCameraTarget) == 0x3D);
    static_assert(offsetof(CCheckInside, m_bReceiverIsList) == 0x3E);
    static_assert(offsetof(CCheckInside, m_bOnce) == 0x3F);
    static_assert(offsetof(CCheckInside, m_bNotifyInitialOutside) == 0x40);
    static_assert(offsetof(CCheckInside, m_rMainCamera) == 0x44);
    static_assert(offsetof(CCheckInside, m_msgGetFollowGeom) == 0x48);
    static_assert(offsetof(CCheckInside, m_bInside) == 0x4A);
    static_assert(offsetof(CCheckInside, m_bFirstCheck) == 0x4B);
    static_assert(std::is_same_v<decltype(&CCheckInside::SendInsideMessage), void (CCheckInside::*)(ZMSGID)>);
    static_assert(std::is_same_v<decltype(&CCheckInside::GetCheckObject), ZGEOM* (CCheckInside::*)()>);
    static_assert(std::is_same_v<decltype(&CCheckInside::IsInside), bool (CCheckInside::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&CCheckInside::CheckObjectInside), void (CCheckInside::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&CCheckInside::CheckListInside), void (CCheckInside::*)(ZLIST*)>);
    static_assert(sizeof(ZMirrorIntact) == 0x54);
    static_assert(std::is_convertible_v<ZMirrorIntact*, CCheckInside*>);
    static_assert(offsetof(ZMirrorIntact, m_rMirror) == 0x4C);
    static_assert(offsetof(ZMirrorIntact, m_bBroken) == 0x50);
    static_assert(offsetof(ZMirrorIntact, m_bHasShotActivate) == 0x51);

    class CheckInsideStream final : public ISerializerStream
    {
    public:
        CheckInsideStream() : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame) {}
        ~CheckInsideStream() override { ISerializerStream::End(); }
        bool IsSaving() const override { return false; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char*) override { ADD_FAILURE(); return ZToken(0); }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType) override { ADD_FAILURE(); }
        void ExchangeFooter(EPropertyType) override { ADD_FAILURE(); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
    };

    struct CheckInsideEmptyMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        CheckInsideEmptyMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(CheckInsideEmptyMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(CheckInsideEmptyMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(CheckInsideEmptyMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(CheckInsideEmptyMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(CheckInsideEmptyMaterials, Data);
        }
    };

    class CheckInsideRender final : public ZRender
    {
    public:
        CheckInsideRender() : ZRender(0, nullptr) {}
        void Flip() override {}
        void DrawMouse(int) override {}
        unsigned int GetCamera(int index) override
        {
            EXPECT_EQ(index, 0);
            ++Queries;
            return CameraReference;
        }
        ZREF CameraReference = 0;
        unsigned Queries = 0;
    };

    struct InsideNotification
    {
        ZREF Receiver;
        ZMSGID Message;
        ZREF Owner;
        bool Inside;
        bool First;
        bool Updating;
    };

    class CheckInsideGeom final : public ZSTDOBJ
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
        void Hide(bool value) override { Hidden.push_back(value); }
        void DispBound(bool value) override { Bounds.push_back(value); }
        void SendCommand(ZREF receiver, ZMSGID message, void* data) override
        {
            ASSERT_NE(Watched, nullptr);
            ASSERT_NE(data, nullptr);
            ASSERT_NE(reinterpret_cast<uintptr_t>(data), static_cast<uintptr_t>(GetRef()));
            ZREF owner = 0;
            std::memcpy(&owner, data, sizeof(owner));
            Notifications.push_back({receiver, message, owner, Watched->m_bInside,
                Watched->m_bFirstCheck, (Watched->m_lRoutCases & 8u) != 0});
            if (OnSend) OnSend();
        }
        void SendCommand(ZMSGID message, void* data, ZGEOM* caller) override
        {
            EXPECT_EQ(message, QueryMessage);
            EXPECT_EQ(caller, nullptr);
            ASSERT_NE(data, nullptr);
            ++Queries;
            // Always write the out parameter: native GetCheckObject does not initialize it.
            std::memcpy(data, &QueryResult, sizeof(QueryResult));
            if (OnQuery) OnQuery();
        }
        void SendCommand(ZGEOM*, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected pointer send"; }
        void SendCommandRecursive(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected recursive send"; }
        void SendCommandRecursive(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected recursive send"; }
        ZEventBase* FindEvent(const char* name) const override
        {
            EXPECT_STREQ(name, "ShotActivate");
            ++ShotQueries;
            return ShotEvent;
        }

        CCheckInside* Watched = nullptr;
        ZEventBase* ShotEvent = nullptr;
        mutable unsigned ShotQueries = 0;
        ZMSGID QueryMessage = 0;
        ZREF QueryResult = 0;
        unsigned Queries = 0;
        std::vector<InsideNotification> Notifications;
        std::vector<ZVector3> Points;
        std::vector<float> Tolerances;
        std::vector<bool> Hidden, Bounds;
        std::function<void()> OnCheck, OnSend, OnQuery;
    };

    class CheckInsideGrid final : public ZCubeGrid
    {
    public:
        using ZCubeGrid::ZCubeGrid;
        bool CheckPointInside(ZVector3&, float tolerance) override
        {
            ++Fallbacks;
            EXPECT_FLOAT_EQ(tolerance, -10.0f);
            return true;
        }
        unsigned Fallbacks = 0;
    };

    class CheckInsidePlayer final : public ZPlayer
    {
    public:
        using ZPlayer::ZPlayer;
        void ControlBody() override {}
    };

    class CheckInsideGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return {}; }
    };

    class CheckInsideProbe final : public CCheckInside
    {
    public:
        void Remove() override { ++Removals; }
        void SendInsideMessage(ZMSGID message) override
        {
            Messages.push_back(message);
            InsideAtSend.push_back(m_bInside);
            FirstAtSend.push_back(m_bFirstCheck);
            if (OnMessage) OnMessage();
        }
        unsigned Removals = 0;
        std::vector<ZMSGID> Messages;
        std::vector<bool> InsideAtSend, FirstAtSend;
        std::function<void()> OnMessage;
    };

    class CheckInsideTest : public Tests::EngineFixture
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
            PreviousGame = g_pGameData;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            PreviousContactSound = ZLNKWHANDS::m_MaterialProperty_SoundContact;
            PreviousSoundMaterial = ZLNKWHANDS::m_MaterialProperty_SoundMaterial;
            PreviousCutSequenceEnd = ZLNKWHANDS::s_msgCutSequenceEnd;
            PreviousStaticAnims = ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS;
            PreviousTrackLinks = ZLIST::m_TrackLinkObjectsInstance;
            PreviousGroupId = ZGROUP::m_Id;
            PreviousGroupMask = ZGROUP::m_Mask;
            PreviousListId = ZLIST::m_Id;
            PreviousListMask = ZLIST::m_Mask;
            PreviousGridId = ZCubeGrid::m_Id;
            PreviousGridMask = ZCubeGrid::m_Mask;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            // No scene hierarchy validation runs in EngineFixture. Zero masks would
            // misclassify ordinary owners as grids and ordinary objects as lists.
            ZGROUP::m_Id = ZGROUP::m_TypeId;
            ZGROUP::m_Mask = 0xFFFFFFFFu;
            ZLIST::m_Id = ZLIST::m_TypeId;
            ZLIST::m_Mask = 0xFFFFFFFFu;
            ZCubeGrid::m_Id = ZCubeGrid::m_TypeId;
            ZCubeGrid::m_Mask = 0xFFFFFFFFu;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 32, 65536, 4096, 8192);
            Game = ZUniMemory::New<CheckInsideGame>();
            g_pGameData = Game;
            Root = MakeGeom<ZGROUP>("check inside root");
            Owner = MakeGeom<CheckInsideGeom>("check inside owner");
            Target = MakeGeom<CheckInsideGeom>("check inside target");
            Other = MakeGeom<CheckInsideGeom>("check inside other");
            Receiver = MakeGeom<CheckInsideGeom>("check inside receiver");
            Camera = MakeGeom<CheckInsideGeom>("check inside camera");
            ZMessageResolver::ResolveAll();
            Activate = EngineData().RegisterZMsg("Activate", 0, __FILE__, __LINE__);
            Deactivate = EngineData().RegisterZMsg("DeActivate", 0, __FILE__, __LINE__);
        }

        void TearDown() override
        {
            for (auto* event : Events)
            {
                // Events borrow owners without joining their geom event lists.
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            // Child links used by the mirror test are non-owning fixture topology.
            // Geometry is destroyed separately, in reverse allocation order.
            for (auto* geom : Geoms)
                if (auto* group = dynamic_cast<ZGROUP*>(geom))
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
            while (!Geoms.empty()) DestroyLastGeom();
            ZLIST::m_TrackLinkObjectsInstance = PreviousTrackLinks;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
            ZLNKWHANDS::m_MaterialProperty_SoundContact = PreviousContactSound;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
            ZLNKWHANDS::s_msgCutSequenceEnd = PreviousCutSequenceEnd;
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS = PreviousStaticAnims;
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
            ZGROUP::m_Id = PreviousGroupId;
            ZGROUP::m_Mask = PreviousGroupMask;
            ZLIST::m_Id = PreviousListId;
            ZLIST::m_Mask = PreviousListMask;
            ZCubeGrid::m_Id = PreviousGridId;
            ZCubeGrid::m_Mask = PreviousGridMask;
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
                geom->m_pGroupFirst = nullptr;
                geom->m_pGroupLast = nullptr;
                geom->m_LightList = 0;
                geom->m_NrAttachGeom = 0;
            }
            if (Root) base->SetParent(Root->BaseGeom());
            Geoms.push_back(geom);
            return geom;
        }
        void Append(ZGROUP* parent, ZGEOM* child)
        {
            auto* base = child->BaseGeom();
            base->SetParent(parent->BaseGeom());
            base->SetPrev(parent->m_pGroupLast);
            base->SetNext(nullptr);
            if (parent->m_pGroupLast)
                parent->m_pGroupLast->SetNext(base);
            else
                parent->m_pGroupFirst = base;
            parent->m_pGroupLast = base;
            ++parent->m_NrAttachGeom;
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
        CCheckInside* Create(const char* alias = "CheckInside")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event) Events.push_back(event);
            return dynamic_cast<CCheckInside*>(event);
        }
        CheckInsideProbe* Probe()
        {
            const auto* info = ZBaseConRout::GetFactory().Find("CheckInside");
            if (!info) return nullptr;
            auto* event = ZBaseConRout::ZRoutCreator::Create::Do<CheckInsideProbe>(*info);
            if (event) Events.push_back(event);
            return event;
        }
        void Configure(CCheckInside* event)
        {
            event->m_pBaseGeom = Owner;
            event->m_rObject = Target->GetRef();
            event->m_rReceiver = Receiver->GetRef();
            event->m_msgEnter = 3101;
            event->m_msgLeave = 3102;
            event->m_bHideOwner = false;
            event->m_bUseCameraTarget = false;
            event->m_bReceiverIsList = false;
            event->m_bOnce = false;
            event->m_bNotifyInitialOutside = false;
            event->m_rMainCamera = Camera->GetRef();
            event->m_bInside = false;
            event->m_bFirstCheck = true;
            Owner->Watched = event;
            Camera->QueryMessage = event->m_msgGetFollowGeom;
        }
        ZMirrorIntact* Mirror()
        {
            auto* event = dynamic_cast<ZMirrorIntact*>(Create("MirrorIntact"));
            if (event)
            {
                Configure(event);
                event->m_rMirror = Other->GetRef();
            }
            return event;
        }
        template <typename T>
        static RTP::cNode* Property(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, const CCheckInside* event,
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
        void ExpectSend(size_t index, ZREF receiver, ZMSGID message, bool inside, bool first)
        {
            ASSERT_LT(index, Owner->Notifications.size());
            const auto& sent = Owner->Notifications[index];
            EXPECT_EQ(sent.Receiver, receiver);
            EXPECT_EQ(sent.Message, message);
            EXPECT_EQ(sent.Owner, Owner->GetRef());
            EXPECT_EQ(sent.Inside, inside);
            EXPECT_EQ(sent.First, first);
        }

        ZGROUP* Root = nullptr;
        CheckInsideGeom *Owner = nullptr, *Target = nullptr, *Other = nullptr;
        CheckInsideGeom *Receiver = nullptr, *Camera = nullptr;
        CheckInsideGame* Game = nullptr;
        ZMSGID Activate = 0, Deactivate = 0;

    private:
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        ZGameData* PreviousGame = nullptr;
        CheckInsideEmptyMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        TAudioPropertyID PreviousContactSound{}, PreviousSoundMaterial{};
        ZMSGID PreviousCutSequenceEnd = 0;
        bool PreviousStaticAnims = false;
        ZLIST* PreviousTrackLinks = nullptr;
        uint32_t PreviousGroupId = 0, PreviousGroupMask = 0;
        uint32_t PreviousDeleteType = 0, PreviousDirectRef = 0;
        uint32_t PreviousListId = 0, PreviousListMask = 0, PreviousGridId = 0, PreviousGridMask = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
    };

    TEST_F(CheckInsideTest, BothClassesHaveRealQualifiedAndShortFactoriesWithPcMetadata)
    {
        for (const char* name : {"CheckInside", "MirrorIntact"})
        {
            const bool mirror = std::strcmp(name, "MirrorIntact") == 0;
            const char* qualifiedName = mirror ? "ZGEOM_MirrorIntact" : "ZGEOM_CheckInside";
            const auto* shortInfo = ZBaseConRout::GetFactory().Find(name);
            const auto* qualified = ZBaseConRout::GetFactory().Find(qualifiedName);
            ASSERT_NE(shortInfo, nullptr);
            ASSERT_NE(qualified, nullptr);
            EXPECT_EQ(shortInfo->m_pCreator, qualified->m_pCreator);
            for (const char* alias : {name, qualifiedName})
            {
                auto* event = Create(alias);
                ASSERT_NE(event, nullptr);
                EXPECT_EQ(dynamic_cast<ZMirrorIntact*>(event) != nullptr, mirror);
                EXPECT_STREQ(event->EventName(), name);
                EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
                EXPECT_EQ(event->m_lRoutCases, 8u);
                EXPECT_EQ(event->m_lEventAllocSize, (mirror ? 0x54u : 0x4Cu) / 4);
                EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
                const auto* info = event->GetRoutClassInfo();
                ASSERT_NE(info, nullptr);
                EXPECT_STREQ(info->ClassInfoName(), qualifiedName);
                EXPECT_STREQ(info->RoutName(), name);
                EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
                EXPECT_EQ(info->m_lSize, mirror ? 0x54u : 0x4Cu);
                EXPECT_EQ(info->m_lPrio, 0);
                EXPECT_EQ(info->RoutCases(), 8u);
            }
        }
    }

    TEST_F(CheckInsideTest, PoisonedCheckInsideConstructorWritesOnlyNativeTailAndQueryMessage)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(event->m_bFirstCheck);
        EXPECT_EQ(event->m_msgGetFollowGeom,
            EngineData().RegisterZMsg("MainCameraControl_GetFollowGeom", 0, __FILE__, __LINE__));
        EXPECT_NE(event->m_msgGetFollowGeom, 0u);
        const auto* bytes = reinterpret_cast<const unsigned char*>(event);
        for (size_t offset = 0x30; offset < 0x48; ++offset)
            EXPECT_EQ(bytes[offset], 0xA5u) << offset;
    }

    TEST_F(CheckInsideTest, PoisonedMirrorConstructorPreservesMirrorReferenceAndPadding)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        auto* event = dynamic_cast<ZMirrorIntact*>(Create("MirrorIntact"));
        ASSERT_NE(event, nullptr);
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(event->m_bFirstCheck);
        EXPECT_FALSE(event->m_bBroken);
        EXPECT_FALSE(event->m_bHasShotActivate);
        const auto* bytes = reinterpret_cast<const unsigned char*>(event);
        for (size_t offset = 0x30; offset < 0x48; ++offset)
            EXPECT_EQ(bytes[offset], 0xA5u) << offset;
        for (size_t offset : {0x4Cu, 0x4Du, 0x4Eu, 0x4Fu, 0x52u, 0x53u})
            EXPECT_EQ(bytes[offset], 0xA5u) << offset;
    }

    TEST_F(CheckInsideTest, ElevenBasePropertiesMatchRawPcOrderFiltersTypesAndOffsets)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &CCheckInside::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_ZGEOMREF, event, &event->m_rObject, 0x30, 5);
        node = Property(node, &RTP::VirtualTables::Data_ZGEOMREF, event, &event->m_rReceiver, 0x34, 5);
        node = Property(node, &RTP::VirtualTables::Data_ZMsg, event, &event->m_msgEnter, 0x38, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZMsg, event, &event->m_msgLeave, 0x3A, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bHideOwner, 0x3C, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bUseCameraTarget, 0x3D, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bReceiverIsList, 0x3E, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bOnce, 0x3F, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bNotifyInitialOutside, 0x40, 1);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bInside, 0x4A, 2);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bFirstCheck, 0x4B, 2);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(CheckInsideTest, ThreeMirrorPropertiesHaveCheckInsideParentAndNativeFilters)
    {
        auto* event = Mirror();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZMirrorIntact::Info);
        EXPECT_EQ(info.Super, &CCheckInside::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_ZGEOMREF, event, &event->m_rMirror, 0x4C, 5);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bBroken, 0x50, 2);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bHasShotActivate, 0x51, 2);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(CheckInsideTest, PostLoadReadsMainCameraSceneReferenceAndReturnsTrue)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_rMainCamera = 0;
        EngineData().GetSceneCom()->SetVal("MainCamera", Camera->GetRef(), CCOM_TYPE_REF);
        CheckInsideStream stream;
        EXPECT_TRUE(static_cast<ZEventBase*>(event)->PostLoad(stream));
        EXPECT_EQ(event->m_rMainCamera, Camera->GetRef());
        EXPECT_EQ(Camera->Queries, 0u);
    }

    TEST_F(CheckInsideTest, PostLoadFallsBackToRendererCameraZeroOnlyWhenSceneReferenceIsZero)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        CheckInsideRender renderer;
        ASSERT_EQ(SysInterface().WindowFirst, &renderer);
        renderer.CameraReference = Other->GetRef();
        EngineData().GetSceneCom()->SetVal("MainCamera", 0, CCOM_TYPE_REF);
        CheckInsideStream stream;
        EXPECT_TRUE(event->PostLoad(stream));
        EXPECT_EQ(event->m_rMainCamera, Other->GetRef());
        EXPECT_EQ(renderer.Queries, 1u);

        EngineData().GetSceneCom()->SetVal("MainCamera", Camera->GetRef(), CCOM_TYPE_REF);
        EXPECT_TRUE(event->PostLoad(stream));
        EXPECT_EQ(event->m_rMainCamera, Camera->GetRef());
        EXPECT_EQ(renderer.Queries, 1u);

        EngineData().GetSceneCom()->SetVal("MainCamera", 0, CCOM_TYPE_REF);
        renderer.CameraReference = 0;
        EXPECT_TRUE(event->PostLoad(stream));
        EXPECT_EQ(event->m_rMainCamera, 0u);
        EXPECT_EQ(renderer.Queries, 2u);
    }

    TEST_F(CheckInsideTest, InitDefaultsObjectToPlayerAndListReceiverToTrackLinks)
    {
        auto* event = Probe();
        ASSERT_NE(event, nullptr);
        Configure(event);
        auto* player = MakeGeom<CheckInsidePlayer>("check inside player");
        auto* list = MakeGeom<ZLIST>("TrackLinkObjects");
        Game->SetPlayer(player, 0);
        Game->SetTrackLinkObjectList(list);
        event->m_rObject = 0;
        event->m_rReceiver = 0;
        event->m_bReceiverIsList = true;
        event->m_bHideOwner = true;
        event->Init();
        EXPECT_EQ(event->m_rObject, player->GetRef());
        EXPECT_EQ(event->m_rReceiver, list->GetRef());
        EXPECT_EQ(event->Removals, 0u);
        EXPECT_EQ(Owner->Hidden, (std::vector<bool>{true}));
        EXPECT_EQ(Owner->Bounds, (std::vector<bool>{true}));
    }

    TEST_F(CheckInsideTest, InitKeepsExplicitReferencesAndDoesNotDefaultNonListReceiver)
    {
        auto* event = Probe();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_rReceiver = 0;
        Game->SetTrackLinkObjectList(MakeGeom<ZLIST>("unused track links"));
        event->Init();
        EXPECT_EQ(event->m_rObject, Target->GetRef());
        EXPECT_EQ(event->m_rReceiver, 0u);
        EXPECT_EQ(event->Removals, 0u);
        EXPECT_TRUE(Owner->Hidden.empty());
        EXPECT_EQ(Owner->Bounds, (std::vector<bool>{true}));
    }

    TEST_F(CheckInsideTest, InitRemovesInvalidObjectButCameraModeRequiresCameraInstead)
    {
        auto* expired = MakeGeom<CheckInsideGeom>("expired check object");
        const ZREF expiredRef = expired->GetRef();
        DestroyLastGeom();
        ASSERT_EQ(ZGEOM::RefToPtr(expiredRef), nullptr);
        for (bool cameraMode : {false, true})
            for (bool valid : {false, true})
            {
                auto* event = Probe();
                ASSERT_NE(event, nullptr);
                Configure(event);
                event->m_bUseCameraTarget = cameraMode;
                event->m_rObject = valid && !cameraMode ? Target->GetRef() : expiredRef;
                event->m_rMainCamera = valid ? Camera->GetRef() : expiredRef;
                event->Init();
                EXPECT_EQ(event->Removals, valid ? 0u : 1u);
            }
        EXPECT_EQ(Camera->Queries, 0u);
        EXPECT_EQ(Owner->Bounds.size(), 2u);
    }

    TEST_F(CheckInsideTest, GetCheckObjectUsesReferenceOrWrittenCameraResultThenPlayerFallback)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        EXPECT_EQ(event->GetCheckObject(), Target);
        EXPECT_EQ(Camera->Queries, 0u);
        auto* player = MakeGeom<CheckInsidePlayer>("camera fallback player");
        Game->SetPlayer(player, 0);
        event->m_bUseCameraTarget = true;
        Camera->QueryResult = Other->GetRef();
        EXPECT_EQ(event->GetCheckObject(), Other);
        Camera->QueryResult = 0;
        EXPECT_EQ(event->GetCheckObject(), player);
        auto* expired = MakeGeom<CheckInsideGeom>("expired follow geom");
        Camera->QueryResult = expired->GetRef();
        DestroyLastGeom();
        EXPECT_EQ(event->GetCheckObject(), player);
        EXPECT_EQ(Camera->Queries, 3u);
    }

    TEST_F(CheckInsideTest, SingleChecksOwnerLocalCenterWithExactNegativeTenTolerance)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        Owner->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        Target->BaseGeom()->m_vPos = ZVector3(12, 23, 34);
        Target->BaseGeom()->m_vCen = ZVector3(1, 2, 3);
        EXPECT_TRUE(event->IsInside(Target));
        ASSERT_EQ(Owner->Points.size(), 1u);
        EXPECT_FLOAT_EQ(Owner->Points[0].x, 3.0f);
        EXPECT_FLOAT_EQ(Owner->Points[0].y, 5.0f);
        EXPECT_FLOAT_EQ(Owner->Points[0].z, 7.0f);
        EXPECT_EQ(Owner->Tolerances, (std::vector<float>{-10.0f}));
    }

    TEST_F(CheckInsideTest, GridSingleUsesNonvirtualLocalTestButListUsesGenericContainment)
    {
        auto* event = Probe();
        ASSERT_NE(event, nullptr);
        Configure(event);
        auto* grid = MakeGeom<CheckInsideGrid>("check inside grid");
        event->m_pBaseGeom = grid;
        EXPECT_FALSE(event->IsInside(Target));
        EXPECT_EQ(grid->Fallbacks, 0u);
        grid->SetSubBoxes(ZRawData{});
        EXPECT_TRUE(event->IsInside(Target));
        Target->BaseGeom()->m_vPos.x = 1000.0f;
        EXPECT_FALSE(event->IsInside(Target));
        EXPECT_EQ(grid->Fallbacks, 0u);
        auto* list = MakeGeom<ZLIST>("grid check list");
        list->AddGeom(Target);
        event->CheckListInside(list);
        EXPECT_EQ(grid->Fallbacks, 1u);
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(event->Messages, (std::vector<ZMSGID>{3101}));
    }

    TEST_F(CheckInsideTest, SingleTransitionsNotifyEdgesAndOnlyRequestedInitialOutside)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        Target->BaseGeom()->m_vPos.x = 10;
        event->TimeUpdate();
        EXPECT_TRUE(Owner->Notifications.empty());
        EXPECT_FALSE(event->m_bFirstCheck);
        Target->BaseGeom()->m_vPos.x = 0;
        event->TimeUpdate();
        event->TimeUpdate();
        Target->BaseGeom()->m_vPos.x = 10;
        event->TimeUpdate();
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectSend(0, Receiver->GetRef(), 3101, true, false);
        ExpectSend(1, Receiver->GetRef(), 3102, false, false);
        event->m_bFirstCheck = true;
        event->m_bNotifyInitialOutside = true;
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 3u);
        ExpectSend(2, Receiver->GetRef(), 3102, false, true);
    }

    TEST_F(CheckInsideTest, FirstCheckForcesEnterEvenWhenAlreadyInsideAndDispatchesVirtualSend)
    {
        auto* event = Probe();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_bInside = true;
        event->TimeUpdate();
        event->TimeUpdate();
        EXPECT_EQ(event->Messages, (std::vector<ZMSGID>{3101}));
        EXPECT_EQ(event->InsideAtSend, (std::vector<bool>{true}));
        EXPECT_EQ(event->FirstAtSend, (std::vector<bool>{true}));
        EXPECT_FALSE(event->m_bFirstCheck);
        EXPECT_TRUE(Owner->Notifications.empty());
    }

    TEST_F(CheckInsideTest, UnresolvedUpdateKeepsBothTransitionFlagsAndDoesNotCheckGeometry)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_rObject = 0;
        event->m_bInside = true;
        event->TimeUpdate();
        EXPECT_TRUE(event->m_bFirstCheck);
        EXPECT_TRUE(event->m_bInside);
        EXPECT_TRUE(Owner->Points.empty());
        EXPECT_TRUE(Owner->Notifications.empty());
    }

    TEST_F(CheckInsideTest, ListStopsAtFirstInsideAndIgnoresInitialOutsideNotificationFlag)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        auto* list = MakeGeom<ZLIST>("checked object list");
        list->AddGeom(Target);
        list->AddGeom(Other);
        event->m_rObject = list->GetRef();
        event->m_bNotifyInitialOutside = true;
        Target->BaseGeom()->m_vPos.x = 10;
        Other->BaseGeom()->m_vPos.x = 20;
        event->TimeUpdate();
        EXPECT_TRUE(Owner->Notifications.empty());
        EXPECT_FALSE(event->m_bFirstCheck);
        Target->BaseGeom()->m_vPos.x = 0;
        Owner->Points.clear();
        event->TimeUpdate();
        ASSERT_EQ(Owner->Points.size(), 1u);
        event->TimeUpdate();
        Target->BaseGeom()->m_vPos.x = 10;
        event->TimeUpdate();
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectSend(0, Receiver->GetRef(), 3101, true, false);
        ExpectSend(1, Receiver->GetRef(), 3102, false, false);
    }

    TEST_F(CheckInsideTest, EmptyListLeavesOnlyIfPreviouslyInsideAndFirstInsideListForcesEnter)
    {
        auto* event = Probe();
        ASSERT_NE(event, nullptr);
        Configure(event);
        auto* list = MakeGeom<ZLIST>("empty check list");
        event->m_bNotifyInitialOutside = true;
        event->CheckListInside(list);
        EXPECT_TRUE(event->Messages.empty());
        event->m_bInside = true;
        event->CheckListInside(list);
        EXPECT_EQ(event->Messages, (std::vector<ZMSGID>{3102}));
        EXPECT_FALSE(event->m_bInside);
        list->AddGeom(Target);
        event->m_bInside = true;
        event->CheckListInside(list);
        EXPECT_EQ(event->Messages, (std::vector<ZMSGID>{3102, 3101}));
        EXPECT_TRUE(event->m_bFirstCheck);
    }

    TEST_F(CheckInsideTest, SendInsideMessageUnresolvedReceiverNeedsNoOwnerAndHasNoOnceEffect)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_rReceiver = 0;
        event->m_pBaseGeom = nullptr;
        event->m_bOnce = true;
        event->m_bFirstCheck = false;
        event->ActivateTimeUpdate(0);
        EXPECT_NO_THROW(event->SendInsideMessage(3101));
        EXPECT_NE(event->m_lRoutCases & 8u, 0u);
        EXPECT_TRUE(Owner->Notifications.empty());
    }

    TEST_F(CheckInsideTest, ReceiverListSendsReferencesFromOwnerInOrderWithOwnerPointerPayload)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        auto* list = MakeGeom<ZLIST>("notification list");
        list->AddGeom(Receiver);
        list->AddGeom(Other);
        event->m_rReceiver = list->GetRef();
        event->m_bReceiverIsList = true;
        event->SendInsideMessage(0);
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectSend(0, Receiver->GetRef(), 0, false, true);
        ExpectSend(1, Other->GetRef(), 0, false, true);
    }

    TEST_F(CheckInsideTest, ListFlagOnOrdinaryReceiverStillUsesSingleReferenceSend)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_bReceiverIsList = true;
        event->SendInsideMessage(3101);
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectSend(0, Receiver->GetRef(), 3101, false, true);
    }

    TEST_F(CheckInsideTest, OnceKeepsFirstNotificationActiveAndDeactivatesOnlyAfterLaterCallback)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_bOnce = true;
        event->ActivateTimeUpdate(0);
        event->TimeUpdate();
        EXPECT_NE(event->m_lRoutCases & 8u, 0u);
        Target->BaseGeom()->m_vPos.x = 10;
        event->TimeUpdate();
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        EXPECT_TRUE(Owner->Notifications[0].Updating);
        EXPECT_TRUE(Owner->Notifications[1].Updating);
        EXPECT_EQ(event->m_lRoutCases & 8u, 0u);
    }

    TEST_F(CheckInsideTest, OnceDecisionReloadsFlagsChangedBySendCallback)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_bFirstCheck = false;
        event->m_bOnce = true;
        Owner->OnSend = [event] { event->m_bOnce = false; };
        event->SendInsideMessage(3101);
        EXPECT_NE(event->m_lRoutCases & 8u, 0u);
        Owner->OnSend = [event] { event->m_bOnce = true; event->m_bFirstCheck = true; };
        event->SendInsideMessage(3101);
        EXPECT_NE(event->m_lRoutCases & 8u, 0u);
        Owner->OnSend = [event] { event->m_bFirstCheck = false; };
        event->SendInsideMessage(3101);
        EXPECT_EQ(event->m_lRoutCases & 8u, 0u);
    }

    TEST_F(CheckInsideTest, ResolvedEmptyReceiverListStillAppliesOnceAfterIteration)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->m_rReceiver = MakeGeom<ZLIST>("empty receiver list")->GetRef();
        event->m_bReceiverIsList = true;
        event->m_bOnce = true;
        event->m_bFirstCheck = false;
        event->SendInsideMessage(3101);
        EXPECT_TRUE(Owner->Notifications.empty());
        EXPECT_EQ(event->m_lRoutCases & 8u, 0u);
    }

    TEST_F(CheckInsideTest, CallbackStateIsNotOverwrittenExceptSuccessfulUpdateClearsFirst)
    {
        auto* event = Probe();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->OnMessage = [event] { event->m_bInside = false; event->m_bFirstCheck = true; };
        event->TimeUpdate();
        EXPECT_FALSE(event->m_bInside);
        EXPECT_FALSE(event->m_bFirstCheck);
        EXPECT_EQ(event->Messages, (std::vector<ZMSGID>{3101}));
        event->TimeUpdate();
        EXPECT_EQ(event->Messages, (std::vector<ZMSGID>{3101, 3101}));
    }

    TEST_F(CheckInsideTest, RegisteredCommandsRearmFirstAndTimeUpdatesWithoutImmediateCheck)
    {
        auto* event = Probe();
        ASSERT_NE(event, nullptr);
        Configure(event);
        event->Init();
        ASSERT_NE(Activate, 0u);
        ASSERT_NE(Deactivate, 0u);
        ASSERT_NE(Activate, Deactivate);
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        EXPECT_EQ(event->m_lRoutCases & 8u, 0u);
        event->m_bFirstCheck = false;
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        EXPECT_NE(event->m_lRoutCases & 8u, 0u);
        EXPECT_TRUE(event->m_bFirstCheck);
        EXPECT_TRUE(Owner->Points.empty());
        EXPECT_TRUE(event->Messages.empty());
        const auto unknown = EngineData().RegisterZMsg("CheckInside unknown", 0, __FILE__, __LINE__);
        EXPECT_EQ(event->Command(unknown, nullptr), 0);
        EXPECT_NE(event->m_lRoutCases & 8u, 0u);
    }

    TEST_F(CheckInsideTest, MirrorInitLatchesShotPresenceWithoutResettingExistingFlags)
    {
        auto* event = Mirror();
        ASSERT_NE(event, nullptr);
        event->Init2();
        EXPECT_FALSE(event->m_bHasShotActivate);
        Other->ShotEvent = event;
        event->Init2();
        EXPECT_TRUE(event->m_bHasShotActivate);
        Other->ShotEvent = nullptr;
        event->m_bBroken = true;
        event->Init2();
        EXPECT_TRUE(event->m_bHasShotActivate);
        EXPECT_TRUE(event->m_bBroken);
    }

    TEST_F(CheckInsideTest, MirrorFindsShotActivateOnImmediateGroupChildAndLatchesItsRemoval)
    {
        auto* event = Mirror();
        ASSERT_NE(event, nullptr);
        auto* group = MakeGeom<ZGROUP>("mirror group");
        ASSERT_TRUE(group->IsDerivedFrom<ZGROUP>());
        Append(group, Target);
        Append(group, Other);
        event->m_rMirror = group->GetRef();
        Other->ShotEvent = event;
        event->Init2();
        EXPECT_TRUE(event->m_bHasShotActivate);
        EXPECT_EQ(Target->ShotQueries, 1u);
        EXPECT_EQ(Other->ShotQueries, 1u);
        event->SendInsideMessage(2085);
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectSend(0, Receiver->GetRef(), 2085, false, true);
        Other->ShotEvent = nullptr;
        event->SendInsideMessage(2085);
        EXPECT_TRUE(event->m_bBroken);
        EXPECT_EQ(Owner->Notifications.size(), 1u);
        EXPECT_EQ(Target->ShotQueries, 3u);
        EXPECT_EQ(Other->ShotQueries, 3u);
    }

    TEST_F(CheckInsideTest, Mirror2085LatchesBrokenWhenShotDisappearsAndSuppressesLater2085)
    {
        auto* event = Mirror();
        ASSERT_NE(event, nullptr);
        Other->ShotEvent = event;
        event->Init2();
        event->SendInsideMessage(2085);
        ASSERT_EQ(Owner->Notifications.size(), 1u);
        ExpectSend(0, Receiver->GetRef(), 2085, false, true);
        Other->ShotEvent = nullptr;
        event->SendInsideMessage(2085);
        EXPECT_TRUE(event->m_bBroken);
        EXPECT_EQ(Owner->Notifications.size(), 1u);
        const auto queries = Other->ShotQueries;
        Other->ShotEvent = event;
        event->SendInsideMessage(2085);
        EXPECT_EQ(Other->ShotQueries, queries);
        EXPECT_EQ(Owner->Notifications.size(), 1u);
        event->SendInsideMessage(2086);
        ASSERT_EQ(Owner->Notifications.size(), 2u);
        ExpectSend(1, Receiver->GetRef(), 2086, false, true);
    }

    TEST_F(CheckInsideTest, Mirror2085GuardRequiresBothReferenceAndLatchedShotFlag)
    {
        auto* event = Mirror();
        ASSERT_NE(event, nullptr);
        event->m_bBroken = true;
        event->SendInsideMessage(2085);
        EXPECT_EQ(Other->ShotQueries, 0u);
        EXPECT_EQ(Owner->Notifications.size(), 1u);
        event->m_bHasShotActivate = true;
        event->m_rMirror = 0;
        event->SendInsideMessage(2085);
        EXPECT_EQ(Other->ShotQueries, 0u);
        EXPECT_EQ(Owner->Notifications.size(), 2u);
    }

    TEST_F(CheckInsideTest, MirrorSuppressionDoesNotApplyBaseOnceButOrdinaryMessageDoes)
    {
        auto* event = Mirror();
        ASSERT_NE(event, nullptr);
        event->m_bHasShotActivate = true;
        event->m_bOnce = true;
        event->m_bFirstCheck = false;
        event->SendInsideMessage(2085);
        EXPECT_TRUE(event->m_bBroken);
        EXPECT_TRUE(Owner->Notifications.empty());
        EXPECT_NE(event->m_lRoutCases & 8u, 0u);
        event->SendInsideMessage(3102);
        EXPECT_EQ(Owner->Notifications.size(), 1u);
        EXPECT_EQ(event->m_lRoutCases & 8u, 0u);
    }
}
