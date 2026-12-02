#include <BloodMoney/Game/ZKnifeThrower.h>
#include <BloodMoney/Game/ZNotorietyPapers.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Physics/CRigidBody.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZEngineGeomControl.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/ZOctreeCompiled.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/CObjectInfo.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZKnifeThrower) == 0x68);
    static_assert(sizeof(ZNotorietyPapers) == 0x30);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZKnifeThrower>);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZNotorietyPapers>);
    static_assert(offsetof(ZKnifeThrower, m_vDirection) == 0x30);
    static_assert(offsetof(ZKnifeThrower, m_rOwner) == 0x3C);
    static_assert(offsetof(ZKnifeThrower, m_fMoveAngle) == 0x40);
    static_assert(offsetof(ZKnifeThrower, m_fMoveStep) == 0x44);
    static_assert(offsetof(ZKnifeThrower, m_vTarget) == 0x48);
    static_assert(offsetof(ZKnifeThrower, m_vStartPos) == 0x54);
    static_assert(offsetof(ZKnifeThrower, m_iSpinAxisOffset) == 0x60);
    static_assert(offsetof(ZKnifeThrower, m_pCrowd) == 0x64);

    void ExpectVector(const ZVector3& actual, const ZVector3& expected, float tolerance = 0.00001f)
    {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }

    template <typename T> struct KnifeSavedValue
    {
        explicit KnifeSavedValue(T& value) : Value(value), Previous(value) {}
        ~KnifeSavedValue() { Value = Previous; }
        T& Value;
        T Previous;
    };

    struct KnifeRigidTrace
    {
        ZMSGID Activate = 0, SetMaterial = 0, SendImpactEvent = 0, SetVelocity = 0;
        std::vector<ZMSGID> Commands;
        uint32_t Material = 0;
        bool Impact = true;
        SRigidBodyVelocity Velocity{};
    };
    KnifeRigidTrace* ActiveKnifeRigidTrace = nullptr;

    // Observe the caller's contract through real factory/arena/Call dispatch, not the solver.
    // No fields or slots are added to the native CRigidBody layout.
    class KnifeRigidCommandSpy final : public CRigidBody
    {
    public:
        void Init() override {}
        int32_t Command(ZMSGID command, ZDATA data) override
        {
            auto* trace = ActiveKnifeRigidTrace;
            if (!trace) return 0;
            trace->Commands.push_back(command);
            if (command == trace->Activate)
                EXPECT_EQ(data, nullptr);
            else
            {
                EXPECT_NE(data, nullptr);
                if (!data) return 0;
                if (command == trace->SetMaterial)
                    trace->Material = *static_cast<const uint32_t*>(data);
                else if (command == trace->SendImpactEvent)
                    trace->Impact = *static_cast<const bool*>(data);
                else if (command == trace->SetVelocity)
                    trace->Velocity = *static_cast<const SRigidBodyVelocity*>(data);
                else
                    ADD_FAILURE() << "Unexpected rigid-body command " << command;
            }
            return 0;
        }
    };
    static_assert(sizeof(KnifeRigidCommandSpy) == sizeof(CRigidBody));

    class ZKnifeThrowerTest : public Tests::EngineFixture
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
            PreviousSerializationClass = RTP::GetSerializationClassContext();
            PreviousSerializationProperty = RTP::GetSerializationPropertyContext();
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZEngineGeomControl::GetInstance().SetChangeDetection(false);
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().DeltaFrameTime = 0.0f;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 64, 0x40000, 4096, 0x10000);
            Root = MakeGeom<ZROOM>("ROOT");
            Host = MakeGeom<ZSTDOBJ>("knife test host");
            ASSERT_NE(Root, nullptr);
            ASSERT_NE(Host, nullptr);
            EngineData().m_pRoot = Root;
            Link(*Root, *Host);
            Host->BaseGeom()->m_vPos = {11, 22, 33};
        }

        void ReleaseScene()
        {
            for (auto* event : Events) event->Delete();
            Events.clear();
            EngineData().m_pRoot = nullptr;
            // Break borrowed hierarchy links before individually deleting arena-owned geoms.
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
            Geoms.clear();
        }

        void TearDown() override
        {
            ReleaseScene();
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
            context.Name = PreviousSerializationClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousSerializationProperty);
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

        template <typename T> T* Event(const char* alias, ZGEOM* host = nullptr)
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* typed = dynamic_cast<T*>(event);
            if (typed && host) host->AttachEvent(*typed);
            return typed;
        }

        ZKnifeThrower* Knife()
        {
            auto* knife = Event<ZKnifeThrower>("KnifeThrower", Host);
            if (knife)
            {
                knife->m_rOwner = 0;
                knife->m_fMoveAngle = 0.0f;
                knife->m_fMoveStep = 7.0f;
                knife->m_iSpinAxisOffset = 3;
                knife->m_pCrowd = nullptr;
            }
            return knife;
        }

        template <typename T> void ExpectConstructorMetadata(const char* alias)
        {
            const auto* info = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(info, nullptr);
            alignas(T) unsigned char storage[sizeof(T)];
            std::memset(storage, 0xA5, sizeof(storage));
            auto* event = znew_placement<T>(reinterpret_cast<T*>(storage));
            event->InitBaseConRout(info);
            // AllocEventRam stamps this before construction; it must not be value-zeroed.
            EXPECT_EQ(event->m_lEventAllocSize, 0xA5A5u);
            EXPECT_EQ(event->GetRoutClassInfo(), info);
            EXPECT_EQ(event->m_lRoutCases, info->RoutCases());
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
            event->~T();
        }

        ZROOM* Root = nullptr;
        ZSTDOBJ* Host = nullptr;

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
        const char* PreviousSerializationClass = nullptr;
        const char* PreviousSerializationProperty = nullptr;
    };

    // Real game construction and ownership cleanup, following GameEventsRTTI_Tests.cpp.
    class KnifeProfileGame
    {
    public:
        KnifeProfileGame() : Storage{} { znew_placement(&Data); }
        ~KnifeProfileGame()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menus)
            {
                if (menus->m_pHM3MenuFactory)
                {
                    auto*& online = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(online));
                    online = nullptr;
                }
                for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menus->m_apMenuFactory[i];
                    if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(ZHM3GameData)];
            ZHM3GameData Data;
        };
    };

    class ZKnifeThrowerGameTest : public ZKnifeThrowerTest
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousKeep = ZHM3SaveBase::s_bKeepSave;
            PreviousLoading = ZHM3SaveBase::s_bLoadingSaveGame;
            PreviousNumSaves = ZHM3SaveBase::s_iNumOfSaves;
            for (int i = 0; i < 3; ++i) PreviousSaveInfo[i] = ZHM3SaveBase::s_aGameInfo[i];
            ZKnifeThrowerTest::SetUp();
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<KnifeProfileGame>();
            Game->Data.m_LevelLinking.m_sProfile = {};
        }
        void TearDown() override
        {
            // Geom/item destructors need the live game; game destruction needs the live engine.
            ReleaseScene();
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZHM3SaveBase::s_bKeepSave = PreviousKeep;
            ZHM3SaveBase::s_bLoadingSaveGame = PreviousLoading;
            ZHM3SaveBase::s_iNumOfSaves = PreviousNumSaves;
            for (int i = 0; i < 3; ++i) ZHM3SaveBase::s_aGameInfo[i] = PreviousSaveInfo[i];
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            ZKnifeThrowerTest::TearDown();
        }
        void ExpectRigidActivation(bool sendImpact)
        {
            ASSERT_TRUE(ZItem::CanAllocateItemTables());
            auto* item = MakeGeom<ZItem>("rigid activation item");
            auto* itemTemplate = MakeGeom<ZItemTemplate>("rigid activation template");
            auto* parent = MakeGeom<ZGROUP>("rigid activation parent");
            ASSERT_NE(item, nullptr);
            ASSERT_NE(itemTemplate, nullptr);
            ASSERT_NE(parent, nullptr);
            Link(*Root, *parent);
            Link(*parent, *item);
            parent->BaseGeom()->m_vPos = {100, 200, 300};
            item->BaseGeom()->m_vPos = {11, -7, 3};
            const ZMat3x3 matrix(0, 1, 0, -1, 0, 0, 0, 0, 1);
            item->BaseGeom()->m_mMat = matrix;
            item->m_rItemTemplate = itemTemplate->GetRef();
            itemTemplate->m_rMaterial = 0x1234ABCDu;
            itemTemplate->m_bSendImpactEvent = sendImpact;

            // Real empty material database required by the native CRigidBody constructor.
            struct MaterialStream
            {
                BS_Runtime::SRoot Root{};
                BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
                BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
                BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
                BS_Runtime::ZStringDB Strings{};
                BS_Runtime::ZStream Data{};
            } stream;
            stream.Root.m_MaterialDefinition.Offset = offsetof(MaterialStream, Materials);
            stream.Root.m_PropertyDefinition.Offset = offsetof(MaterialStream, Properties);
            stream.Root.m_EnumDefinition.Offset = offsetof(MaterialStream, Enums);
            stream.Root.m_StringDB.Offset = offsetof(MaterialStream, Strings);
            stream.Root.m_MaterialData.Offset = offsetof(MaterialStream, Data);
            KnifeSavedValue savedMaterials(BS_Runtime::ZMaterialDescriptionDB::m_Instance);
            BS_Runtime::ZMaterialDescriptionDB materials;
            materials.Init(reinterpret_cast<uint8_t*>(&stream));
            KnifeSavedValue savedSoundMaterial(CRigidBody::m_MaterialProperty_SoundMaterial);
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &materials;

            KnifeRigidTrace trace;
            trace.Activate = EngineData().RegisterZMsg("Activate", 0, __FILE__, __LINE__);
            trace.SetMaterial = EngineData().RegisterZMsg("SetMaterial", 0, __FILE__, __LINE__);
            trace.SendImpactEvent = EngineData().RegisterZMsg("SendImpactEvent", 0, __FILE__, __LINE__);
            trace.SetVelocity = EngineData().RegisterZMsg("SetVelocity", 0, __FILE__, __LINE__);
            KnifeSavedValue savedTrace(ActiveKnifeRigidTrace);
            ActiveKnifeRigidTrace = &trace;
            auto* producer = ZBaseConRout::GetFactory().Find("ZGEOM_QRigidBody");
            ASSERT_NE(producer, nullptr);
            ASSERT_EQ(producer->Size(), sizeof(KnifeRigidCommandSpy));
            KnifeSavedValue savedCreator(producer->m_pCreator);
            producer->m_pCreator = [](const ZROUTCLASSINFO& info) -> ZBaseConRout*
            {
                return ZBaseConRout::ZRoutCreator::Create::Do<KnifeRigidCommandSpy>(info);
            };
            // Init-only is a working status; the spy deliberately excludes solver initialization.
            KnifeSavedValue savedStatus(ZEventBase::m_DefaultStatus);
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_Init;
            EXPECT_EQ(item->FindEvent("QRigidBody"), nullptr);
            EXPECT_EQ(ZKnifeThrower::ActivateRigidBody(item), 1);
            auto* body = dynamic_cast<KnifeRigidCommandSpy*>(item->FindEvent("QRigidBody"));
            ASSERT_NE(body, nullptr);
            EXPECT_EQ(body->GetRoutClassInfo(), producer);
            EXPECT_EQ(body->m_pBaseGeom, item);
            EXPECT_EQ(body->ZEventBase::m_Status, ZEventBase::STATUS_Init);
            EXPECT_EQ(ZEventBase::RefToPtr(body->GetRef()), body);
            const std::vector<ZMSGID> expected = sendImpact
                ? std::vector<ZMSGID>{trace.Activate, trace.SetMaterial, trace.SetVelocity}
                : std::vector<ZMSGID>{trace.Activate, trace.SetMaterial, trace.SendImpactEvent, trace.SetVelocity};
            EXPECT_EQ(trace.Commands, expected);
            EXPECT_EQ(trace.Material, 0x1234ABCDu);
            EXPECT_EQ(trace.Impact, sendImpact);
            EXPECT_FLOAT_EQ(trace.Velocity.m_fTime, 0.017999999f);
            ExpectVector(trace.Velocity.m_vOldPos, {111, 193, 303});
            ExpectVector(trace.Velocity.m_vPos, {111, 193.018f, 303});
            for (size_t i = 0; i < 9; ++i)
            {
                SCOPED_TRACE(i);
                EXPECT_FLOAT_EQ(trace.Velocity.m_mOldMat.data[i], matrix.data[i]);
                EXPECT_FLOAT_EQ(trace.Velocity.m_mMat.data[i], matrix.data[i]);
            }
            ExpectVector(item->BaseGeom()->m_vPos, {11, -7, 3});
            body->Delete();
            EXPECT_EQ(item->FindEvent("QRigidBody"), nullptr);
        }

        KnifeProfileGame* Game = nullptr;

    private:
        CConfiguration* Configuration = nullptr;
        ZGameData* PreviousGame = nullptr;
        bool PreviousKeep = false;
        bool PreviousLoading = false;
        int PreviousNumSaves = 0;
        SGameInfo PreviousSaveInfo[3];
    };

    class ZNotorietyPapersTest : public ZKnifeThrowerGameTest {};

    TEST_F(ZKnifeThrowerTest, FactoryAliasesExposeNativeMetadataAndArenaSize)
    {
        for (const char* alias : {"KnifeThrower", "ZGEOM_KnifeThrower"})
        {
            SCOPED_TRACE(alias);
            const auto* info = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_KnifeThrower");
            EXPECT_STREQ(info->RoutName(), "KnifeThrower");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->Size(), 0x68u);
            EXPECT_EQ(info->RoutCases(), 48u);
            EXPECT_EQ(info->m_lPrio, 0);
            auto* knife = Event<ZKnifeThrower>(alias);
            ASSERT_NE(knife, nullptr);
            EXPECT_EQ(knife->GetRoutClassInfo(), info);
            EXPECT_EQ(knife->m_lRoutCases, 48u);
            EXPECT_EQ(knife->m_lEventAllocSize, 26u);
            EXPECT_EQ(knife->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_STREQ(knife->EventName(), "KnifeThrower");
            EXPECT_EQ(ZEventBase::RefToPtr(knife->GetRef()), knife);
            EXPECT_EQ(knife->m_pBaseGeom, nullptr);
        }
    }

    TEST_F(ZKnifeThrowerTest, ConstructorsPreservePreallocatedEventMetadata)
    {
        ExpectConstructorMetadata<ZKnifeThrower>("KnifeThrower");
        ExpectConstructorMetadata<ZNotorietyPapers>("NotorietyPapers");
    }

    TEST_F(ZKnifeThrowerTest, EightAnonymousPropertiesUseSerializableRelativeOffsets)
    {
        auto* knife = Knife();
        ASSERT_NE(knife, nullptr);
        const auto& info = knife->GetProperties();
        EXPECT_EQ(&info, &ZKnifeThrower::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        const auto delta = reinterpret_cast<const uint8_t*>(static_cast<ZSerializableBase*>(knife))
            - reinterpret_cast<const uint8_t*>(knife);
        ASSERT_EQ(delta, 4);
        struct Property { uintptr_t Offset; const void* Type; };
        using namespace RTP::VirtualTables;
        const Property expected[] = {
            {0x30, &Data_float_3}, {0x3C, &Data_ZGEOMREF},
            {0x40, &Data_float}, {0x44, &Data_float},
            {0x48, &Data_float_3}, {0x54, &Data_float_3},
            {0x60, &Data_uchar}, {0x64, &Data_ZGEOM_ptr}
        };
        auto* node = info.First;
        EXPECT_EQ(node, ZKnifeThrower::PropertyList());
        for (const auto& property : expected)
        {
            SCOPED_TRACE(property.Offset);
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 2u);
            const auto* bytes = reinterpret_cast<const uint8_t*>(node);
            const void* type = nullptr;
            uintptr_t offset = 0;
            std::memcpy(&type, bytes + offsetof(RTP::ZDataProperty<int>, m_VirtualTable), sizeof(type));
            std::memcpy(&offset, bytes + offsetof(RTP::ZDataProperty<int>, m_Offset), sizeof(offset));
            EXPECT_EQ(type, property.Type);
            EXPECT_EQ(offset, property.Offset - delta);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZKnifeThrowerTest, InitResetsFlightAndSpinAndResolvesOrClearsSceneCrowd)
    {
        auto* knife = Knife();
        ASSERT_NE(knife, nullptr);
        auto* crowd = MakeGeom<ZGROUP>("crowd reference");
        ASSERT_NE(crowd, nullptr);
        knife->m_rOwner = Host->GetRef();
        knife->m_fMoveAngle = 0.25f;
        knife->m_vTarget = {3, 4, 5};
        EngineData().GetSceneCom()->SetVal("rCrowd", static_cast<int>(crowd->GetRef()), CCOM_TYPE_GEOMREF);
        knife->Init();
        EXPECT_FLOAT_EQ(knife->m_fMoveStep, 0.0f);
        EXPECT_EQ(knife->m_iSpinAxisOffset, 6u);
        EXPECT_EQ(knife->m_pCrowd, crowd);
        EXPECT_EQ(knife->m_rOwner, Host->GetRef());
        EXPECT_FLOAT_EQ(knife->m_fMoveAngle, 0.25f);
        ExpectVector(knife->m_vTarget, {3, 4, 5});
        EngineData().GetSceneCom()->SetVal("rCrowd", 0, CCOM_TYPE_GEOMREF);
        knife->m_fMoveStep = 9.0f;
        knife->m_iSpinAxisOffset = 3;
        knife->Init();
        EXPECT_FLOAT_EQ(knife->m_fMoveStep, 0.0f);
        EXPECT_EQ(knife->m_iSpinAxisOffset, 6u);
        EXPECT_EQ(knife->m_pCrowd, nullptr);
    }

    TEST_F(ZKnifeThrowerGameTest, InitDisablesRealItemPickupAction)
    {
        ASSERT_TRUE(ZItem::CanAllocateItemTables());
        auto* item = MakeGeom<ZItem>("throwable item");
        auto* itemTemplate = MakeGeom<ZItemTemplate>("throwable template");
        ASSERT_NE(item, nullptr);
        ASSERT_NE(itemTemplate, nullptr);
        itemTemplate->SetItemHands(IH_ONEHANDED);
        item->m_rItemTemplate = itemTemplate->GetRef();
        auto* action = Event<ZAction>("Action", item);
        ASSERT_NE(action, nullptr);
        action->Initialize("Pickup", "Pickup", AT_PICKUP, 0, 0, 200, 5, itemTemplate->GetRef());
        action->Show();
        ASSERT_EQ(item->GetAction(AT_PICKUP), action);
        bool visible = false;
        action->GetVisible(visible);
        ASSERT_TRUE(visible);
        auto* knife = Event<ZKnifeThrower>("KnifeThrower", item);
        ASSERT_NE(knife, nullptr);
        EngineData().GetSceneCom()->SetVal("rCrowd", 0, CCOM_TYPE_GEOMREF);
        knife->Init();
        action->GetVisible(visible);
        EXPECT_FALSE(visible);
        EXPECT_EQ(action->m_lActionControl & 1u, 1u);
        EXPECT_EQ(knife->m_iSpinAxisOffset, 6u);
        EXPECT_FLOAT_EQ(knife->m_fMoveStep, 0.0f);
        EXPECT_EQ(knife->m_pCrowd, nullptr);
    }

    TEST_F(ZKnifeThrowerGameTest, ActivateRigidBodySendsCommandsInOrderWithImpactDisabled)
    {
        ExpectRigidActivation(false);
    }

    TEST_F(ZKnifeThrowerGameTest, ActivateRigidBodyOmitsImpactOverrideWhenTemplateEnablesIt)
    {
        ExpectRigidActivation(true);
    }

    TEST_F(ZKnifeThrowerTest, InitializeThrowUsesRootStartAndUnnormalizedCrossProductBasis)
    {
        auto* knife = Knife();
        ASSERT_NE(knife, nullptr);
        auto* intermediate = MakeGeom<ZGROUP>("translated knife parent");
        ASSERT_NE(intermediate, nullptr);
        // Native SetRootTM assumes the top-level ROOT transform is identity.
        ASSERT_EQ(Root->FirstChild(), Host->BaseGeom());
        ASSERT_EQ(Root->LastChild(), Host->BaseGeom());
        ASSERT_EQ(Root->ChildCount(), 1u);
        Root->m_pGroupFirst = Root->m_pGroupLast = nullptr;
        Root->m_NrAttachGeom = 0;
        Host->BaseGeom()->SetParent(nullptr);
        Host->BaseGeom()->SetPrev(nullptr);
        Host->BaseGeom()->SetNext(nullptr);
        Link(*Root, *intermediate);
        Link(*intermediate, *Host);
        intermediate->BaseGeom()->m_vPos = {100, 200, 300};
        EXPECT_EQ(Root->FirstChild(), intermediate->BaseGeom());
        EXPECT_EQ(Root->LastChild(), intermediate->BaseGeom());
        EXPECT_EQ(Root->ChildCount(), 1u);
        EXPECT_EQ(intermediate->FirstChild(), Host->BaseGeom());
        EXPECT_EQ(intermediate->LastChild(), Host->BaseGeom());
        EXPECT_EQ(intermediate->ChildCount(), 1u);
        const ZVector3 start(111, 222, 333);
        const ZVector3 target(114, 226, 345); // direction (3,4,12)/13, distance 13
        ZVector3 before;
        Host->GetRootPoint(before);
        ExpectVector(before, start);
        knife->InitializeThrow(target);
        ExpectVector(knife->m_vStartPos, start);
        ExpectVector(knife->m_vTarget, target);
        ExpectVector(knife->m_vDirection, {3.0f / 13, 4.0f / 13, 12.0f / 13});
        ZMat3x3 matrix;
        ZVector3 position;
        Host->GetRootTM(matrix, position);
        ExpectVector(position, start);
        ExpectVector(Host->BaseGeom()->m_vPos, {11, 22, 33});
        ExpectVector(Root->BaseGeom()->m_vPos, {0, 0, 0});
        ExpectVector(matrix.ZAxis(), {3.0f / 13, 4.0f / 13, 12.0f / 13});
        ExpectVector(matrix.XAxis(), {12.0f / 13, 0, -3.0f / 13});
        ExpectVector(matrix.YAxis(), {-12.0f / 169, 153.0f / 169, -48.0f / 169});
        EXPECT_FLOAT_EQ(knife->m_fMoveStep, 0.0f);
        const float argument = static_cast<float>(13.0 * 9.8100004f * 0.000004f);
        EXPECT_NEAR(knife->m_fMoveAngle, 0.5 * std::asin(static_cast<double>(argument)), 1e-8);
    }

    TEST_F(ZKnifeThrowerTest, InitializeThrowResetsElapsedTimeAndSaturatesUnreachableArcToZero)
    {
        auto* knife = Knife();
        ASSERT_NE(knife, nullptr);
        Host->BaseGeom()->m_vPos = ZVector3(0.0f);
        for (float distance : {1000.0f, 20000.0f, 30000.0f, 100000.0f})
        {
            SCOPED_TRACE(distance);
            knife->m_fMoveStep = 42.0f;
            knife->m_fMoveAngle = -1.0f;
            knife->InitializeThrow({0, 0, distance});
            ExpectVector(knife->m_vDirection, {0, 0, 1});
            EXPECT_FLOAT_EQ(knife->m_fMoveStep, 0.0f);
            const float argument = static_cast<float>(static_cast<double>(distance) * 9.8100004f * 0.000004f);
            if (argument < 1.0f)
                EXPECT_NEAR(knife->m_fMoveAngle, 0.5 * std::asin(static_cast<double>(argument)), 1e-7);
            else
                EXPECT_FLOAT_EQ(knife->m_fMoveAngle, 0.0f); // Not asin(clamp(argument)).
        }
    }

    TEST_F(ZKnifeThrowerTest, FrameUpdateWithoutHitAdvancesBallisticsAndRestoresCollisionFlags)
    {
        auto* knife = Knife();
        auto* owner = MakeGeom<ZSTDOBJ>("throw owner");
        ASSERT_NE(knife, nullptr);
        ASSERT_NE(owner, nullptr);
        knife->m_rOwner = owner->GetRef();
        knife->m_pCrowd = nullptr;
        knife->m_iSpinAxisOffset = 6;
        knife->InitializeThrow({11, 22, 1033});
        // Real serialized empty leaf: the full static query runs, but no callbacks can hit.
        struct EmptyRoomTree
        {
            uint32_t ObjectsOffset;
            ZVector3 Origin;
            float Scale;
            ZNodeCompiled Root;
            CObjectInfo Sentinel;
        } data{};
        static_assert(offsetof(EmptyRoomTree, Root) == 0x14);
        data.ObjectsOffset = offsetof(EmptyRoomTree, Sentinel);
        data.Scale = 1.0f;
        data.Root.m_iInfo = 0x8000u;
        ZOctreeCompiled tree;
        tree.Init(&data);
        ZCollisionWintel collision(false);
        collision.m_pRoomColiTree = &tree;
        auto* previousCollision = ZCollisionBase::s_pCollisionBase;
        ZCollisionBase::s_pCollisionBase = &collision;
        // No fatal assertions after installing the borrowed collision service.
        SysInterface().DeltaFrameTime = 0.01f;
        SysInterface().m_fActualTimeDelta = 17.0f;
        double time = 0.0;
        unsigned frame = 0;
        for (uint32_t bits : {0u, 2u, 4u, 0x10u, 0x16u})
        {
            SCOPED_TRACE(bits);
            owner->BaseGeom()->SetControlDirect(0x1000u | bits, 0x16u & ~bits);
            Host->BaseGeom()->SetControlDirect(0x2000u | (0x16u ^ bits), bits);
            const uint32_t ownerControl = owner->BaseGeom()->m_lControl;
            const uint32_t knifeControl = Host->BaseGeom()->m_lControl;
            time = SysInterface().DeltaFrameTime * static_cast<double>(0.029999999f) * 200.0
                + knife->m_fMoveStep;
            knife->FrameUpdate();
            EXPECT_FLOAT_EQ(knife->m_fMoveStep, static_cast<float>(time));
            const double angle = knife->m_fMoveAngle;
            const float height = static_cast<float>(std::sin(angle) * time * 500.0
                - time * time * 9.8100004f * 0.5);
            const float distance = static_cast<float>(std::cos(angle) * time * 500.0);
            ZVector3 position;
            Host->GetRootPoint(position);
            ExpectVector(position, {11, static_cast<float>(height * 20.0 + 22.0), 33 + distance}, 0.0001f);
            EXPECT_EQ(owner->BaseGeom()->m_lControl, ownerControl);
            EXPECT_EQ(Host->BaseGeom()->m_lControl & 0x16u, knifeControl & 0x16u);
            EXPECT_EQ(Host->BaseGeom()->m_lControl & 0x2000u, 0x2000u);
            EXPECT_NE(Host->BaseGeom()->m_lControl & 0x100000u, 0u);
            EXPECT_FALSE(knife->IsPendingForRemoval());
            EXPECT_EQ(knife->m_pBaseGeom, Host);
            const auto& matrix = Host->BaseGeom()->m_mMat;
            const double spin = -30.0 * ++frame * 3.14159265358979323846 / 180.0;
            ExpectVector(matrix.XAxis(), {1, 0, 0});
            ExpectVector(matrix.YAxis(), {0, static_cast<float>(std::cos(spin)), -static_cast<float>(std::sin(spin))});
            ExpectVector(matrix.ZAxis(), {0, static_cast<float>(std::sin(spin)), static_cast<float>(std::cos(spin))});
            for (const auto* axis : {&matrix.XAxis(), &matrix.YAxis(), &matrix.ZAxis()})
                EXPECT_NEAR(axis->x * axis->x + axis->y * axis->y + axis->z * axis->z, 1.0f, 0.00001f);
        }
        collision.m_pRoomColiTree = nullptr;
        ZCollisionBase::s_pCollisionBase = previousCollision;
    }

    TEST_F(ZKnifeThrowerTest, NotorietyPapersFactoryAliasesExposeNativeMetadataAndEmptyProperties)
    {
        for (const char* alias : {"NotorietyPapers", "ZGEOM_NotorietyPapers"})
        {
            SCOPED_TRACE(alias);
            const auto* info = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_NotorietyPapers");
            EXPECT_STREQ(info->RoutName(), "NotorietyPapers");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->Size(), 0x30u);
            EXPECT_EQ(info->RoutCases(), 0u);
            EXPECT_EQ(info->m_lPrio, 0);
            auto* papers = Event<ZNotorietyPapers>(alias);
            ASSERT_NE(papers, nullptr);
            EXPECT_EQ(papers->GetRoutClassInfo(), info);
            EXPECT_EQ(papers->m_lRoutCases, 0u);
            EXPECT_EQ(papers->m_lEventAllocSize, 12u);
            EXPECT_EQ(papers->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_STREQ(papers->EventName(), "NotorietyPapers");
            EXPECT_EQ(ZEventBase::RefToPtr(papers->GetRef()), papers);
            EXPECT_EQ(papers->m_pBaseGeom, nullptr);
            const auto& properties = papers->GetProperties();
            EXPECT_EQ(&properties, &ZNotorietyPapers::Info);
            EXPECT_EQ(properties.Name, nullptr);
            EXPECT_EQ(properties.Super, &ZEventBase::Info);
            EXPECT_EQ(properties.First, nullptr);
        }
    }

    TEST_F(ZNotorietyPapersTest, PostInit2UsesSelectedDifficultyNotMissionStatsAndHidesChildrenRecursively)
    {
        auto* group = MakeGeom<ZGROUP>("papers");
        ASSERT_NE(group, nullptr);
        ZGROUP* children[10]{};
        ZSTDOBJ* descendants[10]{};
        for (int i = 0; i < 10; ++i)
        {
            children[i] = MakeGeom<ZGROUP>("paper variant");
            descendants[i] = MakeGeom<ZSTDOBJ>("paper content");
            ASSERT_NE(children[i], nullptr);
            ASSERT_NE(descendants[i], nullptr);
            Link(*group, *children[i]);
            Link(*children[i], *descendants[i]);
        }
        auto& linking = Game->Data.m_LevelLinking;
        auto& profile = linking.m_sProfile;
        std::vector<uint32_t> values;
        for (uint32_t value = 0; value < 110; ++value) values.push_back(value);
        values.push_back(999);
        values.push_back(std::numeric_limits<uint32_t>::max());
        for (int difficulty = 0; difficulty < 4; ++difficulty)
        {
            SCOPED_TRACE(difficulty);
            profile.m_iDifficulty = difficulty;
            for (uint32_t notoriety : values)
            {
                SCOPED_TRACE(notoriety);
                for (auto& entry : profile.m_aDifficulties)
                {
                    entry.m_iNotoriety = notoriety < 10 ? 90 : 0;
                    entry.m_sStats.m_lNotoriety = 40;
                    entry.m_sStats.m_lTotalNotoriety = 60;
                    entry.m_aLevelStats[0].m_lNotoriety = 80;
                }
                profile.m_aDifficulties[difficulty].m_iNotoriety = notoriety;
                ASSERT_EQ(linking.GetNotoriety(), notoriety);
                const int visible = notoriety < 10 ? -1 : notoriety >= 90 ? 8
                    : static_cast<int>(notoriety / 10) - 1;
                // Start every expected-hidden node visible and the selected node hidden.
                for (int i = 0; i < 10; ++i)
                {
                    children[i]->BaseGeom()->SetControlDirect(i == visible ? ZCHIDDEN : 0, i == visible ? 0 : ZCHIDDEN);
                    descendants[i]->BaseGeom()->SetControlDirect(i == visible ? ZCHIDDEN : 0, i == visible ? 0 : ZCHIDDEN);
                }
                auto* papers = Event<ZNotorietyPapers>("NotorietyPapers", group);
                ASSERT_NE(papers, nullptr);
                EXPECT_FALSE(papers->IsPendingForRemoval());
                static_cast<ZEventBase*>(papers)->Init2();
                EXPECT_FALSE(papers->IsPendingForRemoval());
                static_cast<ZEventBase*>(papers)->PostInit2();
                EXPECT_TRUE(papers->IsPendingForRemoval());
                for (int i = 0; i < 10; ++i)
                {
                    SCOPED_TRACE(i);
                    EXPECT_EQ((children[i]->BaseGeom()->m_lControl & ZCHIDDEN) != 0, i != visible);
                    EXPECT_EQ((descendants[i]->BaseGeom()->m_lControl & ZCHIDDEN) != 0, i != visible);
                }
            }
        }
    }

    TEST_F(ZKnifeThrowerTest, NotorietyPapersPostInit2AlwaysRemovesOnNonGroupWithoutGameData)
    {
        auto* papers = Event<ZNotorietyPapers>("NotorietyPapers", Host);
        ASSERT_NE(papers, nullptr);
        ASSERT_FALSE(Host->IsDerivedFrom<ZGROUP>());
        const auto control = Host->BaseGeom()->m_lControl;
        auto* previousGame = g_pGameData;
        g_pGameData = nullptr;
        static_cast<ZEventBase*>(papers)->PostInit2();
        g_pGameData = previousGame;
        EXPECT_TRUE(papers->IsPendingForRemoval());
        EXPECT_EQ(Host->BaseGeom()->m_lControl, control);
        EXPECT_EQ(papers->m_pBaseGeom, Host);
    }

    TEST_F(ZNotorietyPapersTest, PostInit2RemovesForEmptyGroup)
    {
        auto* group = MakeGeom<ZGROUP>("empty papers");
        ASSERT_NE(group, nullptr);
        auto* papers = Event<ZNotorietyPapers>("NotorietyPapers", group);
        ASSERT_NE(papers, nullptr);
        static_cast<ZEventBase*>(papers)->PostInit2();
        EXPECT_TRUE(papers->IsPendingForRemoval());
        EXPECT_EQ(group->FirstChild(), nullptr);
    }
}
