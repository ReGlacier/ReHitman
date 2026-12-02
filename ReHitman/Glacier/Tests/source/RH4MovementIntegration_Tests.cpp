#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/OnLevel/ZFurniture.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementPrimaryMove.h>
#include <BloodMoney/Game/ZHM3MovementClimbWall.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Locomotion/ZMoveSets.h>
#include <Glacier/Locomotion/ZSet.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Items/ZItem.h>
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

    template <typename T, size_t Count> struct MovementSavedArray
    {
        T (&Target)[Count];
        T Previous[Count];
        explicit MovementSavedArray(T (&target)[Count]) : Target(target)
        { std::memcpy(Previous, Target, sizeof(Previous)); }
        ~MovementSavedArray() { std::memcpy(Target, Previous, sizeof(Previous)); }
    };

    struct MovementAnimationStatics
    {
        MovementSaved<int> FirstRun{ZHumanState::firstRun};
        MovementSavedArray<const char*, 9> StateNames{ZHumanState::m_StateName};
        MovementSavedArray<const char*, 74> Names{ZHumanState::m_Names};
        MovementSavedArray<int, 9> FloatCount{ZHumanState::m_FloatCount};
        MovementSavedArray<int, 9> FloatStart{ZHumanState::m_FloatStart};
        MovementSavedArray<int, 9> QuatCount{ZHumanState::m_QuatCount};
        MovementSavedArray<int, 9> QuatStart{ZHumanState::m_QuatStart};
        MovementSavedArray<DataInfo, 74> Data{ZHumanState::m_DataInfo};
        MovementSavedArray<int16_t, 74> Positions{ZHumanState::m_StateId2Pos};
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

    class ClimbLifecycleCamera final : public ZHM3CameraConsole
    {
    public:
        using ZHM3CameraConsole::ZHM3CameraConsole;
        void Activate() override {}
        void Deactivate() override {}
        void Update() override {}
        void UpdateCameraPosition(ZMat3x3& matrix, ZVector3& position) override
        {
            matrix.Reset();
            position.Reset();
        }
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

    class ActorAnimationSubmissionProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void GetActorRootTM(float* matrix, float* position) override
        {
            std::memcpy(matrix, Root.data, sizeof(Root));
            std::memcpy(position, Position.Get(), sizeof(Position));
        }
        void SetActorRootTM(const float* matrix, const float* position) override
        {
            std::memcpy(Root.data, matrix, sizeof(Root));
            Position = position;
        }
        void ShootIntoGroundRegularly(float*, bool, bool, float) override {}
        bool UpdateAnimationsAndGroundLink(float) override { return false; }
        void UpdatePosition() override {}
        void UpdatePositionOffScreen() override {}
        void UpdateCurrentLnkAction() override {}
        void UpdateTargets() override {}
        uint32_t CurrentLnkActionId() const override { return 0; }
        Animation::Header* GetCurrentUBAnim(ZItem*, ZItem*, bool& mirror) override
        {
            mirror = MirrorUpper;
            return Upper;
        }
        Animation::ActiveAnimation* SetBoneFrameBlend(Animation::Header* header, float frame,
            float blend, bool absolute, unsigned int control) override
        {
            ++Submissions;
            Submitted = header;
            Phase = frame;
            Blend = blend;
            Absolute = absolute;
            Control = control;
            if (SubmitToModel)
                return ZLNKOBJ::SetBoneFrameBlend(header, frame, blend, absolute, control);
            return &Output;
        }
        ZMat3x3 Root;
        ZVector3 Position{};
        Animation::Header* Upper = nullptr;
        Animation::Header* Submitted = nullptr;
        Animation::ActiveAnimation Output;
        unsigned Submissions = 0;
        unsigned Control = 0;
        float Phase = -1.0f, Blend = -1.0f;
        bool Absolute = true, MirrorUpper = false, SubmitToModel = false;
    };

    // Real variation lookup, metadata and uncompressed ground decoding for SyncMoveSet.
    struct ActorMoveSetClips
    {
        MovementAnimationStatics SavedStatics;
        MovementSaved<Animation::Manager*> SavedManager{Animation::instance};
        Animation::Manager Manager;
        MovementSaved<Animation::Manager*> SavedGroundManager;
        MovementSaved<ZAnimVariationBuffer> SavedVariations;
        MovementSaved<Locomotion::ZSet*> SavedSet{Locomotion::ZMoveSets::m_pSets[14]};
        MovementSaved<int> SavedSize{Locomotion::ZMoveSets::m_iSize};
        MovementSaved<int32_t> SavedRebuildControl{g_ActorMoveSetRebuildControl};
        struct VariationData
        {
            int List[3]{2, 12, 20};
            SFlagOffsetPair Pairs[2];
        } Variations;
        struct GroundData
        {
            uint32_t Count{1};
            uint32_t State{56};
            Animation::ZAngelBone Frames[11];
        } Ground;
        struct MetaData
        {
            uint32_t Empty[4]{};
            uint32_t Count{};
            uint32_t Padding[3]{};
            Animation::ZMetaKey Keys[5]{};
        } Meta;
        Animation::Header Headers[2]{};
        Locomotion::ZSet Set;
        Locomotion::ZSubTransition Subs[3];
        ZActor& Actor;

        ActorMoveSetClips(ZEngineDataBase& engine, ZActor& actor)
            : SavedGroundManager(engine.m_AnimationManager), SavedVariations(actor.m_AnimVariations), Actor(actor)
        {
            engine.m_AnimationManager = &Manager;
            g_ActorMoveSetRebuildControl = -1;
            Manager.m_Headers = Headers;
            Manager.m_Animcount = 2;
            Manager.m_Data = reinterpret_cast<uint8_t*>(&Ground);
            Manager.m_pMetaKeyData = reinterpret_cast<char*>(&Meta);
            Headers[0].m_Frames = 20;
            Headers[0].m_BlendFrames = 6.0f;
            Headers[0].m_CycleDist[2] = 80.0f;
            Headers[1].m_Frames = 11;
            Headers[1].m_Mask = Animation::Header::ZHM_UNCOMPRESSED;
            Headers[1].m_QuatOffset = offsetof(GroundData, Frames);
            Headers[1].m_MetaDataOffset = offsetof(MetaData, Count);
            for (int f = 0; f < 11; ++f)
            {
                const float yaw = f * (40.0f * 3.1415927f / 180.0f);
                Ground.Frames[f].m_Quat = {0.0f, std::sin(yaw * 0.5f), 0.0f, std::cos(yaw * 0.5f)};
                Ground.Frames[f].m_Pos = {f * 6.0f, f * 2.0f, f * 8.0f};
            }
            Variations.Pairs[0].iOffset = 0;
            Variations.Pairs[1].iOffset = 1;
            actor.m_AnimVariations.m_pBuffer = reinterpret_cast<const char*>(&Variations);
            actor.m_AnimVariations.m_AnimList = Variations.List;
            actor.m_MoveSetBindings.m_VariationSeed = 0.25f;
            actor.m_MoveSetBindings.m_VariationMask = 0;
            Set.m_iEntries = 2;
            Set.m_DefaultState = 1;
            Set.m_Entries[0].m_AnimHandle.iIndex = Set.m_Entries[1].m_AnimHandle.iIndex = 0;
            Set.m_iTransitions = 1;
            for (int i = 0; i < 3; ++i)
            {
                auto& transition = Set.m_Transitions[i];
                transition.m_Transition[0] = 0;
                transition.m_Transition[1] = 1;
                transition.m_SubCount = 1;
                transition.m_Sub[0] = &Subs[i];
                transition.m_Direction = {1.0f, 0.0f}; // Deliberately not the sampled direction.
                transition.m_BlendInFromPhase = 0.17f;
                transition.m_BlendOutToPhase = 0.23f;
                transition.m_QuickStartFramePct = 0.31f;
                Subs[i].m_AnimHandle.iIndex = 1;
                Subs[i].m_StartFramePct = 0.2f;
                Subs[i].m_EndFramePct = 0.8f;
            }
            Locomotion::ZMoveSets::Set(14, &Set);
        }
        void Bind()
        {
            Actor.m_Locomotion.m_MoveSetNr = -1;
            Actor.SyncMoveSet(14, 1, true);
        }
    };

    class MovementLevel : public ZHM3LevelControl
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

    class AnimationLifecycleProbe final : public ZLNKOBJ
    {
    public:
        using ZLNKOBJ::ZLNKOBJ;
        using ZLNKOBJ::SendCommand;

        void EnableClassCall(uint32_t cases) override { Enabled |= cases; }
        void DisableClassCall(uint32_t cases) override { Disabled |= cases; }
        void SendCommand(ZMSGID message, void* data, ZGEOM* sender) override
        {
            EXPECT_EQ(message, 0x803u);
            EXPECT_EQ(sender, nullptr);
            Record(1, *static_cast<int*>(data));
            if (MutateNotification)
                *static_cast<int*>(data) = -999;
        }
        void AnimEnd(Animation::ActiveAnimation* animation, int control) override
        {
            EXPECT_EQ(control, Control());
            if (RequireInactiveAtEnd)
            {
                EXPECT_EQ(animation->mode, 0);
                EXPECT_EQ(animation->m_prtCallBacks, nullptr);
            }
            Record(3, animation->sequenceId);
        }
        bool OnCancelled(Animation::ActiveAnimation* animation, float frame, float delta, unsigned int ref)
        {
            EXPECT_FLOAT_EQ(frame, 9.0f);
            EXPECT_FLOAT_EQ(delta, -1.0f);
            EXPECT_EQ(ref, 0u);
            EXPECT_NE(animation->mode & 7, 0);
            Record(2, animation->sequenceId);
            return true;
        }
        void OnMetaKey(Animation::ActiveAnimation* animation, Animation::ZMetaKey* key,
            const char* value) override
        {
            MetaAnimation = animation;
            MetaKey = key;
            MetaValue = value;
            ++MetaCalls;
        }
        void Record(int stage, int sequence)
        {
            ASSERT_LT(Stages, 8);
            Order[Stages] = stage;
            Sequences[Stages++] = sequence;
        }

        bool MutateNotification = false, RequireInactiveAtEnd = true;
        uint32_t Enabled = 0, Disabled = 0;
        int Stages = 0, Order[8]{}, Sequences[8]{};
        int MetaCalls = 0;
        Animation::ActiveAnimation* MetaAnimation = nullptr;
        Animation::ZMetaKey* MetaKey = nullptr;
        const char* MetaValue = nullptr;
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

    TEST_F(RH4MovementIntegration, ClimbWallLocksCollisionWithoutDisablingT1)
    {
        // The fixture creates only the camera owner; wall entry needs its console subcamera.
        ClimbLifecycleCamera console(camera);
        MovementSaved<ZHM3CameraConsole*> savedConsole(camera->m_pCameraConsole);
        camera->m_pCameraConsole = &console;
        MovementSaved<ZHM3HitmanMovementGuide*> active(ZHM3MovementGuideTools::m_pActiveGuide);
        MovementSaved<ZHM3HitmanMovementGuide*> previous(ZHM3MovementGuideTools::m_pPreviousGuide);
        ZHM3MovementClimbWall wall(hero, 10);
        for (const int existingLocks : {0, 1, 3})
        {
            SCOPED_TRACE(existingLocks);
            hero->m_bT1Disabled = false;
            hero->m_lCollisionLockCount = existingLocks;
            hero->m_bCollisionEnabled = existingLocks == 0;
            wall.m_eClimbStatus = ZHM3MovementClimbWall::eAttached;
            wall.GotControl();
            EXPECT_FALSE(hero->m_bT1Disabled);
            EXPECT_EQ(hero->m_lCollisionLockCount, existingLocks + 1);
            EXPECT_FALSE(hero->m_bCollisionEnabled);
            EXPECT_NE(hero->m_CurrentStatus & 0x400000u, 0u);
            EXPECT_TRUE(hero->m_bStrafeModeActive);
            EXPECT_TRUE(wall.TerminateControl(false));
            EXPECT_FALSE(hero->m_bT1Disabled);
            EXPECT_EQ(hero->m_lCollisionLockCount, existingLocks);
            EXPECT_EQ(hero->m_bCollisionEnabled, existingLocks == 0);
            EXPECT_EQ(hero->m_CurrentStatus & 0x400000u, 0u);
            EXPECT_FALSE(hero->m_bStrafeModeActive);
            EXPECT_EQ(wall.m_eClimbStatus, ZHM3MovementClimbWall::eInactive);
        }
    }

    TEST_F(RH4MovementIntegration, ClimbWallDoesNotReleaseAnIndependentT1Disable)
    {
        ClimbLifecycleCamera console(camera);
        MovementSaved<ZHM3CameraConsole*> savedConsole(camera->m_pCameraConsole);
        camera->m_pCameraConsole = &console;
        MovementSaved<ZHM3HitmanMovementGuide*> active(ZHM3MovementGuideTools::m_pActiveGuide);
        MovementSaved<ZHM3HitmanMovementGuide*> previous(ZHM3MovementGuideTools::m_pPreviousGuide);
        ZHM3MovementClimbWall wall(hero, 10);
        hero->m_bT1Disabled = true;
        hero->m_lCollisionLockCount = 0;
        hero->m_bCollisionEnabled = true;
        wall.GotControl();
        EXPECT_TRUE(hero->m_bT1Disabled);
        EXPECT_EQ(hero->m_lCollisionLockCount, 1);
        EXPECT_TRUE(wall.TerminateControl(true));
        EXPECT_TRUE(hero->m_bT1Disabled);
        EXPECT_EQ(hero->m_lCollisionLockCount, 0);
        EXPECT_TRUE(hero->m_bCollisionEnabled);
    }

    TEST_F(RH4MovementIntegration, ClimbWallRemainsUpdateableAcrossConsecutiveUpwardMoves)
    {
        ClimbLifecycleCamera console(camera);
        MovementSaved<ZHM3CameraConsole*> savedConsole(camera->m_pCameraConsole);
        camera->m_pCameraConsole = &console;
        MovementSaved<ZHM3HitmanMovementGuide*> active(ZHM3MovementGuideTools::m_pActiveGuide);
        MovementSaved<ZHM3HitmanMovementGuide*> previous(ZHM3MovementGuideTools::m_pPreviousGuide);
        ZHM3MovementClimbWall wall(hero, 10);
        auto* fence = Make<ZHM3HitmanMovementGuide>("climb_wall");
        fence->BaseGeom()->m_vCen.Reset();
        fence->BaseGeom()->m_vSize = ZVector3(1000.0f, 1000.0f, 0.0f);
        fence->m_eGuideType = ZHM3HitmanMovementGuide::eClimbWall;
        fence->m_mGuide.Reset();
        fence->m_vGuideOrigin.Reset();
        fence->m_vGuideMin = {0.0f, 0.0f};
        fence->m_vGuideMax = {150.0f, 480.0f};
        fence->m_vUsableMin = {30.0f, 30.0f};
        fence->m_vUsableMax = {120.0f, 290.0f};
        ZHM3MovementGuideTools::m_pActiveGuide = fence;
        wall.m_eClimbStatus = ZHM3MovementClimbWall::eAttached;
        wall.m_FenceUp.m_fSpeed = 1.0f;
        hero->m_CurrentStatus = 0x41u;
        hero->m_fCenterHeight = 100.0f;
        hero->m_bT1Disabled = false;
        hero->m_lCollisionLockCount = 0;
        hero->m_bCollisionEnabled = true;
        wall.m_fDeltaFrameTime = 0.02f;
        wall.GotControl();
        Position = ZVector3(60.0f, 150.0f, 31.0f);
        ZVector3 speed;
        for (int frame = 0; frame < 3; ++frame)
        {
            SCOPED_TRACE(frame);
            // This is the gate used by ZPlayer::ClassFrameUpdate before movement dispatch.
            EXPECT_FALSE(hero->m_bT1Disabled);
            wall.Move(Matrix, Position, NewMatrix, NewPosition, speed);
            EXPECT_NEAR(NewPosition.y, Position.y + 1.2f, 0.0001f);
            EXPECT_NEAR(NewPosition.x, Position.x, 0.0001f);
            EXPECT_NEAR(NewPosition.z, Position.z, 0.0001f);
            EXPECT_NEAR(speed.y, 2.4f, 0.0001f);
            EXPECT_EQ(wall.m_eClimbStatus, ZHM3MovementClimbWall::eAttached);
            EXPECT_EQ(wall.m_eMovementStatus, ZHM3MovementClimbWall::eUp);
            EXPECT_EQ(hero->m_lCollisionLockCount, 1);
            Position = NewPosition;
        }
        EXPECT_TRUE(wall.TerminateControl(false));
        EXPECT_FALSE(hero->m_bT1Disabled);
        EXPECT_TRUE(hero->m_bCollisionEnabled);
        EXPECT_EQ(hero->m_lCollisionLockCount, 0);
    }

    TEST_F(RH4MovementIntegration, HugWallBalancesCollisionLocksAndPreservesT1State)
    {
        MovementSaved<ZHM3HitmanMovementGuide*> active(ZHM3MovementGuideTools::m_pActiveGuide);
        MovementSaved<ZHM3HitmanMovementGuide*> previous(ZHM3MovementGuideTools::m_pPreviousGuide);
        // Keep the real mode/zoom stack operations without invoking camera world queries.
        ClimbLifecycleCamera console(camera);
        MovementSaved<ZHM3CameraConsole*> savedConsole(camera->m_pCameraConsole);
        MovementSaved<ZHM3CameraBase*> savedSubCamera(camera->m_pActiveSubCamera);
        camera->m_pCameraConsole = &console;
        camera->m_pActiveSubCamera = nullptr;
        camera->m_eActiveMode = eCameraMode_None;
        ZHM3MovementHugWall ledge(hero, 11);
        for (const bool t1Disabled : {false, true})
        {
            for (const int existingLocks : {0, 2})
            {
                SCOPED_TRACE(t1Disabled);
                SCOPED_TRACE(existingLocks);
                hero->m_bT1Disabled = t1Disabled;
                hero->m_lCollisionLockCount = existingLocks;
                hero->m_bCollisionEnabled = existingLocks == 0;
                const auto zoomCount = camera->m_pCameraConsole->m_nZoomStackCount;
                ledge.GotControl();
                EXPECT_EQ(hero->m_bT1Disabled, t1Disabled);
                EXPECT_EQ(hero->m_lCollisionLockCount, existingLocks + 1);
                EXPECT_FALSE(hero->m_bCollisionEnabled);
                EXPECT_TRUE(hero->m_bNoTurnStrafeMode);
                EXPECT_TRUE(ledge.TerminateControl(false));
                EXPECT_EQ(hero->m_bT1Disabled, t1Disabled);
                EXPECT_EQ(hero->m_lCollisionLockCount, existingLocks);
                EXPECT_EQ(hero->m_bCollisionEnabled, existingLocks == 0);
                EXPECT_FALSE(hero->m_bNoTurnStrafeMode);
                ledge.RemoveControl();
                EXPECT_EQ(camera->m_pCameraConsole->m_nZoomStackCount, zoomCount);
            }
        }
    }

    TEST_F(RH4MovementIntegration, ItemAnimationReenablesFrameCallAfterIdle)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header header{};
        manager.m_Headers = &header;
        manager.m_Animcount = 1;
        header.m_Frames = 11;
        header.m_GroundOffset = -1;
        auto* item = Make<ZItem>("animation_item");
        auto* link = Make<AnimationLifecycleProbe>("animation_item_link");
        link->BaseGeom()->SetParent(item->BaseGeom());
        link->ClassFrameUpdate();
        EXPECT_EQ(link->Disabled, 16u);
        EXPECT_EQ(link->Enabled, 0u);

        EXPECT_NE(link->ActivateAnimSegment(&header, 0, 0.0f, -1.0f, 1.0f), nullptr);
        EXPECT_EQ(link->Enabled, 16u);
        link->Enabled = 0;
        // Native scheduling is restored even when subsequent range validation fails.
        EXPECT_EQ(link->ActivateAnimSegment(&header, 0, -1.0f, 5.0f, 1.0f), nullptr);
        EXPECT_EQ(link->Enabled, 16u);
        link->Enabled = 0;
        EXPECT_EQ(link->ActivateAnimSegment(static_cast<Animation::Header*>(nullptr),
            0, 0.0f, -1.0f, 1.0f), nullptr);
        EXPECT_EQ(link->Enabled, 0u);
        link->BaseGeom()->SetParent(root->BaseGeom());
        EXPECT_NE(link->ActivateAnimSegment(&header, 0, 0.0f, -1.0f, 1.0f), nullptr);
        EXPECT_EQ(link->Enabled, 0u);
    }

    TEST_F(RH4MovementIntegration, ReplacingAnimationNotifiesThenRunsAlwaysCallbacksThenAnimEnd)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header header{};
        manager.m_Headers = &header;
        manager.m_Animcount = 1;
        header.m_Frames = 11;
        header.m_GroundOffset = -1;
        auto* link = Make<AnimationLifecycleProbe>("animation_replacement");
        link->m_eStatus = ZGEOM::STATUS_PostInit2;
        link->MutateNotification = true;
        auto& active = link->m_Model->m_ActiveAnims;
        const int modes[] = {0x8001, 0x8003, 1, 2};
        for (int i = 0; i < 4; ++i)
        {
            active[i].header = &header;
            active[i].mode = modes[i];
            active[i].sequenceId = 100 + i;
        }
        for (int i = 0; i < 2; ++i)
            active[i].AddCallBackAlways(9.0f,
                static_cast<Animation::ActiveAnimation::CallBack_t>(&AnimationLifecycleProbe::OnCancelled), 0x5678);

        EXPECT_EQ(link->ActivateAnimSegment(&header, 1, 0.0f, -1.0f, 1.0f), &active[0]);
        ASSERT_EQ(link->Stages, 6);
        for (int i = 0; i < 6; ++i)
        {
            EXPECT_EQ(link->Order[i], i % 3 + 1);
            EXPECT_EQ(link->Sequences[i], 100 + i / 3);
        }
        EXPECT_EQ(active[1].mode, 0);
        EXPECT_EQ(active[2].mode, 1); // Other body category is not cancelled.
        EXPECT_EQ(active[2].sequenceId, 102);
        EXPECT_EQ(active[3].mode, 2); // Frame submissions are not cancelled.
        EXPECT_EQ(active[3].sequenceId, 103);
    }

    TEST_F(RH4MovementIntegration, ReplacingUpperAnimationBeforeInitStillCallsAnimEndWithoutNotification)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header header{};
        manager.m_Headers = &header;
        manager.m_Animcount = 1;
        header.m_Frames = 11;
        header.m_GroundOffset = -1;
        header.m_OldControl = 0x10;
        auto* link = Make<AnimationLifecycleProbe>("animation_upper_replacement");
        link->m_eStatus = ZGEOM::STATUS_Init;
        auto& active = link->m_Model->m_ActiveAnims;
        active[0].header = active[1].header = &header;
        active[0].mode = 0x8003;
        active[1].mode = 3;
        active[1].sequenceId = 111;
        EXPECT_EQ(link->ActivateAnimSegment(&header, 1, 0.0f, -1.0f, 1.0f), &active[1]);
        ASSERT_EQ(link->Stages, 1);
        EXPECT_EQ(link->Order[0], 3);
        EXPECT_EQ(link->Sequences[0], 111);
        EXPECT_EQ(active[0].mode, 0x8003);
    }

    TEST_F(RH4MovementIntegration, StopAllAnimationsNotifiesBetweenAnimEndAndAlwaysCallbacks)
    {
        Animation::Header header{};
        auto* link = Make<AnimationLifecycleProbe>("animation_stop_all");
        link->m_eStatus = ZGEOM::STATUS_PostInit2;
        link->RequireInactiveAtEnd = false;
        link->MutateNotification = true;
        auto& active = link->m_Model->m_ActiveAnims[0];
        active.header = &header;
        active.mode = 0x8003;
        active.sequenceId = 123;
        active.AddCallBackAlways(9.0f,
            static_cast<Animation::ActiveAnimation::CallBack_t>(&AnimationLifecycleProbe::OnCancelled), 0x5678);
        link->StopAllAnims(false);
        ASSERT_EQ(link->Stages, 3);
        EXPECT_EQ(link->Order[0], 3);
        EXPECT_EQ(link->Order[1], 1);
        EXPECT_EQ(link->Order[2], 2);
        for (int i = 0; i < 3; ++i)
            EXPECT_EQ(link->Sequences[i], 123);
        EXPECT_EQ(active.sequenceId, 123);
        EXPECT_EQ(active.mode, 0);
        EXPECT_EQ(active.m_prtCallBacks, nullptr);
    }

    TEST_F(RH4MovementIntegration, NaturalAnimationCompletionNotificationCannotOverwriteSequence)
    {
        Animation::Header header{};
        header.m_Frames = 11;
        auto* link = Make<AnimationLifecycleProbe>("animation_natural_end");
        link->m_eStatus = ZGEOM::STATUS_PostInit2;
        link->MutateNotification = true;
        auto& active = link->m_Model->m_ActiveAnims[0];
        active.header = &header;
        active.mode = 3;
        active.sequenceId = 456;
        active.frame = active.endFrame = 10.0f;
        active.deltaframe = 25.0f;
        link->UpdateAnimationsAndGroundLink(0.1f);
        ASSERT_EQ(link->Stages, 2);
        EXPECT_EQ(link->Order[0], 1);
        EXPECT_EQ(link->Order[1], 3);
        EXPECT_EQ(link->Sequences[0], 456);
        EXPECT_EQ(link->Sequences[1], 456);
        EXPECT_EQ(active.sequenceId, 456);
        EXPECT_EQ(active.mode, 0);
    }

    TEST_F(RH4MovementIntegration, MetaKeyCallbackPassesEmptyStringForNumericKeysAndKeepsByteOffset)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        struct
        {
            uint32_t Count = 2;
            uint32_t Padding[3]{};
            Animation::ZMetaKey Keys[2]{{1, 7, 0, 0xFFFFFFFFu}, {2, 1024, 0, 1}};
        } metadata;
        char strings[] = {'\0', 'e', 'v', 'e', 'n', 't', '\0'};
        manager.m_pMetaKeyData = reinterpret_cast<char*>(&metadata);
        manager.m_pMetaKeyDataStrings = strings;
        auto* link = Make<AnimationLifecycleProbe>("animation_metakey");
        Animation::Header header{};
        header.m_MetaDataOffset = 0;
        auto& active = link->m_Model->m_ActiveAnims[0];
        active.header = &header;
        EXPECT_TRUE(link->MetaKeyCallBack(&active, 0.0f, 0.0f, 0));
        ASSERT_NE(link->MetaValue, nullptr);
        EXPECT_STREQ(link->MetaValue, "");
        EXPECT_EQ(link->MetaKey, &metadata.Keys[0]);
        EXPECT_EQ(link->MetaAnimation, &active);
        EXPECT_TRUE(link->MetaKeyCallBack(&active, 0.0f, 0.0f, sizeof(Animation::ZMetaKey)));
        EXPECT_STREQ(link->MetaValue, "event");
        EXPECT_EQ(link->MetaKey, &metadata.Keys[1]);
        EXPECT_EQ(link->MetaCalls, 2);
        manager.m_pMetaKeyData = nullptr;
        manager.m_pMetaKeyDataStrings = nullptr;
    }

    TEST_F(RH4MovementIntegration, ActivateAnimSegmentWritesNativeLowWordHistoryAndKeepsHighWord)
    {
        // PC 0x519610, history block 0x5197B4..0x519870.
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header headers[3]{};
        manager.m_Headers = headers;
        manager.m_Animcount = 3;
        auto& header = headers[2];
        header.m_Frames = 51;
        header.m_RealFPS = 25;
        header.m_GroundOffset = -1; // Real GetGround returns identity; no packed-data substitute.
        header.m_BlendFrames = 3.0f;
        actor->m_bMetaKeyCallBacks = false;
        auto& model = *actor->m_Model;
        for (bool upper : {false, true})
            for (bool mirrored : {false, true})
                for (uint32_t upperSeed : {0x5A5A1234u, 0x5A5A9234u})
                {
                    SCOPED_TRACE(testing::Message() << upper << "/" << mirrored << "/" << upperSeed);
                    for (auto& active : model.m_ActiveAnims) active.mode = 0;
                    model.m_LastFullBody.m_Raw = 0xA5A51234u;
                    model.m_LastUpperBody.m_Raw = upperSeed;
                    header.m_OldControl = upper ? 0x10 : 0;
                    auto* result = actor->ZLNKOBJ::ActivateAnimSegment(&header,
                        4 | (mirrored ? 0x8000 : 0), 2.0f, 12.0f, 0.5f);
                    ASSERT_EQ(result, &model.m_ActiveAnims[0]);
                    EXPECT_EQ(result->header, &header);
                    EXPECT_FLOAT_EQ(result->frame, 2.0f);
                    EXPECT_FLOAT_EQ(result->startFrame, 2.0f);
                    EXPECT_FLOAT_EQ(result->endFrame, 12.0f);
                    EXPECT_FLOAT_EQ(result->deltaframe, 12.5f);
                    EXPECT_EQ(result->mode, 1 | (upper ? 0 : 0x8000) | (mirrored ? 0x100 : 0));
                    const uint32_t low = 2u | (mirrored ? 0x8000u : 0u);
                    EXPECT_EQ(model.m_LastFullBody.m_Raw,
                        upper ? 0xA5A51234u : (0xA5A50000u | low));
                    EXPECT_EQ(model.m_LastUpperBody.m_Raw,
                        upper ? (0x5A5A0000u | low) : (upperSeed | 0x7FFFu));
                }
        for (auto& active : model.m_ActiveAnims) active.mode = 0;
    }

    TEST_F(RH4MovementIntegration, ActivateAnimSegmentRejectedRequestsDoNotChangeHistory)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header header{};
        manager.m_Headers = &header;
        manager.m_Animcount = 1;
        header.m_Frames = 11;
        header.m_RealFPS = 25;
        header.m_GroundOffset = -1;
        header.m_OldControl = 0x10;
        actor->m_bMetaKeyCallBacks = false;
        auto& model = *actor->m_Model;
        model.m_LastFullBody.m_Raw = 0x12345678u;
        model.m_LastUpperBody.m_Raw = 0x87654321u;
        EXPECT_EQ(actor->ZLNKOBJ::ActivateAnimSegment(static_cast<Animation::Header*>(nullptr),
            4, 0.0f, -1.0f, 1.0f), nullptr);
        EXPECT_EQ(actor->ZLNKOBJ::ActivateAnimSegment(&header, 4, -1.0f, 10.0f, 1.0f), nullptr);
        EXPECT_EQ(actor->ZLNKOBJ::ActivateAnimSegment(&header, 4, 5.0f, 4.0f, 1.0f), nullptr);
        EXPECT_EQ(actor->ZLNKOBJ::ActivateAnimSegment(&header, 4, 0.0f, 11.0f, 1.0f), nullptr);
        for (auto& active : model.m_ActiveAnims) active.mode = 1;
        EXPECT_EQ(actor->ZLNKOBJ::ActivateAnimSegment(&header, 4, 0.0f, -1.0f, 1.0f), nullptr);
        EXPECT_EQ(model.m_LastFullBody.m_Raw, 0x12345678u);
        EXPECT_EQ(model.m_LastUpperBody.m_Raw, 0x87654321u);
        for (auto& active : model.m_ActiveAnims) active.mode = 0;
    }

    TEST_F(RH4MovementIntegration, BoneFrameBlendWritesNativeLowWordHistoryAndKeepsHighWord)
    {
        EXPECT_EQ(offsetof(Animation::Model, m_LastFullBody), 0xDCu);
        EXPECT_EQ(offsetof(Animation::Model, m_LastUpperBody), 0xE0u);
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header headers[3]{};
        manager.m_Headers = headers;
        manager.m_Animcount = 3;
        auto& header = headers[2];
        header.m_Frames = 51;
        header.m_RealFPS = 25;
        header.m_BlendFrames = 3.0f;
        auto& model = *actor->m_Model;
        for (bool upper : {false, true})
            for (bool mirrored : {false, true})
            {
                for (auto& active : model.m_ActiveAnims) active.mode = 0;
                model.m_LastFullBody.m_Raw = 0xA5A51234u;
                model.m_LastUpperBody.m_Raw = 0x5A5A9234u;
                model.m_Animated = false;
                header.m_OldControl = upper ? 0x10 : 0;
                auto* result = actor->ZLNKOBJ::SetBoneFrameBlend(&header, 1.25f, 0.4f,
                    false, mirrored ? 0x8000u : 0u);
                ASSERT_EQ(result, &model.m_ActiveAnims[0]);
                EXPECT_TRUE(model.m_Animated);
                EXPECT_EQ(result->header, &header);
                EXPECT_FLOAT_EQ(result->frame, 12.5f);
                EXPECT_FLOAT_EQ(result->startFrame, 0.0f);
                EXPECT_FLOAT_EQ(result->endFrame, 50.0f);
                EXPECT_FLOAT_EQ(result->deltaframe, 25.0f);
                EXPECT_FLOAT_EQ(result->blend, 8.0f);
                EXPECT_EQ(result->sequenceId, -1);
                EXPECT_EQ(static_cast<unsigned>(result->mode),
                    2u | (upper ? 0u : 0x8000u) | (mirrored ? 0x100u : 0u));
                const uint32_t low = 2u | (mirrored ? 0x8000u : 0u);
                EXPECT_EQ(model.m_LastFullBody.m_Raw, upper ? 0xA5A51234u : (0xA5A50000u | low));
                EXPECT_EQ(model.m_LastUpperBody.m_Raw, upper ? (0x5A5A0000u | low) : 0x5A5AFFFFu);
            }
        // An unmirrored full-body submission must preserve an unmirrored UB sentinel too.
        model.m_LastUpperBody.m_Raw = 0x87650012u;
        header.m_OldControl = 0;
        actor->ZLNKOBJ::SetBoneFrameBlend(&header, 1.0f, 0.0f, false, 0);
        EXPECT_EQ(model.m_LastUpperBody.m_Raw, 0x87657FFFu);
        EXPECT_FLOAT_EQ(model.m_ActiveAnims[0].frame, 50.0f);
        model.PostAnim(0.0f);
    }

    TEST_F(RH4MovementIntegration, BoneFrameBlendPreservesNativeControlAndFrameConversions)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header header{};
        manager.m_Headers = &header;
        manager.m_Animcount = 1;
        header.m_Frames = 51;
        header.m_RealFPS = 25;
        header.m_BlendFrames = 3.0f;
        struct Case { unsigned control; float blend; unsigned mode; };
        const Case cases[] = {
            {0, 8.0f, 0x8002}, {0x80, 3.0f, 0xA002},
            {0x100, 8.0f, 0x28002}, {0x8000, 8.0f, 0x8102},
            {0x4000, 10.0f, 0x8002}, {0xC180, 10.0f, 0x2A102},
            {0xC182, 0.0f, 0x2A102}, {0x10000, 8.0f, 0x8002},
        };
        for (const auto& test : cases)
        {
            SCOPED_TRACE(test.control);
            auto* result = actor->ZLNKOBJ::SetBoneFrameBlend(&header, 1.0f, 0.4f, false, test.control);
            ASSERT_NE(result, nullptr);
            EXPECT_FLOAT_EQ(result->frame, 50.0f);
            EXPECT_FLOAT_EQ(result->blend, test.blend);
            EXPECT_EQ(static_cast<unsigned>(result->mode), test.mode);
        }
        header.m_RealFPS = 50;
        auto* result = actor->ZLNKOBJ::SetBoneFrameBlend(&header, 0.5f, 0.0f, false, 0);
        ASSERT_NE(result, nullptr);
        EXPECT_FLOAT_EQ(result->frame, 12.5f);
        result = actor->ZLNKOBJ::SetBoneFrameBlend(&header, 80.0f, 0.0f, true, 0);
        EXPECT_FLOAT_EQ(result->frame, 40.0f);
        result = actor->ZLNKOBJ::SetBoneFrameBlend(&header, 120.0f, 0.0f, true, 0);
        EXPECT_FLOAT_EQ(result->frame, 50.0f);
        header.m_RealFPS = 25;
        header.m_BlendFrames = 12.0f;
        result = actor->ZLNKOBJ::SetBoneFrameBlend(&header, 17.0f, 0.0f, true, 0);
        EXPECT_FLOAT_EQ(result->frame, 17.0f);
        EXPECT_FLOAT_EQ(result->blend, 12.0f);
        actor->m_Model->PostAnim(0.0f);
    }

    TEST_F(RH4MovementIntegration, BoneFrameBlendMarksAnimatedOnExhaustionWithoutChangingHistory)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header header{};
        manager.m_Headers = &header;
        manager.m_Animcount = 1;
        header.m_Frames = 2;
        header.m_RealFPS = 25;
        auto& model = *actor->m_Model;
        for (auto& active : model.m_ActiveAnims)
        {
            active.mode = 1;
            active.header = nullptr;
            active.frame = 7.0f;
        }
        model.m_Animated = false;
        model.m_LastFullBody.m_Raw = 0x12345678u;
        model.m_LastUpperBody.m_Raw = 0x87654321u;
        EXPECT_EQ(actor->ZLNKOBJ::SetBoneFrameBlend(&header, 0.5f, 0.0f, false, 0), nullptr);
        EXPECT_TRUE(model.m_Animated);
        EXPECT_EQ(model.m_LastFullBody.m_Raw, 0x12345678u);
        EXPECT_EQ(model.m_LastUpperBody.m_Raw, 0x87654321u);
        for (const auto& active : model.m_ActiveAnims)
        {
            EXPECT_EQ(active.mode, 1);
            EXPECT_EQ(active.header, nullptr);
            EXPECT_FLOAT_EQ(active.frame, 7.0f);
        }
        model.m_ActiveAnims[1].mode = 2;
        model.m_ActiveAnims[1].header = &header;
        model.m_ActiveAnims[2].mode = 0;
        EXPECT_EQ(actor->ZLNKOBJ::SetBoneFrameBlend(&header, 0.5f, 0.0f, false, 0), &model.m_ActiveAnims[1]);
        model.m_ActiveAnims[0].mode = 0;
        EXPECT_EQ(actor->ZLNKOBJ::SetBoneFrameBlend(&header, 0.5f, 0.0f, false, 0), &model.m_ActiveAnims[0]);
        model.m_Animated = false;
        EXPECT_EQ(actor->ZLNKOBJ::SetBoneFrameBlend(nullptr, 0.0f, 0.0f, false, 0), nullptr);
        EXPECT_FALSE(model.m_Animated);
        header.m_Frames = 0;
        EXPECT_EQ(actor->ZLNKOBJ::SetBoneFrameBlend(&header, 0.0f, 0.0f, false, 0), nullptr);
        EXPECT_FALSE(model.m_Animated);
        // Do not leave synthetic active headers for fixture destruction.
        for (auto& active : model.m_ActiveAnims) active.mode = 0;
    }

    TEST_F(RH4MovementIntegration, ActorLocomotionAndHoldReachRealModelSlotsAndHistory)
    {
        MovementAnimationStatics savedStatics;
        MovementSaved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        Animation::Header headers[3]{};
        manager.m_Headers = headers;
        manager.m_Animcount = 3;
        headers[1].m_Frames = headers[2].m_Frames = 25;
        headers[1].m_RealFPS = headers[2].m_RealFPS = 25;
        headers[1].m_BlendFrames = headers[2].m_BlendFrames = 6.0f;
        headers[2].m_OldControl = 0x10;
        Locomotion::ZSet set;
        set.m_iEntries = set.m_iTransitions = 0;
        MovementSaved<Locomotion::ZSet*> savedSet(Locomotion::ZMoveSets::m_pSets[14]);
        MovementSaved<int> savedSize(Locomotion::ZMoveSets::m_iSize);
        Locomotion::ZMoveSets::Set(14, &set);
        auto* probe = Make<ActorAnimationSubmissionProbe>("actor_real_pose_submission");
        probe->SubmitToModel = true;
        probe->m_eActorSpecies = eRat;
        probe->Root.Reset();
        probe->m_ActorState = ZActor::ACTORSTATE_AWAKE;
        probe->m_bCutSequence = probe->m_bForceOnScreen = probe->m_bInMotion = false;
        probe->m_rHeadTarget = 0;
        probe->m_pScriptUBAnimToPlay = nullptr;
        probe->m_Locomotion.m_State = LOCOSTATE_STAND;
        probe->m_Locomotion.m_MoveSetNr = 14;
        probe->m_Locomotion.m_LocomotionSetEntry = -1;
        probe->m_Locomotion.m_CurrentAnim = &headers[1];
        probe->m_Locomotion.m_ActiveAnim = nullptr;
        probe->m_Locomotion.m_BlendFrames = 6.0f;
        probe->m_MoveSetBindings.m_PreferredSpeed = 0.0f;
        probe->m_fMoveSpeedMultiplier = 1.0f;
        probe->m_fCurrentBaseMoveFramePrc = 0.2f;
        probe->m_pkBoid->m_Tracker.Reset();
        probe->m_pkBoid->m_kPosition.Reset();
        probe->m_pkBoid->SetMode(eInActive);
        probe->m_pkBoid->SetSpeed(0.0f);
        probe->BaseGeom()->m_lControl |= 0x1000u;
        probe->Upper = &headers[2];
        probe->MirrorUpper = true;
        auto& model = *probe->m_Model;
        ZVector3 position{}, direction{0, 0, -1};
        for (int tick = 0; tick < 2; ++tick)
        {
            probe->LocoFromMotion(position, direction, position, direction, false, 0.1f);
            probe->ZActor::ClassFrameUpdate();
            EXPECT_EQ(model.m_ActiveAnims[0].header, &headers[1]);
            EXPECT_EQ(model.m_ActiveAnims[0].mode, 0xA002);
            EXPECT_NEAR(model.m_ActiveAnims[0].frame, (0.3f + tick * 0.1f) * 24.0f, 0.00001f);
            EXPECT_FLOAT_EQ(model.m_ActiveAnims[0].deltaframe, 25.0f);
            EXPECT_EQ(model.m_ActiveAnims[1].header, &headers[2]);
            EXPECT_EQ(model.m_ActiveAnims[1].mode, 0x102);
            EXPECT_EQ(model.m_LastFullBody.m_Raw & 0xFFFFu, 1u);
            EXPECT_EQ(model.m_LastUpperBody.m_Raw & 0xFFFFu, 0x8002u);
            model.PrepareAnim();
            EXPECT_EQ(model.m_OrderSize, 2);
            model.PostAnim(0.1f);
            EXPECT_EQ(model.m_ActiveAnims[0].mode & 7, 0);
            EXPECT_EQ(model.m_ActiveAnims[1].mode & 7, 0);
        }
        EXPECT_EQ(probe->Submissions, 4u);
        probe->m_Locomotion.m_CurrentAnim = nullptr;
        probe->Upper = nullptr;
    }

    TEST_F(RH4MovementIntegration, ActorLocomotionSubmitsCyclicPoseAndNativeFrameRate)
    {
        Locomotion::ZSet set;
        set.m_iEntries = 0; // Keep the supplied current animation; isolate submission from lookup.
        set.m_iTransitions = 0;
        MovementSaved<Locomotion::ZSet*> savedSet(Locomotion::ZMoveSets::m_pSets[14]);
        MovementSaved<int> savedSize(Locomotion::ZMoveSets::m_iSize);
        Locomotion::ZMoveSets::Set(14, &set);
        auto* probe = Make<ActorAnimationSubmissionProbe>("actor_locomotion_submission");
        probe->m_eActorSpecies = eRat;
        probe->m_bPositionLock = false;
        probe->Root.Reset();
        Animation::Header header{};
        header.m_Frames = 25;
        probe->m_Locomotion.m_State = LOCOSTATE_STAND;
        probe->m_Locomotion.m_MoveSetNr = 14;
        probe->m_Locomotion.m_LocomotionSetEntry = -1;
        probe->m_Locomotion.m_CurrentAnim = &header;
        probe->m_Locomotion.m_ActiveAnim = nullptr;
        probe->m_Locomotion.m_BlendFrames = 6.0f;
        probe->m_MoveSetBindings.m_PreferredSpeed = 0.0f;
        probe->m_fMoveSpeedMultiplier = 1.0f;
        probe->m_pkBoid->m_Tracker.Reset();
        probe->m_pkBoid->m_kPosition.Reset();
        probe->m_pkBoid->SetMode(eInActive);
        probe->m_pkBoid->SetSpeed(0.0f);
        ZVector3 position{}, direction{0, 0, -1};
        for (bool mirrored : {false, true})
        {
            probe->m_Locomotion.m_CurrentAnimMirrored = mirrored;
            probe->m_fCurrentBaseMoveFramePrc = 0.95f;
            probe->LocoFromMotion(position, direction, position, direction, false, 0.1f);
            EXPECT_EQ(probe->Submitted, &header);
            EXPECT_NEAR(probe->Phase, 0.05f, 0.00001f);
            EXPECT_FLOAT_EQ(probe->Blend, 6.0f * Animation::Header::TIME_SCALE);
            EXPECT_FALSE(probe->Absolute);
            EXPECT_EQ(probe->Control, mirrored ? 0x8080u : 0x80u);
            EXPECT_FLOAT_EQ(probe->Output.deltaframe, 25.0f);
        }
        EXPECT_EQ(probe->Submissions, 2u);
        probe->m_Locomotion.m_CurrentAnim = nullptr;
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetRefreshesVariationMaskAndClearsStaleMaxSpeed)
    {
        Locomotion::ZSet set;
        set.m_iEntries = 1;
        set.m_iTransitions = 0;
        set.m_DefaultState = 0;
        MovementSaved<Locomotion::ZSet*> savedSet(Locomotion::ZMoveSets::m_pSets[14]);
        MovementSaved<int> savedSize(Locomotion::ZMoveSets::m_iSize);
        Locomotion::ZMoveSets::Set(14, &set);
        auto* probe = Make<ActorAnimationSubmissionProbe>("actor_moveset_bindings");
        probe->m_Locomotion.m_MoveSetNr = -1;
        probe->m_iAnimVariationFlags = 0x1234u;
        probe->m_lVariantId = 0x56u; // Not the variation-mask source (PC reads actor+0x80).
        probe->m_MoveSetBindings.m_VariationMask = 0x77;
        probe->m_MoveSetBindings.m_MaxSpeed = 9999.0f;
        probe->SyncMoveSet(14, 0, false);
        EXPECT_EQ(probe->m_MoveSetBindings.m_VariationMask, 0x34);
        EXPECT_FLOAT_EQ(probe->m_MoveSetBindings.m_MaxSpeed, 0.0f);
        EXPECT_FLOAT_EQ(probe->m_MoveSetBindings.m_LongestStoppingDistance, 30.0f);
        EXPECT_FLOAT_EQ(probe->m_MoveSetBindings.m_Speed[0], -1.0f);
        EXPECT_FLOAT_EQ(probe->m_MoveSetBindings.m_MoveSpeed, 170.0f);
        probe->m_Locomotion.m_MoveSetNr = -1;
        probe->m_MoveSetBindings.m_VariationMask = 0x66;
        probe->m_MoveSetBindings.m_VariationSeed = 0.25f;
        probe->SyncMoveSet(14, 0, true);
        EXPECT_EQ(probe->m_MoveSetBindings.m_VariationMask, 0x66);
        EXPECT_FLOAT_EQ(probe->m_MoveSetBindings.m_VariationSeed, 0.25f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetSameSetZeroControlOnlyRefreshesPreferredSpeedAndCachedStop)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        g_ActorMoveSetRebuildControl = 0;
        clips.Set.m_iTransitions = 3;
        for (int i = 0; i < 3; ++i)
        {
            clips.Set.m_Transitions[i].m_Transition[0] = 1;
            clips.Set.m_Transitions[i].m_Transition[1] = 0;
            actor->m_MoveSetBindings.m_BlendOutToPhase[i] = 0.0f;
            actor->m_MoveSetBindings.m_TransitionRotation[i] = 0.0f;
        }
        actor->m_MoveSetBindings.m_BlendOutToPhase[0] = 0.3f;
        clips.Set.m_Transitions[1].m_UseGroundAnimFully = true;
        actor->m_MoveSetBindings.m_Distance[0] = 5.0f;
        actor->m_MoveSetBindings.m_Distance[1] = 1.0f;
        actor->m_MoveSetBindings.m_Distance[2] = 35.0f;
        actor->m_MoveSetBindings.m_Speed[1] = 100.0f;
        actor->m_MoveSetBindings.m_MoveSpeed = 7.0f;
        actor->m_MoveSetBindings.m_PreferredSpeed = 8.0f;
        actor->m_MoveSetBindings.m_MaxSpeed = 999.0f;
        actor->m_MoveSetBindings.m_LongestStoppingDistance = 888.0f;
        const ZSetBindings before = actor->m_MoveSetBindings;
        actor->m_Locomotion.m_MoveSetNr = 14;
        actor->m_Locomotion.m_State = LOCOSTATE_ACTIVEANIM;
        actor->m_Locomotion.m_CurrentAnim = &clips.Headers[1];
        actor->m_Locomotion.m_LocomotionSetEntry = 7;
        actor->m_Locomotion.m_LocomotionSetTransition = 2;
        actor->m_fCurrentBaseMoveFramePrc = 0.42f;
        actor->m_fMoveSpeedMultiplier = 2.0f;
        actor->m_pkBoid->SetMaxSpeed(44.0f);
        actor->m_pkBoid->SetSpeed(13.0f);
        for (bool force : {false, true})
        {
            actor->m_Locomotion.m_ShortestMoveStopDist = 777.0f;
            actor->SyncMoveSet(14, 1, force);
            auto expected = before;
            EXPECT_NEAR(actor->m_MoveSetBindings.m_MoveSpeed, 100.0f, 0.0001f);
            EXPECT_NEAR(actor->m_MoveSetBindings.m_PreferredSpeed, 100.0f, 0.0001f);
            expected.m_MoveSpeed = actor->m_MoveSetBindings.m_MoveSpeed;
            expected.m_PreferredSpeed = actor->m_MoveSetBindings.m_PreferredSpeed;
            EXPECT_EQ(std::memcmp(&expected, &actor->m_MoveSetBindings, sizeof(expected)), 0);
            EXPECT_FLOAT_EQ(actor->m_Locomotion.m_ShortestMoveStopDist, 35.0f); // Best-fit, not minimum distance.
            EXPECT_EQ(actor->m_Locomotion.m_State, LOCOSTATE_ACTIVEANIM);
            EXPECT_EQ(actor->m_Locomotion.m_CurrentAnim, &clips.Headers[1]);
            EXPECT_EQ(actor->m_Locomotion.m_LocomotionSetEntry, 7);
            EXPECT_EQ(actor->m_Locomotion.m_LocomotionSetTransition, 2);
            EXPECT_FLOAT_EQ(actor->m_fCurrentBaseMoveFramePrc, 0.42f);
            EXPECT_FLOAT_EQ(actor->m_pkBoid->GetMaxSpeed(), 44.0f);
            EXPECT_FLOAT_EQ(actor->m_pkBoid->GetSpeed(), 13.0f);
        }
        clips.Set.m_iTransitions = 0;
        actor->SyncMoveSet(14, 1, true);
        EXPECT_FLOAT_EQ(actor->m_Locomotion.m_ShortestMoveStopDist, 0.0f);
        actor->m_Locomotion.m_CurrentAnim = nullptr;
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetSameSetNonzeroControlRebuildsRegardlessOfForce)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Set.m_Entries[0].m_AnimHandle.iIndex = 1;
        clips.Headers[1].m_CycleDist[0] = 880.0f; // Entry max speed 2000, preferred entry stays 100.
        for (int32_t control : {-1, 1})
        {
            g_ActorMoveSetRebuildControl = control;
            for (bool force : {false, true})
            {
                actor->m_Locomotion.m_MoveSetNr = 14;
                actor->m_Locomotion.m_CurrentAnim = &clips.Headers[0];
                actor->m_MoveSetBindings.m_Speed[1] = 100.0f;
                actor->m_MoveSetBindings.m_MaxSpeed = 9999.0f;
                actor->m_fCurrentBaseMoveFramePrc = 0.42f;
                actor->m_fMoveSpeedMultiplier = 1.5f;
                actor->m_pkBoid->SetMaxSpeed(44.0f);
                actor->m_pkBoid->SetSpeed(13.0f);
                actor->SyncMoveSet(14, 1, force);
                EXPECT_EQ(actor->m_Locomotion.m_CurrentAnim, nullptr);
                EXPECT_FLOAT_EQ(actor->m_fCurrentBaseMoveFramePrc, 0.0f);
                EXPECT_NEAR(actor->m_pkBoid->GetMaxSpeed(), 150.0f, 0.0001f);
                EXPECT_FLOAT_EQ(actor->m_pkBoid->GetSpeed(), 13.0f);
                EXPECT_NEAR(actor->m_MoveSetBindings.m_MaxSpeed, 2000.0f, 0.001f);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_VariationSeed, 0.25f);
                EXPECT_EQ(actor->m_MoveSetBindings.m_VariationMask, 0);
            }
        }
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetPreferredStateHandlesInvalidNegativeZeroAndUnorderedCache)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        g_ActorMoveSetRebuildControl = 0;
        clips.Set.m_iTransitions = 0;
        clips.Set.m_Entries[0].m_AnimHandle.iIndex = 1;
        clips.Headers[1].m_CycleDist[0] = 22.0f; // Requested entry 50, default entry 100.
        struct Case { int8_t Requested; float CachedSpeed; int8_t Expected; };
        const Case cases[] = {
            {-1, 50.0f, 1}, {2, 50.0f, 1}, {127, 50.0f, 1},
            {0, -1.0f, 1}, {0, 0.0f, 1}, {0, -0.0f, 1}, {0, 50.0f, 0},
            {0, std::numeric_limits<float>::quiet_NaN(), 0},
            {0, std::numeric_limits<float>::infinity(), 0}
        };
        for (const auto& sample : cases)
        {
            for (float defaultSpeed : {-1.0f, 0.0f, 100.0f})
            {
                actor->m_Locomotion.m_MoveSetNr = 14;
                actor->m_MoveSetBindings.m_Speed[0] = sample.CachedSpeed;
                actor->m_MoveSetBindings.m_Speed[1] = defaultSpeed;
                actor->SyncMoveSet(14, sample.Requested, true);
                EXPECT_EQ(actor->m_Locomotion.m_PreferredState, sample.Expected);
                EXPECT_NEAR(actor->m_MoveSetBindings.m_MoveSpeed, sample.Expected == 0 ? 50.0f : 100.0f, 0.0001f);
                EXPECT_NEAR(actor->m_MoveSetBindings.m_PreferredSpeed, sample.Expected == 0 ? 50.0f : 100.0f, 0.0001f);
            }
        }
        clips.Variations.List[1] = -1;
        actor->m_MoveSetBindings.m_Speed[1] = 0.0f;
        actor->SyncMoveSet(14, -1, true);
        EXPECT_EQ(actor->m_Locomotion.m_PreferredState, 1);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_MoveSpeed, 170.0f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetChangedSetIgnoresOldSpeedCacheAndZeroRebuildControl)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        g_ActorMoveSetRebuildControl = 0;
        clips.Set.m_iTransitions = 0;
        clips.Set.m_Entries[0].m_AnimHandle.iIndex = 1;
        clips.Headers[1].m_CycleDist[0] = 22.0f;
        for (float cachedSpeed : {-1.0f, 0.0f})
        {
            for (bool force : {false, true})
            {
                actor->m_Locomotion.m_MoveSetNr = -1;
                actor->m_MoveSetBindings.m_Speed[0] = cachedSpeed;
                actor->m_fMoveSpeedMultiplier = 2.0f;
                actor->m_pkBoid->SetMaxSpeed(44.0f);
                actor->SyncMoveSet(14, 0, force);
                EXPECT_EQ(actor->m_Locomotion.m_PreferredState, 0);
                EXPECT_NEAR(actor->m_MoveSetBindings.m_MoveSpeed, 50.0f, 0.0001f);
                EXPECT_NEAR(actor->m_MoveSetBindings.m_Speed[0], 50.0f, 0.0001f);
                EXPECT_NEAR(actor->m_pkBoid->GetMaxSpeed(), 100.0f, 0.0001f);
            }
        }
        actor->m_Locomotion.m_MoveSetNr = -1;
        actor->SyncMoveSet(14, -1, true);
        EXPECT_EQ(actor->m_Locomotion.m_PreferredState, 1);
        EXPECT_NEAR(actor->m_pkBoid->GetMaxSpeed(), 200.0f, 0.0001f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetDesiredSpeedUsesPreferredFloorFallbackAndUnclampedMultiplier)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Set.m_iTransitions = 0;
        actor->m_pkBoid->SetSpeed(7.0f);
        for (float multiplier : {0.0f, -2.0f, 2.5f})
        {
            actor->m_fMoveSpeedMultiplier = multiplier;
            for (int mode = 0; mode < 4; ++mode)
            {
                clips.Headers[0].m_Frames = mode == 1 ? 0 : 20;
                clips.Headers[0].m_CycleDist[0] = 0.0f;
                clips.Headers[0].m_CycleDist[1] = 999999.0f; // Height does not set horizontal walk speed.
                clips.Headers[0].m_CycleDist[2] = mode == 2 ? 0.0f : 80.0f;
                clips.Variations.List[1] = mode == 3 ? -1 : 12;
                clips.Bind();
                const float expected = mode == 0 ? 100.0f : mode == 3 ? 170.0f : 5.0f;
                EXPECT_NEAR(actor->m_MoveSetBindings.m_MoveSpeed, expected, 0.0001f);
                EXPECT_NEAR(actor->m_MoveSetBindings.m_PreferredSpeed, expected, 0.0001f);
                EXPECT_NEAR(actor->m_pkBoid->GetMaxSpeed(), expected * multiplier, 0.0001f);
                EXPECT_FLOAT_EQ(actor->m_pkBoid->GetSpeed(), 7.0f);
            }
        }
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetSamplesTrimmedMirroredGroundAndLongRotation)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        for (bool mirrored : {false, true})
        {
            clips.Subs[0].m_Mirrored = mirrored;
            clips.Bind();
            const float turn = (mirrored ? -1.0f : 1.0f) * 240.0f * 3.1415927f / 180.0f;
            const auto& bindings = actor->m_MoveSetBindings;
            EXPECT_NEAR(bindings.m_Distance[0], std::sqrt(3744.0f), 0.0001f);
            EXPECT_NEAR(bindings.m_TransitionRotation[0], turn, 0.0001f);
            EXPECT_NEAR(bindings.m_TransitionEndDirection[0].x, std::sin(turn), 0.0001f);
            EXPECT_NEAR(bindings.m_TransitionEndDirection[0].y, std::cos(turn), 0.0001f);
        }
        // A short segment clamps the +2 frame probe to its end, including zero rotation.
        clips.Subs[0].m_Mirrored = false;
        clips.Subs[0].m_EndFramePct = 0.3f;
        clips.Bind();
        EXPECT_NEAR(actor->m_MoveSetBindings.m_TransitionRotation[0], 40.0f * 3.1415927f / 180.0f, 0.0001f);
        clips.Subs[0].m_EndFramePct = clips.Subs[0].m_StartFramePct;
        clips.Bind();
        EXPECT_NEAR(actor->m_MoveSetBindings.m_TransitionRotation[0], 0.0f, 0.001f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_Distance[0], 0.0f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetAggregatesOnlyStoppingDistancesAndKeepsShortest)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Set.m_iTransitions = 3;
        clips.Set.m_Transitions[0].m_Transition[0] = clips.Set.m_Transitions[1].m_Transition[0] = 1;
        clips.Set.m_Transitions[0].m_Transition[1] = clips.Set.m_Transitions[1].m_Transition[1] = 0;
        clips.Subs[1].m_StartFramePct = 0.5f;
        clips.Subs[2].m_StartFramePct = 0.0f;
        clips.Subs[2].m_EndFramePct = 1.0f;
        clips.Bind();
        EXPECT_NEAR(actor->m_MoveSetBindings.m_LongestStoppingDistance, std::sqrt(3744.0f), 0.0001f);
        EXPECT_NEAR(actor->m_Locomotion.m_ShortestMoveStopDist, std::sqrt(936.0f), 0.0001f);
        EXPECT_NEAR(actor->m_MoveSetBindings.m_Distance[2], std::sqrt(10400.0f), 0.0001f);
        clips.Set.m_iTransitions = 1;
        clips.Subs[0].m_EndFramePct = 0.3f;
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_LongestStoppingDistance, 30.0f);
        EXPECT_NEAR(actor->m_Locomotion.m_ShortestMoveStopDist, std::sqrt(104.0f), 0.0001f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetBindsFirstContactAndQuickStartMetadataWithMirroring)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Meta.Count = 5;
        for (bool mirrored : {false, true})
        {
            for (uint32_t contact : {2000u, 2001u})
            {
                clips.Subs[0].m_Mirrored = mirrored;
                clips.Meta.Keys[0] = {0, 2001, 0, 0};
                clips.Meta.Keys[1] = {7, contact, 0, 0};
                clips.Meta.Keys[2] = {9, contact == 2000 ? 2001u : 2000u, 0, 0};
                clips.Meta.Keys[3] = {3, 2002, 0, 0};
                clips.Meta.Keys[4] = {5, 2002, 0, 0};
                clips.Bind();
                const bool zero = (!mirrored && contact == 2001) || (mirrored && contact == 2000);
                EXPECT_NEAR(actor->m_MoveSetBindings.m_BlendOutToPhase[0], zero ? 0.7f : 0.2f, 0.00001f);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.1f);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_QuickStartFramePct[0], 0.3f);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendInFromPhase[0], 0.17f);
            }
        }
        // Blend frames are capped at the contact frame before either phase division.
        clips.Meta.Keys[1].lFrame = 2;
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.0f);
        EXPECT_NEAR(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.4f, 0.00001f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_PhaseShift[1], 0.0f); // Entry has no contact keys.
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetContactWithoutFrameZeroKeepsNativePhasePrecedence)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Subs[0].m_Mirrored = true;
        clips.Meta.Count = 1;
        for (uint32_t contact : {2000u, 2001u})
        {
            clips.Meta.Keys[0] = {7, contact, 0, 0};
            clips.Bind();
            // No initial contact: firstMirrored stays false. Both mirrored end-key
            // cases select zeroPhase (2000 also matches halfPhase, but zero wins).
            EXPECT_NEAR(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.7f, 0.00001f);
            EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.1f);
        }
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetEntryPhaseUsesFirst2001AndEntryFrameCount)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Headers[0].m_MetaDataOffset = clips.Headers[1].m_MetaDataOffset;
        clips.Meta.Count = 3;
        clips.Meta.Keys[0] = {3, 2000, 0, 0};
        clips.Meta.Keys[1] = {5, 2001, 0, 0};
        clips.Meta.Keys[2] = {8, 2001, 0, 0};
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_PhaseShift[0], 5.0f / 19.0f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_PhaseShift[1], 5.0f / 19.0f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetStoppingContactOnlyChangesBlendInPhase)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Set.m_Transitions[0].m_Transition[0] = 1;
        clips.Set.m_Transitions[0].m_Transition[1] = 0;
        clips.Meta.Count = 1;
        for (bool mirrored : {false, true})
        {
            for (uint32_t contact : {2000u, 2001u})
            {
                clips.Subs[0].m_Mirrored = mirrored;
                clips.Meta.Keys[0] = {0, contact, 0, 0};
                clips.Bind();
                const bool half = (!mirrored && contact == 2000) || (mirrored && contact == 2001);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendInFromPhase[0], half ? 0.5f : 0.0f);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.23f);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.8f);
                EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_QuickStartFramePct[0], 0.31f);
            }
        }
        clips.Meta.Count = 0;
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendInFromPhase[0], 0.17f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetMovingContactUsesHalfBlendAndNoStartFallback)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Set.m_Transitions[0].m_Transition[0] = 1;
        clips.Meta.Count = 3;
        clips.Meta.Keys[0] = {0, 2001, 0, 0};
        clips.Meta.Keys[1] = {7, 2001, 0, 0};
        clips.Meta.Keys[2] = {3, 2002, 0, 0};
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendInFromPhase[0], 0.0f);
        EXPECT_NEAR(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.85f, 0.00001f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.4f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_QuickStartFramePct[0], 0.31f);
        clips.Meta.Count = 0;
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.23f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.8f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetStartFallbackUsesLastClipFrameAndNativeMirrorCondition)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Bind();
        EXPECT_NEAR(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.7f, 0.00001f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.4f); // (10 - 6) / 10, not (8 - 6) / 10.
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_QuickStartFramePct[0], 0.31f);
        // PC fallback is unmirrored, but phase selection still reads the first contact's mirror.
        clips.Subs[0].m_Mirrored = true;
        clips.Meta.Count = 1;
        clips.Meta.Keys[0] = {0, 2001, 0, 0};
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.23f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.8f);
        clips.Set.m_Entries[1].m_AnimHandle.iIndex = -1;
        clips.Meta.Count = 2;
        clips.Meta.Keys[1] = {3, 2002, 0, 0};
        clips.Bind();
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_BlendOutToPhase[0], 0.23f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_EndFramePct[0], 0.8f);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_QuickStartFramePct[0], 0.3f);
    }

    TEST_F(RH4MovementIntegration, ActorMoveSetMissingTransitionVariationClearsOnlyDistance)
    {
        ActorMoveSetClips clips(EngineData(), *actor);
        clips.Subs[0].m_AnimHandle.iIndex = -1;
        auto& bindings = actor->m_MoveSetBindings;
        bindings.m_Distance[0] = 999.0f;
        bindings.m_TransitionRotation[0] = 1.2f;
        bindings.m_TransitionEndDirection[0] = {0.4f, 0.6f};
        bindings.m_BlendInFromPhase[0] = 0.1f;
        bindings.m_BlendOutToPhase[0] = 0.2f;
        bindings.m_QuickStartFramePct[0] = 0.3f;
        bindings.m_EndFramePct[0] = 0.4f;
        clips.Bind();
        EXPECT_FLOAT_EQ(bindings.m_Distance[0], 0.0f);
        EXPECT_FLOAT_EQ(bindings.m_TransitionRotation[0], 1.2f);
        EXPECT_FLOAT_EQ(bindings.m_TransitionEndDirection[0].x, 0.4f);
        EXPECT_FLOAT_EQ(bindings.m_TransitionEndDirection[0].y, 0.6f);
        EXPECT_FLOAT_EQ(bindings.m_BlendInFromPhase[0], 0.1f);
        EXPECT_FLOAT_EQ(bindings.m_BlendOutToPhase[0], 0.2f);
        EXPECT_FLOAT_EQ(bindings.m_QuickStartFramePct[0], 0.3f);
        EXPECT_FLOAT_EQ(bindings.m_EndFramePct[0], 0.4f);
        EXPECT_FLOAT_EQ(bindings.m_LongestStoppingDistance, 30.0f);
        EXPECT_FLOAT_EQ(actor->m_Locomotion.m_ShortestMoveStopDist, 0.0f);
    }

    TEST_F(RH4MovementIntegration, ActorActiveAnimationOwnsPhaseAndIsNotResubmittedAsCyclic)
    {
        Locomotion::ZSet set;
        set.m_iEntries = 0;
        set.m_iTransitions = 0;
        MovementSaved<Locomotion::ZSet*> savedSet(Locomotion::ZMoveSets::m_pSets[14]);
        MovementSaved<int> savedSize(Locomotion::ZMoveSets::m_iSize);
        Locomotion::ZMoveSets::Set(14, &set);
        auto* probe = Make<ActorAnimationSubmissionProbe>("actor_active_phase");
        probe->m_eActorSpecies = eRat;
        probe->Root.Reset();
        Animation::Header header{};
        header.m_Frames = 26;
        Animation::ActiveAnimation active;
        active.header = &header;
        active.frame = 12.5f;
        active.mode = 1;
        probe->m_Locomotion.m_State = LOCOSTATE_STAND;
        probe->m_Locomotion.m_MoveSetNr = 14;
        probe->m_Locomotion.m_CurrentAnim = &header;
        probe->m_Locomotion.m_ActiveAnim = &active;
        probe->m_Locomotion.m_BlendFrames = 7.0f;
        probe->m_MoveSetBindings.m_PreferredSpeed = 0.0f;
        probe->m_fCurrentBaseMoveFramePrc = 0.1f;
        probe->m_pkBoid->m_Tracker.Reset();
        probe->m_pkBoid->m_kPosition.Reset();
        probe->m_pkBoid->SetMode(eInActive);
        probe->m_pkBoid->SetSpeed(0.0f);
        ZVector3 position{}, direction{0, 0, -1};
        probe->LocoFromMotion(position, direction, position, direction, false, 0.1f);
        EXPECT_FLOAT_EQ(probe->m_fCurrentBaseMoveFramePrc, 0.5f);
        EXPECT_FLOAT_EQ(active.frame, 12.5f);
        EXPECT_FLOAT_EQ(active.blend, 7.0f);
        EXPECT_EQ(probe->Submissions, 0u);
        active.mode = 0;
        probe->LocoFromMotion(position, direction, position, direction, false, 0.1f);
        EXPECT_FLOAT_EQ(probe->m_fCurrentBaseMoveFramePrc, 1.0f);
        EXPECT_EQ(probe->Submissions, 0u);
        probe->m_Locomotion.m_CurrentAnim = nullptr;
        probe->m_Locomotion.m_ActiveAnim = nullptr;
    }

    TEST_F(RH4MovementIntegration, ActorHoldOverlayForwardsNativeControlAndMirroring)
    {
        auto* probe = Make<ActorAnimationSubmissionProbe>("actor_upper_submission");
        Animation::Header header{};
        probe->Upper = &header;
        probe->m_ActorState = ZActor::ACTORSTATE_AWAKE;
        probe->m_bCutSequence = false;
        probe->m_bForceOnScreen = false;
        probe->m_bInMotion = false;
        probe->m_rHeadTarget = 0;
        probe->m_pScriptUBAnimToPlay = nullptr;
        probe->m_fCurrentBaseMoveFramePrc = 1.25f;
        probe->BaseGeom()->m_lControl |= 0x1000u;
        for (bool mirrored : {false, true})
        {
            probe->MirrorUpper = mirrored;
            probe->ZActor::ClassFrameUpdate();
            EXPECT_EQ(probe->Submitted, &header);
            EXPECT_FLOAT_EQ(probe->Phase, 0.25f);
            EXPECT_FLOAT_EQ(probe->Blend, 1.0f);
            EXPECT_FALSE(probe->Absolute);
            EXPECT_EQ(probe->Control, mirrored ? 0x18000u : 0x10000u);
        }
        EXPECT_EQ(probe->Submissions, 2u);
        probe->Upper = nullptr;
    }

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
