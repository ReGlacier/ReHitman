#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(std::is_same_v<decltype(&ZHitman3::IsFiberwireTightened), bool (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetMovementOnTable),
        ZMovementBase* (ZHitman3::*)()>);

    struct RemainingMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        RemainingMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(RemainingMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(RemainingMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(RemainingMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(RemainingMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(RemainingMaterials, Data);
        }
    };

    class RemainingInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class RemainingHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        uint32_t CurrentLnkActionId() const override { return ActionId; }
        ZMovementBase* GetMovement(ZHM3MOVEMENTS type) override
        {
            ++MovementQueries;
            RequestedMovement = type;
            return Movement;
        }
        uint32_t ActionId = 0;
        int MovementQueries = 0;
        ZHM3MOVEMENTS RequestedMovement = static_cast<ZHM3MOVEMENTS>(0);
        ZMovementBase* Movement = nullptr;
    };

    class ZHitman3RemainingTest : public Tests::EngineFixture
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
            PreviousGame = g_pGameData;
            PreviousInput = SysInput::instance;
            PreviousActions = Action::instance;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            const bool init = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<RemainingInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_LevelControl = nullptr;
            Root = Geom<ZROOM>("Root");
            EngineData().m_pRoot = Root;
            Player = Geom<RemainingHitman>("Remaining");
            Player->BaseGeom()->SetParent(Root->BaseGeom());
        }

        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            auto* consoleStrafe = Player ? static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe) : nullptr;
            for (int i = GeomCount - 1; i >= 0; --i)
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
            ZUniMemory::Delete(consoleStrafe);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Actions);
            Action::instance = PreviousActions;
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        ZActionManager* PreviousActions = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        struct ResolverState { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<ResolverState> Resolvers;
        RemainingMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* Configuration = nullptr;
        RemainingInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        ZROOM* Root = nullptr;
        RemainingHitman* Player = nullptr;
        ZGEOM* Geoms[16]{};
        int GeomCount = 0;
    };
}

// PC 0x5ECF90 compares CurrentLnkActionId against the dedicated tightening id.
TEST_F(ZHitman3RemainingTest, FiberwireTightenedMatchesDedicatedActionId)
{
    Player->ActionId = 0x10000007u;
    EXPECT_TRUE(Player->IsFiberwireTightened());

    Player->ActionId = 0x10000006u;
    EXPECT_FALSE(Player->IsFiberwireTightened());

    Player->ActionId = 0;
    EXPECT_FALSE(Player->IsFiberwireTightened());
}

// PC 0x5F1E90 forwards movement slot 24 (HM3MC_M13TABLE) to GetMovement.
TEST_F(ZHitman3RemainingTest, MovementOnTableQueriesSlot24)
{
    auto* sentinel = reinterpret_cast<ZMovementBase*>(static_cast<uintptr_t>(0x1234));
    Player->Movement = sentinel;

    EXPECT_EQ(Player->GetMovementOnTable(), sentinel);
    EXPECT_EQ(Player->MovementQueries, 1);
    EXPECT_EQ(static_cast<int>(Player->RequestedMovement), 24);
    EXPECT_EQ(static_cast<int>(Glacier::HM3MC_M13TABLE), 24);
}
