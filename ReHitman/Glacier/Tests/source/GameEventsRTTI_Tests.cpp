#include <BloodMoney/Background/CMetalDetectorAudioDef.h>
#include <BloodMoney/Background/ZFriskBox.h>
#include <BloodMoney/Background/ZHM3CoverPoint.h>
#include <BloodMoney/Background/ZLightFlicker.h>
#include <BloodMoney/Background/ZSecurityCamera.h>
#include <BloodMoney/Game/CExplosionController.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/OnLevel/CKeycardReader.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/ZHM3Boid.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <Glacier/GameBase/ZActorCommunication.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <bit>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    // Same recording-stream pattern as SerializerHelpers_Tests; actual RTP callbacks do the work.
    class EventOutputStream final : public IOutputSerializerStream
    {
    public:
        explicit EventOutputStream(EContent content) : IOutputSerializerStream(TYPE_TagsAndDictionary, content) {}
        ~EventOutputStream() override { End(); }
        void Skip() override { ++UnexpectedCalls; }
        void ExchangeContainer(ZToken, unsigned int*) override { ++UnexpectedCalls; }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ++UnexpectedCalls; }
        ZToken GetToken(const char* name) override
        {
            LastName = name;
            ++TokenCalls;
            return ZToken(static_cast<int32_t>(TokenCalls));
        }
        void BeginArray(ZToken, unsigned int count) override { ArrayCounts.push_back(count); }
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType type) override
        {
            if (!LastName) AnonymousTypes.push_back(type);
        }
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ++UnexpectedCalls; }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ++UnexpectedCalls; }
        void ExchangeData(void*, const ZEnumInfo*) override { ++UnexpectedCalls; }
        void ExchangeData(zstring&) override { ++UnexpectedCalls; }
        void ExchangeData(const char*&) override { ++UnexpectedCalls; }
        void ExchangeData(double&) override { ++UnexpectedCalls; }
        void ExchangeData(float& value) override { if (!LastName) AnonymousFloats.push_back(value); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t& value) override { Number(value); }
        void ExchangeData(int16_t& value) override { Number(value); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }

        std::vector<EPropertyType> AnonymousTypes;
        std::vector<float> AnonymousFloats;
        std::vector<int64_t> AnonymousNumbers;
        std::vector<uint32_t> ArrayCounts;
        uint32_t TokenCalls = 0;
        int UnexpectedCalls = 0;

    private:
        template <typename T> void Number(T value)
        {
            if (!LastName) AnonymousNumbers.push_back(static_cast<int64_t>(value));
        }
        const char* LastName = "not a property";
    };

    class DoorInfoReply final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        int32_t ClassCommand(ZMSGID command, void* data) override
        {
            if (command == RequestDoorInfo)
            {
                ++Replies;
                static_cast<SDoorInfoRequest*>(data)->vReferenceNormal = ZVector3(0.0f, 0.0f, 1.0f);
            }
            return 0;
        }
        ZMSGID RequestDoorInfo = 0;
        int Replies = 0;
    };

    class ExplosionResetProbe final : public CExplosionController
    {
    public:
        void Reset() override { ++ResetCalls; }
        int ResetCalls = 0;
    };

    class ExplosionGeometry final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void MakeActive() override { ++Activations; BaseGeom()->m_lControl &= ~ZCINACTIVE; }
        void MakeInactive() override { ++Deactivations; BaseGeom()->m_lControl |= ZCINACTIVE; }
        ZGEOM* DuplicateInit(ZGROUP* parent, const ZMat3x3* matrix,
            const ZVector3* position, const char* name, bool recursive) override
        {
            ++Duplications;
            Destination = parent;
            Matrix = *matrix;
            Position = *position;
            EXPECT_EQ(name, nullptr);
            EXPECT_FALSE(recursive);
            return Replacement;
        }
        unsigned Activations = 0, Deactivations = 0, Duplications = 0;
        ZGROUP* Destination = nullptr;
        ZGEOM* Replacement = nullptr;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class ExplosionWeaponTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        double CalcDamage(const ZItemWeapon*, float distance) override
        {
            ++Calls;
            Distance = distance;
            return Damage;
        }
        unsigned Calls = 0;
        float Distance = 0.0f;
        double Damage = 5.0;
    };

    class ExplosionCollision final : public ZCollisionWintel
    {
    public:
        ExplosionCollision() : ZCollisionWintel(false) {}
        uint32_t GetGeomsInBox(ZBaseGeom** begin, ZBaseGeom** end, eGlobalTreeType type,
            const float*, const float*, const float*, int mask,
            bool checkStatic, bool checkDynamic, bool exact) override
        {
            ++Queries;
            EXPECT_EQ(end - begin, 30);
            EXPECT_EQ(type, GT_StdObjs);
            EXPECT_EQ(mask, 2);
            EXPECT_FALSE(checkStatic);
            EXPECT_TRUE(checkDynamic);
            EXPECT_TRUE(exact);
            if (Attacker) EXPECT_NE(Attacker->Control() & 2u, 0u);
            return 0;
        }
        uint32_t GetInnerRoomsLst(ZROOM**, ZROOM**, const float*, const float*,
            const float*, bool includeBackdrop) override
        {
            EXPECT_FALSE(includeBackdrop);
            return 0;
        }
        ZGEOM* Attacker = nullptr;
        unsigned Queries = 0;
    };

    class KeycardResetProbe final : public CKeycardReader
    {
    public:
        void Reset() override { ++ResetCalls; }
        int ResetCalls = 0;
    };

    class GameEventsRTTITest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterialStream, Materials);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterialStream, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterialStream, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterialStream, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterialStream, Data);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.emplace_back(&resolver, resolver.m_MessageID);
            ZMessageResolver::ResolveAll();
        }
        void TearDown() override
        {
            for (int i = NumEvents - 1; i >= 0; --i)
            {
                Events[i]->m_pBaseGeom = nullptr;
                Events[i]->Delete();
            }
            // Extra geometries are separately allocated, as in InventoryCommandsTest.
            for (int i = NumGeoms - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            for (const auto& saved : ResolverIds)
                saved.first->m_MessageID = saved.second;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
        }
        template <typename T> T* MakeEvent(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events[NumEvents++] = event;
            return dynamic_cast<T*>(event);
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            // ClassInit normally selects this dispatcher; these tests do not load a scene.
            if constexpr (std::is_base_of_v<ZIKLNKOBJ, T>)
                geom->CreateActionDispatcher();
            Geoms[NumGeoms++] = geom;
            return geom;
        }
        ZMSGID Message(const char* name) { return EngineData().RegisterZMsg(name, 0, __FILE__, __LINE__); }

    private:
        // Real empty material stream, as in GameplayRuntimeTest: ContactDust may be absent.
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
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        std::vector<std::pair<ZMessageResolver*, uint32_t>> ResolverIds;
        ZBaseConRout* Events[16]{};
        ZGEOM* Geoms[8]{};
        int NumEvents = 0;
        int NumGeoms = 0;
    };

    void ExpectAnonymousChain(const RTP::ZPropertyInfo& info, std::initializer_list<uint32_t> filters)
    {
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* node = info.First;
        for (auto filter : filters)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, filter);
            const auto* property = reinterpret_cast<const RTP::cProperty*>(node);
            ASSERT_NE(property->m_VirtualTable, nullptr);
            EXPECT_NE(property->m_VirtualTable->Load, nullptr);
            EXPECT_NE(property->m_VirtualTable->Save, nullptr);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    template <typename T> void ExpectInheritedPcSlots()
    {
        // All four 36-slot PC tables inherit slots 6..8 and slot 35; no serializer overrides.
        EXPECT_TRUE((std::is_same_v<decltype(&T::LoadSave), decltype(&ZBaseConRout::LoadSave)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::LoadObject), decltype(&ZBaseConRout::LoadObject)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::SaveObject), decltype(&ZBaseConRout::SaveObject)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::EventName), decltype(&ZBaseConRout::EventName)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::DoEvent), decltype(&ZBaseConRout::DoEvent)>));
    }

    // MenuLists_Tests' typed-union fixture calls the real constructor. Zero backing storage is
    // needed before it publishes itself to menu/save constructors; no unconstructed game is used.
    class ConstructedProfileGame
    {
    public:
        ConstructedProfileGame() : Storage{} { znew_placement(&Data); }
        ~ConstructedProfileGame()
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

    class GameEventsProfileTest : public GameEventsRTTITest
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousKeep = ZHM3SaveBase::s_bKeepSave;
            PreviousLoading = ZHM3SaveBase::s_bLoadingSaveGame;
            PreviousNumSaves = ZHM3SaveBase::s_iNumOfSaves;
            for (int i = 0; i < 3; ++i) PreviousSaveInfo[i] = ZHM3SaveBase::s_aGameInfo[i];
            GameEventsRTTITest::SetUp();
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<ConstructedProfileGame>();
            Game->Data.m_LevelLinking.m_sProfile = {};
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZHM3SaveBase::s_bKeepSave = PreviousKeep;
            ZHM3SaveBase::s_bLoadingSaveGame = PreviousLoading;
            ZHM3SaveBase::s_iNumOfSaves = PreviousNumSaves;
            for (int i = 0; i < 3; ++i) ZHM3SaveBase::s_aGameInfo[i] = PreviousSaveInfo[i];
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            GameEventsRTTITest::TearDown();
        }
        ZHM3GameData& ProfileGame() { return Game->Data; }

    private:
        ConstructedProfileGame* Game = nullptr;
        CConfiguration* Configuration = nullptr;
        ZGameData* PreviousGame = nullptr;
        bool PreviousKeep = false;
        bool PreviousLoading = false;
        int PreviousNumSaves = 0;
        SGameInfo PreviousSaveInfo[3];
    };
}

TEST_F(GameEventsRTTITest, BoidRuntimeSettersPreserveUnclampedValuesAndConstrainVelocity)
{
    auto* boid = MakeGeom<ZHM3Boid>("BoidSetters");
    boid->SetMinMaxSpeed(80.0f, -2.0f);
    boid->SetMinMaxForce(9.0f, -3.0f);
    EXPECT_FLOAT_EQ(boid->m_fMinSpeed, 80.0f);
    EXPECT_FLOAT_EQ(boid->m_fMaxSpeed, -2.0f);
    EXPECT_FLOAT_EQ(boid->m_fMinForce, 9.0f);
    EXPECT_FLOAT_EQ(boid->m_fMaxForce, -3.0f);
    boid->SetVisionRangeAndAngle(125.0f, 180.0f);
    EXPECT_FLOAT_EQ(boid->m_fVisionRange, 125.0f);
    EXPECT_FLOAT_EQ(boid->m_fVisionAngle, 180.0f);
    EXPECT_NEAR(boid->m_fCosVisionAngle, 0.0f, 0.000001f);
    boid->m_vVelocity = {2.0f, -3.0f, 4.0f};
    boid->SetForceConstraint(0.0f, 2.0f, -1.0f);
    EXPECT_EQ(boid->m_vForceConstraint, ZVector3(0.0f, 2.0f, -1.0f));
    EXPECT_EQ(boid->m_vVelocity, ZVector3(0.0f, -6.0f, -4.0f));
    boid->m_fSpeed = 17.0f;
    boid->ResetSpeed();
    EXPECT_EQ(boid->m_vVelocity, ZVector3(0.0f));
    EXPECT_FLOAT_EQ(boid->m_fSpeed, 17.0f);
    boid->SetBoidState(ZHM3Boid::ALIVE);
    EXPECT_EQ(boid->GetBoidState(), ZHM3Boid::ALIVE);
    boid->EnableClassCall(16);
    boid->DisableBoid();
    EXPECT_EQ(boid->GetBoidState(), ZHM3Boid::DEAD);
}

TEST_F(GameEventsRTTITest, BoidBehaviorFlagsCountTransitionsAndPreserveIndependentControls)
{
    auto* boid = MakeGeom<ZHM3Boid>("BoidFlags");
    EXPECT_EQ(boid->m_BehaviorMask, 0x400000u);
    boid->EnableSeparation(2.5f, -1);
    boid->EnableSeparation(3.5f, 1);
    EXPECT_EQ(boid->m_BehaviorMask, 0x420004u);
    EXPECT_FLOAT_EQ(boid->m_fSeparation, 3.5f);
    boid->EnableCohesion(1);
    boid->EnableAllignment(1);
    EXPECT_EQ(boid->m_BehaviorMask, 0x46001Cu);
    boid->EnableSeparation(99.0f, 0);
    boid->EnableSeparation(99.0f, 0);
    EXPECT_FLOAT_EQ(boid->m_fSeparation, 3.5f);
    EXPECT_EQ(boid->m_BehaviorMask, 0x440018u);
    boid->ApplyConstantForce(1.0f, 2.0f, 3.0f, true);
    boid->EnableBanking(true);
    boid->UpdateLocalSpace(false);
    EXPECT_EQ(boid->m_BehaviorMask, 0x58018u);
    boid->ApplyConstantForce(4.0f, 5.0f, 6.0f, false);
    EXPECT_EQ(boid->m_vConstantForce, ZVector3(4.0f, 5.0f, 6.0f));
    EXPECT_EQ(boid->m_BehaviorMask, 0x50018u);
    boid->EnableStayInSphere(ZVector3(7.0f, 8.0f, 9.0f), 12.0f, 1);
    EXPECT_EQ(boid->m_pSphere, nullptr);
    EXPECT_EQ(boid->m_vSphere, ZVector3(7.0f, 8.0f, 9.0f));
    EXPECT_FLOAT_EQ(boid->m_fSphereRadius, 12.0f);
    boid->EnableStayInSphere(ZVector3(0.0f), 99.0f, 0);
    EXPECT_FLOAT_EQ(boid->m_fSphereRadius, 0.0f);
    EXPECT_EQ(boid->m_vSphere, ZVector3(7.0f, 8.0f, 9.0f));
    const auto mask = boid->m_BehaviorMask;
    boid->EnableStayInBox(0, 1);
    EXPECT_EQ(boid->m_BehaviorMask, mask);
    boid->m_vBoxForce = {9.0f, 8.0f, 7.0f};
    boid->m_vForceConstraint = {0.0f, 0.0f, 0.0f};
    boid->DisableAllBehaviors();
    EXPECT_EQ(boid->m_BehaviorMask, 0x10000u);
    EXPECT_EQ(boid->m_vForceConstraint, ZVector3(1.0f));
    EXPECT_EQ(boid->m_vConstantForce, ZVector3(0.0f));
    EXPECT_EQ(boid->m_vBoxForce, ZVector3(0.0f));
}

TEST_F(GameEventsRTTITest, BoidSafeTailVirtualsUpdateRealMoverWithoutGroundQueries)
{
    class TailDispatchProbe final : public ZHM3Boid
    {
    public:
        using ZHM3Boid::ZHM3Boid;
        void SetPos(float x, float y, float z) override
        {
            ++PositionCalls;
            ZHM3Boid::SetPos(x, y, z);
        }
        void SetUpVector(float x, float y, float z) override
        {
            ++UpCalls;
            ZHM3Boid::SetUpVector(x, y, z);
        }
        int PositionCalls = 0;
        int UpCalls = 0;
    };
    auto* parent = MakeGeom<ZGROUP>("BoidMoverParent");
    auto* mover = MakeGeom<ZSTDOBJ>("BoidMover");
    // SetRootTM needs a parent even for an identity world transform.
    mover->BaseGeom()->SetParent(parent->BaseGeom());
    auto* boid = MakeGeom<TailDispatchProbe>("BoidTail");
    boid->m_pMover = mover;
    boid->m_mLocalSpace.Reset();
    ZHM3Boid* runtime = boid;
    void (ZHM3Boid::*setPos)(float, float, float) = &ZHM3Boid::SetPos;
    void (ZHM3Boid::*setUp)(float, float, float) = &ZHM3Boid::SetUpVector;
    (runtime->*setPos)(12.0f, 34.0f, 56.0f);
    EXPECT_EQ(boid->PositionCalls, 1);
    EXPECT_EQ(boid->m_vPosition, ZVector3(12.0f, 34.0f, 56.0f));
    ZMat3x3 matrix;
    ZVector3 position;
    mover->GetRootTM(matrix, position);
    EXPECT_EQ(position, boid->m_vPosition);
    (runtime->*setUp)(0.0f, 2.0f, 0.0f);
    EXPECT_EQ(boid->UpCalls, 1);
    EXPECT_EQ(boid->m_mLocalSpace.YAxis(), ZVector3(0.0f, 1.0f, 0.0f));
    EXPECT_EQ(boid->m_vFacing, ZVector3(0.0f, 0.0f, -1.0f));
    mover->GetRootTM(matrix, position);
    EXPECT_EQ(matrix.YAxis(), boid->m_mLocalSpace.YAxis());
    EXPECT_EQ(position, boid->m_vPosition);
}

TEST_F(GameEventsRTTITest, FriskBoxConstructorAndEnabledTogglePreserveOtherFlags)
{
    auto* box = MakeGeom<ZFriskBox>("FriskDefaults");
    EXPECT_EQ(box->m_Vars, ZFriskBox::Enabled | ZFriskBox::SurrendWeapon);
    EXPECT_TRUE(box->IsEnabled());
    EXPECT_TRUE(box->IsSurrendWeaponEnabled());
    EXPECT_FALSE(box->CanPickupWeaponsItems());
    EXPECT_FLOAT_EQ(box->m_fOuterExtra10, 50.0f);
    EXPECT_FLOAT_EQ(box->m_fOuterExtra14, 50.0f);
    EXPECT_FLOAT_EQ(box->m_fOuterExtra18, 50.0f);
    EXPECT_EQ(box->m_vBoxSize, ZVector3(100.0f));
    EXPECT_EQ(box->m_vOuterBoxSize, ZVector3(150.0f, 100.0f, 150.0f));
    EXPECT_EQ(box->m_eFriskOp, ZFriskBox::eFriskOp_Attack);
    EXPECT_EQ(box->m_Guards.Count(), 0u);
    EXPECT_EQ(box->m_IgnoredWeapons.Count(), 0u);
    EXPECT_EQ(box->m_Access.Count(), 0u);
    box->m_Vars = 0xFFFFu;
    box->SetEnabled(false);
    box->SetEnabled(false);
    EXPECT_FALSE(box->IsEnabled());
    EXPECT_EQ(box->m_Vars, 0xFF7Fu);
    box->SetEnabled(true);
    box->SetEnabled(true);
    EXPECT_TRUE(box->IsEnabled());
    EXPECT_EQ(box->m_Vars, 0xFFFFu);
}

TEST_F(GameEventsProfileTest, FriskBoxIgnoredWeaponsMatchItemOrTemplateAndIgnoreNonWeapons)
{
    auto* box = MakeGeom<ZFriskBox>("FriskIgnored");
    auto* itemTemplate = MakeGeom<ZItemTemplate>("IgnoredTemplate");
    auto* weapon = MakeGeom<ZHM3ItemWeapon>("IgnoredWeapon");
    // Normally supplied by loading; the native weapon destructor resolves this ref.
    weapon->m_rMuzzleLight = 0;
    weapon->m_rItemTemplate = itemTemplate->GetRef();
    EXPECT_TRUE(box->IsIgnoredWeapon(itemTemplate->GetRef()));
    EXPECT_FALSE(box->IsIgnoredWeapon(weapon->GetRef()));
    box->m_IgnoredWeapons.Add(box->GetRef());
    EXPECT_FALSE(box->IsIgnoredWeapon(weapon->GetRef()));
    box->m_IgnoredWeapons.Add(weapon->GetRef());
    EXPECT_TRUE(box->IsIgnoredWeapon(weapon->GetRef()));
    box->m_IgnoredWeapons.Remove(weapon->GetRef());
    box->m_IgnoredWeapons.Add(itemTemplate->GetRef());
    EXPECT_TRUE(box->IsIgnoredWeapon(weapon->GetRef()));
    box->m_IgnoredWeapons.Clear();
    EXPECT_FALSE(box->IsIgnoredWeapon(weapon->GetRef()));
}

TEST_F(GameEventsRTTITest, CoverConstructorsAndOccupancyUseOwnerRatherThanThreat)
{
    ZHM3CoverPoint point;
    ZHM3LowCover low;
    ZHM3CoverCorner corner;
    ZHM3CylindricalCover cylinder;
    EXPECT_EQ(point.GetCoverType(), 0);
    EXPECT_EQ(low.GetCoverType(), 1);
    EXPECT_EQ(cylinder.GetCoverType(), 2);
    EXPECT_EQ(corner.GetCoverType(), 3);
    const ZVector3 position(1.0f, 2.0f, 3.0f);
    point.Init(position, ZVector3(1.0f, 0.0f, 0.0f), ZVector3(0.0f, 0.0f, 1.0f));
    EXPECT_EQ(point.m_vPosition, position);
    EXPECT_EQ(point.m_pThreat, nullptr);
    EXPECT_TRUE(point.IsCoverFree());
    auto* owner = MakeGeom<ZSTDOBJ>("CoverOwner");
    auto* threat = MakeGeom<ZSTDOBJ>("CoverThreat");
    point.OccupyCover(nullptr, threat);
    EXPECT_TRUE(point.IsCoverFree());
    EXPECT_EQ(point.m_pThreat, threat);
    point.OccupyCover(owner, nullptr);
    EXPECT_FALSE(point.IsCoverFree());
    EXPECT_EQ(point.m_pOwner, owner);
    point.ReleaseCover();
    EXPECT_TRUE(point.IsCoverFree());
    EXPECT_EQ(point.m_pThreat, nullptr);
    point.OccupyCover(owner, threat);
    point.Init(position, ZVector3(1.0f, 0.0f, 0.0f), ZVector3(0.0f, 0.0f, 1.0f));
    EXPECT_TRUE(point.IsCoverFree());
    EXPECT_EQ(point.m_pThreat, nullptr);
}

TEST_F(GameEventsRTTITest, CoverSevenSlotSurfaceDispatchesWithoutVirtualDestructor)
{
    EXPECT_FALSE(std::has_virtual_destructor_v<ZHM3CoverPoint>);
    EXPECT_FALSE(std::has_virtual_destructor_v<ZHM3LowCover>);
    EXPECT_FALSE(std::has_virtual_destructor_v<ZHM3CoverCorner>);
    EXPECT_FALSE(std::has_virtual_destructor_v<ZHM3CylindricalCover>);
    ZHM3CoverPoint point;
    point.Init(ZVector3(0.0f), ZVector3(1.0f, 0.0f, 0.0f), ZVector3(0.0f, 0.0f, 1.0f));
    ZHM3CoverPoint* runtime = &point;
    const ZVector3 threat(10.0f, 0.0f, 10.0f);
    EXPECT_TRUE(runtime->IsCover(threat));
    EXPECT_FLOAT_EQ(runtime->GetQuality(threat), 1.0f);
    runtime->CheckCover(); // No stored threat: no script/world dependency.
    sCover cover{};
    cover.position = {7.0f, 8.0f, 9.0f};
    runtime->GetPissPosDir(0, cover);
    EXPECT_EQ(cover.position, ZVector3(7.0f, 8.0f, 9.0f));
    runtime->GetCoverPosDir(cover, &threat);
    EXPECT_EQ(cover.position, ZVector3(0.0f));
    EXPECT_EQ(cover.movedirection, eDirection_DOWN);
    EXPECT_FLOAT_EQ(cover.distance, 0.0f);
    runtime->GetShootPosDir(cover, &threat, false);
    EXPECT_EQ(cover.movedirection, eDirection_UP);
    ZVector3 intermediate(7.0f, 8.0f, 9.0f);
    runtime->GetIntermediatePos(ZVector3(0.0f), threat, 1.0f, intermediate);
    EXPECT_EQ(intermediate, ZVector3(7.0f, 8.0f, 9.0f));
}

TEST_F(GameEventsRTTITest, DerivedCoverDispatchHonorsCornerSidesAndCylinderHeightBoundary)
{
    const ZVector3 origin(0.0f), a(1.0f, 0.0f, 0.0f), b(0.0f, 0.0f, 1.0f);
    ZHM3LowCover low;
    low.Init(origin, a, b);
    ZHM3CoverPoint* runtime = &low;
    const ZVector3 threat(10.0f, 0.0f, 10.0f);
    sCover cover{};
    runtime->GetShootPosDir(cover, &threat, true);
    EXPECT_EQ(cover.movedirection, eDirection_DOWN);
    ZHM3CoverCorner corner;
    runtime = &corner;
    corner.Init(origin, a, b, ZHM3CoverCorner::TYPE_0);
    EXPECT_FALSE(runtime->IsCover(threat));
    EXPECT_TRUE(runtime->IsCover(ZVector3(-10.0f, 0.0f, 10.0f)));
    corner.Init(origin, a, b, ZHM3CoverCorner::TYPE_1);
    EXPECT_TRUE(runtime->IsCover(ZVector3(-10.0f, 0.0f, 10.0f)));
    EXPECT_FALSE(runtime->IsCover(ZVector3(10.0f, 0.0f, -10.0f)));
    corner.Init(origin, a, b, ZHM3CoverCorner::TYPE_2);
    EXPECT_TRUE(runtime->IsCover(ZVector3(10.0f, 0.0f, -10.0f)));
    EXPECT_FALSE(runtime->IsCover(ZVector3(-10.0f, 0.0f, 10.0f)));
    ZHM3CylindricalCover cylinder;
    cylinder.Init(origin, 30.0f);
    EXPECT_FLOAT_EQ(cylinder.m_fRadius, 30.0f);
    EXPECT_TRUE(cylinder.IsCoverFree());
    runtime = &cylinder;
    EXPECT_TRUE(runtime->IsCover(ZVector3(-10.0f, 0.0f, -10.0f)));
    EXPECT_FLOAT_EQ(runtime->GetQuality(ZVector3(10.0f, 199.0f, 10.0f)), 1.0f);
    EXPECT_FLOAT_EQ(runtime->GetQuality(ZVector3(10.0f, 200.0f, 10.0f)), 0.005f);
    EXPECT_FLOAT_EQ(runtime->GetQuality(ZVector3(10.0f, -200.0f, 10.0f)), 0.005f);
}

TEST_F(GameEventsRTTITest, TrailControlConstructorInitializesCountByteAndAllReadState)
{
    // PC 0x5DC3D0 writes +0xED, not the preserved short at +0xEE.
    alignas(ZTrailControl) unsigned char storage[sizeof(ZTrailControl)];
    std::memset(storage, 0xA5, sizeof(storage));
    auto* control = znew_placement(reinterpret_cast<ZTrailControl*>(storage));
    EXPECT_EQ(control->m_ElementCount, 0u);
    EXPECT_EQ(storage[0xEE], 0xA5u);
    EXPECT_EQ(storage[0xEF], 0xA5u);
    EXPECT_EQ(control->m_currentTrail, -1);
    EXPECT_EQ(control->m_currentElement, 0);
    EXPECT_EQ(control->m_currentReadTrail, 0);
    EXPECT_EQ(control->m_currentReadElement, 0);
    for (int trail = 0; trail < 5; ++trail)
    {
        EXPECT_FALSE(control->m_bActiveTrails[trail]);
        for (int element = 0; element < 5; ++element)
        {
            EXPECT_EQ(control->m_pTrails[trail][element], nullptr);
            EXPECT_FALSE(control->m_bActiveElements[trail][element]);
            EXPECT_EQ(control->m_bDecalIndex[trail][element], 0);
        }
    }
    control->~ZTrailControl();
}

TEST_F(GameEventsRTTITest, TrailControlRegistrationLookupAndReadBoundariesUseNativeCount)
{
    ZTrailControl control;
    control.m_NumElements = 1234;
    ZBloodTrail* trails[7];
    for (int i = 0; i < 7; ++i)
    {
        trails[i] = MakeGeom<ZBloodTrail>("TrailElement");
        EXPECT_FALSE(trails[i]->m_bIsRegistered);
        control.RegisterItem(trails[i]);
        EXPECT_EQ(control.m_pTrails[i / 5][i % 5], trails[i]);
    }
    EXPECT_EQ(control.m_ElementCount, 7u);
    EXPECT_EQ(control.m_NumElements, 1234);
    control.m_currentReadTrail = 3;
    control.m_currentReadElement = 4;
    EXPECT_EQ(control.GetTrailByPointer(trails[6]), 1);
    EXPECT_EQ(control.m_currentReadTrail, 3);
    EXPECT_EQ(control.m_currentReadElement, 4);
    EXPECT_EQ(control.GetElementByPointer(trails[5]), 0);
    EXPECT_EQ(control.m_currentReadTrail, 1);
    EXPECT_EQ(control.m_currentReadElement, 0);
    control.m_bActiveElements[1][1] = true;
    EXPECT_EQ(control.GetNextElementInTrail(), trails[6]);
    EXPECT_EQ(control.GetNextElementInTrail(), nullptr);
    auto* absent = MakeGeom<ZBloodTrail>("UnregisteredTrail");
    EXPECT_EQ(control.GetElementByPointer(absent), -1);
    EXPECT_EQ(control.GetTrailByPointer(absent), -1);
    EXPECT_EQ(control.m_currentReadTrail, 1);
    EXPECT_EQ(control.m_currentReadElement, 2);
    control.m_currentReadElement = 4;
    EXPECT_EQ(control.GetNextElementInTrail(), nullptr);
    EXPECT_EQ(control.m_currentReadElement, 5);
    control.m_ElementCount = 24;
    control.RegisterItem(absent);
    EXPECT_EQ(control.m_pTrails[4][4], absent);
    EXPECT_EQ(control.m_ElementCount, 25u);
    control.RegisterItem(trails[0]);
    EXPECT_EQ(control.m_ElementCount, 25u);
    EXPECT_EQ(control.m_pTrails[4][4], absent);
    control.m_currentElement = 4;
    EXPECT_TRUE(control.NextElement());
    EXPECT_EQ(control.m_currentElement, 5);
    EXPECT_FALSE(control.NextElement());
    EXPECT_EQ(control.m_currentElement, 5);
}

TEST_F(GameEventsProfileTest, BloodTrailVirtualRegistrationIsOncePerConstructedGeometry)
{
    auto* control = ProfileGame().m_pTrailControl;
    ASSERT_NE(control, nullptr);
    EXPECT_EQ(control->m_ElementCount, 0u);
    auto* first = MakeGeom<ZBloodTrail>("BloodTrailFirst");
    auto* second = MakeGeom<ZBloodTrail>("BloodTrailSecond");
    ZGEOM* runtime = first;
    EXPECT_EQ(&runtime->GetProperties(), &ZBloodTrail::Info);
    EXPECT_TRUE(runtime->IsDerivedFrom<ZBloodTrail>());
    runtime->PostClassInit2();
    runtime->PostClassInit2();
    EXPECT_TRUE(first->m_bIsRegistered);
    EXPECT_EQ(control->m_ElementCount, 1u);
    runtime = second;
    runtime->PostClassInit2();
    EXPECT_TRUE(second->m_bIsRegistered);
    EXPECT_EQ(control->m_ElementCount, 2u);
    EXPECT_EQ(control->m_pTrails[0][0], first);
    EXPECT_EQ(control->m_pTrails[0][1], second);
    EXPECT_EQ(control->GetTrailByPointer(second), 0);
    EXPECT_EQ(control->GetElementByPointer(second), 1);
}

TEST_F(GameEventsRTTITest, CameraAndMetalAudioFactoriesExposePcMetadataAndSafeDefaults)
{
    auto& factory = ZBaseConRout::GetFactory();
    for (const char* name : {"ZGEOM_SecurityCamera", "SecurityCamera"})
    {
        SCOPED_TRACE(name);
        ASSERT_NE(factory.Find(name), nullptr);
        auto* camera = MakeEvent<ZSecurityCamera>(name);
        ASSERT_NE(camera, nullptr);
        ZEventBase* runtime = camera;
        EXPECT_STREQ(runtime->EventName(), "SecurityCamera");
        EXPECT_EQ(&runtime->GetProperties(), &ZSecurityCamera::Info);
        EXPECT_EQ(runtime->m_lRoutCases, 0x30u);
        ASSERT_NE(camera->GetRoutClassInfo(), nullptr);
        EXPECT_EQ(camera->GetRoutClassInfo()->Size(), 0x248u);
        EXPECT_EQ(camera->m_rSecurityControl, 0u);
        EXPECT_EQ(camera->m_iMaxBody, 0u);
        EXPECT_EQ(camera->m_iStoreBody, 0u);
        EXPECT_FLOAT_EQ(camera->m_ttLastPictureInPictureActivateTime, -120.0f);
    }
    for (const char* name : {"ZGEOM_MetalDetectorAudioDef", "MetalDetectorAudioDef"})
    {
        SCOPED_TRACE(name);
        ASSERT_NE(factory.Find(name), nullptr);
        auto* audio = MakeEvent<CMetalDetectorAudioDef>(name);
        ASSERT_NE(audio, nullptr);
        ZEventBase* runtime = audio;
        EXPECT_STREQ(runtime->EventName(), "MetalDetectorAudioDef");
        EXPECT_EQ(&runtime->GetProperties(), &CMetalDetectorAudioDef::Info);
        EXPECT_EQ(runtime->m_lRoutCases, 0x20u);
        ASSERT_NE(audio->GetRoutClassInfo(), nullptr);
        EXPECT_EQ(audio->GetRoutClassInfo()->Size(), 0x38u);
    }
    ExpectAnonymousChain(CMetalDetectorAudioDef::Info, {1, 1});
    ExpectAnonymousChain(ZSecurityCamera::Info, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 2, 2, 2});
}

TEST_F(GameEventsProfileTest, ActorCommunicationInitPublishesOnlyItsTypedGameDataReference)
{
    auto* communication = MakeEvent<ZActorCommunication>("ActorCommunication");
    ASSERT_NE(communication, nullptr);
    ProfileGame().m_rActorCommunication = 0;
    ProfileGame().m_rFightController = 0x12345678u;
    ProfileGame().m_rCoverList = 0x87654321u;

    communication->Init();

    EXPECT_EQ(ProfileGame().m_rActorCommunication, communication->GetRef());
    EXPECT_EQ(ProfileGame().m_rFightController, 0x12345678u);
    EXPECT_EQ(ProfileGame().m_rCoverList, 0x87654321u);
}

TEST_F(GameEventsRTTITest, ActorCommunicationNonHm3RegistrationIsDiagnosticNotAnAssertion)
{
    auto* communication = MakeEvent<ZActorCommunication>("ActorCommunication");
    auto* receiver = MakeGeom<ZSTDOBJ>("non-HM3 receiver");
    ASSERT_NE(communication, nullptr);
    ASSERT_NE(receiver, nullptr);

    EXPECT_NO_THROW(communication->RegisterRadioUser(receiver->GetRef(), 0xFFu));
    EXPECT_EQ(communication->m_iNrOfRadioUsers, 1);
    EXPECT_EQ(communication->m_aRadioUsers[0].rUser, receiver->GetRef());
    EXPECT_EQ(communication->m_aRadioUsers[0].iChannel, 0xFFu);
    EXPECT_FALSE(communication->IsReceiverDead(receiver));
    EXPECT_TRUE(communication->IsReceiverDead(nullptr));

    communication->m_iNrOfRadioUsers = 100;
    EXPECT_NO_THROW(communication->RegisterRadioUser(receiver->GetRef(), 0));
    EXPECT_EQ(communication->m_iNrOfRadioUsers, 100);
}

TEST_F(GameEventsRTTITest, BothFactoryNamesCreateRealEventsWithPcMetadataAndVirtualIdentity)
{
    struct Registration
    {
        const char* Qualified;
        const char* Short;
        uint32_t Size;
        uint32_t Cases;
        const RTP::ZPropertyInfo* Properties;
    };
    const Registration registrations[] = {
        {"ZGEOM_LightFlicker", "LightFlicker", 0x88, 0, &ZLightFlicker::Info},
        {"ZGEOM_ClothTracker", "ClothTracker", 0x88, 48, &ZClothTracker::Info},
        {"ZGEOM_KeycardReader", "KeycardReader", 0x8C, 48, &CKeycardReader::Info},
        {"ZGEOM_ExplosionController", "ExplosionController", 0x104, 48, &CExplosionController::Info},
    };
    auto& factory = ZBaseConRout::GetFactory();
    for (const auto& registration : registrations)
    {
        SCOPED_TRACE(registration.Short);
        const auto* qualified = factory.Find(registration.Qualified);
        const auto* plain = factory.Find(registration.Short);
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(plain, nullptr);
        EXPECT_EQ(qualified->m_pCreator, plain->m_pCreator);
        for (const char* name : {registration.Qualified, registration.Short})
        {
            auto* event = MakeEvent<ZBaseConRout>(name);
            ASSERT_NE(event, nullptr);
            ZEventBase* base = event;
            EXPECT_STREQ(base->EventName(), registration.Short);
            EXPECT_EQ(&base->GetProperties(), registration.Properties);
            EXPECT_EQ(base->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(base->m_lRoutCases, registration.Cases);
            const auto* metadata = event->GetRoutClassInfo();
            ASSERT_NE(metadata, nullptr);
            EXPECT_STREQ(metadata->ClassInfoName(), registration.Qualified);
            EXPECT_STREQ(metadata->m_szGeomName, "ZGEOM");
            EXPECT_EQ(metadata->Size(), registration.Size);
            EXPECT_EQ(metadata->m_lPrio, 0);
            EXPECT_EQ(metadata->RoutCases(), registration.Cases);
            EXPECT_EQ(event->UnknownCommand(Message("GameEvents.Unhandled"), nullptr), 0);
        }
    }
}

TEST_F(GameEventsRTTITest, PcVirtualSurfaceRetainsInheritedSerializerAndRoutingSlots)
{
    ExpectInheritedPcSlots<ZLightFlicker>();
    ExpectInheritedPcSlots<ZClothTracker>();
    ExpectInheritedPcSlots<CKeycardReader>();
    ExpectInheritedPcSlots<CExplosionController>();
    EXPECT_TRUE((std::is_same_v<decltype(&ZLightFlicker::Command), decltype(&ZEventBase::Command)>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZClothTracker::Command), decltype(&ZEventBase::Command)>));
    EXPECT_TRUE((std::is_same_v<decltype(&CKeycardReader::Command), int (CKeycardReader::*)(ZMSGID, ZDATA)>));
    EXPECT_TRUE((std::is_same_v<decltype(&CExplosionController::Command), int (CExplosionController::*)(ZMSGID, ZDATA)>));
}

TEST_F(GameEventsRTTITest, AnonymousPropertyChainsRetainPcOrderFiltersAndCallbacks)
{
    ExpectAnonymousChain(ZLightFlicker::Info, {1, 1, 1, 1, 1, 1, 2, 2, 2});
    ExpectAnonymousChain(ZClothTracker::Info, {2, 2, 2});
    ExpectAnonymousChain(CKeycardReader::Info, {2, 3, 1, 1, 1, 1, 1, 2, 2, 2, 1, 2});
    ExpectAnonymousChain(CExplosionController::Info, {1, 1, 1, 1, 1, 1, 1, 3, 1});
    const auto* counter = reinterpret_cast<const RTP::ZDataProperty<float>*>(ZClothTracker::Info.First);
    EXPECT_EQ(counter->m_Offset, CLASS_PROPERTY(ZClothTracker, m_fInspectTime));
    EXPECT_EQ(counter->m_VirtualTable, &RTP::VirtualTables::Data_float);
    const auto* speed = reinterpret_cast<const RTP::ZDataProperty<float>*>(counter->m_Node.m_Next);
    EXPECT_EQ(speed->m_Offset, CLASS_PROPERTY(ZClothTracker, m_fDiffSpeedMult));
    const auto* cloth = reinterpret_cast<const RTP::ZDataProperty<int>*>(speed->m_Node.m_Next);
    EXPECT_EQ(cloth->m_Offset, CLASS_PROPERTY(ZClothTracker, m_iCurrInspectCloth));
    EXPECT_EQ(cloth->m_VirtualTable, &RTP::VirtualTables::Data_int);
}

TEST_F(GameEventsRTTITest, LightFlickerConstructorHasPcSentinelAndEmptyTables)
{
    auto* flicker = MakeEvent<ZLightFlicker>("LightFlicker");
    ASSERT_NE(flicker, nullptr);
    EXPECT_TRUE(flicker->m_bState);
    EXPECT_FLOAT_EQ(flicker->m_fDelay, 0.0f);
    EXPECT_EQ(std::bit_cast<uint32_t>(flicker->m_fTimeCounter), 0x7E958599u);
    EXPECT_EQ(flicker->m_OnGeoms.Count(), 0u);
    EXPECT_EQ(flicker->m_OffGeoms.Count(), 0u);
    // PC leaves the configuration scalars and affected-switch pointer to loading/Init.
}

TEST_F(GameEventsRTTITest, LightFlickerVirtualFrameUpdateHonorsDelayWithoutToggling)
{
    auto* flicker = MakeEvent<ZLightFlicker>("LightFlicker");
    ASSERT_NE(flicker, nullptr);
    flicker->m_pAffectedByLightSwitch = nullptr;
    flicker->m_iFlickerTime = 0;
    flicker->m_fDelay = 1.0f;
    SysInterface().m_fActualTimeDelta = 0.25f;
    ZEventBase* event = flicker;
    event->FrameUpdate();
    EXPECT_FLOAT_EQ(flicker->m_fDelay, 0.75f);
    EXPECT_TRUE(flicker->m_bState);
    EXPECT_EQ(std::bit_cast<uint32_t>(flicker->m_fTimeCounter), 0x7E958599u);
}

TEST_F(GameEventsRTTITest, LightFlickerSavedGameSerializationExcludesConfiguration)
{
    auto* flicker = MakeEvent<ZLightFlicker>("LightFlicker");
    ASSERT_NE(flicker, nullptr);
    flicker->m_bState = false;
    flicker->m_fDelay = 2.5f;
    flicker->m_fTimeCounter = 9.0f;
    EventOutputStream stream(ISerializerStream::CONTENT_SavedGame);
    ZEventBase* event = flicker;
    event->SaveObject(stream);
    EXPECT_EQ(stream.AnonymousTypes, (std::vector<ISerializerStream::EPropertyType>{
        ISerializerStream::PT_Bool, ISerializerStream::PT_Float32, ISerializerStream::PT_Float32}));
    EXPECT_EQ(stream.AnonymousFloats, (std::vector<float>{2.5f, 9.0f}));
    EXPECT_EQ(stream.AnonymousNumbers, (std::vector<int64_t>{0}));
    EXPECT_EQ(stream.UnexpectedCalls, 0);
}

TEST_F(GameEventsRTTITest, ClothTrackerConstructorBuildsPcArraysAndZeroInspectionTimer)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    EXPECT_FLOAT_EQ(tracker->m_fInspectTime, 0.0f);
    EXPECT_EQ(tracker->m_Clothes.Count(), 0u);
    EXPECT_EQ(tracker->m_Inspectors.Count(), 0u);
    EXPECT_EQ(tracker->m_Clothes.m_ItemSize, 0xCu);
    EXPECT_EQ(tracker->m_Inspectors.m_ItemSize, 0x10u);
    EXPECT_EQ(tracker->m_Clothes.m_BlockSizeExhibitor, 5u);
    EXPECT_EQ(tracker->m_Inspectors.m_BlockSizeExhibitor, 5u);
    EXPECT_EQ(tracker->GetClothInfoIndex(101), static_cast<uint32_t>(-1));
    EXPECT_EQ(tracker->GetInspectorIndex(101, 202), -1);
}

TEST_F(GameEventsRTTITest, ClothTrackerLookupsUseSuitAndInspectorTogetherWithoutChangingQuality)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    tracker->m_Clothes.Add(SClothInfo{101, 0.7f, false, {}});
    tracker->m_Clothes.Add(SClothInfo{102, 0.5f, true, {}});
    SInspector first{};
    first.rSeerActor = 201;
    first.fQuality = 0.25f;
    first.iClothIdx = 1;
    tracker->m_Inspectors.Add(first);
    first.iClothIdx = 0;
    first.fQuality = 0.75f;
    tracker->m_Inspectors.Add(first);
    EXPECT_EQ(tracker->GetClothInfoIndex(101), 0u);
    EXPECT_EQ(tracker->GetClothInfoIndex(102), 1u);
    EXPECT_EQ(tracker->GetClothInfoIndex(103), static_cast<uint32_t>(-1));
    EXPECT_EQ(tracker->GetInspectorIndex(102, 201), 0);
    EXPECT_EQ(tracker->GetInspectorIndex(101, 201), 1);
    EXPECT_EQ(tracker->GetInspectorIndex(101, 202), -1);
    EXPECT_EQ(tracker->GetInspectorIndex(103, 201), -1);
    EXPECT_FLOAT_EQ(tracker->m_Clothes[0].fDisguiseQuality, 0.7f);
    EXPECT_FLOAT_EQ(tracker->m_Clothes[1].fDisguiseQuality, 0.5f);
    EXPECT_FLOAT_EQ(tracker->m_Inspectors[0].fQuality, 0.25f);
    EXPECT_FLOAT_EQ(tracker->m_Inspectors[1].fQuality, 0.75f);
}

TEST_F(GameEventsRTTITest, ClothTrackerVirtualCopyDoesNotCopyQualityArraysOrScalars)
{
    // PC 0x5C91C0 copies only the vptr. Same-class source keeps both real objects valid.
    auto* source = MakeEvent<ZClothTracker>("ClothTracker");
    auto* destination = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(source, nullptr);
    ASSERT_NE(destination, nullptr);
    source->m_Clothes.Add(SClothInfo{101, 0.7f, false, {}});
    source->m_fInspectTime = 8.0f;
    destination->m_Clothes.Add(SClothInfo{202, 0.25f, true, {}});
    destination->m_fInspectTime = 2.0f;
    ZEventBase* event = destination;
    event->CopyData(source);
    ASSERT_EQ(destination->m_Clothes.Count(), 1u);
    EXPECT_EQ(destination->m_Clothes[0].rHitmanAs, 202u);
    EXPECT_FLOAT_EQ(destination->m_Clothes[0].fDisguiseQuality, 0.25f);
    EXPECT_TRUE(destination->m_Clothes[0].bDisguiseBlown);
    EXPECT_FLOAT_EQ(destination->m_fInspectTime, 2.0f);
    EXPECT_EQ(&event->GetProperties(), &ZClothTracker::Info);
}

TEST_F(GameEventsRTTITest, ClothTrackerInheritedSerializationUsesOnlyThreeSavedGameFields)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    tracker->m_fInspectTime = 0.25f;
    tracker->m_fDiffSpeedMult = 1.75f;
    tracker->m_iCurrInspectCloth = -1;
    tracker->m_Clothes.Add(SClothInfo{101, 0.7f, false, {}});
    ZEventBase* event = tracker;
    EventOutputStream level(ISerializerStream::CONTENT_LevelFile);
    event->SaveObject(level);
    EXPECT_EQ(level.TokenCalls, 0u);
    EventOutputStream saved(ISerializerStream::CONTENT_SavedGame);
    event->SaveObject(saved);
    EXPECT_EQ(saved.AnonymousTypes, (std::vector<ISerializerStream::EPropertyType>{
        ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Int32}));
    EXPECT_EQ(saved.AnonymousFloats, (std::vector<float>{0.25f, 1.75f}));
    EXPECT_EQ(saved.AnonymousNumbers, (std::vector<int64_t>{-1}));
    EXPECT_TRUE(saved.ArrayCounts.empty());
    EXPECT_EQ(saved.UnexpectedCalls, 0);
}

TEST_F(GameEventsProfileTest, ClothNotorietyModifiersMatchPcThresholdsAndResetBetweenCalls)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    auto& profile = ProfileGame().m_LevelLinking.m_sProfile;
    profile.m_iDifficulty = 2;
    profile.m_aDifficulties[0].m_iNotoriety = 100;
    struct Case { uint32_t Notoriety; float Speed; float Distance; };
    const Case cases[] = {{0, 1, 1}, {29, 1, 1}, {30, 1.1f, 1}, {39, 1.1f, 1},
        {40, 1.15f, 1}, {49, 1.15f, 1}, {50, 1.2f, 1}, {59, 1.2f, 1},
        {60, 1.2f, 1.1f}, {69, 1.2f, 1.1f}, {70, 1.25f, 1.2f}, {79, 1.25f, 1.2f},
        {80, 1.25f, 1.3f}, {89, 1.25f, 1.3f}, {90, 1.4f, 1.5f}, {100, 1.4f, 1.5f},
        {101, 1, 1}, {0, 1, 1}};
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.Notoriety);
        profile.m_aDifficulties[2].m_iNotoriety = test.Notoriety;
        tracker->CalculateNotorietyModifiers();
        EXPECT_EQ(tracker->m_iNotoriety, static_cast<int>(test.Notoriety));
        EXPECT_FLOAT_EQ(tracker->m_fNotorietySpeedMult, test.Speed);
        EXPECT_FLOAT_EQ(tracker->m_fNotorietyDistMult, test.Distance);
    }
}

TEST_F(GameEventsProfileTest, ClothVirtualInit2ReadsCurrentDifficultySettingsAndProfileNotoriety)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    ZDifficultySettings settings{};
    auto& profile = ProfileGame().m_LevelLinking.m_sProfile;
    profile.m_iDifficulty = 1;
    profile.m_aDifficulties[1].m_iNotoriety = 65;
    settings.aSettings[1].fseethroughdisguisespeed = 2.25f;
    settings.aSettings[1].fforgetdisguisespeed = 3.5f;
    settings.aSettings[1].fseethroughdisguisedistance = 450.0f;
    auto* ownedSettings = ProfileGame().m_pDifficultySettings;
    ProfileGame().m_pDifficultySettings = &settings;
    ZEventBase* event = tracker;
    event->Init2();
    EXPECT_FLOAT_EQ(tracker->m_fDiffSpeedMult, 2.25f);
    EXPECT_FLOAT_EQ(tracker->m_fDiffForgetMult, 3.5f);
    EXPECT_FLOAT_EQ(tracker->m_fDiffSeeThroughDisguiseDistance, 450.0f);
    EXPECT_EQ(tracker->m_iNotoriety, 65);
    EXPECT_FLOAT_EQ(tracker->m_fNotorietySpeedMult, 1.2f);
    EXPECT_FLOAT_EQ(tracker->m_fNotorietyDistMult, 1.1f);
    ProfileGame().m_pDifficultySettings = ownedSettings;
}

TEST_F(GameEventsRTTITest, KeycardReaderConstructorInitializesPcConfigurationAndTables)
{
    auto* reader = MakeEvent<CKeycardReader>("KeycardReader");
    ASSERT_NE(reader, nullptr);
    EXPECT_EQ(reader->m_pAction, nullptr);
    EXPECT_EQ(reader->m_rControlledObject.GetRef(), 0u);
    EXPECT_STREQ(reader->m_szKeyCardTemplates.c_str(), "");
    EXPECT_EQ(reader->m_szKeyCard.m_StringObject, nullptr);
    EXPECT_EQ(reader->m_msgObjectActivator.m_Value, 0);
    EXPECT_EQ(reader->m_sValidCardSound, 0u);
    EXPECT_EQ(reader->m_sInvalidCardSound, 0u);
    EXPECT_EQ(reader->m_rValidKeyCardTemplate.Count(), 0u);
    EXPECT_EQ(reader->m_rValidKeycardItems.Count(), 0u);
    EXPECT_FALSE(reader->m_bElevRequested);
    EXPECT_FALSE(reader->m_bUseLnkAction);
    EXPECT_EQ(reader->m_eObjectType, eDoor);
}

TEST_F(GameEventsRTTITest, KeycardPropertyTypesAndControlledObjectEnumMatchPcMetadata)
{
    auto* node = CKeycardReader::Info.First;
    ASSERT_NE(node, nullptr);
    const auto* action = reinterpret_cast<const RTP::ZDataProperty<ZAction*>*>(node);
    EXPECT_EQ(action->m_Offset, CLASS_PROPERTY(CKeycardReader, m_pAction));
    EXPECT_EQ(action->m_VirtualTable, &RTP::VirtualTables::Data_ZAction_ptr);
    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    const auto* controlled = reinterpret_cast<const RTP::ZDataProperty<ZGEOMREF>*>(node);
    EXPECT_EQ(controlled->m_Offset, CLASS_PROPERTY(CKeycardReader, m_rControlledObject));
    EXPECT_EQ(controlled->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    while (node->m_Next) node = node->m_Next;
    const auto* objectType = reinterpret_cast<const RTP::ZEnumProperty*>(node);
    EXPECT_EQ(objectType->m_Offset, CLASS_PROPERTY(CKeycardReader, m_eObjectType));
    EXPECT_EQ(objectType->m_VirtualTable, &RTP::VirtualTables::Enum);
    ASSERT_NE(objectType->m_Info, nullptr);
    EXPECT_STREQ(objectType->m_Info->m_Name, "eControlledObjecttype");
    EXPECT_EQ(objectType->m_Info->GetSize(), 4u);
    EXPECT_STREQ(objectType->m_Info->FindItem(uint32_t{0}), "eDoor");
    EXPECT_STREQ(objectType->m_Info->FindItem(uint32_t{1}), "eElevator");
    EXPECT_EQ(objectType->m_Info->FindItem(uint32_t{2}), nullptr);
}

TEST_F(GameEventsRTTITest, KeycardLocationCommandClearsReplyForMissingLinkedOrControlledGeometry)
{
    auto* reader = MakeEvent<CKeycardReader>("KeycardReader");
    ASSERT_NE(reader, nullptr);
    ZEventBase* event = reader;
    sQueryLnkObjLocation request{0, true};
    EXPECT_EQ(event->Command(Message("MSG_DETERMINELNKOBJLOC"), &request), 0);
    EXPECT_FALSE(request.m_bLocatedNearToKeycardReader);
    auto* linked = MakeGeom<ZLNKOBJ>("linked");
    request.m_geomToDetermineREF = linked->GetRef();
    request.m_bLocatedNearToKeycardReader = true;
    EXPECT_EQ(event->Command(Message("MSG_DETERMINELNKOBJLOC"), &request), 0);
    EXPECT_FALSE(request.m_bLocatedNearToKeycardReader);
}

TEST_F(GameEventsRTTITest, KeycardLocationCommandRepliesFromDoorNormalOnBothSidesAndPlane)
{
    auto* reader = MakeEvent<CKeycardReader>("KeycardReader");
    ASSERT_NE(reader, nullptr);
    auto* readerGeom = MakeGeom<ZSTDOBJ>("reader");
    auto* door = MakeGeom<DoorInfoReply>("door");
    auto* linked = MakeGeom<ZLNKOBJ>("linked");
    reader->m_pBaseGeom = readerGeom;
    reader->m_rControlledObject.m_Value = door->GetRef();
    door->RequestDoorInfo = Message("RequestDoorInfo");
    door->BaseGeom()->m_vPos = ZVector3(0.0f, 100.0f, 100.0f);
    struct Case { float ReaderZ; float LinkedZ; bool Near; };
    const Case cases[] = {{110, 105, true}, {110, 95, false}, {90, 95, true},
        {90, 105, false}, {110, 100, false}};
    ZEventBase* event = reader;
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.LinkedZ);
        readerGeom->BaseGeom()->m_vPos = ZVector3(0.0f, -300.0f, test.ReaderZ);
        linked->BaseGeom()->m_vPos = ZVector3(0.0f, 700.0f, test.LinkedZ);
        sQueryLnkObjLocation request{linked->GetRef(), !test.Near};
        EXPECT_EQ(event->Command(Message("MSG_DETERMINELNKOBJLOC"), &request), 0);
        EXPECT_EQ(request.m_bLocatedNearToKeycardReader, test.Near);
    }
    EXPECT_EQ(door->Replies, 5);
}

TEST_F(GameEventsRTTITest, KeycardPostLoadDispatchesResetOnlyForSavedGame)
{
    KeycardResetProbe reader;
    reader.InitBaseConRout(&CKeycardReader::CKeycardReader_Producer.m_Data);
    ZEventBase* event = &reader;
    EventOutputStream level(ISerializerStream::CONTENT_LevelFile);
    EventOutputStream saved(ISerializerStream::CONTENT_SavedGame);
    EXPECT_TRUE(event->PostLoad(level));
    EXPECT_EQ(reader.ResetCalls, 0);
    EXPECT_TRUE(event->PostLoad(saved));
    EXPECT_EQ(reader.ResetCalls, 1);
    EXPECT_EQ(level.TokenCalls, 0u);
    EXPECT_EQ(saved.TokenCalls, 0u);
}

TEST_F(GameEventsRTTITest, ExplosionConstructorAndIdleVirtualDispatchLeaveStateUnchanged)
{
    auto* explosion = MakeEvent<CExplosionController>("ExplosionController");
    ASSERT_NE(explosion, nullptr);
    EXPECT_FALSE(explosion->m_bExploded);
    EXPECT_FALSE(explosion->m_bExploding);
    EXPECT_EQ(explosion->m_rAfterEffectGeomsToActivate.Count(), 0u);
    EXPECT_EQ(explosion->m_rAfterEffectGeomsToInactivate.Count(), 0u);
    explosion->m_fHitPoints = 42.0f;
    explosion->m_iNumberOfTargets = 7;
    explosion->m_iTargetCheck = 3;
    ZEventBase* event = explosion;
    EXPECT_EQ(event->Command(Message("GameEvents.Unhandled"), nullptr), 0);
    event->FrameUpdate();
    EXPECT_FALSE(explosion->m_bExploded);
    EXPECT_FALSE(explosion->m_bExploding);
    EXPECT_FLOAT_EQ(explosion->m_fHitPoints, 42.0f);
    EXPECT_EQ(explosion->m_iNumberOfTargets, 7u);
    EXPECT_EQ(explosion->m_iTargetCheck, 3u);
}

TEST_F(GameEventsRTTITest, ExplosionInit2CallsVirtualResetRatherThanQualifiedReset)
{
    ExplosionResetProbe explosion;
    explosion.InitBaseConRout(&CExplosionController::CExplosionController_Producer.m_Data);
    ZEventBase* event = &explosion;
    event->Init2();
    EXPECT_EQ(explosion.ResetCalls, 1);
    EXPECT_FALSE(explosion.m_bExploded);
    EXPECT_FALSE(explosion.m_bExploding);
}

TEST_F(GameEventsProfileTest, ExplosionProjectileDamageDuplicatesEffectOnceAndFinishesOnNextUpdate)
{
    auto* root = MakeGeom<ZROOM>("explosion root");
    auto* owner = MakeGeom<ExplosionGeometry>("barrel controller owner");
    auto* effect = MakeGeom<ExplosionGeometry>("explosion effect template");
    auto* replacement = MakeGeom<ExplosionGeometry>("independent explosion effect");
    auto* attacker = MakeGeom<ZSTDOBJ>("explosion attacker");
    auto* weapon = MakeGeom<ZHM3ItemWeapon>("explosion weapon");
    auto* itemTemplate = MakeGeom<ExplosionWeaponTemplate>("explosion weapon template");
    auto* explosion = MakeEvent<CExplosionController>("ExplosionController");
    ASSERT_NE(explosion, nullptr);
    owner->BaseGeom()->SetParent(root->BaseGeom());
    attacker->BaseGeom()->m_lControl &= ~2u;
    attacker->BaseGeom()->m_vPos = ZVector3(0, 0, 30);
    owner->BaseGeom()->m_vPos = ZVector3(0, 0, 10);
    replacement->BaseGeom()->m_lControl |= ZCDYNAMIC | ZCROOMASSIGN;
    effect->Replacement = replacement;
    weapon->SetItemTemplate(itemTemplate->GetRef());
    explosion->m_pBaseGeom = owner;
    explosion->m_rEffectGroup.m_Value = effect->GetRef();
    explosion->m_rExplodedGeom.m_Value = 0;
    explosion->m_fMaxRange = 100.0f;
    explosion->m_fHitPoints = 10.0f;
    explosion->m_msgDirectActivationMessage.m_Value = Message("Explosion.Direct");
    explosion->m_iNumberOfTargets = 17;
    explosion->m_iTargetCheck = 9;

    ExplosionCollision collision;
    struct RestoreExplosionGlobals
    {
        ZCollisionBase* Collision = ZCollisionBase::s_pCollisionBase;
        ZROOM*& Root;
        ZROOM* PreviousRoot;
        explicit RestoreExplosionGlobals(ZROOM*& root) : Root(root), PreviousRoot(root) {}
        ~RestoreExplosionGlobals() { ZCollisionBase::s_pCollisionBase = Collision; Root = PreviousRoot; }
    } restore{EngineData().m_pRoot};
    EngineData().m_pRoot = root;
    ZCollisionBase::s_pCollisionBase = &collision;
    collision.Attacker = attacker;
    ZHM3Damage damage{};
    damage.m_eDamageType = PROJECTILE;
    damage.HitInfo.rWeapon = weapon->GetRef();
    damage.HitInfo.rWeaponOwner = attacker->GetRef();
    damage.HitInfo.fRange = 999.0f;
    const auto projectileHit = Message("ProjectileHit");

    explosion->Command(projectileHit, &damage);
    EXPECT_FLOAT_EQ(explosion->m_fHitPoints, 5.0f);
    EXPECT_FLOAT_EQ(itemTemplate->Distance, 20.0f);
    EXPECT_EQ(effect->Duplications, 0u);
    explosion->Command(projectileHit, &damage);
    EXPECT_TRUE(explosion->m_bExploded);
    EXPECT_TRUE(explosion->m_bExploding);
    EXPECT_EQ(explosion->m_iNumberOfTargets, 0u);
    EXPECT_EQ(explosion->m_iTargetCheck, 0u);
    EXPECT_EQ(collision.Queries, 1u);
    EXPECT_EQ(attacker->Control() & 2u, 0u);
    EXPECT_EQ(effect->Duplications, 1u);
    EXPECT_EQ(effect->Destination, root);
    EXPECT_EQ(effect->Position, ZVector3(0, 0, 10));
    EXPECT_NE(explosion->m_lRoutCases & 0x10u, 0u);

    explosion->Command(projectileHit, &damage);
    explosion->Command(explosion->m_msgDirectActivationMessage.m_Value, nullptr);
    EXPECT_EQ(itemTemplate->Calls, 2u);
    EXPECT_EQ(effect->Duplications, 1u);
    explosion->FrameUpdate();
    EXPECT_FALSE(explosion->m_bExploding);
    EXPECT_TRUE(explosion->m_bExploded);
    EXPECT_EQ(owner->Deactivations, 1u);
    EXPECT_EQ(replacement->Deactivations, 0u);
    EXPECT_EQ(explosion->m_lRoutCases & 0x10u, 0u);
}

TEST_F(GameEventsRTTITest, ExplosionExplosivePacketUsesBaseDamageAndIgnoresRepeatAfterDetonation)
{
    auto* explosion = MakeEvent<CExplosionController>("ExplosionController");
    ASSERT_NE(explosion, nullptr);
    explosion->m_fHitPoints = 25.0f;
    explosion->m_msgDirectActivationMessage.m_Value = Message("Explosion.Direct");
    ZHM3Damage damage{};
    damage.m_eDamageType = EXPLOSIVE;
    damage.m_fBaseDamage = 12.5f;
    // No weapon/template refs: explosive damage must not enter CalculateDamage.
    explosion->Command(Message("ProjectileHit"), &damage);
    EXPECT_FLOAT_EQ(explosion->m_fHitPoints, 12.5f);
    EXPECT_FALSE(explosion->m_bExploded);
    explosion->m_bExploded = true;
    explosion->Command(Message("ProjectileHit"), &damage);
    EXPECT_FLOAT_EQ(explosion->m_fHitPoints, 12.5f);
}

TEST_F(GameEventsRTTITest, ExplosionDamageRoutesThroughGeometryToAttachedControllerWithLinearFalloff)
{
    auto* source = MakeGeom<ZSTDOBJ>("explosion source");
    auto* target = MakeGeom<ZSTDOBJ>("explosion recipient");
    auto* sender = MakeEvent<CExplosionController>("ExplosionController");
    auto* receiver = MakeEvent<CExplosionController>("ExplosionController");
    ASSERT_NE(sender, nullptr);
    ASSERT_NE(receiver, nullptr);
    sender->m_pBaseGeom = source;
    sender->m_fMaxDamage = 20.0f;
    sender->m_fMaxDamageRange = 10.0f;
    sender->m_fMaxRange = 30.0f;
    receiver->m_fHitPoints = 100.0f;
    receiver->m_msgDirectActivationMessage.m_Value = Message("Explosion.Direct");
    target->AttachEvent(*receiver);
    struct DetachReceiver
    {
        ZGEOM* Target;
        ZEventBase* Event;
        ~DetachReceiver() { Target->RemoveEventFromList(Event); }
    } detach{target, receiver};
    receiver->m_Status = ZEventBase::STATUS_OK;
    ASSERT_EQ(target->FindEvent("ExplosionController"), receiver);

    COLI collision;
    collision.ColiRef = target->GetRef();
    collision.lp = ZVector3(0, 0, 0);
    collision.cp = ZVector3(0, 0, 5);
    sender->ApplyDamage(collision);
    EXPECT_FLOAT_EQ(receiver->m_fHitPoints, 80.0f);
    collision.cp.z = 20.0f;
    sender->ApplyDamage(collision);
    EXPECT_FLOAT_EQ(receiver->m_fHitPoints, 70.0f);
    collision.cp.z = 30.0f;
    sender->ApplyDamage(collision);
    EXPECT_FLOAT_EQ(receiver->m_fHitPoints, 70.0f);
    EXPECT_FALSE(receiver->m_bExploded);

}

TEST_F(GameEventsRTTITest, ExplosionInheritedSavedGameSerializationIncludesOnlyHitPoints)
{
    auto* explosion = MakeEvent<CExplosionController>("ExplosionController");
    ASSERT_NE(explosion, nullptr);
    explosion->m_fHitPoints = 37.5f;
    EventOutputStream stream(ISerializerStream::CONTENT_SavedGame);
    ZEventBase* event = explosion;
    event->SaveObject(stream);
    EXPECT_EQ(stream.AnonymousTypes, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Float32}));
    EXPECT_EQ(stream.AnonymousFloats, (std::vector<float>{37.5f}));
    EXPECT_TRUE(stream.AnonymousNumbers.empty());
    EXPECT_TRUE(stream.ArrayCounts.empty());
    EXPECT_EQ(stream.UnexpectedCalls, 0);
}
