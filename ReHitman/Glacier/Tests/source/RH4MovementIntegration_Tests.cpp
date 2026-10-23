#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/OnLevel/ZFurniture.h>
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
#include <Glacier/PF4/ZData.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cmath>
#include <cstddef>
#include <cstring>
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
        bool ChkLineColi(COLI* coli, eGlobalTreeType, int32_t, int32_t, bool, bool) override
        {
            ++lineQueries;
            if (!lineHit) return false;
            // Non-const Vector3::operator* scales its receiver in place.
            const ZVector3 direction = coli->ln;
            coli->cp = coli->lp + direction * 0.25f;
            EXPECT_EQ(coli->ln, direction);
            coli->t = 0.25f;
            coli->ColiRef = hitRef;
            return true;
        }
        bool lineHit = false;
        ZREF hitRef = 0;
        int lineQueries = 0;
    };

    class ActorAuditFurniture final : public ZGEOM
    {
    public:
        ActorAuditFurniture(const char* name, ZBaseGeom* base) : ZGEOM(name, base)
        {
            furniture.InitBaseConRout(&ZFurniture::ZFurniture_Producer.m_Data);
            furniture.m_pBaseGeom = this;
            furniture.m_iMaxNumUser = 1;
        }
        ~ActorAuditFurniture() override
        {
            // FindEvent lends this member; it was never attached to the owner's event list.
            furniture.m_pBaseGeom = nullptr;
        }
        void CalcCenSize() override {}
        ZEventBase* FindEvent(const char* name) const override
        {
            if (std::strcmp(name, "Furniture") == 0)
                return const_cast<ZFurniture*>(&furniture);
            return ZGEOM::FindEvent(name);
        }
        ZFurniture furniture;
    };

    class ActorAuditCollision final : public ZCollisionWintel
    {
    public:
        ActorAuditCollision() : ZCollisionWintel(false) {}
        uint32_t GetInnerRoomsLst(ZROOM** begin, ZROOM** end, const float*,
            const float*, const float* size, bool includeBackdrop) override
        {
            EXPECT_EQ(end - begin, 16);
            EXPECT_FLOAT_EQ(size[0], 1.0f);
            EXPECT_FLOAT_EQ(size[1], 1.0f);
            EXPECT_FLOAT_EQ(size[2], 1.0f);
            EXPECT_FALSE(includeBackdrop);
            begin[0] = room;
            return 1;
        }
        uint32_t GetGeomsInBox(ZBaseGeom**, ZBaseGeom**, eGlobalTreeType,
            const float*, const float*, const float*, int, bool, bool, bool) override
        {
            return 0;
        }
        ZROOM* room = nullptr;
    };

    class ActorAuditPathfinder final : public PF4::ZData
    {
    public:
        int FindNodes(const PF4::ZLocation&, ZResult* results, int capacity,
            float distance, int type) override
        {
            EXPECT_EQ(capacity, 32);
            queryDistance = distance;
            queryType = type;
            if (!node) return 0;
            results[0] = {0.0f, node};
            return 1;
        }
        PF4::ZMetaNode* node = nullptr;
        float queryDistance = 0.0f;
        int queryType = -1;
    };

    class ActorAuditElevator final : public ZGEOM
    {
    public:
        using ZGEOM::ZGEOM;
        void CalcCenSize() override {}
        void SendCommand(ZMSGID message, void* data, ZGEOM*) override
        {
            if (message == g_pEngineData->RegisterZMsg("GETELEVBOUND", 0, __FILE__, __LINE__))
            {
                ++boundsQueries;
                *static_cast<ZGEOM**>(data) = bounds;
            }
            else if (message == g_pEngineData->RegisterZMsg("GetHatchGeom", 0, __FILE__, __LINE__))
            {
                ++hatchQueries;
                *static_cast<ZREF*>(data) = hatch;
            }
            else
                ADD_FAILURE() << "Unexpected elevator query: " << message;
        }
        ZGEOM* bounds = nullptr;
        ZREF hatch = 0;
        int boundsQueries = 0;
        int hatchQueries = 0;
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

    // PC 0x63AE00 checks the movement flag before a missing door when the path exists.
    TEST_F(RH4MovementIntegration, ActorDoorUsePreservesInactivePathStateWithoutCurrentDoor)
    {
        actor->m_Path.m_Size = 1;
        actor->m_UseDoorInfo.m_CurrentDoorGeom = nullptr;
        actor->m_UseDoorInfo.m_LastDoorPing = 1234;
        actor->m_UseDoorInfo.m_LastDirectPathQuery = 5678;
        actor->m_DoorMovementFlags &= ~1u;
        actor->UpdateDoorUse();
        EXPECT_EQ(actor->m_UseDoorInfo.m_LastDoorPing, 1234);
        EXPECT_EQ(actor->m_UseDoorInfo.m_LastDirectPathQuery, 5678);
        actor->m_Path.m_Size = 0;
    }

    TEST_F(RH4MovementIntegration, ActorDoorUseStillResetsEmptyPathWithMovementDisabled)
    {
        actor->m_Path.m_Size = 0;
        actor->m_UseDoorInfo.m_CurrentDoorGeom = nullptr;
        actor->m_UseDoorInfo.m_LastDoorPing = 1234;
        actor->m_UseDoorInfo.m_LastDirectPathQuery = 5678;
        actor->m_DoorMovementFlags &= ~1u;
        actor->UpdateDoorUse();
        EXPECT_EQ(actor->m_UseDoorInfo.m_LastDoorPing, 0);
        EXPECT_EQ(actor->m_UseDoorInfo.m_LastDirectPathQuery, 0);
    }

    // PC 0x635EA0: the secondary test has a squared 30-unit tolerance (900).
    TEST_F(RH4MovementIntegration, ActorShotPathIncludesConeEdgeToleranceButNotOutsideOrBehind)
    {
        ActorAuditPathfinder pathfinder;
        ZEntityTracker tracker(&pathfinder);
        MovementSaved<ZEntityTracker*> savedTracker(EngineData().m_pEntityTracker);
        EngineData().m_pEntityTracker = &tracker;
        auto* other = Make<MovementActor>("shot_path_actor");
        other->m_ActorState = ZActor::ACTORSTATE_AWAKE;
        PF4::ZMetaNode node;
        node.m_Data = other;
        pathfinder.node = &node;
        actor->BaseGeom()->m_vPos.Reset();
        struct Sample { float x, z; bool blocked; };
        const Sample samples[]{{500.0f, 0.0f, true}, {500.0f, 40.0f, true},
            {500.0f, 50.0f, false}, {-500.0f, 0.0f, false}};
        for (const auto& sample : samples)
        {
            SCOPED_TRACE(testing::Message() << sample.x << ", " << sample.z);
            other->BaseGeom()->m_vPos = {sample.x, 200.0f, sample.z};
            ZVector3 direction{1000.0f, 47.0f, 0.0f};
            EXPECT_EQ(actor->IsActorInShotPath(direction, 1.0f), sample.blocked);
            ExpectVector(direction, {1.0f, 0.0f, 0.0f});
            EXPECT_FLOAT_EQ(pathfinder.queryDistance, 1000.0f);
            EXPECT_EQ(pathfinder.queryType, EngineData().m_pEntityTracker->ActorType());
        }
        other->BaseGeom()->m_vPos = {500.0f, 0.0f, 0.0f};
        other->m_ActorState = ZActor::ACTORSTATE_SLEEPING;
        ZVector3 direction{1000.0f, 0.0f, 0.0f};
        EXPECT_FALSE(actor->IsActorInShotPath(direction, 1.0f));
        node.m_Data = actor;
        direction = {1000.0f, 0.0f, 0.0f};
        EXPECT_FALSE(actor->IsActorInShotPath(direction, 1.0f));
    }

    // PC 0x6354F0 measures from lp + ln to cp, not from lp to cp.
    TEST_F(RH4MovementIntegration, ActorBedApproachMeasuresCollisionFromRayEndpoint)
    {
        ActorAuditCollision collision;
        MovementSaved<ZCollisionBase*> savedCollision(ZCollisionBase::s_pCollisionBase);
        ZCollisionBase::s_pCollisionBase = &collision;
        collision.room = root;
        auto* bed = Make<ActorAuditFurniture>("approach_bed");
        bed->furniture.m_iType = BED;
        bed->BaseGeom()->m_vSize = {200.0f, 20.0f, 80.0f};
        root->m_FurnitureList.Add(bed->GetRef());
        root->lineHit = true;
        root->hitRef = bed->GetRef();
        actor->BaseGeom()->m_vPos.Reset();
        for (bool mirrored : {false, true})
        {
            bed->furniture.m_iNumUsers = 0;
            ZVector3 position, direction;
            ASSERT_TRUE(actor->FindBedUse(position, direction, mirrored));
            EXPECT_EQ(actor->m_pChair, bed);
            EXPECT_NEAR(vlen(position), 225.0f, 0.001f);
            EXPECT_NEAR(vlen(actor->m_vUseFurniture), 145.0f, 0.001f);
            EXPECT_NEAR(vlen(direction), 1.0f, 0.00001f);
        }
        EXPECT_EQ(root->lineQueries, 2);
        actor->m_pChair = nullptr;
    }

    TEST_F(RH4MovementIntegration, ActorBedApproachUsesSizeFallbackForMissOrDifferentHit)
    {
        ActorAuditCollision collision;
        MovementSaved<ZCollisionBase*> savedCollision(ZCollisionBase::s_pCollisionBase);
        ZCollisionBase::s_pCollisionBase = &collision;
        collision.room = root;
        auto* bed = Make<ActorAuditFurniture>("fallback_bed");
        bed->furniture.m_iType = BED;
        bed->BaseGeom()->m_vSize = {200.0f, 20.0f, 80.0f};
        root->m_FurnitureList.Add(bed->GetRef());
        root->hitRef = root->GetRef();
        actor->BaseGeom()->m_vPos.Reset();
        for (bool hit : {false, true})
        {
            root->lineHit = hit;
            bed->furniture.m_iNumUsers = 0;
            ZVector3 position, direction;
            ASSERT_TRUE(actor->FindBedUse(position, direction, true));
            EXPECT_NEAR(vlen(position), 210.0f, 0.001f);
        }
        actor->m_pChair = nullptr;
    }

    TEST_F(RH4MovementIntegration, ActorFurnitureSearchRejectsNegativeTypeBeforeReservingSeat)
    {
        ActorAuditCollision collision;
        MovementSaved<ZCollisionBase*> savedCollision(ZCollisionBase::s_pCollisionBase);
        ZCollisionBase::s_pCollisionBase = &collision;
        collision.room = root;
        auto* invalid = Make<ActorAuditFurniture>("invalid_furniture");
        invalid->furniture.m_iType = static_cast<EFurnitureType>(-1);
        root->m_FurnitureList.Add(invalid->GetRef());
        ZVector3 position, direction;
        bool barSeat = true;
        EXPECT_FALSE(actor->FindFurnitureUse(position, direction, barSeat, 0, 0));
        EXPECT_FALSE(barSeat);
        EXPECT_EQ(actor->m_pChair, nullptr);
        EXPECT_EQ(invalid->furniture.m_iNumUsers, 0);
    }

    TEST_F(RH4MovementIntegration, ActorBedSearchUsesInclusiveRadiusAndLastUnoccupiedTie)
    {
        ActorAuditCollision collision;
        MovementSaved<ZCollisionBase*> savedCollision(ZCollisionBase::s_pCollisionBase);
        ZCollisionBase::s_pCollisionBase = &collision;
        collision.room = root;
        auto* first = Make<ActorAuditFurniture>("first_bed");
        auto* last = Make<ActorAuditFurniture>("last_bed");
        auto* occupied = Make<ActorAuditFurniture>("occupied_bed");
        for (auto* bed : {first, last, occupied})
        {
            bed->furniture.m_iType = BED;
            root->m_FurnitureList.Add(bed->GetRef());
        }
        actor->BaseGeom()->m_vPos.Reset();
        first->BaseGeom()->m_vPos = {400.0f, 0.0f, 0.0f};
        last->BaseGeom()->m_vPos = {-400.0f, 0.0f, 0.0f};
        occupied->furniture.m_iNumUsers = 1;
        ZVector3 position, direction;
        ASSERT_TRUE(actor->FindBedUse(position, direction, true));
        EXPECT_EQ(actor->m_pChair, last);
        EXPECT_EQ(first->furniture.m_iNumUsers, 0);
        EXPECT_EQ(last->furniture.m_iNumUsers, 1);
        actor->m_pChair = nullptr;
    }

    // PC 0x63B120/0x746230: GetHatchGeom adds height only without custom bounds.
    TEST_F(RH4MovementIntegration, ActorElevatorHatchExtendsOnlyHeightWithoutCustomBounds)
    {
        auto* elevator = Make<ActorAuditElevator>("audit_elevator");
        auto* bounds = Make<ZGROUP>("audit_elevator_bounds");
        elevator->BaseGeom()->m_vSize = {100.0f, 50.0f, 100.0f};
        bounds->BaseGeom()->m_vSize = {100.0f, 50.0f, 100.0f};
        game->m_Elevators.Add(elevator->GetRef());
        struct Sample { bool customBounds, hatch; ZVector3 position; bool inside; };
        const Sample samples[]{
            {false, false, {0.0f, 175.0f, 0.0f}, false},
            {false, true, {0.0f, 175.0f, 0.0f}, true},
            {false, true, {150.0f, 50.0f, 0.0f}, false},
            {false, true, {0.0f, 50.0f, 150.0f}, false},
            {true, true, {0.0f, 125.0f, 0.0f}, false},
            {true, true, {0.0f, 75.0f, 0.0f}, true}};
        for (const auto& sample : samples)
        {
            SCOPED_TRACE(testing::Message() << sample.customBounds << ", " << sample.hatch
                << ", " << sample.position.x << ", " << sample.position.y << ", " << sample.position.z);
            elevator->bounds = sample.customBounds ? bounds : nullptr;
            elevator->hatch = sample.hatch ? 123u : 0u;
            actor->BaseGeom()->m_vPos = sample.position;
            actor->m_rContainingElevator = 0;
            actor->m_sActorElevatorInfo.eAEState = AE_MOVE_INSIDEELEVATOR;
            actor->m_ExtraFlags.m_bUpdateElevatorState = true;
            actor->UpdateElevatorState(true);
            EXPECT_EQ(actor->m_rContainingElevator, sample.inside ? elevator->GetRef() : 0u);
        }
        EXPECT_EQ(elevator->boundsQueries, 6);
        EXPECT_EQ(elevator->hatchQueries, 6);
        actor->m_rContainingElevator = 0;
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
