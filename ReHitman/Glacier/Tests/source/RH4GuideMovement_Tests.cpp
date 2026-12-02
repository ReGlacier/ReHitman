#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementGuide.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZSHAPE.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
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

    static_assert(sizeof(ZMovementGuide) == 0x530);
    static_assert(sizeof(ZHM3MovementGuide) == 0x534);
    static_assert(std::is_base_of_v<ZMovementGuide, ZHM3MovementGuide>);
    static_assert(std::is_same_v<decltype(&ZHitman3::CreateMovementGuide), ZMovementBase* (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetMovementOnTable), ZMovementBase* (ZHitman3::*)()>);

    template<typename T> struct GuideSaved
    {
        T& value;
        T previous;
        explicit GuideSaved(T& current) : value(current), previous(current) {}
        ~GuideSaved() { value = previous; }
    };

    struct GuideMaterials
    {
        BS_Runtime::SRoot root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> enums{};
        BS_Runtime::ZStringDB strings{};
        BS_Runtime::ZStream data{};
        GuideMaterials()
        {
            root.m_MaterialDefinition.Offset = offsetof(GuideMaterials, materials);
            root.m_PropertyDefinition.Offset = offsetof(GuideMaterials, properties);
            root.m_EnumDefinition.Offset = offsetof(GuideMaterials, enums);
            root.m_StringDB.Offset = offsetof(GuideMaterials, strings);
            root.m_MaterialData.Offset = offsetof(GuideMaterials, data);
        }
    };
    class GuideInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };
    class GuidePlayer final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        ZMovementBase* GetMovement(ZHM3MOVEMENTS type) override
        {
            requested = static_cast<int>(type);
            ++lookups;
            return lookupResult;
        }
        int requested = -1;
        int lookups = 0;
        ZMovementBase* lookupResult = nullptr;
    };
    class GuidePrimitives final : public ZPrimControlWintel
    {
    public:
        GuidePrimitives() : ZPrimControlWintel(false) {}
        const float* GetPrimSplineVertices(uint32_t) override { return &controls[0][0]; }
        uint32_t* GetPrimSplineIndices(uint32_t) override { return &count; }
        uint32_t count = 2;
        float controls[4][3]{};
    };
    class GuideMoveProbe final : public ZHM3MovementGuide
    {
    public:
        using ZHM3MovementGuide::ZHM3MovementGuide;
        void CalcNewSpeed(const float*, const float*, float* speed, float* turn) override
        {
            sawRun = (m_pPlayer->m_CurrentStatus & 2u) != 0;
            vcpy(speed, ZVector3(1.0f, 2.0f, 3.0f));
            vreset(turn);
        }
        bool CheckCollision(const float*, const float*, float*, float*, float*) const override
        {
            ++collisions;
            return false;
        }
        bool sawRun = true;
        mutable int collisions = 0;
    };

    class GuideSaveStream final : public IOutputSerializerStream
    {
    public:
        GuideSaveStream() : IOutputSerializerStream(TYPE_Tags, CONTENT_SavedGame) {}
        ~GuideSaveStream() override { End(); }
        void Skip() override {}
        void ExchangeContainer(ZToken, unsigned int*) override {}
        void ExchangeRaw(ZToken, void*, unsigned int) override {}
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int count) override { arrays.push_back(count); }
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType) override {}
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override {}
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override {}
        void ExchangeData(void*, const ZEnumInfo*) override {}
        void ExchangeData(zstring&) override {}
        void ExchangeData(const char*&) override {}
        void ExchangeData(double&) override {}
        void ExchangeData(float& value) override { floats.push_back(value); }
        void ExchangeData(uint8_t&) override {}
        void ExchangeData(int8_t&) override {}
        void ExchangeData(uint16_t&) override {}
        void ExchangeData(int16_t&) override {}
        void ExchangeData(uint32_t& value) override { refs.push_back(value); }
        void ExchangeData(int32_t&) override {}
        void ExchangeData(bool& value) override { flags.push_back(value); }
        stlp::vector<float> floats;
        stlp::vector<uint32_t> refs;
        stlp::vector<uint32_t> arrays;
        stlp::vector<bool> flags;
    };

    class RH4GuideMovement : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().DeltaFrameTime = 0.02f;
            SysInterface().m_bUseGameController = false;
            previousConfiguration = SysInterface().m_pConfiguration;
            {
                GuideSaved<bool> saved(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = configuration;
            materials.Init(reinterpret_cast<uint8_t*>(&materialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &materials;
            input = ZUniMemory::New<GuideInput>();
            SysInput::instance = input;
            actions = ZUniMemory::New<ZActionManager>();
            actions->SetJoinControllers(false, -1);
            Action::instance = actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            game = ZUniMemory::New<ZHM3GameData>();
            game->m_pTotalWeaponPrims = game->m_pUsedWeaponPrims = game->m_pBigWeaponPrims = nullptr;
            player = Make<GuidePlayer>("guide_player");
            player->ZIKLNKOBJ::CreateActionDispatcher();
            player->m_CurrentStatus = 0;
            player->m_CurrentStatusExtended = 0;
            player->m_vCenterSize = ZVector3(40.0f, 100.0f, 40.0f);
            shape = Make<ZSHAPE>("classic_guide");
            shape->BaseGeom()->m_vCen = ZVector3(0.0f, 105.0f, 50.0f);
            shape->BaseGeom()->m_vSize = ZVector3(10.0f, 10.0f, 60.0f);
            list = Make<ZLIST>("T1GuideList");
            list->AddGeom(shape);
            render = ZUniMemory::New<ZRenderBaseDll>();
            primitives = ZUniMemory::New<GuidePrimitives>();
            render->m_pPrimControl = primitives;
            g_pRenderDll = render;
            guide = ZUniMemory::New<ZHM3MovementGuide>(player, 5);
            ConfigureCurve(false);
            Matrix.Reset();
        }
        void TearDown() override
        {
            ZUniMemory::Delete(guide);
            auto* console = static_cast<ZHitman3ControlConsoleStrafe*>(player->m_pControlConsoleStrafe);
            for (int i = geomCount - 1; i >= 0; --i)
            {
                auto* base = geoms[i]->BaseGeom();
                base->SetParent(nullptr); base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(console);
            ZUniMemory::Delete(render);
            ZUniMemory::Delete(game);
            ZUniMemory::Delete(actions);
            ++ZActionManager::m_iSeq;
            ZUniMemory::Delete(input);
            SysInterface().m_pConfiguration = previousConfiguration;
            ZUniMemory::Delete(configuration);
            EngineFixture::TearDown();
            for (const auto& saved : resolvers) saved.resolver->m_MessageID = saved.id;
        }
        template<typename T> T* Make(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* result = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset(); base->m_vPos.Reset();
            geoms[geomCount++] = result;
            return result;
        }
        void ConfigureCurve(bool vertical)
        {
            for (int i = 0; i < 4; ++i)
            {
                primitives->controls[i][0] = 0.0f;
                primitives->controls[i][1] = vertical ? 105.0f + i * (100.0f / 3.0f) : 105.0f;
                primitives->controls[i][2] = vertical ? 0.0f : i * (100.0f / 3.0f);
            }
            curve.DefineBezier(&primitives->controls[0], &primitives->controls[1],
                &primitives->controls[2], &primitives->controls[3], 0.1f);
            shape->m_S.m_pSegments = &curve;
            shape->m_S.m_lNrSegment = 1;
            shape->m_S.m_fLen = 100.0f;
        }
        void PrepareDestinationAnimation()
        {
            // No ground track: Header::GetGround returns identity without archive data.
            destinationHeader.m_Frames = 11;
            destinationHeader.m_GroundOffset = -1;
            destinationHeader.m_Mask = 0x40;
            auto& animation = player->m_Model->m_ActiveAnims[0];
            animation.header = &destinationHeader;
            animation.mode = 0x8001;
            animation.frame = 2.0f;
            animation.startFrame = 0.0f;
            animation.endFrame = 10.0f;
        }
        struct SavedResolver { ZMessageResolver* resolver; uint32_t id; };
        GuideSaved<ZGeomBuffer*> savedBuffer{ZGeomBuffer::m_Instance};
        GuideSaved<ZEventBuffer*> savedEvents{ZEventBuffer::m_Instance};
        GuideSaved<ZGeomEventListBuffers*> savedLists{ZGeomEventList::m_pGeomEventListBuffers};
        GuideSaved<uint32_t> savedDelete{ZGeomBuffer::m_lDeleteGeomType};
        GuideSaved<const char*> savedName{g_pGeomName};
        GuideSaved<ZBaseGeom*> savedBase{g_pBaseGeom};
        GuideSaved<ZGameData*> savedGame{g_pGameData};
        GuideSaved<SysInput::ZInterface*> savedInput{SysInput::instance};
        GuideSaved<ZActionManager*> savedActions{Action::instance};
        GuideSaved<BS_Runtime::ZMaterialDescriptionDB*> savedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        GuideSaved<ZRenderBaseDll*> savedRender{g_pRenderDll};
        GuideSaved<int32_t> savedContactSound{ZMovementBase::m_lContactSoundProperty};
        stlp::vector<SavedResolver> resolvers;
        GuideMaterials materialStream;
        BS_Runtime::ZMaterialDescriptionDB materials;
        CConfiguration* configuration = nullptr;
        CConfiguration* previousConfiguration = nullptr;
        GuideInput* input = nullptr;
        ZActionManager* actions = nullptr;
        ZHM3GameData* game = nullptr;
        GuidePlayer* player = nullptr;
        ZSHAPE* shape = nullptr;
        ZLIST* list = nullptr;
        ZRenderBaseDll* render = nullptr;
        GuidePrimitives* primitives = nullptr;
        ZHM3MovementGuide* guide = nullptr;
        ParametricCurve curve;
        Animation::Header destinationHeader{};
        ZGEOM* geoms[8]{};
        int geomCount = 0;
        ZMat3x3 Matrix;
    };

    TEST_F(RH4GuideMovement, NativeFactoryReturnsTheClassicTypeFiveGuideAndExactExtent)
    {
        ZPlayer* base = player;
        auto* created = base->CreateMovementGuide();
        ASSERT_NE(created, nullptr);
        auto* concrete = dynamic_cast<ZHM3MovementGuide*>(created);
        ASSERT_NE(concrete, nullptr);
        EXPECT_EQ(created->GetType(), 5u);
        EXPECT_EQ(created->m_pPlayer, player);
        EXPECT_FALSE(concrete->m_bWantsControl);
        EXPECT_EQ(sizeof(*concrete), 0x534u);
        EXPECT_EQ(offsetof(ZHM3MovementGuide, m_bWantsControl), 0x530u);
        ZUniMemory::Delete(created);
    }

    TEST_F(RH4GuideMovement, OnTableGetterKeepsTheVirtualLookupAndNativeBasePointerType)
    {
        player->lookupResult = guide;
        EXPECT_EQ(player->GetMovementOnTable(), guide);
        EXPECT_EQ(player->requested, 24);
        EXPECT_EQ(player->lookups, 1);
        player->lookupResult = nullptr;
        EXPECT_EQ(player->GetMovementOnTable(), nullptr);
        EXPECT_EQ(player->lookups, 2);
    }

    TEST_F(RH4GuideMovement, ConstructorAndControlLifecycleMatchNativeFields)
    {
        EXPECT_EQ(guide->m_pGuideGeom, nullptr);
        EXPECT_EQ(guide->m_pGuideList, nullptr);
        EXPECT_FLOAT_EQ(guide->m_fGuideParameter, 0.0f);
        EXPECT_FLOAT_EQ(guide->m_fGuideSide, -1.0f);
        EXPECT_FALSE(guide->m_bGuiding);
        EXPECT_FALSE(guide->m_ClimbLadder.m_hAnim.IsValid());
        EXPECT_TRUE(guide->DisableUpperBody());
        EXPECT_TRUE(guide->DisableHeadDirection());
        player->m_CurrentStatus = 0x10u;
        guide->GotControl();
        EXPECT_TRUE(player->m_bStrafeModeActive);
        EXPECT_EQ(player->m_CurrentStatus, 0x400010u);
        guide->m_pGuideGeom = shape;
        guide->m_bWantsControl = true;
        EXPECT_TRUE(guide->TerminateControl(false));
        EXPECT_FALSE(player->m_bStrafeModeActive);
        EXPECT_EQ(guide->m_pGuideGeom, nullptr);
        EXPECT_EQ(player->m_CurrentStatus, 0x10u);
        EXPECT_TRUE(guide->m_bWantsControl);
    }

    TEST_F(RH4GuideMovement, WantControlStoresBothSuccessAndFailureWithoutBaseMoveGracePeriod)
    {
        const ZVector3 position(0.0f, 100.0f, 0.0f), zero, speed(0.0f, 0.0f, 1.0f);
        guide->m_ttMovementEnd.secs = 10000;
        EXPECT_FALSE(guide->WantControl(Matrix, position, zero));
        EXPECT_FALSE(guide->m_bWantsControl);
        guide->m_pGuideGeom = shape;
        EXPECT_TRUE(guide->WantControl(Matrix, position, zero));
        EXPECT_TRUE(guide->m_bWantsControl);
        guide->m_pGuideGeom = nullptr;
        guide->m_pGuideList = nullptr;
        EXPECT_FALSE(guide->WantControl(Matrix, position, speed));
        EXPECT_FALSE(guide->m_bWantsControl);
    }

    TEST_F(RH4GuideMovement, WantControlExecutesPrimitiveEndpointAndFacingSelection)
    {
        guide->m_pGuideList = list;
        player->m_CurrentStatus = 1;
        const ZVector3 position(0.0f, 100.0f, 0.0f), speed(0.0f, 0.0f, 1.0f);
        ASSERT_TRUE(guide->WantControl(Matrix, position, speed));
        EXPECT_TRUE(guide->m_bWantsControl);
        EXPECT_EQ(guide->m_pGuideGeom, shape);
        EXPECT_FLOAT_EQ(guide->m_fGuideParameter, 0.0f);
        EXPECT_FALSE(guide->m_bGuideLeft);
        EXPECT_FALSE(guide->m_bWallLeft);
        EXPECT_FALSE(guide->m_bWallRight);
    }

    TEST_F(RH4GuideMovement, MoveClearsRunBeforeVirtualSpeedAndNeverUsesOrdinaryCollision)
    {
        auto* probe = ZUniMemory::New<GuideMoveProbe>(player, 5);
        player->m_CurrentStatus = 3;
        ZMat3x3 output;
        ZVector3 position(10.0f, 20.0f, 30.0f), result, speed;
        probe->Move(Matrix, position, output, result, speed);
        EXPECT_FALSE(probe->sawRun);
        EXPECT_EQ(player->m_CurrentStatus, 1u);
        EXPECT_EQ(probe->collisions, 0);
        EXPECT_FLOAT_EQ(speed.x, 1.0f);
        EXPECT_FLOAT_EQ(speed.y, 2.0f);
        EXPECT_FLOAT_EQ(speed.z, 3.0f);
        EXPECT_FLOAT_EQ(result.x, 10.5f);
        EXPECT_FLOAT_EQ(result.y, 21.0f);
        EXPECT_FLOAT_EQ(result.z, 31.5f);
        ZUniMemory::Delete(probe);
    }

    TEST_F(RH4GuideMovement, NativeSpeedCombinesGuideAndUpAndHandlesAlignedLadderExit)
    {
        guide->m_vGuideOffset = ZVector3(0.0f, 0.0f, 1.0f);
        guide->m_bGuideAligned = false;
        guide->m_bGuiding = false;
        ZVector3 position, speed, turn;
        guide->m_DirectionalAnims[0].m_aAnims[1] = &guide->m_Animations[7];
        player->m_CurrentStatus = 1;
        guide->CalcNewSpeed(Matrix, position, speed, turn);
        EXPECT_NEAR(speed.Length(), 3.0f, 0.00001f);
        // PC 0x525DE0 adds the up vector for an unaligned forward guide.
        EXPECT_GT(speed.y, 0.0f);
        EXPECT_LT(speed.z, 0.0f);
        player->m_CurrentStatus = 0;
        guide->m_bGuiding = true;
        guide->m_bGuideAligned = true;
        guide->CalcNewSpeed(Matrix, position, speed, turn);
        EXPECT_FLOAT_EQ(speed.Length(), 0.0f);
        EXPECT_FALSE(guide->m_bGuideAligned);
        EXPECT_FLOAT_EQ(guide->m_vGuideOffset.z, -1.0f);
    }

    TEST_F(RH4GuideMovement, GuideDestinationCorrectionDoesNotIncludeWorldTranslation)
    {
        PrepareDestinationAnimation();
        player->BaseGeom()->m_vPos = ZVector3(100.0f, 20.0f, 300.0f);
        const ZVector3 destination(107.0f, 20.0f, 311.0f);
        ASSERT_TRUE(player->SetActiveAnimDestination(Matrix, destination, 4.0f));

        // PC 0x517C81..0x517CB9: Relative(currentSample, endSample),
        // Relative(rootWorld, targetWorld), then Relative(first, second).
        const auto& correction = player->m_QGroundAnimDest;
        EXPECT_NEAR(correction.m_OffsetPos[0], 7.0f, 0.0001f);
        EXPECT_NEAR(correction.m_OffsetPos[1], 0.0f, 0.0001f);
        EXPECT_NEAR(correction.m_OffsetPos[2], 11.0f, 0.0001f);
        EXPECT_FLOAT_EQ(player->m_GroundAnimDestStartFrame, 2.0f);
        EXPECT_FLOAT_EQ(player->m_GroundAnimDestEndFrame, 6.0f);
    }

    TEST_F(RH4GuideMovement, GuideDestinationCorrectionUsesCharacterLocalAxesAtRotatedRoot)
    {
        PrepareDestinationAnimation();
        const ZMat3x3 root(1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f);
        player->BaseGeom()->m_mMat = root;
        player->BaseGeom()->m_vPos = ZVector3(100.0f, 20.0f, 300.0f);
        // Root-local (7, 0, 11) is world (11, 0, -7), not a world-space correction.
        const ZVector3 destination(111.0f, 20.0f, 293.0f);
        ASSERT_TRUE(player->SetActiveAnimDestination(root, destination, 4.0f));

        const auto& correction = player->m_QGroundAnimDest;
        EXPECT_NEAR(correction.m_OffsetPos[0], 7.0f, 0.0001f);
        EXPECT_NEAR(correction.m_OffsetPos[1], 0.0f, 0.0001f);
        EXPECT_NEAR(correction.m_OffsetPos[2], 11.0f, 0.0001f);
        ZMat3x3 rotation;
        quattomat(rotation, correction.m_OffsetQuat);
        for (int i = 0; i < 9; ++i)
            EXPECT_NEAR(rotation.data[i], Matrix.data[i], 0.0001f);
    }

    TEST_F(RH4GuideMovement, GuideDestinationKeepsCurrentGroundSampleAndOnlyResetsOldCorrection)
    {
        PrepareDestinationAnimation();
        auto& current = player->m_QGroundAnimCurrent;
        current.m_OffsetPos[0] = 3.0f;
        current.m_OffsetPos[1] = 4.0f;
        current.m_OffsetPos[2] = 5.0f;
        player->m_QGroundAnimDestOld.m_OffsetPos[0] = 9.0f;
        const ZVector3 destination(7.0f, 0.0f, 11.0f);
        ASSERT_TRUE(player->SetActiveAnimDestination(Matrix, destination, 4.0f));

        // PC 0x517CBE..0x517CE6 resets +0x8C only; +0xC4 is still the last sample.
        EXPECT_FLOAT_EQ(current.m_OffsetPos[0], 3.0f);
        EXPECT_FLOAT_EQ(current.m_OffsetPos[1], 4.0f);
        EXPECT_FLOAT_EQ(current.m_OffsetPos[2], 5.0f);
        EXPECT_FLOAT_EQ(current.m_OffsetQuat[3], 1.0f);
        EXPECT_NEAR(player->m_QGroundAnimDest.m_OffsetPos[0], 10.0f, 0.0001f);
        EXPECT_NEAR(player->m_QGroundAnimDest.m_OffsetPos[1], 4.0f, 0.0001f);
        EXPECT_NEAR(player->m_QGroundAnimDest.m_OffsetPos[2], 16.0f, 0.0001f);
        EXPECT_FLOAT_EQ(player->m_QGroundAnimDestOld.m_OffsetPos[0], 0.0f);
        EXPECT_FLOAT_EQ(player->m_QGroundAnimDestOld.m_OffsetPos[1], 0.0f);
        EXPECT_FLOAT_EQ(player->m_QGroundAnimDestOld.m_OffsetPos[2], 0.0f);
        EXPECT_FLOAT_EQ(player->m_QGroundAnimDestOld.m_OffsetQuat[3], 1.0f);
    }

    TEST_F(RH4GuideMovement, LadderAnimationReturnsZeroStoresOneAndDoesNotRewriteMode)
    {
        Animation::Header ladder{};
        Animation::Header* result = nullptr;
        guide->m_ClimbLadder.m_pHeader = &ladder;
        guide->m_bGuiding = true;
        guide->m_fAnimPrc = 0.25f;
        int mode = 0x1234;
        ZVector3 position;
        EXPECT_FLOAT_EQ(guide->GetActiveAnim(&result, Matrix, position, Matrix, position, mode), 0.0f);
        EXPECT_EQ(result, &ladder);
        EXPECT_FLOAT_EQ(guide->m_fAnimPrc, 1.0f);
        EXPECT_EQ(mode, 0x1234);
        guide->m_ClimbLadder.m_pHeader = nullptr;
        EXPECT_FLOAT_EQ(guide->GetActiveAnim(&result, Matrix, position, Matrix, position, mode), 0.0f);
        EXPECT_EQ(result, nullptr);
    }

    TEST_F(RH4GuideMovement, RunGuideFollowsHorizontalSplineAndDecaysTransitionByTwo)
    {
        guide->m_pGuideGeom = shape;
        guide->m_fGuideParameter = 0.5f;
        guide->m_vGuideTransition = ZVector3(4.0f, 0.0f, 0.0f);
        guide->m_bGuiding = true;
        ZVector3 previous(0.0f, 100.0f, 50.0f), result, zero;
        guide->RunGuide(previous, Matrix, result, zero);
        EXPECT_NEAR(result.x, 2.0f, 0.0001f);
        EXPECT_NEAR(result.y, 100.0f, 0.0001f);
        EXPECT_NEAR(result.z, 50.0f, 0.0001f);
        EXPECT_FLOAT_EQ(guide->m_vGuideTransition.x, 2.0f);
        EXPECT_FALSE(guide->m_bGuiding);
        EXPECT_EQ(guide->m_pGuideGeom, shape);
    }

    TEST_F(RH4GuideMovement, RunGuideEntersLadderAndRecordsItsUpperEndpoint)
    {
        ConfigureCurve(true);
        guide->m_pGuideGeom = shape;
        guide->m_fGuideParameter = 0.5f;
        guide->m_vGuideTransition.Reset();
        ZVector3 previous(0.0f, 150.0f, 0.0f), result, zero;
        guide->RunGuide(previous, Matrix, result, zero);
        EXPECT_TRUE(guide->m_bGuiding);
        EXPECT_NEAR(guide->m_vLadderTop.y, 100.0f, 0.0001f);
        EXPECT_NEAR(result.y, 150.0f, 0.0001f);
        EXPECT_EQ(guide->m_pGuideGeom, shape);
    }

    TEST_F(RH4GuideMovement, RunGuideReleasesAtEndpointsWithoutClearingWantsControl)
    {
        guide->m_pGuideGeom = shape;
        guide->m_fGuideParameter = 1.0f;
        guide->m_vGuideTransition.Reset();
        guide->m_bWantsControl = true;
        ZVector3 previous(0.0f, 100.0f, 100.0f), result, zero;
        guide->RunGuide(previous, Matrix, result, zero);
        EXPECT_EQ(guide->m_pGuideGeom, nullptr);
        EXPECT_FLOAT_EQ(guide->m_fGuideParameter, 0.0f);
        EXPECT_TRUE(guide->m_bWantsControl);
    }

    TEST_F(RH4GuideMovement, SerializationContainsDerivedByteAndAllThirteenClassicGuideFields)
    {
        const auto& info = guide->GetProperties();
        ASSERT_NE(info.First, nullptr);
        EXPECT_EQ(info.First->m_Next, nullptr);
        ASSERT_NE(info.Super, nullptr);
        EXPECT_EQ(info.Super->Super, &ZMovementBaseMove::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super->Name, nullptr);
        int count = 0;
        for (auto* node = info.Super->First; node; node = node->m_Next)
        {
            EXPECT_EQ(node->m_Filter, 2u);
            EXPECT_EQ(node->m_Name, nullptr);
            ++count;
        }
        EXPECT_EQ(count, 13);
        guide->m_pGuideGeom = shape;
        guide->m_pGuideList = list;
        guide->m_fGuideParameter = 0.25f;
        guide->m_vLadderTop = ZVector3(1.0f, 2.0f, 3.0f);
        guide->m_vGuideTransition = ZVector3(4.0f, 5.0f, 6.0f);
        guide->m_fGuideSide = -1.0f;
        guide->m_bGuiding = true;
        guide->m_bGuideLeft = false;
        guide->m_vGuideOffset = ZVector3(7.0f, 8.0f, 9.0f);
        guide->m_bWallLeft = true;
        guide->m_bWallRight = false;
        guide->m_bGuideReverse = true;
        guide->m_bGuideAligned = false;
        guide->m_bWantsControl = true;
        auto classic = *info.Super;
        classic.Super = nullptr;
        GuideSaveStream stream;
        RTP::SaveSerializable(guide, &classic, stream);
        auto own = info;
        own.Super = nullptr;
        RTP::SaveSerializable(guide, &own, stream);
        ASSERT_EQ(stream.refs.size(), 2u);
        EXPECT_EQ(stream.refs[0], shape->GetRef());
        EXPECT_EQ(stream.refs[1], list->GetRef());
        ASSERT_EQ(stream.arrays.size(), 3u);
        for (auto size : stream.arrays) EXPECT_EQ(size, 3u);
        ASSERT_EQ(stream.floats.size(), 11u);
        EXPECT_FLOAT_EQ(stream.floats[0], 0.25f);
        EXPECT_FLOAT_EQ(stream.floats[10], 9.0f);
        ASSERT_EQ(stream.flags.size(), 7u);
        EXPECT_TRUE(stream.flags[0]);
        EXPECT_FALSE(stream.flags[1]);
        EXPECT_TRUE(stream.flags[6]);
    }
}
