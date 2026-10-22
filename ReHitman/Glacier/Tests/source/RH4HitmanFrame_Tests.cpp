#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZTie.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/ZWaterManager.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(std::is_same_v<decltype(&ZHitman3::UpdateAdrenaline), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::UpdateHumanShield), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHM3Inventory::CycleInventoryToHands), void (ZHM3Inventory::*)()>);
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatus, 0x3D8);
    RE_VERIFY_OFFSET(ZHitman3, m_pCameraControl, 0xB50);
    RE_VERIFY_OFFSET(ZHitman3, m_fMapClosedTime, 0xF88);
    RE_VERIFY_OFFSET(ZHitman3, m_GrabData, 0xFFC);
    RE_VERIFY_OFFSET(ZHitman3, m_vForceDragpos, 0x142C);

    template <typename T> struct FrameSaved
    {
        T& Value;
        T Previous;
        explicit FrameSaved(T& value) : Value(value), Previous(value) {}
        ~FrameSaved() { Value = Previous; }
    };

    struct FrameMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        FrameMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(FrameMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(FrameMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(FrameMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(FrameMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(FrameMaterials, Data);
        }
    };

    class FrameInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class FrameHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        ZItemWeapon* GetRHandWeapon() const override { return nullptr; }
        ZItemWeapon* GetLHandWeapon() const override { return nullptr; }
        bool IsFirstPersonCamera() const override { return FirstPerson; }
        bool IsRunning() const override { return Running; }
        bool IsSneaking() const override { return Sneaking; }
        bool IsWalking() override { return Walking; }
        float LightReceived() override { return Light; }
        int GetActiveMovementType() override { return Movement; }
        bool FirstPerson = false;
        bool Running = false;
        bool Sneaking = false;
        bool Walking = false;
        float Light = 0.2f;
        int Movement = 3;
    };

    class RH4HitmanFrame : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 2048;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            SysInterface().m_fActualTimeDelta = 0.25f;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                FrameSaved<bool> saved(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Database.Init(reinterpret_cast<uint8_t*>(&Materials));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Database;
            Input = ZUniMemory::New<FrameInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_OSD = nullptr;
            Game->m_LevelControl = nullptr;
            Game->m_Gui = nullptr;
            Hero = Make<FrameHitman>("frame_hero");
            Hero->ZIKLNKOBJ::CreateActionDispatcher();
            Hero->m_CurrentStatus = 0;
            Hero->m_CurrentStatusExtended = 0;
            Hero->m_Actions = {};
            Hero->m_bZoneClear = true;
            Hero->m_pCurrentSuit = nullptr;
            Hero->m_pHMAsHM = nullptr;
            Hero->m_pCameraControl = nullptr;
            Hero->m_pRequiredHeadwear = nullptr;
            Hero->m_pRequiredAttachedItem = nullptr;
            Hero->m_pHumanShieldTarget = nullptr;
            Hero->ZHM3WeaponsControl::m_pHitman = Hero;
            Hero->ZHM3WeaponsControl::m_Flags = {};
            ZLIST::m_TrackLinkObjectsInstance = nullptr;
            g_pWaterManager = nullptr;
        }

        void TearDown() override
        {
            auto* console = static_cast<ZHitman3ControlConsoleStrafe*>(Hero->m_pControlConsoleStrafe);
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
            ZUniMemory::Delete(console);
            ZUniMemory::Delete(Game);
            ZUniMemory::Delete(Actions);
            ++ZActionManager::m_iSeq;
            ZUniMemory::Delete(Input);
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }

        template <typename T> T* Make(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            Geoms[GeomCount++] = geom;
            return geom;
        }

        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        FrameSaved<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        FrameSaved<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        FrameSaved<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        FrameSaved<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        FrameSaved<const char*> SavedName{g_pGeomName};
        FrameSaved<ZBaseGeom*> SavedBase{g_pBaseGeom};
        FrameSaved<ZGameData*> SavedGame{g_pGameData};
        FrameSaved<SysInput::ZInterface*> SavedInput{SysInput::instance};
        FrameSaved<ZActionManager*> SavedActions{Action::instance};
        FrameSaved<BS_Runtime::ZMaterialDescriptionDB*> SavedDatabase{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        FrameSaved<ZLIST*> SavedTracked{ZLIST::m_TrackLinkObjectsInstance};
        FrameSaved<ZWaterManager*> SavedWater{g_pWaterManager};
        stlp::vector<SavedResolver> Resolvers;
        FrameMaterials Materials;
        BS_Runtime::ZMaterialDescriptionDB Database;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        FrameInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        FrameHitman* Hero = nullptr;
        ZGEOM* Geoms[16]{};
        int GeomCount = 0;
    };

    TEST_F(RH4HitmanFrame, AdrenalineTimerCrossingZeroDefersDecayUntilNextFrame)
    {
        Hero->m_fHitpoints = 20.0f;
        Hero->m_fAdrenalineHitpoints = 5.0f;
        Hero->m_fAdrenalineTimer = 0.1f;
        Hero->UpdateAdrenaline();
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineTimer, -0.15f);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 20.0f);
        Hero->UpdateAdrenaline();
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 19.75f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, 4.75f);
    }

    TEST_F(RH4HitmanFrame, AdrenalineDecayIsNotClampedAndClearsAtOneHitpoint)
    {
        Hero->m_fHitpoints = 1.1f;
        Hero->m_fAdrenalineHitpoints = 0.1f;
        Hero->m_fAdrenalineTimer = 0.0f;
        Hero->UpdateAdrenaline();
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 0.85f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, -0.15f);
        Hero->m_fAdrenalineHitpoints = 1.0f;
        Hero->m_fAdrenalineTimer = 9.0f;
        Hero->UpdateAdrenaline();
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, 0.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineTimer, 0.0f);
    }

    TEST_F(RH4HitmanFrame, VisionUsesStationaryCrouchQuarterBeforeSmoothing)
    {
        Hero->m_fLightMultiplier = 0.2f;
        Hero->m_fVisionRangeMultiplier = 0.0f;
        Hero->m_CurrentStatusExtended = 0x800u;
        Hero->UpdateVisionRangeMultiplier();
        EXPECT_FLOAT_EQ(Hero->m_fLightMultiplier, 0.2f);
        EXPECT_FLOAT_EQ(Hero->m_fVisionRangeMultiplier, 0.0125f);
        Hero->m_CurrentStatusExtended = 0;
        Hero->Running = true;
        Hero->m_fVisionRangeMultiplier = 0.0f;
        Hero->UpdateVisionRangeMultiplier();
        EXPECT_FLOAT_EQ(Hero->m_fVisionRangeMultiplier, 0.1f);
    }

    TEST_F(RH4HitmanFrame, VisibleFlagsCombineActionDangerAndRetainWaterStateWithoutManager)
    {
        Hero->m_CurrentStatus = 0x800u;
        Hero->m_CurrentStatusExtended = 0x40000u;
        Hero->m_Actions.m_bChangingClothes = true;
        Hero->m_Actions.m_bChangingClothesAllowed = false;
        Hero->m_Actions.m_bLockPicking = true;
        Hero->m_Actions.m_bInjecting = true;
        Hero->m_Actions.m_bPunching = true;
        Hero->m_bIsInWater = true;
        Hero->UpdateObjectVisibleFlags();
        EXPECT_EQ(Hero->m_iObjectVisibleFlags[0], 0x15501000u);
        EXPECT_EQ(Hero->m_iObjectVisibleFlags[1], 0x82000000u);
        EXPECT_TRUE(Hero->m_bIsInWater);
        Hero->m_Actions = {};
        Hero->m_CurrentStatus = 0;
        Hero->m_CurrentStatusExtended = 0;
        Hero->UpdateObjectVisibleFlags();
        EXPECT_EQ(Hero->m_iObjectVisibleFlags[0], 0x10000000u);
        EXPECT_EQ(Hero->m_iObjectVisibleFlags[1], 0u);
    }

    TEST_F(RH4HitmanFrame, NearEnemyCacheClearsWithoutTrackingList)
    {
        Hero->m_NearEnemiesList.Push(SNearEnemy{});
        Hero->UpdateNearEnemiesList();
        EXPECT_EQ(Hero->m_NearEnemiesList.Count(), 0u);
    }

    TEST_F(RH4HitmanFrame, MissingElevatorClearsContainingReferenceAndTopState)
    {
        Hero->m_rContainingElevator = 55;
        Hero->m_bHMIsOnTopOfElevator = true;
        Hero->UpdateElevatorState();
        EXPECT_EQ(Hero->m_rContainingElevator, 0u);
        EXPECT_FALSE(Hero->m_bHMIsOnTopOfElevator);
    }

    TEST_F(RH4HitmanFrame, TieFirstPersonVisibilityDoesNotHideItsMirror)
    {
        Hero->m_pTie = Make<ZTie>("frame_tie");
        Hero->FirstPerson = true;
        Hero->HandleTieState();
        EXPECT_TRUE(Hero->m_pTie->m_bHidden);
        EXPECT_FALSE(Hero->m_pTie->m_bHiddenInMirror);
        Hero->FirstPerson = false;
        Hero->m_CurrentStatusExtended = 0x40000u;
        Hero->HandleTieState();
        EXPECT_TRUE(Hero->m_pTie->m_bHidden);
        EXPECT_TRUE(Hero->m_pTie->m_bHiddenInMirror);
        Hero->m_CurrentStatusExtended = 0;
        Hero->HandleTieState();
        EXPECT_FALSE(Hero->m_pTie->m_bHidden);
        EXPECT_FALSE(Hero->m_pTie->m_bHiddenInMirror);
    }
}
