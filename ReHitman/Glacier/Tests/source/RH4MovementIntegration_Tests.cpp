#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementPrimaryMove.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZCheckVisible.h>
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
#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(sizeof(ZHM3MovementPrimaryMove) == 0xE74);

    static_assert(std::is_same_v<decltype(&ZHitman3::DragBody), void (ZHitman3::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::MovementControl),
        void (ZHitman3::*)(float*, float*, float*, float*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::StartDragBodyBloodTrail), void (ZHitman3::*)()>);

    template <typename T> struct MovementSaved
    {
        T& value;
        T previous;
        explicit MovementSaved(T& source) : value(source), previous(source) {}
        ~MovementSaved() { value = previous; }
    };

    struct MovementMaterials
    {
        BS_Runtime::SRoot root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> enums{};
        BS_Runtime::ZStringDB strings{};
        BS_Runtime::ZStream data{};
        MovementMaterials()
        {
            root.m_MaterialDefinition.Offset = offsetof(MovementMaterials, materials);
            root.m_PropertyDefinition.Offset = offsetof(MovementMaterials, properties);
            root.m_EnumDefinition.Offset = offsetof(MovementMaterials, enums);
            root.m_StringDB.Offset = offsetof(MovementMaterials, strings);
            root.m_MaterialData.Offset = offsetof(MovementMaterials, data);
        }
    };

    class MovementInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class MovementHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        ZMovementBase* GetMovement(ZHM3MOVEMENTS type) override
        {
            EXPECT_EQ(static_cast<int>(type), 3);
            ++primaryQueries;
            return primary;
        }
        int32_t GetBoneControl(int bone) const override
        {
            EXPECT_EQ(bone, 0);
            ++baseMovementQueries;
            bankingAtBaseCall = primary->m_fBanking;
            if (forceDuringBaseCall)
            {
                auto* self = const_cast<MovementHitman*>(this);
                self->m_bMatPosForced = true;
                self->m_vForcePos = forcedDuringBase;
            }
            return 0x20;
        }
        ZHM3MovementPrimaryMove* primary = nullptr;
        int primaryQueries = 0;
        mutable int baseMovementQueries = 0;
        mutable float bankingAtBaseCall = 0.0f;
        bool forceDuringBaseCall = false;
        ZVector3 forcedDuringBase{51.0f, 62.0f, 73.0f};
    };

    class MovementActor final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        using ZHM3Actor::SendCommand;
        void SendCommand(ZMSGID message, void* data, ZGEOM* sender) override
        {
            ++commands;
            lastMessage = message;
            lastData = data;
            lastSender = sender;
        }
        int commands = 0;
        ZMSGID lastMessage = 0;
        void* lastData = nullptr;
        ZGEOM* lastSender = nullptr;
    };

    class MovementLevel final : public ZHM3LevelControl
    {
    public:
        void HitmanDragBody(ZGEOM* body) override
        {
            ++notifications;
            lastBody = body;
            EXPECT_EQ(hero->m_rDragTarget, body->GetRef());
            EXPECT_EQ(hero->m_CurrentStatus & 0x800u, 0x800u);
            EXPECT_FLOAT_EQ(hero->m_fMovementSpeedPrc, 0.0f);
            if (expectBlood)
            {
                EXPECT_TRUE(hero->m_BloodTrailStartFlag);
                EXPECT_EQ(hero->m_iNumTrailsInCurrentTrail, 5);
            }
        }
        MovementHitman* hero = nullptr;
        int notifications = 0;
        ZGEOM* lastBody = nullptr;
        bool expectBlood = false;
    };

    class MovementTrail final : public ZBloodTrail
    {
    public:
        using ZBloodTrail::ZBloodTrail;
        void MakeInactive() override { ++deactivations; }
        int deactivations = 0;
    };

    class MovementRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI*, eGlobalTreeType, int32_t, int32_t, bool, bool) override { return false; }
    };

    class RH4MovementIntegration : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 4096;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().DeltaFrameTime = 0.5f;
            SysInterface().m_bUseGameController = false;
            previousConfiguration = SysInterface().m_pConfiguration;
            {
                MovementSaved<bool> saved(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = configuration;
            materials.Init(reinterpret_cast<uint8_t*>(&materialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &materials;
            input = ZUniMemory::New<MovementInput>();
            SysInput::instance = input;
            actions = ZUniMemory::New<ZActionManager>();
            actions->SetJoinControllers(false, -1);
            Action::instance = actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 32, 0x40000, 4096, 0x10000);
            game = ZUniMemory::New<ZHM3GameData>();
            game->m_pTotalWeaponPrims = game->m_pUsedWeaponPrims = game->m_pBigWeaponPrims = nullptr;
            game->m_LevelControl = nullptr;
            game->m_OSD = nullptr;
            game->m_Gui = nullptr;
            game->m_pEventCamera = nullptr;
            hero = Make<MovementHitman>("movement_hero");
            hero->ZIKLNKOBJ::CreateActionDispatcher();
            originalModel = hero->m_Model;
            hero->m_Model = nullptr;
            hero->m_pActiveMovement = nullptr;
            hero->m_lHighestMovementType = 0;
            hero->m_CurrentStatus = 0;
            hero->m_CurrentStatusExtended = 0;
            hero->m_rDragTarget = 0;
            primary = ZUniMemory::New<ZHM3MovementPrimaryMove>(hero, 3);
            primary->GotControl();
            primary->m_fBanking = 0.0f;
            hero->primary = primary;
            actor = Make<MovementActor>("movement_body");
            actor->ZIKLNKOBJ::CreateActionDispatcher();
            actor->m_Flags.m_LoadSaveMask = 0;
            level = ZUniMemory::New<MovementLevel>();
            level->InitBaseConRout(&LevelInfo);
            level->hero = hero;
            visibility = ZUniMemory::New<ZCheckVisible>();
            visibility->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
            ZCheckVisible::m_pCheckVisible = visibility;
            root = Make<MovementRoom>("movement_root");
            EngineData().m_pRoot = root;
            camera = ZUniMemory::New<ZHM3Camera>();
            camera->InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
            camera->m_pBaseGeom = Make<ZGROUP>("movement_camera");
            hero->m_pCameraControl = camera;
            for (int i = 0; i < 5; ++i)
            {
                trails[i] = Make<MovementTrail>("movement_trail");
                game->m_pTrailControl->m_pTrails[0][i] = trails[i];
                game->m_pTrailControl->m_bActiveElements[0][i] = true;
            }
            Matrix.Reset();
            NewMatrix.Reset();
        }

        void TearDown() override
        {
            hero->m_Model = originalModel;
            hero->m_pActiveMovement = nullptr;
            hero->m_rDragTarget = 0;
            ZUniMemory::Delete(primary);
            camera->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(camera);
            level->End();
            game->m_LevelControl = nullptr;
            ZUniMemory::Delete(level);
            auto* console = static_cast<ZHitman3ControlConsoleStrafe*>(hero->m_pControlConsoleStrafe);
            for (int i = geomCount - 1; i >= 0; --i)
            {
                auto* base = geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(console);
            EngineData().m_pRoot = nullptr;
            ZUniMemory::Delete(visibility);
            ZUniMemory::Delete(game);
            ZUniMemory::Delete(actions);
            ++ZActionManager::m_iSeq;
            ZUniMemory::Delete(input);
            SysInterface().m_pConfiguration = previousConfiguration;
            ZUniMemory::Delete(configuration);
            EngineFixture::TearDown();
            for (const auto& saved : resolvers)
                saved.resolver->m_MessageID = saved.id;
        }

        template <typename T> T* Make(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            geoms[geomCount++] = geom;
            return geom;
        }
        void Move()
        {
            ZPlayer* player = hero;
            player->MovementControl(Matrix, Position, NewMatrix, NewPosition);
        }
        void Drag(ZGEOM* body)
        {
            ZPlayer* player = hero;
            player->DragBody(body);
        }
        void ExpectVector(const ZVector3& actual, const ZVector3& expected)
        {
            EXPECT_FLOAT_EQ(actual.x, expected.x);
            EXPECT_FLOAT_EQ(actual.y, expected.y);
            EXPECT_FLOAT_EQ(actual.z, expected.z);
        }

        const ZROUTCLASSINFO LevelInfo{"RH4MovementLevel", sizeof(MovementLevel),
            nullptr, "RH4MovementLevel", "ZGEOM", 0, 0, nullptr};
        struct SavedResolver { ZMessageResolver* resolver; uint32_t id; };
        MovementSaved<ZGeomBuffer*> savedBuffer{ZGeomBuffer::m_Instance};
        MovementSaved<ZEventBuffer*> savedEvents{ZEventBuffer::m_Instance};
        MovementSaved<ZGeomEventListBuffers*> savedLists{ZGeomEventList::m_pGeomEventListBuffers};
        MovementSaved<uint32_t> savedDelete{ZGeomBuffer::m_lDeleteGeomType};
        MovementSaved<const char*> savedName{g_pGeomName};
        MovementSaved<ZBaseGeom*> savedBase{g_pBaseGeom};
        MovementSaved<ZGameData*> savedGame{g_pGameData};
        MovementSaved<SysInput::ZInterface*> savedInput{SysInput::instance};
        MovementSaved<ZActionManager*> savedActions{Action::instance};
        MovementSaved<BS_Runtime::ZMaterialDescriptionDB*> savedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        MovementSaved<ZCheckVisible*> savedVisibility{ZCheckVisible::m_pCheckVisible};
        MovementSaved<int32_t> savedContactSound{ZMovementBase::m_lContactSoundProperty};
        stlp::vector<SavedResolver> resolvers;
        MovementMaterials materialStream;
        BS_Runtime::ZMaterialDescriptionDB materials;
        CConfiguration* configuration = nullptr;
        CConfiguration* previousConfiguration = nullptr;
        MovementInput* input = nullptr;
        ZActionManager* actions = nullptr;
        ZHM3GameData* game = nullptr;
        MovementHitman* hero = nullptr;
        MovementActor* actor = nullptr;
        MovementLevel* level = nullptr;
        MovementRoom* root = nullptr;
        ZCheckVisible* visibility = nullptr;
        ZHM3Camera* camera = nullptr;
        ZHM3MovementPrimaryMove* primary = nullptr;
        Animation::Model* originalModel = nullptr;
        MovementTrail* trails[5]{};
        ZGEOM* geoms[16]{};
        int geomCount = 0;
        ZMat3x3 Matrix;
        ZMat3x3 NewMatrix;
        ZVector3 Position{1.0f, 2.0f, 3.0f};
        ZVector3 NewPosition{-1.0f, -2.0f, -3.0f};
    };

    TEST(RH4MovementIntegrationLayout, NativeForcedTransformAndElevatorFlagsAreDistinct)
    {
        EXPECT_EQ(offsetof(ZHitman3, m_bHMIsOnTopOfElevator), 0x137Cu);
        EXPECT_EQ(offsetof(ZHitman3, m_bMatPosForced), 0x13C0u);
        EXPECT_EQ(offsetof(ZHitman3, m_vForcePos), 0x13C4u);
        EXPECT_EQ(offsetof(ZHitman3, m_mForceMat), 0x13D0u);
        EXPECT_EQ(offsetof(ZHM3MovementPrimaryMove, m_fBanking), 0xE2Cu);
    }

    TEST_F(RH4MovementIntegration, DragAnimationClearsSoundIndexWithoutChangingOldControl)
    {
        Animation::Header header{};
        ZAnimVariationDefs variation;
        variation.m_pHeader = &header;
        variation.m_vMovement.Reset();
        ZHM3MovementPrimaryMove::SAnimPair pair{{&variation, &variation}};
        primary->m_pActiveAnims = &pair;
        primary->m_lActiveAnim = 0;
        primary->m_bMovementBlocked = false;
        primary->m_bResetAnimPrc = false;
        primary->m_eMode = ZHM3MovementPrimaryMove::eNormal;
        primary->m_fAnimPrc = 0.25f;
        hero->m_fMovementSpeedPrc = 0.0f;
        for (uint32_t status : {1u, 0x801u})
        {
            hero->m_CurrentStatus = status;
            header.m_OldControl = 0x2468;
            header.m_SoundIndex = 321;
            Animation::Header* selected = nullptr;
            int mode = 0;
            primary->GetActiveAnim(&selected, Matrix, Position, NewMatrix, NewPosition, mode);
            EXPECT_EQ(selected, &header);
            EXPECT_EQ(header.m_SoundIndex, status & 0x800u ? 0 : 321);
            EXPECT_EQ(header.m_OldControl, 0x2468);
        }
    }

    TEST_F(RH4MovementIntegration, StandingIdleUsesStandAmbientInBothCameraModes)
    {
        Animation::Header ambient{};
        Animation::Header standardPose{};
        ambient.m_Frames = 101;
        standardPose.m_Frames = 26;
        primary->m_StandAmbient.m_pHeader = &ambient;
        primary->m_StandardPose.m_pHeader = &standardPose;
        hero->m_CurrentStatus = 0x100u;
        hero->m_CurrentStatusExtended = 0;

        for (const auto cameraMode : {eCameraMode_Console, eCameraMode_1stPerson})
        {
            SCOPED_TRACE(static_cast<int>(cameraMode));
            camera->m_eActiveMode = cameraMode;
            primary->m_fAnimPrc = 0.25f;
            Animation::Header* selected[2]{};
            int mode = 0;
            const float phase = primary->GetActiveAnim(selected, Matrix, Position, NewMatrix, NewPosition, mode);
            EXPECT_EQ(selected[0], &ambient);
            EXPECT_EQ(selected[1], nullptr);
            EXPECT_FLOAT_EQ(phase, 0.375f);
            EXPECT_EQ(mode, 0);
        }
    }

    TEST_F(RH4MovementIntegration, StandingIdleWithMissingStandardPoseReplacesPreviousFinalControlFrame)
    {
        Animation::Model model;
        MovementSaved<Animation::Model*> savedModel(hero->m_Model);
        hero->m_Model = &model;
        camera->m_eActiveMode = eCameraMode_Console;
        hero->m_CurrentStatus = 0x100u;
        hero->m_CurrentStatusExtended = 0;
        Animation::Header ambient{};
        ambient.m_Frames = 101;
        ambient.m_RealFPS = 25;
        primary->m_StandAmbient.m_pHeader = &ambient;
        primary->m_StandardPose.m_pHeader = nullptr;
        Animation::Header previous[2]{};

        // Exercise the same handoff for a retained fall frame and a movement frame.
        for (auto& header : previous)
        {
            header.m_Frames = 51;
            header.m_RealFPS = 25;
            auto* finalFrame = hero->ZLNKOBJ::SetBoneFrameBlend(&header, 1.0f, 0.0f, false, 0);
            ASSERT_NE(finalFrame, nullptr);
            EXPECT_FLOAT_EQ(finalFrame->frame, 50.0f);
            primary->m_fAnimPrc = 0.25f;
            for (const float expectedPhase : {0.375f, 0.5f})
            {
                model.PostAnim(SysInterface().DeltaFrameTime);
                Animation::Header* selected[2]{};
                int mode = 0;
                const float phase = primary->GetActiveAnim(selected, Matrix, Position, NewMatrix, NewPosition, mode);
                ASSERT_EQ(selected[0], &ambient);
                EXPECT_FLOAT_EQ(phase, expectedPhase);
                auto* frame = hero->ZLNKOBJ::SetBoneFrameBlend(selected[0], phase, 0.0f, false, mode);
                ASSERT_NE(frame, nullptr);
                EXPECT_EQ(frame->header, &ambient);
                EXPECT_FLOAT_EQ(frame->frame, expectedPhase * 100.0f);
                EXPECT_EQ(frame->mode & 7, 2u);
            }
            model.PostAnim(SysInterface().DeltaFrameTime);
        }
    }

    TEST_F(RH4MovementIntegration, ElevatorTopDisablesPrimaryCrowdAvoidanceWithoutUsingForcedPositionFlag)
    {
        hero->m_bHMIsOnTopOfElevator = true;
        hero->m_bMatPosForced = false;
        ZVector3 destination(20.0f, 30.0f, 40.0f);
        primary->AvoidActors(Position, destination);
        ExpectVector(destination, ZVector3(20.0f, 30.0f, 40.0f));
    }

    TEST_F(RH4MovementIntegration, BankingDecaysBothSignsClampsAndPreservesSignedZeroAndNaN)
    {
        struct Sample { float initial; float expected; };
        const Sample samples[] = {{1.0f, 0.75f}, {-1.0f, -0.75f}, {0.1f, 0.0f},
            {-0.1f, 0.0f}, {0.0f, 0.0f}, {-0.0f, -0.0f}};
        for (const auto& sample : samples)
        {
            primary->m_fBanking = sample.initial;
            Move();
            EXPECT_FLOAT_EQ(primary->m_fBanking, sample.expected);
            EXPECT_EQ(std::signbit(primary->m_fBanking), std::signbit(sample.expected));
            ExpectVector(NewPosition, Position);
        }
        primary->m_fBanking = std::numeric_limits<float>::quiet_NaN();
        Move();
        EXPECT_TRUE(std::isnan(primary->m_fBanking));
        EXPECT_EQ(hero->primaryQueries, 7);
    }

    TEST_F(RH4MovementIntegration, DecayPrecedesBaseCallAndForcedTransformIsReadAfterBaseCall)
    {
        Animation::Model model;
        Animation::Header ground{};
        ground.m_Mask = 0x40;
        model.m_ActiveAnims[0].header = &ground;
        model.m_ActiveAnims[0].mode = 0x8001;
        hero->m_Model = &model;
        primary->m_fBanking = 1.0f;
        hero->forceDuringBaseCall = true;
        hero->m_bMatPosForced = false;
        hero->m_mForceMat.Reset();
        hero->m_mForceMat.data[0] = -1.0f;
        hero->m_mForceMat.data[8] = -1.0f;
        Move();
        EXPECT_EQ(hero->baseMovementQueries, 1);
        EXPECT_FLOAT_EQ(hero->bankingAtBaseCall, 0.75f);
        EXPECT_FALSE(hero->m_bMatPosForced);
        ExpectVector(Position, hero->forcedDuringBase);
        ExpectVector(NewPosition, hero->forcedDuringBase);
        for (int i = 0; i < 9; ++i)
        {
            EXPECT_FLOAT_EQ(Matrix.data[i], hero->m_mForceMat.data[i]);
            EXPECT_FLOAT_EQ(NewMatrix.data[i], hero->m_mForceMat.data[i]);
        }
        hero->m_Model = nullptr;
        hero->forceDuringBaseCall = false;
        Position = ZVector3(7.0f, 8.0f, 9.0f);
        Move();
        ExpectVector(NewPosition, Position);
        EXPECT_FALSE(hero->m_bMatPosForced);
    }

    TEST_F(RH4MovementIntegration, NoForcedTransformLeavesInputAndCopiesBaseOutput)
    {
        hero->m_bMatPosForced = false;
        hero->m_vForcePos = ZVector3(100.0f, 200.0f, 300.0f);
        Move();
        ExpectVector(Position, ZVector3(1.0f, 2.0f, 3.0f));
        ExpectVector(NewPosition, Position);
        for (int i = 0; i < 9; ++i)
            EXPECT_FLOAT_EQ(NewMatrix.data[i], Matrix.data[i]);
    }

    TEST_F(RH4MovementIntegration, DragStartUsesNativeBaseThenClearsSpeedAndNotifiesLevel)
    {
        hero->m_fMovementSpeedPrc = 0.9f;
        hero->m_BloodTrailStartFlag = false;
        hero->m_iNumTrailsInCurrentTrail = 27;
        hero->m_LastUpdateBloodTrails.secs = -9;
        hero->m_NextWaitTimeBloodTrails = -4.0f;
        hero->m_fCurrentTrailSize = -3.0f;
        actor->m_Flags.m_bLeaveBloodTrail = false;
        Drag(actor);
        EXPECT_EQ(hero->m_rDragTarget, actor->GetRef());
        EXPECT_EQ(actor->commands, 1);
        EXPECT_EQ(actor->lastSender, hero);
        EXPECT_EQ(level->notifications, 1);
        EXPECT_EQ(level->lastBody, actor);
        EXPECT_FLOAT_EQ(hero->m_fMovementSpeedPrc, 0.0f);
        EXPECT_FALSE(hero->m_BloodTrailStartFlag);
        EXPECT_EQ(hero->m_iNumTrailsInCurrentTrail, 27);
        EXPECT_EQ(hero->m_LastUpdateBloodTrails.secs, -9);
        EXPECT_FLOAT_EQ(hero->m_NextWaitTimeBloodTrails, -4.0f);
        EXPECT_FLOAT_EQ(hero->m_fCurrentTrailSize, -3.0f);
        EXPECT_EQ(game->m_pTrailControl->m_currentTrail, -1);
    }

    TEST_F(RH4MovementIntegration, ReplacingDraggedBodyPreservesNativeVirtualReentryAndNotifications)
    {
        auto* replacement = Make<MovementActor>("movement_replacement_body");
        replacement->ZIKLNKOBJ::CreateActionDispatcher();
        replacement->m_Flags.m_LoadSaveMask = 0;
        Drag(actor);
        Drag(replacement);
        EXPECT_EQ(hero->m_rDragTarget, replacement->GetRef());
        EXPECT_EQ(actor->commands, 2);
        EXPECT_EQ(replacement->commands, 1);
        // ZPlayer releases the old body and re-enters the virtual DragBody for
        // the new target. Both the inner and outer native calls notify level.
        EXPECT_EQ(level->notifications, 3);
        EXPECT_EQ(level->lastBody, replacement);
        EXPECT_FLOAT_EQ(hero->m_fMovementSpeedPrc, 0.0f);
    }

    TEST_F(RH4MovementIntegration, DragBloodInitializerAdvancesTrailAndSetsNativeTimerSizeAndCount)
    {
        actor->m_Flags.m_bLeaveBloodTrail = true;
        level->expectBlood = true;
        SysInterface().SRand(17, __FILE__, __LINE__);
        const float expected = static_cast<float>(static_cast<double>(
            SysInterface().FRand(const_cast<char*>(__FILE__), __LINE__)) * 3.0 + 2.0);
        SysInterface().SRand(17, __FILE__, __LINE__);
        Drag(actor);
        EXPECT_EQ(game->m_pTrailControl->m_currentTrail, 0);
        EXPECT_EQ(game->m_pTrailControl->m_currentElement, 0);
        EXPECT_EQ(hero->m_LastUpdateBloodTrails.secs, 4096);
        EXPECT_EQ(hero->m_iNumTrailsInCurrentTrail, 5);
        EXPECT_FLOAT_EQ(hero->m_fCurrentTrailSize, 45.0f);
        EXPECT_FLOAT_EQ(hero->m_NextWaitTimeBloodTrails, expected);
        EXPECT_TRUE(hero->m_BloodTrailStartFlag);
        EXPECT_EQ(level->notifications, 1);
        for (int i = 0; i < 5; ++i)
        {
            EXPECT_FALSE(game->m_pTrailControl->m_bActiveElements[0][i]);
            EXPECT_EQ(trails[i]->deactivations, 1);
        }
    }

    TEST_F(RH4MovementIntegration, DragWithoutLevelStillInitializesBloodAndClearsSpeed)
    {
        game->m_LevelControl = nullptr;
        actor->m_Flags.m_bLeaveBloodTrail = true;
        hero->m_fMovementSpeedPrc = 0.7f;
        Drag(actor);
        EXPECT_EQ(level->notifications, 0);
        EXPECT_TRUE(hero->m_BloodTrailStartFlag);
        EXPECT_EQ(hero->m_iNumTrailsInCurrentTrail, 5);
        EXPECT_FLOAT_EQ(hero->m_fMovementSpeedPrc, 0.0f);
    }

    TEST_F(RH4MovementIntegration, StopDragRestoresCameraPopsOneForceAndOnlyClearsTrailCount)
    {
        Drag(actor);
        hero->m_bCameraToggleAllowed = false;
        hero->m_iOnFirstPersonModeForceThirdPersonModeCount = 1;
        hero->m_BloodTrailStartFlag = true;
        hero->m_iNumTrailsInCurrentTrail = 5;
        hero->m_fCurrentTrailSize = 45.0f;
        hero->m_NextWaitTimeBloodTrails = 3.0f;
        hero->m_fMovementSpeedPrc = 0.6f;
        camera->m_eActiveMode = eCameraMode_Console;
        camera->m_aModeStack[0] = eCameraMode_None;
        camera->m_aModeStack[1] = eCameraMode_Positional;
        Drag(nullptr);
        EXPECT_TRUE(hero->m_bCameraToggleAllowed);
        EXPECT_EQ(hero->m_iOnFirstPersonModeForceThirdPersonModeCount, 0);
        EXPECT_EQ(camera->m_eActiveMode, eCameraMode_None);
        EXPECT_EQ(camera->m_aModeStack[0], eCameraMode_Positional);
        EXPECT_EQ(hero->m_rDragTarget, 0u);
        EXPECT_EQ(hero->m_CurrentStatus & 0x800u, 0u);
        EXPECT_EQ(actor->commands, 2);
        EXPECT_EQ(level->notifications, 1);
        EXPECT_EQ(hero->m_iNumTrailsInCurrentTrail, 0);
        EXPECT_TRUE(hero->m_BloodTrailStartFlag);
        EXPECT_FLOAT_EQ(hero->m_fCurrentTrailSize, 45.0f);
        EXPECT_FLOAT_EQ(hero->m_NextWaitTimeBloodTrails, 3.0f);
        EXPECT_FLOAT_EQ(hero->m_fMovementSpeedPrc, 0.6f);
    }

    TEST_F(RH4MovementIntegration, StopWithoutDragDoesNotRestoreCameraOrReleaseUnrelatedForce)
    {
        hero->m_rDragTarget = 0;
        hero->m_bCameraToggleAllowed = false;
        hero->m_iOnFirstPersonModeForceThirdPersonModeCount = 1;
        hero->m_iNumTrailsInCurrentTrail = 9;
        Drag(nullptr);
        EXPECT_FALSE(hero->m_bCameraToggleAllowed);
        EXPECT_EQ(hero->m_iOnFirstPersonModeForceThirdPersonModeCount, 1);
        EXPECT_EQ(hero->m_iNumTrailsInCurrentTrail, 0);
        EXPECT_EQ(level->notifications, 0);
    }
}
