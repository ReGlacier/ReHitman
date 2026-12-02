#include <Glacier/EventBase/ZCollisionDamage.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZCollisionDamage) == 0x48);
    static_assert(std::is_convertible_v<ZCollisionDamage*, CBaseEvent<ZGEOM>*>);
    static_assert(std::is_same_v<decltype(ZCollisionDamage::m_vLastPosition), ZVector3>);
    static_assert(std::is_same_v<decltype(ZCollisionDamage::m_fDamage), float>);
    static_assert(std::is_same_v<decltype(ZCollisionDamage::m_fMovementDamageMultiplier), float>);
    static_assert(std::is_same_v<decltype(ZCollisionDamage::m_bActive), bool>);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_vLastPosition, 0x30);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_fDamage, 0x3C);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_fMovementDamageMultiplier, 0x40);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_bActive, 0x44);
    static_assert(std::is_same_v<decltype(&ZCollisionDamage::ApplyDamage),
        bool (ZCollisionDamage::*)(ZLNKWHANDS*, uint32_t)>);

    template <typename T>
    class CollisionDamageSavedValue
    {
    public:
        explicit CollisionDamageSavedValue(T& value) : Value(value), Previous(value) {}
        ~CollisionDamageSavedValue() { Value = Previous; }

    private:
        T& Value;
        T Previous;
    };

    class CollisionDamageSerializationContext
    {
    public:
        ~CollisionDamageSerializationContext()
        {
            RTP::ZPropertyInfo context{};
            context.Name = Class;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(Property);
        }

    private:
        const char* Class = RTP::GetSerializationClassContext();
        const char* Property = RTP::GetSerializationPropertyContext();
    };

    class CollisionDamageInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return true; }
    };

    // Exercise the real LoadObject/SaveObject RTP callbacks; replace only wire transport.
    template <bool Saving>
    class CollisionDamageStream final
        : public std::conditional_t<Saving, IOutputSerializerStream, CollisionDamageInput>
    {
    public:
        CollisionDamageStream()
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = ISerializerStream::CONTENT_LevelFile;
        }
        ~CollisionDamageStream() override { this->End(); }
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
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override { Number(value); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T>
        void Number(T& value)
        {
            if constexpr (Saving) Numbers.push_back(static_cast<double>(value));
            else
            {
                ASSERT_LT(Cursor, Numbers.size());
                value = static_cast<T>(Numbers[Cursor++]);
            }
        }

        std::vector<double> Numbers;
        std::vector<std::string> Names;
        std::vector<ISerializerStream::EPropertyType> Types;
        std::vector<ISerializerStream::EPropertyType> Footers;
        size_t Cursor = 0;
    };

    struct CollisionDamageHit
    {
        ZGEOM* Target;
        ZMSGID Message;
        Hitman::ZHM3Damage Damage;
        ZVector3 LastPositionAtSend;
    };

    class CollisionDamageHost final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;

        void SendCommand(ZGEOM* target, ZMSGID message, void* data) override
        {
            ASSERT_NE(data, nullptr);
            ASSERT_NE(Watched, nullptr);
            const auto* packet = static_cast<const Hitman::ZHM3Damage*>(data);
            EXPECT_EQ(packet->HitInfo.pColi, &packet->m_Coli);
            Hits.push_back({target, message, *packet, Watched->m_vLastPosition});
        }
        void SendCommand(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected reference-send overload"; }
        void SendCommand(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected self-send overload"; }
        void SendCommandRecursive(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Unexpected recursive send"; }
        void SendCommandRecursive(ZMSGID, void*, ZGEOM*) override { ADD_FAILURE() << "Unexpected recursive send"; }

        ZCollisionDamage* Watched = nullptr;
        std::vector<CollisionDamageHit> Hits;
    };

    template <typename T>
    class CollisionDamageTarget final : public T
    {
    public:
        using T::T;

        uint32_t CheckBoxCollision(const float* matrix, const float* center, const float* size) const override
        {
            ++Checks;
            for (int i = 0; i < 9; ++i) Matrix.data[i] = matrix[i];
            Center = ZVector3(center[0], center[1], center[2]);
            Size = ZVector3(size[0], size[1], size[2]);
            return BodyPart;
        }

        // A non-actor reporting IsDead must still be considered by FrameUpdate.
        bool IsDead() const override { return ReportsDead; }

        mutable unsigned Checks = 0;
        mutable ZMat3x3 Matrix;
        mutable ZVector3 Center;
        mutable ZVector3 Size;
        uint32_t BodyPart = 1;
        bool ReportsDead = false;
    };

    class CollisionDamageHM3Actor final : public Hitman::ZHM3Actor
    {
    public:
        using Hitman::ZHM3Actor::ZHM3Actor;

        float GetHitpoints() const override
        {
            ++HitpointQueries;
            return Hitman::ZHM3Actor::GetHitpoints();
        }
        float GetHealth() const override
        {
            ++HealthQueries;
            return Hitman::ZHM3Actor::GetHealth();
        }

        mutable unsigned HitpointQueries = 0;
        mutable unsigned HealthQueries = 0;
    };

    using CollisionDamageHands = CollisionDamageTarget<ZLNKWHANDS>;
    using CollisionDamageActor = CollisionDamageTarget<ZActor>;

    class CollisionDamageBroadPhase final : public ZCollisionWintel
    {
    public:
        CollisionDamageBroadPhase() : ZCollisionWintel(false) {}

        uint32_t GetGeomsInBox(ZBaseGeom** begin, ZBaseGeom** end, eGlobalTreeType type,
            const float* matrix, const float* center, const float* size, int mask,
            bool checkStatic, bool checkDynamic, bool exact) override
        {
            ++Queries;
            EXPECT_EQ(end - begin, 64);
            EXPECT_EQ(type, GT_StdObjs);
            EXPECT_EQ(mask, 2);
            EXPECT_FALSE(checkStatic);
            EXPECT_TRUE(checkDynamic);
            EXPECT_TRUE(exact);
            for (int i = 0; i < 9; ++i) Matrix.data[i] = matrix[i];
            Center = ZVector3(center[0], center[1], center[2]);
            Size = ZVector3(size[0], size[1], size[2]);
            EXPECT_LE(Candidates.size(), static_cast<size_t>(end - begin));
            if (Candidates.size() > static_cast<size_t>(end - begin)) return 0;
            for (size_t i = 0; i < Candidates.size(); ++i) begin[i] = Candidates[i];
            return static_cast<uint32_t>(Candidates.size());
        }

        unsigned Queries = 0;
        ZMat3x3 Matrix;
        ZVector3 Center;
        ZVector3 Size;
        std::vector<ZBaseGeom*> Candidates;
    };

    class ZCollisionDamageTest : public Tests::EngineFixture
    {
        CollisionDamageSavedValue<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        CollisionDamageSavedValue<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        CollisionDamageSavedValue<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        CollisionDamageSavedValue<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        CollisionDamageSavedValue<const char*> SavedName{g_pGeomName};
        CollisionDamageSavedValue<ZBaseGeom*> SavedBase{g_pBaseGeom};
        CollisionDamageSavedValue<uint32_t> SavedDirectRef{ZEventBase::m_DirectRef};
        CollisionDamageSavedValue<bool> SavedLock{ZEventBase::m_LockCreation};
        CollisionDamageSavedValue<ZEventBase::EStatus> SavedStatus{ZEventBase::m_DefaultStatus};
        CollisionDamageSavedValue<ZGameData*> SavedGame{g_pGameData};

        CollisionDamageSavedValue<ZCollisionBase*> SavedCollision{ZCollisionBase::s_pCollisionBase};
        CollisionDamageSavedValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        CollisionDamageSavedValue<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        CollisionDamageSavedValue<TAudioPropertyID> SavedContactSound{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        CollisionDamageSavedValue<TAudioPropertyID> SavedSoundMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        CollisionDamageSavedValue<ZMSGID> SavedCutEnd{ZLNKWHANDS::s_msgCutSequenceEnd};
        CollisionDamageSavedValue<bool> SavedStaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        CollisionDamageSavedValue<bool> SavedHM3StaticAnims{Hitman::ZHM3Actor::bInitializedStaticAnimsZHM3Actor};
        CollisionDamageSavedValue<float> SavedActorSpeechTime{Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech};

    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            // Isolate actors from any game/boid pool installed by another fixture.
            g_pGameData = nullptr;
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterialStream, Materials);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterialStream, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterialStream, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterialStream, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterialStream, Data);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;

            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 80, 131072, 8192, 16384);
            ZCollisionBase::s_pCollisionBase = &Collision;
            Root = MakeGeom<ZGROUP>("collision damage root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Owner = MakeGeom<CollisionDamageHost>("collision damage owner");
            Owner->BaseGeom()->SetParent(Root->BaseGeom());
            Target = MakeGeom<CollisionDamageHands>("collision damage target");
            ZMessageResolver::ResolveAll();
            Activate = Message("Activate");
            Deactivate = Message("Deactivate");
            ProjectileHit = Message("ProjectileHit");
            ASSERT_NE(Activate, 0u);
            ASSERT_NE(Deactivate, 0u);
            ASSERT_NE(ProjectileHit, 0u);
        }

        void TearDown() override
        {
            for (auto* event : Events) event->Delete();
            while (!Geoms.empty())
            {
                auto* geom = Geoms.back();
                Geoms.pop_back();
                if (auto* actor = dynamic_cast<ZActor*>(geom))
                {
                    // Without a game-owned boid system the fixture owns this allocation.
                    ZUniMemory::Delete(actor->m_pkBoid);
                    actor->m_pkBoid = nullptr;
                }
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            // Engine destruction clears all resolver ids, including unrelated classes.
            for (const auto& saved : ResolverIds) saved.Resolver->m_MessageID = saved.Id;
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_vCen.Reset();
            base->m_vSize = ZVector3(2.0f, 3.0f, 4.0f);
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }

        ZCollisionDamage* Create(const char* alias = "CollisionDamage")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event) Events.push_back(event);
            return dynamic_cast<ZCollisionDamage*>(event);
        }

        ZCollisionDamage* Attach()
        {
            auto* event = Create();
            if (event)
            {
                Owner->AttachEvent(*event);
                Owner->Watched = event;
                // These are authored properties, not constructor-initialized defaults.
                event->m_fDamage = 10.0f;
                event->m_fMovementDamageMultiplier = 0.0f;
                event->m_bActive = true;
                event->m_vLastPosition = ZVector3(0.0f);
            }
            return event;
        }

        ZMSGID Message(const char* name)
        {
            return EngineData().RegisterZMsg(name, 0, __FILE__, __LINE__);
        }

        ZVector3 RootPoint() const
        {
            ZVector3 point(0.0f);
            Owner->GetRootPoint(point);
            return point;
        }

        template <typename T>
        static RTP::cNode* Property(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, const ZCollisionDamage* event,
            const void* member, std::ptrdiff_t offset)
        {
            if (!node)
            {
                ADD_FAILURE() << "Missing property at offset " << offset;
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
            EXPECT_EQ(address - reinterpret_cast<const unsigned char*>(event), offset);
            return property->m_Node.m_Next;
        }

        CollisionDamageBroadPhase Collision;
        ZGROUP* Root = nullptr;
        CollisionDamageHost* Owner = nullptr;
        CollisionDamageHands* Target = nullptr;
        ZMSGID Activate = 0, Deactivate = 0, ProjectileHit = 0;

    private:
        struct EmptyMaterialStream
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZStream Data{};
        } MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
    };

    TEST_F(ZCollisionDamageTest, BothAliasesExposePcRegistrationAndAllocationMetadata)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_CollisionDamage");
        const auto* shortName = factory.Find("CollisionDamage");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);
        for (const char* alias : {"CollisionDamage", "ZGEOM_CollisionDamage"})
        {
            SCOPED_TRACE(alias);
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "CollisionDamage");
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_AboveNormal);
            EXPECT_EQ(event->m_lRoutCases, 48u);
            EXPECT_EQ(event->m_lEventAllocSize, 72u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_CollisionDamage");
            EXPECT_STREQ(info->RoutName(), "CollisionDamage");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 72u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 48u);
        }
    }

    TEST_F(ZCollisionDamageTest, PropertiesHaveExactAnonymousPcOrderTypesFiltersAndOffsets)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = static_cast<const ZEventBase*>(event)->GetProperties();
        EXPECT_EQ(&info, &ZCollisionDamage::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_float,
            event, &event->m_fDamage, 0x3C);
        node = Property(node, &RTP::VirtualTables::Data_float,
            event, &event->m_fMovementDamageMultiplier, 0x40);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bActive, 0x44);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZCollisionDamageTest, LevelRtpRoundTripUsesThreeAnonymousPropertiesAndLeavesRuntimeStateUntouched)
    {
        CollisionDamageSerializationContext savedContext;
        auto* source = Create();
        auto* target = Attach();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        const auto cases = target->m_lRoutCases;
        const auto reference = target->GetRef();
        const auto previous = ZVector3(71.0f, 72.0f, 73.0f);
        target->m_vLastPosition = previous;
        for (bool active : {false, true})
        {
            SCOPED_TRACE(active);
            source->m_fDamage = -12.5f;
            source->m_fMovementDamageMultiplier = 3.25f;
            source->m_bActive = active;
            source->m_vLastPosition = ZVector3(-1.0f);
            target->m_fDamage = 999.0f;
            target->m_fMovementDamageMultiplier = -999.0f;
            target->m_bActive = !active;
            CollisionDamageStream<true> output;
            static_cast<ZSerializable*>(source)->SaveObject(output);
            EXPECT_EQ(output.Numbers, (std::vector<double>{-12.5, 3.25, active ? 1.0 : 0.0}));
            EXPECT_EQ(output.Names, (std::vector<std::string>{"<anonymous>", "<anonymous>", "<anonymous>"}));
            EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{
                ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Bool}));
            EXPECT_EQ(output.Footers, output.Types);
            CollisionDamageStream<false> input;
            input.Numbers = output.Numbers;
            static_cast<ZSerializable*>(target)->LoadObject(input);
            EXPECT_EQ(input.Cursor, 3u);
            EXPECT_EQ(input.Names, output.Names);
            EXPECT_EQ(input.Types, output.Types);
            EXPECT_EQ(input.Footers, input.Types);
            EXPECT_FLOAT_EQ(target->m_fDamage, -12.5f);
            EXPECT_FLOAT_EQ(target->m_fMovementDamageMultiplier, 3.25f);
            EXPECT_EQ(target->m_bActive, active);
            EXPECT_EQ(target->m_vLastPosition, previous);
            EXPECT_EQ(target->m_lRoutCases, cases);
            EXPECT_EQ(target->GetRef(), reference);
            EXPECT_EQ(target->m_pBaseGeom, Owner);
        }
        EXPECT_TRUE(Owner->Hits.empty());
    }

    TEST_F(ZCollisionDamageTest, InactiveInit2DisablesUpdatesAndCapturesWorldOrigin)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Root->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        Owner->BaseGeom()->m_vPos = ZVector3(1.0f, 2.0f, 3.0f);
        event->m_vLastPosition = ZVector3(91.0f, 92.0f, 93.0f);
        event->m_bActive = false;
        event->ActivateFrameUpdate(false);
        static_cast<ZEventBase*>(event)->Init2();
        EXPECT_EQ(event->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(event->m_vLastPosition, RootPoint());
        EXPECT_NE(event->m_vLastPosition, Owner->BaseGeom()->m_vPos);
        EXPECT_FALSE(event->m_bActive);
    }

    TEST_F(ZCollisionDamageTest, ActiveInit2PreservesExistingFrameActivation)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Owner->BaseGeom()->m_vPos = ZVector3(4.0f, -5.0f, 6.0f);
        event->ActivateFrameUpdate(true);
        static_cast<ZEventBase*>(event)->Init2();
        EXPECT_NE(event->m_lRoutCases & 0x10u, 0u);
        EXPECT_NE(event->m_lRoutCases & 0x100u, 0u);
        EXPECT_EQ(event->m_vLastPosition, RootPoint());
        EXPECT_TRUE(event->m_bActive);
    }

    TEST_F(ZCollisionDamageTest, ActiveInit2DoesNotReenablePreviouslyDisabledUpdates)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->DeactivateFrameUpdate();
        event->Init2();
        EXPECT_EQ(event->m_lRoutCases & 0x10u, 0u);
        EXPECT_TRUE(event->m_bActive);
    }

    TEST_F(ZCollisionDamageTest, CommandsToggleFrameUpdatesWithoutChangingAuthoredActiveOrLastPosition)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_bActive = false;
        event->m_vLastPosition = ZVector3(7.0f, 8.0f, 9.0f);
        event->ActivateFrameUpdate(true);
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        EXPECT_EQ(event->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        EXPECT_NE(event->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(event->m_lRoutCases & 0x100u, 0u);
        EXPECT_EQ(event->Command(Activate, nullptr), 0);
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        EXPECT_EQ(event->Command(Deactivate, nullptr), 0);
        EXPECT_EQ(event->m_lRoutCases & 0x10u, 0u);
        EXPECT_FALSE(event->m_bActive);
        EXPECT_EQ(event->m_vLastPosition, ZVector3(7.0f, 8.0f, 9.0f));
        EXPECT_TRUE(Owner->Hits.empty());
    }

    TEST_F(ZCollisionDamageTest, UnknownCommandIsANoOp)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        const auto cases = event->m_lRoutCases;
        int payload = 123;
        EXPECT_EQ(event->Command(Message("CollisionDamage.Tests.Unknown"), &payload), 0);
        EXPECT_EQ(event->m_lRoutCases, cases);
        EXPECT_EQ(payload, 123);
        EXPECT_TRUE(event->m_bActive);
        EXPECT_TRUE(Owner->Hits.empty());
    }

    TEST_F(ZCollisionDamageTest, BaseDamageDispatchesLargeBluntPacketThroughHostPointerOverload)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_fDamage = 12.5f;
        event->m_vLastPosition = ZVector3(17.0f, 18.0f, 19.0f);
        EXPECT_TRUE(event->ApplyDamage(Target, 0x80000021u));
        ASSERT_EQ(Owner->Hits.size(), 1u);
        const auto& hit = Owner->Hits.front();
        EXPECT_EQ(hit.Target, Target);
        EXPECT_EQ(hit.Message, ProjectileHit);
        EXPECT_EQ(hit.Damage.m_eDamageType, Hitman::LARGEBLUNT);
        EXPECT_FLOAT_EQ(hit.Damage.m_fBaseDamage, 12.5f);
        EXPECT_EQ(hit.Damage.m_BodyPart, 0x80000021u);
        EXPECT_FALSE(hit.Damage.m_bBigForce);
        EXPECT_EQ(hit.Damage.HitInfo.rShot, 0u);
        EXPECT_EQ(hit.Damage.HitInfo.rWeapon, 0u);
        EXPECT_EQ(hit.Damage.HitInfo.rWeaponOwner, 0u);
        EXPECT_EQ(hit.Damage.HitInfo.rWeaponTemplate, 0u);
        EXPECT_FLOAT_EQ(hit.Damage.HitInfo.fRange, 0.0f);
        EXPECT_EQ(hit.Damage.m_Coli.lp, ZVector3(0.0f));
        EXPECT_EQ(hit.Damage.m_Coli.ln, ZVector3(0.0f));
        EXPECT_EQ(hit.Damage.m_Coli.cp, ZVector3(0.0f));
        EXPECT_FLOAT_EQ(hit.Damage.m_Coli.t, 0.0f);
        EXPECT_EQ(hit.Damage.m_Coli.m_BoneId, 0u);
        EXPECT_EQ(hit.Damage.m_Coli.m_HitCache.___u0.__s0.lIdLo, 0u);
        EXPECT_EQ(hit.Damage.m_Coli.ColiRef, 0u);
        EXPECT_FALSE(hit.Damage.m_Coli.m_bBothSides);
        EXPECT_EQ(event->m_vLastPosition, ZVector3(17.0f, 18.0f, 19.0f));
    }

    TEST_F(ZCollisionDamageTest, NonlethalHM3DamageChecksAbsoluteHitpointsNotNormalizedHealth)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        ASSERT_EQ(g_pGameData, nullptr);
        auto* actor = MakeGeom<CollisionDamageHM3Actor>("nonlethal collision damage actor");
        ASSERT_TRUE(actor->IsDerivedFrom<Hitman::ZHM3Actor>());
        actor->InitializeHitpoints(100.0f);
        EXPECT_FLOAT_EQ(actor->GetHitpoints(), 100.0f);
        EXPECT_FLOAT_EQ(actor->GetHealth(), 1.0f);
        actor->HitpointQueries = 0;
        actor->HealthQueries = 0;
        actor->m_Flags.m_bAccidentKilled = false;
        event->m_fDamage = 10.0f;

        // A normalized-health comparison would enter accident accounting and
        // dereference the deliberately absent game/level controller here.
        EXPECT_TRUE(event->ApplyDamage(actor, 7));
        EXPECT_EQ(actor->HitpointQueries, 1u);
        EXPECT_EQ(actor->HealthQueries, 0u);
        EXPECT_FALSE(actor->m_Flags.m_bAccidentKilled);
        EXPECT_EQ(g_pGameData, nullptr);
        ASSERT_EQ(Owner->Hits.size(), 1u);
        EXPECT_EQ(Owner->Hits.front().Target, actor);
        EXPECT_EQ(Owner->Hits.front().Message, ProjectileHit);
        EXPECT_FLOAT_EQ(Owner->Hits.front().Damage.m_fBaseDamage, 10.0f);
        EXPECT_EQ(Owner->Hits.front().Damage.m_BodyPart, 7u);
    }

    TEST_F(ZCollisionDamageTest, NonpositiveBaseDamageDoesNotDispatchWithoutMovementMultiplier)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        for (float damage : {0.0f, -1.0f, -100.0f})
        {
            SCOPED_TRACE(damage);
            event->m_fDamage = damage;
            EXPECT_FALSE(event->ApplyDamage(Target, 3));
        }
        EXPECT_TRUE(Owner->Hits.empty());
    }

    TEST_F(ZCollisionDamageTest, NegativeMovementMultiplierIsIgnored)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Owner->BaseGeom()->m_vPos = ZVector3(300.0f, 400.0f, 0.0f);
        event->m_fDamage = 7.0f;
        event->m_fMovementDamageMultiplier = -100.0f;
        EXPECT_TRUE(event->ApplyDamage(Target, 4));
        ASSERT_EQ(Owner->Hits.size(), 1u);
        EXPECT_FLOAT_EQ(Owner->Hits.front().Damage.m_fBaseDamage, 7.0f);
    }

    TEST_F(ZCollisionDamageTest, PositiveMultiplierRejectsTinyMovementEvenWithPositiveBaseDamage)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_fDamage = 100.0f;
        event->m_fMovementDamageMultiplier = 2.0f;
        for (float displacement : {0.0f, 0.005f, 0.01f})
        {
            SCOPED_TRACE(displacement);
            Owner->BaseGeom()->m_vPos = ZVector3(displacement, 0.0f, 0.0f);
            EXPECT_FALSE(event->ApplyDamage(Target, 5));
        }
        EXPECT_TRUE(Owner->Hits.empty());
    }

    TEST_F(ZCollisionDamageTest, MovementDamageUsesWorldDistanceNotSquaredDistanceOrFrameTime)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Root->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        event->m_vLastPosition = RootPoint();
        Owner->BaseGeom()->m_vPos = ZVector3(3.0f, 4.0f, 12.0f);
        event->m_fDamage = 2.0f;
        event->m_fMovementDamageMultiplier = 3.0f;
        SysInterface().DeltaFrameTime = 0.25f;
        EXPECT_TRUE(event->ApplyDamage(Target, 6));
        SysInterface().DeltaFrameTime = 0.001f;
        EXPECT_TRUE(event->ApplyDamage(Target, 7));
        ASSERT_EQ(Owner->Hits.size(), 2u);
        for (const auto& hit : Owner->Hits) EXPECT_FLOAT_EQ(hit.Damage.m_fBaseDamage, 41.0f);
        EXPECT_EQ(event->m_vLastPosition, ZVector3(100.0f, 200.0f, 300.0f));
    }

    TEST_F(ZCollisionDamageTest, MovementCanOvercomeNegativeBaseButFinalNonpositiveDamageIsRejected)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Owner->BaseGeom()->m_vPos = ZVector3(3.0f, 4.0f, 0.0f);
        event->m_fMovementDamageMultiplier = 2.0f;
        for (float damage : {-11.0f, -10.0f})
        {
            event->m_fDamage = damage;
            EXPECT_FALSE(event->ApplyDamage(Target, 8));
        }
        EXPECT_TRUE(Owner->Hits.empty());
        event->m_fDamage = -9.0f;
        EXPECT_TRUE(event->ApplyDamage(Target, 8));
        ASSERT_EQ(Owner->Hits.size(), 1u);
        EXPECT_FLOAT_EQ(Owner->Hits.front().Damage.m_fBaseDamage, 1.0f);
    }

    TEST_F(ZCollisionDamageTest, FrameWithoutCandidatesStillUpdatesLastWorldPosition)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Owner->BaseGeom()->m_vPos = ZVector3(4.0f, 5.0f, 6.0f);
        event->m_vLastPosition = ZVector3(-1.0f);
        event->FrameUpdate();
        EXPECT_EQ(Collision.Queries, 1u);
        EXPECT_EQ(event->m_vLastPosition, RootPoint());
        EXPECT_TRUE(Owner->Hits.empty());
    }

    TEST_F(ZCollisionDamageTest, FrameFiltersNonHandsAndSkipsDeadActorsButNotOtherDeadReportingObjects)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        auto* dead = MakeGeom<CollisionDamageActor>("dead collision actor");
        dead->m_ActorState = ZActor::ACTORSTATE_DEAD;
        auto* unconscious = MakeGeom<CollisionDamageActor>("unconscious collision actor");
        unconscious->m_ActorState = ZActor::ACTORSTATE_UNCONSCIOUS;
        unconscious->BodyPart = 13;
        Target->ReportsDead = true;
        Target->BodyPart = 19;
        Collision.Candidates = {Owner->BaseGeom(), dead->BaseGeom(),
            unconscious->BaseGeom(), Target->BaseGeom()};
        event->FrameUpdate();
        EXPECT_EQ(dead->Checks, 0u);
        EXPECT_EQ(unconscious->Checks, 1u);
        EXPECT_EQ(Target->Checks, 1u);
        ASSERT_EQ(Owner->Hits.size(), 2u);
        EXPECT_EQ(Owner->Hits[0].Target, unconscious);
        EXPECT_EQ(Owner->Hits[0].Damage.m_BodyPart, 13u);
        EXPECT_EQ(Owner->Hits[1].Target, Target);
        EXPECT_EQ(Owner->Hits[1].Damage.m_BodyPart, 19u);
    }

    TEST_F(ZCollisionDamageTest, FramePassesBroadPhaseWorldBoxToNarrowPhase)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Root->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        Owner->BaseGeom()->m_vPos = ZVector3(7.0f, 8.0f, 9.0f);
        Owner->BaseGeom()->m_vCen = ZVector3(1.0f, 2.0f, 3.0f);
        Owner->BaseGeom()->m_vSize = ZVector3(11.0f, 12.0f, 13.0f);
        Target->BodyPart = 0;
        Collision.Candidates = {Target->BaseGeom()};
        event->FrameUpdate();
        EXPECT_EQ(Collision.Queries, 1u);
        EXPECT_EQ(Target->Checks, 1u);
        for (int i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(Target->Matrix.data[i], Collision.Matrix.data[i]);
        EXPECT_EQ(Target->Center, Collision.Center);
        EXPECT_EQ(Target->Size, Collision.Size);
        EXPECT_EQ(Collision.Size, Owner->BaseGeom()->m_vSize);
        EXPECT_TRUE(Owner->Hits.empty());
        EXPECT_EQ(event->m_vLastPosition, RootPoint());
    }

    TEST_F(ZCollisionDamageTest, FrameLimitsEightNonzeroCollisionsNotEightCandidates)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        std::vector<CollisionDamageHands*> candidates;
        for (unsigned i = 0; i < 12; ++i)
        {
            auto* candidate = MakeGeom<CollisionDamageHands>("collision budget target");
            candidate->BodyPart = i < 3 ? 0u : i + 10;
            candidates.push_back(candidate);
            Collision.Candidates.push_back(candidate->BaseGeom());
        }
        event->FrameUpdate();
        ASSERT_EQ(Owner->Hits.size(), 8u);
        for (unsigned i = 0; i < 12; ++i)
            EXPECT_EQ(candidates[i]->Checks, i < 11 ? 1u : 0u);
        for (unsigned i = 0; i < 8; ++i)
        {
            EXPECT_EQ(Owner->Hits[i].Target, candidates[i + 3]);
            EXPECT_EQ(Owner->Hits[i].Damage.m_BodyPart, i + 13);
        }
    }

    TEST_F(ZCollisionDamageTest, FrameConsumesCollisionBudgetEvenWhenApplyDamageReturnsFalse)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_fMovementDamageMultiplier = 1.0f;
        event->m_vLastPosition = RootPoint();
        std::vector<CollisionDamageHands*> candidates;
        for (unsigned i = 0; i < 10; ++i)
        {
            auto* candidate = MakeGeom<CollisionDamageHands>("rejected damage budget target");
            candidates.push_back(candidate);
            Collision.Candidates.push_back(candidate->BaseGeom());
        }
        event->FrameUpdate();
        EXPECT_TRUE(Owner->Hits.empty());
        for (unsigned i = 0; i < 10; ++i)
            EXPECT_EQ(candidates[i]->Checks, i < 8 ? 1u : 0u);
        EXPECT_EQ(event->m_vLastPosition, RootPoint());
    }

    TEST_F(ZCollisionDamageTest, FrameUsesSamePreviousPositionForEveryHitThenAdvancesIt)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        auto* other = MakeGeom<CollisionDamageHands>("second moving damage target");
        Collision.Candidates = {Target->BaseGeom(), other->BaseGeom()};
        event->m_fDamage = 1.0f;
        event->m_fMovementDamageMultiplier = 2.0f;
        const auto previous = RootPoint();
        event->m_vLastPosition = previous;
        Owner->BaseGeom()->m_vPos = ZVector3(3.0f, 4.0f, 0.0f);
        event->FrameUpdate();
        ASSERT_EQ(Owner->Hits.size(), 2u);
        for (const auto& hit : Owner->Hits)
        {
            EXPECT_FLOAT_EQ(hit.Damage.m_fBaseDamage, 11.0f);
            EXPECT_EQ(hit.LastPositionAtSend, previous);
        }
        EXPECT_EQ(event->m_vLastPosition, RootPoint());
        Owner->Hits.clear();
        event->FrameUpdate();
        EXPECT_TRUE(Owner->Hits.empty());
        EXPECT_EQ(Target->Checks, 2u);
        EXPECT_EQ(other->Checks, 2u);
    }
}
