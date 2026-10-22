#include <BloodMoney/Game/ZHM3MovementPrimaryMove.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    using namespace Glacier;

    RE_VERIFY_OFFSET(Animation::Model, m_Targets, 0xE4);
    RE_VERIFY_OFFSET(Animation::Model, m_Banking, 0x258);
    RE_VERIFY_OFFSET(Animation::Header, m_SoundIndex, 0x38);
    RE_VERIFY_OFFSET(ZHitman3, m_bHMIsOnTopOfElevator, 0x137C);
    RE_VERIFY_OFFSET(ZHitman3, m_vTurnMultiplier, 0x794);

    STATIC_CLASS_VAR_IMPL(ZHM3MovementPrimaryMove, bool, m_bDisableStartTransitions, 0x802790, true);
    STATIC_CLASS_VAR_IMPL(ZHM3MovementPrimaryMove, float, m_fBankingMultiplier, 0x802794, 7.0f);
    STATIC_CLASS_VAR_IMPL(ZHM3MovementPrimaryMove, float, m_fBankingBlendSpeed, 0x802798, 4.0f);

    namespace PrimaryProperties
    {
        using namespace Glacier::RTP;
        // PC descriptors use ZSerializableBase-relative offsets (owner +4).
        // These callbacks deliberately select typed members, never native offsets.
#define PRIMARY_PROPERTY(Name, Prev, Type, Member, Table) \
        static ZDataProperty<Type> Name{{Prev, nullptr, 2}, &VirtualTables::Table, \
            CLASS_PROPERTY(ZHM3MovementPrimaryMove, Member)}
        PRIMARY_PROPERTY(StartTime, nullptr, TIMETYPE, m_ttLastMovementStart, Data_TIMETYPE);
        PRIMARY_PROPERTY(StateTime, StartTime, TIMETYPE, m_ttStateE6C, Data_TIMETYPE);
        PRIMARY_PROPERTY(ShootEnd, StateTime, TIMETYPE, m_ttShootPoseEnd, Data_TIMETYPE);
        PRIMARY_PROPERTY(StationaryTime, ShootEnd, TIMETYPE, m_ttLastStationary, Data_TIMETYPE);
        PRIMARY_PROPERTY(StateTimeE60, StationaryTime, TIMETYPE, m_ttStateE60, Data_TIMETYPE);
        PRIMARY_PROPERTY(StandingTime, StateTimeE60, TIMETYPE, m_ttLastStanding, Data_TIMETYPE);
        PRIMARY_PROPERTY(ResetPhase, StandingTime, bool, m_bResetAnimPrc, Data_bool);
        PRIMARY_PROPERTY(Mirrored, ResetPhase, bool, m_bTransitionMirrored, Data_bool);
        PRIMARY_PROPERTY(Blocked, Mirrored, bool, m_bMovementBlocked, Data_bool);
        PRIMARY_PROPERTY(ShootPose, Blocked, bool, m_bShootPose, Data_bool);
        void ExchangeTurn(ZDataProperty<ZVector3>* property, ISerializerStream& stream, ZSerializableBase& object)
        {
            stream.ExchangeArray(property->m_Node.m_Name,
                            static_cast<ZHM3MovementPrimaryMove&>(object).m_vTransitionTurn.Get(), 3);
        }
        static tVirtualTable<ZDataProperty<ZVector3>> TurnTable{ExchangeTurn, ExchangeTurn};
        static ZDataProperty<ZVector3> Turn{{ShootPose, nullptr, 2}, &TurnTable, nullptr};
        PRIMARY_PROPERTY(Speed, Turn, float, m_fMovementSpeedPrc, Data_float);
        void ExchangeMovement(ZDataProperty<ZVector3>* property, ISerializerStream& stream, ZSerializableBase& object)
        {
            stream.ExchangeArray(property->m_Node.m_Name,
                            static_cast<ZHM3MovementPrimaryMove&>(object).m_vMovement.Get(), 3);
        }
        static tVirtualTable<ZDataProperty<ZVector3>> MovementTable{ExchangeMovement, ExchangeMovement};
        static ZDataProperty<ZVector3> Movement{{Speed, nullptr, 2}, &MovementTable, nullptr};
        PRIMARY_PROPERTY(ExtendedStatus, Movement, uint, m_lMovementStatusExtended, Data_uint);
        PRIMARY_PROPERTY(Status, ExtendedStatus, uint, m_lMovementStatus, Data_uint);
        static const char* const ModeNames[] = {
            "eNormal", "eStandToCrouchTransition", "eCrouchToStandTransition", "eRunStopForward",
            "eRunStartForward", "eRunStartBackward", "eRunStartLeft", "eRunStartRight",
            "eSneakStartForward", "eSneakStartBackward", "eAlignForward", "eAlignLeft",
            "eAlignRight", "eAlignBack", "eDragStartForward"};
        struct ModeEntries
        {
            ZEnumEntry entries[15];
            ModeEntries()
            {
                for (int i = 0; i != 15; ++i)
                    entries[i] = {i ? &entries[i - 1] : nullptr, i, ModeNames[i]};
            }
        };
        static ModeEntries Modes;
        static ZEnumInfo ModeInfo{&Modes.entries[14], "EMovementMode", 4};
        static ZEnumProperty Mode{{Status, nullptr, 2}, &VirtualTables::Enum,
            CLASS_PROPERTY(ZHM3MovementPrimaryMove, m_eMode), &ModeInfo};
        PRIMARY_PROPERTY(Banking, Mode, float, m_fBanking, Data_float);
        PRIMARY_PROPERTY(TurnFrames, Banking, float, m_fTurnFrames, Data_float);
        PRIMARY_PROPERTY(StateE24, TurnFrames, float, m_fStateE24, Data_float);
        PRIMARY_PROPERTY(ActiveAnim, StateE24, int, m_lActiveAnim, Data_int);
        PRIMARY_PROPERTY(StateC64, ActiveAnim, uint, m_lStateC64, Data_uint);
#undef PRIMARY_PROPERTY
    }
    STATIC_CLASS_VAR_IMPL(ZHM3MovementPrimaryMove, RTP::ZPropertyInfo, Info, 0x80ACF4,
        (RTP::ZPropertyInfo{PrimaryProperties::StateC64, &ZHM3MovementBaseMove::Info, nullptr}));

    namespace
    {
        constexpr float Epsilon = 0.0001220703125f;
        bool HasCrouchStatus(const ZHitman3& hitman)
        {
            // PC 0x5ED070 with include-forced=true, not IsCrouching's masks.
            return (hitman.m_CurrentStatusExtended & 0x180800u) != 0;
        }

        bool SneakPosture(const ZHitman3& hitman, bool includeForced)
        {
            // PC 0x5ED020 is nonvirtual and distinct from slot 246 (0x5F6E10).
            if (includeForced && (hitman.m_CurrentStatusExtended & 0x80000u) != 0) return false;
            return (hitman.m_CurrentStatus & 0x400u) != 0
                || (includeForced && (hitman.m_CurrentStatusExtended & 0x100000u) != 0);
        }

        void RotateMatrix(float* matrix, const float* turn)
        {
            // PC mrot, 0x4371C0.
            vrot(matrix + 6, turn);
            vrot(matrix + 3, turn);
            vrot(matrix, turn);
        }

        bool MovementJustStarted(const ZHitman3& hitman)
        {
            // PC 0x5EC0D0 scans indices 14..1, excluding the oldest word.
            if (!g_pSysInterface->m_bUseGameController)
                return !hitman.m_MovementLast.m_bIsInMotion && (hitman.m_CurrentStatus & 0x1E07Fu) != 0;
            int moving = 0;
            for (int i = 14; i >= 1; --i)
            {
                if ((hitman.m_CurrentStatusBuffer[i] & 0x7Fu) != 0
                    || (hitman.m_CurrentStatusExtendedBuffer[i] & 0x3C00Cu) != 0)
                    moving = i;
                else if (moving > 0)
                    return true;
            }
            return false;
        }

        bool IsActionBlockingStart(ZHitman3& hitman)
        {
            // PC 0x5ED720 (called twice by WantControl, including its virtual lookup).
            switch (hitman.CurrentLnkActionId())
            {
            case 0x10000006: case 0x10000010: case 0x10000011: case 0x10000015:
            case 0x10000016: case 0x10000017: case 0x10000040: case 0x10000045:
                return true;
            default:
                return false;
            }
        }

        bool CheckStopObstruction(ZHitman3& hitman, bool side, bool left)
        {
            // PC 0x5EE260(false), 0x5EE420(left,true).
            COLI collision;
            for (int height = 20; height <= 80; height += 30)
            {
                collision.lp = side ? ZVector3(left ? -17.675001f : 17.675001f,
                    static_cast<float>(height), -17.675001f)
                    : ZVector3(0.0f, static_cast<float>(height), -25.0f);
                collision.ln = side ? ZVector3(left ? -141.0f * 0.70700002f : 141.0f * 0.70700002f,
                    0.0f, -141.0f * 0.70700002f) : ZVector3(0.0f, 0.0f, -100.0f);
                hitman.GetRootPoint(collision.lp);
                hitman.GetRootVect(collision.ln);
                if (g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                    &collision, GT_StdObjs, 33, -1, true, false))
                    return true;
            }
            return false;
        }

        void ResolveAnim(ZHM3MovementPrimaryMove& movement, ZAnimVariationDefs& anim, const char* name)
        {
            // PC 0x526A60.
            anim.m_hAnim = movement.FindAnimHandle(name);
            anim.m_pHeader = anim.m_hAnim.IsValid() ? movement.GetAnimHeaderFromVariation(anim.m_hAnim) : nullptr;
            anim.SetAnimProperties();
        }

        float AdvanceAmbient(ZAnimVariationDefs& anim, ZHM3MovementPrimaryMove& movement,
            Animation::Header** header, float phase)
        {
            // PC 0x5265B0 followed by 0x525070. Resolve a new variation only on wrap.
            const auto nextPhase = [&]() -> double
            {
                return anim.m_pHeader ? ::fmod(g_pSysInterface->DeltaFrameTime * 25.0
                    / (anim.m_pHeader->m_Frames - 1) + phase, 1.0) : 0.0;
            };
            if (anim.m_hAnim.iIndex >= 0 && (!anim.m_pHeader || !(phase < nextPhase())))
            {
                anim.m_pHeader = movement.GetAnimHeaderFromVariation(anim.m_hAnim);
                anim.SetAnimProperties();
            }
            *header = anim.m_pHeader;
            return static_cast<float>(nextPhase());
        }

        void Pull(float& value, float target, float step)
        {
            if (value < target)
                value = value + step < target ? value + step : target;
            else if (value > target)
                value = value - step > target ? value - step : target;
        }
    }

    // PC 0x61D320. Animation records retain their native uninitialized flag dword.
    ZHM3MovementPrimaryMove::ZHM3MovementPrimaryMove(ZPlayer* player, uint32_t type)
        : ZHM3MovementBaseMove(player, type), m_ePosture(eStanding), m_bPostureBlocked(false)
        , m_CrouchDirectionalAnims{}, m_PostureAnims{}
        , m_ttLastStanding(0), m_ttStateE60(0), m_ttLastStationary(0)
        , m_ttShootPoseEnd(0), m_ttStateE6C(0), m_ttLastMovementStart(0)
    {
        ZAnimVariationDefs* animations[] = {
            &m_SneakTurnLeft, &m_SneakTurnRight, &m_SneakForwardLeft, &m_SneakForwardRight,
            &m_SneakBackwardRight, &m_SneakBackwardLeft, &m_CrouchForward, &m_CrouchTurnLeft,
            &m_CrouchTurnRight, &m_CrouchLeft, &m_CrouchRight, &m_CrouchBackward,
            &m_CrouchForwardLeft, &m_CrouchForwardRight, &m_CrouchBackwardRight, &m_CrouchBackwardLeft,
            &m_RunLeft, &m_RunRight, &m_RunStop, &m_RunBackwardLeft, &m_RunBackwardRight,
            &m_RunTurnLeft, &m_RunTurnRight, &m_RunStairsUp, &m_RunStairsDown,
            &m_WalkForwardLeft, &m_WalkForwardRight, &m_WalkBackwardRight, &m_WalkBackwardLeft,
            &m_WalkTurnLeft, &m_WalkTurnRight, &m_WalkStairsUp, &m_WalkStairsDown,
            &m_DragForwardLeft, &m_DragForwardRight, &m_DragBackwardRight, &m_DragBackwardLeft,
            &m_DragTurnLeft, &m_DragTurnRight, &m_DragStartForward, &m_StandardPose,
            &m_StandAmbient, &m_DragAmbient, &m_CrouchAmbient, &m_SneakAmbient,
            &m_StandToCrouch, &m_CrouchToStand, &m_RunStopForward, &m_RunStartForward,
            &m_RunStartBackward, &m_RunStartLeft, &m_RunStartRight, &m_SneakStartForward,
            &m_SneakStartBackward, &m_AlignForward, &m_AlignLeft, &m_AlignRight, &m_AlignBack, &m_ShootPose};
        for (auto* anim : animations)
        {
            anim->m_hAnim.iIndex = -1;
            anim->m_pHeader = nullptr;
            anim->SetAnimProperties();
        }
        Initialize();
    }

    ZHM3MovementPrimaryMove::~ZHM3MovementPrimaryMove() = default;
    const RTP::ZPropertyInfo& ZHM3MovementPrimaryMove::GetProperties() const { return Info; }

    // PC 0x618ED0.
    void ZHM3MovementPrimaryMove::Initialize()
    {
        m_pActiveAnims = nullptr;
        m_lActiveAnim = 0;
        m_fStateE24 = 0.0f;
        m_eMode = eNormal;
        m_ttLastStanding = TIMETYPE(0);
        m_ttStateE60 = TIMETYPE(0);
        m_ttLastStationary = TIMETYPE(0);
        m_ttStateE6C = g_pSysInterface->FrameTime;
        m_ttLastMovementStart = g_pSysInterface->FrameTime;
        m_lMovementStatus = 0;
        m_lMovementStatusExtended = 0;
        m_bShootPose = false;
        m_fBanking = 0.0f;
        m_bResetAnimPrc = true;
        m_vMovement.Reset();
    }

    bool ZHM3MovementPrimaryMove::TerminateControl(bool)
    {
        // PC slot 14, 0x618FC0 -> constant-true 0x489C50.
        m_eMode = eNormal;
        return true;
    }

    void ZHM3MovementPrimaryMove::GotControl()
    {
        // PC slot 16, 0x618FA0.
        m_bMovementBlocked = false;
        m_bTransitionMirrored = false;
        m_eMode = eNormal;
    }

    // PC 0x61EE00. Repeated lookups and the unusual turn/transition names are native.
    void ZHM3MovementPrimaryMove::GetAnims()
    {
        ZMovementBaseMove::GetAnims();
#define ANIM(Member, Name) ResolveAnim(*this, Member, Name)
        ANIM(m_WalkForwardLeft, "/Movement/Walk/ForwardLeft");
        ANIM(m_WalkForwardRight, "/Movement/Walk/ForwardRight");
        ANIM(m_WalkBackwardLeft, "/Movement/Walk/BackwardsLeft");
        ANIM(m_WalkBackwardRight, "/Movement/Walk/BackwardsRight");
        ANIM(m_Animations[8], "/Movement/Walk/Backwards");
        ANIM(m_WalkStairsUp, "/Movement/Walk/Stairs_Up");
        ANIM(m_WalkStairsDown, "/Movement/Walk/Stairs_Down");
        ANIM(m_Animations[9], "/Movement/Walk/Left");
        ANIM(m_Animations[10], "/Movement/Walk/Right");
        ANIM(m_WalkTurnLeft, "/Turn/Left_90");
        ANIM(m_WalkTurnRight, "/Turn/Right_90");
        m_DirectionalAnims[0].m_aAnims[5] = &m_WalkForwardLeft;
        m_DirectionalAnims[0].m_aAnims[6] = &m_WalkForwardRight;
        m_DirectionalAnims[0].m_aAnims[7] = &m_WalkBackwardLeft;
        m_DirectionalAnims[0].m_aAnims[8] = &m_WalkBackwardRight;
        ANIM(m_Animations[0], "/Movement/Run/Forward");
        ANIM(m_RunLeft, "/Movement/Run/Left");
        ANIM(m_RunRight, "/Movement/Run/Right");
        ANIM(m_Animations[1], "/Movement/Run/Forward45Left");
        ANIM(m_Animations[2], "/Movement/Run/Forward45Right");
        ANIM(m_RunStop, "/Movement/Run/Stop");
        ANIM(m_RunBackwardLeft, "/Movement/Run/Backward45Left");
        ANIM(m_RunBackwardRight, "/Movement/Run/Backward45Right");
        ANIM(m_Animations[3], "/Movement/Run/Backwards");
        ANIM(m_RunTurnLeft, "/Turn/Left_90");
        ANIM(m_RunTurnRight, "/Turn/Right_90");
        ANIM(m_RunStairsUp, "/Movement/Run/Stairs_Up");
        ANIM(m_RunStairsDown, "/Movement/Run/Stairs_Down");
        ANIM(m_Animations[22], "/Sneak/Forward");
        ANIM(m_Animations[23], "/Sneak/Backward");
        ANIM(m_Animations[24], "/Sneak/Left");
        ANIM(m_Animations[25], "/Sneak/Right");
        ANIM(m_SneakTurnLeft, "Sneak_Turn_Left");
        ANIM(m_SneakTurnRight, "Sneak_Turn_Right");
        ANIM(m_SneakForwardLeft, "/Sneak/Forward45Left");
        ANIM(m_SneakForwardRight, "/Sneak/Forward45Right");
        ANIM(m_SneakBackwardRight, "/Sneak/Backward45Right");
        ANIM(m_SneakBackwardLeft, "/Sneak/Backward45Left");
        ANIM(m_SneakTurnRight, "/Sneak/Forward45Left");
        ANIM(m_SneakTurnLeft, "/Sneak/Forward45Left");
        m_DirectionalAnims[1].m_aAnims[5] = &m_SneakForwardLeft;
        m_DirectionalAnims[1].m_aAnims[6] = &m_SneakForwardRight;
        m_DirectionalAnims[1].m_aAnims[8] = &m_SneakBackwardRight;
        m_DirectionalAnims[1].m_aAnims[7] = &m_SneakBackwardLeft;
        FindAnimHandle("/Crouch/Forward");
        ANIM(m_CrouchForward, "/Crouch/Forward");
        ANIM(m_CrouchTurnRight, "/Crouch/Forward");
        ANIM(m_CrouchTurnLeft, "/Crouch/Forward");
        ANIM(m_CrouchLeft, "/Crouch/Left");
        ANIM(m_CrouchRight, "/Crouch/Right");
        ANIM(m_CrouchBackward, "/Crouch/Backward");
        ANIM(m_CrouchForwardLeft, "/Crouch/Forward45Left");
        ANIM(m_CrouchForwardRight, "/Crouch/Forward45Right");
        ANIM(m_CrouchBackwardRight, "/Crouch/Backward45Right");
        ANIM(m_CrouchBackwardLeft, "/Crouch/Backward45Left");
        m_CrouchDirectionalAnims.m_aAnims[1] = &m_CrouchForward;
        m_CrouchDirectionalAnims.m_aAnims[5] = &m_CrouchForwardLeft;
        m_CrouchDirectionalAnims.m_aAnims[6] = &m_CrouchForwardRight;
        m_CrouchDirectionalAnims.m_aAnims[3] = &m_CrouchLeft;
        m_CrouchDirectionalAnims.m_aAnims[4] = &m_CrouchRight;
        m_CrouchDirectionalAnims.m_aAnims[2] = &m_CrouchBackward;
        m_CrouchDirectionalAnims.m_aAnims[8] = &m_CrouchBackwardRight;
        m_CrouchDirectionalAnims.m_aAnims[7] = &m_CrouchBackwardLeft;
        ANIM(m_DragForwardLeft, "/Drag/Forward45Left");
        ANIM(m_DragForwardRight, "/Drag/Forward45Right");
        ANIM(m_DragBackwardRight, "/Drag/Backward45Right");
        ANIM(m_DragBackwardLeft, "/Drag/Backward45Left");
        ANIM(m_DragTurnLeft, "/Drag/Forward45Left");
        ANIM(m_DragTurnRight, "/Drag/Forward45Left");
        ANIM(m_DragStartForward, "/Drag/DragStartForward");
        m_DirectionalAnims[2].m_aAnims[5] = &m_DragForwardLeft;
        m_DirectionalAnims[2].m_aAnims[6] = &m_DragForwardRight;
        m_DirectionalAnims[2].m_aAnims[8] = &m_DragBackwardRight;
        m_DirectionalAnims[2].m_aAnims[7] = &m_DragBackwardLeft;
        ANIM(m_StandardPose, "Std_Pose");
        ANIM(m_StandAmbient, "/Movement/Ambient/Do_Nothing");
        ANIM(m_DragAmbient, "/Drag/Ambient");
        ANIM(m_CrouchAmbient, "/Crouch/Ambient");
        ANIM(m_SneakAmbient, "/Sneak/Ambient");
        ANIM(m_StandToCrouch, "/Transitions/Crouch_to_stand");
        ANIM(m_CrouchToStand, "/Transitions/Stand_To_Crouch");
        ANIM(m_RunStopForward, "/Movement/Run/Stop");
        ANIM(m_RunStartForward, "/Movement/Run/Start_Forward");
        ANIM(m_RunStartBackward, "/Movement/Run/Start_Backward");
        ANIM(m_RunStartLeft, "/Movement/Run/Start_Left");
        ANIM(m_RunStartRight, "/Movement/Run/Start_Right");
        ANIM(m_SneakStartForward, "/Sneak/Start_Forward");
        ANIM(m_SneakStartBackward, "/Sneak/Start_Backward");
        ANIM(m_AlignForward, "/Movement/Walk/Shuffle_Forward");
        ANIM(m_AlignLeft, "/Turn/Left_90");
        ANIM(m_AlignRight, "/Turn/Right_90");
        ANIM(m_AlignBack, "/Turn/Turn_Left_180");
        ANIM(m_ShootPose, "/Weapon/ShootPoseGun");
#undef ANIM
        InitAnimTables();
    }

    // PC 0x6191E0: all tables point into this object's actual variation records.
    void ZHM3MovementPrimaryMove::InitAnimTables()
    {
        const SAnimPair standing[] = {
            {{&m_StandardPose, &m_StandardPose}}, {{&m_Animations[7], &m_Animations[0]}},
            {{&m_Animations[8], &m_Animations[3]}}, {{&m_Animations[10], &m_RunRight}},
            {{&m_Animations[9], &m_RunLeft}}, {{&m_WalkTurnRight, &m_RunTurnRight}},
            {{&m_WalkTurnLeft, &m_RunTurnLeft}}, {{&m_WalkForwardRight, &m_Animations[2]}},
            {{&m_WalkForwardLeft, &m_Animations[1]}}, {{&m_WalkBackwardRight, &m_RunBackwardRight}},
            {{&m_WalkBackwardLeft, &m_RunBackwardLeft}}, {{&m_WalkStairsUp, &m_RunStairsUp}},
            {{&m_WalkStairsDown, &m_RunStairsDown}}};
        const SAnimPair crouching[] = {
            {{&m_CrouchAmbient, &m_SneakAmbient}}, {{&m_CrouchForward, &m_Animations[22]}},
            {{&m_CrouchBackward, &m_Animations[23]}}, {{&m_CrouchRight, &m_Animations[25]}},
            {{&m_CrouchLeft, &m_Animations[24]}}, {{&m_CrouchTurnLeft, &m_SneakTurnRight}},
            {{&m_CrouchTurnRight, &m_SneakTurnLeft}}, {{&m_CrouchForwardRight, &m_SneakForwardRight}},
            {{&m_CrouchForwardLeft, &m_SneakForwardLeft}}, {{&m_CrouchBackwardRight, &m_SneakBackwardRight}},
            {{&m_CrouchBackwardLeft, &m_SneakBackwardLeft}}};
        const SAnimPair dragging[] = {
            {{&m_DragAmbient, &m_DragAmbient}}, {{&m_Animations[28], &m_Animations[28]}},
            {{&m_Animations[29], &m_Animations[29]}}, {{&m_Animations[31], &m_Animations[31]}},
            {{&m_Animations[30], &m_Animations[30]}}, {{&m_DragTurnRight, &m_DragTurnRight}},
            {{&m_DragTurnLeft, &m_DragTurnLeft}}, {{&m_DragForwardRight, &m_DragForwardRight}},
            {{&m_DragForwardLeft, &m_DragForwardLeft}}, {{&m_DragBackwardRight, &m_DragBackwardRight}},
            {{&m_DragBackwardLeft, &m_DragBackwardLeft}}};
        for (int i = 0; i != 13; ++i)
        {
            m_StandingAnims[i] = standing[i];
            m_PostureAnims[i] = {{&m_StandingAnims[i], &m_CrouchingAnims[i < 11 ? i : 1],
                &m_DraggingAnims[i < 11 ? i : 1]}};
        }
        for (int i = 0; i != 11; ++i)
        {
            m_CrouchingAnims[i] = crouching[i];
            m_DraggingAnims[i] = dragging[i];
        }
    }

    ZHM3MovementPrimaryMove::SAnimPair* ZHM3MovementPrimaryMove::SelectPostureAnims(const SPostureAnims& anims) const
    {
        // PC 0x61D150 selects posture using the global hitman, not m_pPlayer.
        auto* hitman = static_cast<ZHM3GameData*>(g_pGameData)->m_Hitman3;
        ZASSERT(hitman && hitman->IsDerivedFrom<ZHitman3>());
        if ((hitman->m_CurrentStatus & 0x800u) != 0)
            return anims.m_Anims[2];
        return anims.m_Anims[HasCrouchStatus(*hitman) ? 1 : 0];
    }

    ZMovementBaseMove::SDirectionalAnims* ZHM3MovementPrimaryMove::SelectDirectionalAnims()
    {
        // PC 0x61EC60.
        auto* hitman = Hitman();
        auto* anims = (hitman->m_CurrentStatusExtended & 0x800u) != 0
            ? &m_CrouchDirectionalAnims : &m_DirectionalAnims[0];
        if (!hitman->GetDialog() && (hitman->m_CurrentStatus & 0x400u) != 0)
            anims = &m_DirectionalAnims[1];
        return (hitman->m_CurrentStatus & 0x800u) != 0 ? &m_DirectionalAnims[2] : anims;
    }

    // PC 0x61D730.
    bool ZHM3MovementPrimaryMove::WantControl(const float*, const float*, const float*)
    {
        auto* hitman = Hitman();
        const uint32_t status = hitman->m_CurrentStatus;
        const uint32_t extended = hitman->m_CurrentStatusExtended;
        const uint32_t lastStatus = hitman->m_LastStatus;
        const uint32_t lastExtended = hitman->m_LastStatusExtended;
        const int now = g_pSysInterface->FrameTime.secs;
        if ((status & 0x100u) != 0 && (status & 0x80u) == 0)
            m_ttLastStanding.secs = now;
        if ((hitman->m_CurrentStatus & 0x1E07Fu) == 0)
            m_ttLastStationary.secs = now;

        const auto begin = [&](EMovementMode mode, bool resetGround)
        {
            m_eMode = mode;
            m_fAnimPrc = 0.0f;
            if (resetGround)
                InitAnimGroundMovement(nullptr, 0.0f);
        };
        const auto updateStartTime = [&]()
        {
            if (MovementJustStarted(*hitman) && (extended & 0x800u) == 0 && !hitman->IsAiming())
                m_ttLastMovementStart.secs = now;
        };

        if (hitman->IsFirstPersonCamera() || (hitman->m_CurrentStatus & 0x800u) != 0)
        {
            if (!hitman->IsFirstPersonCamera() && (hitman->m_CurrentStatus & 0x800u) != 0 && m_eMode == eNormal)
            {
                updateStartTime();
                if (now - m_ttLastMovementStart.secs < 102)
                    begin(eDragStartForward, true);
            }
        }
        else
        {
            const bool enemyFacing = ZGEOM::RefToPtr(hitman->m_rNearestFrontEnemy)
                && hitman->m_fNearestEnemyFaceHitmanAngle > 135.0f;
            if (!enemyFacing && (m_eMode == eNormal || m_eMode == eCrouchToStandTransition)
                && (extended & 0x800u) != 0 && (lastExtended & 0x800u) == 0
                && (hitman->m_CurrentStatus & 0x1E07Fu) == 0 && !m_bPostureBlocked)
            {
                if (m_eMode == eCrouchToStandTransition)
                {
                    m_eMode = eStandToCrouchTransition;
                    m_fAnimPrc = 1.0f - m_fAnimPrc;
                }
                else
                    begin(eStandToCrouchTransition, false);
            }
            else if (m_eMode <= eStandToCrouchTransition && (extended & 0x800u) == 0
                && (lastExtended & 0x800u) != 0 && (hitman->m_CurrentStatus & 0x1E07Fu) == 0
                && !m_bPostureBlocked)
            {
                m_fAnimPrc = m_eMode == eStandToCrouchTransition ? 1.0f - m_fAnimPrc : 0.0f;
                m_eMode = eCrouchToStandTransition;
            }

            if ((status & 0x80u) != 0 && (extended & 0x800u) == 0
                && !hitman->m_bDisableMovement && !m_bPostureBlocked
                && static_cast<double>(now - m_ttLastStanding.secs) / 1024.0 > 1.0)
            {
                hitman->OnMoving();
                if (hitman->m_MovementLast.m_bIsRunning)
                {
                    bool obstructed = CheckStopObstruction(*hitman, false, false)
                        || CheckStopObstruction(*hitman, true, true)
                        || CheckStopObstruction(*hitman, true, false);
                    if (ZGEOM::RefToPtr(hitman->m_rNearestFrontEnemy))
                        obstructed = true;
                    if ((lastStatus & 1u) != 0 && !obstructed)
                    {
                        begin(eRunStopForward, true);
                        hitman->m_fMovementSpeedPrc = 0.0f;
                    }
                }
            }

            IsActionBlockingStart(*hitman);
            if (!IsActionBlockingStart(*hitman) && !m_bDisableStartTransitions && !m_bPostureBlocked)
            {
                const bool fast = hitman->GetMovementSpeedPrc() > static_cast<double>(0.8f);
                if (m_eMode == eNormal)
                {
                    updateStartTime();
                    const int elapsed = now - m_ttLastMovementStart.secs;
                    if (elapsed >= 102)
                    {
                        hitman->m_CurrentStatusExtended &= 0xFFFC3FFFu;
                        m_bTransitionMirrored = false;
                    }
                    else if (fast)
                    {
                        if ((extended & 0xC000u) != 0 && elapsed < 51)
                        {
                            m_bTransitionMirrored = (extended & 0x8000u) != 0;
                            begin(eRunStartBackward, true);
                        }
                        else if ((extended & 0x10000u) != 0)
                            begin(eRunStartLeft, true);
                        else if ((extended & 0x20000u) != 0)
                            begin(eRunStartRight, true);
                        else if (hitman->IsRunning() && (status & 1u) != 0)
                            begin(eRunStartForward, true);
                    }
                    else if ((hitman->m_CurrentStatus & 0x1E07Fu) != 0)
                        m_eMode = eNormal;
                }
            }
        }

        const bool moving = (hitman->m_CurrentStatus & 0x1E07Fu) != 0;
        switch (m_eMode)
        {
        case eStandToCrouchTransition:
            if (moving) m_eMode = eNormal;
            break;
        case eCrouchToStandTransition: case eRunStopForward:
            if (m_bPostureBlocked || moving) m_eMode = eNormal;
            break;
        case eRunStartForward: case eRunStartLeft: case eRunStartRight:
        case eSneakStartForward: case eDragStartForward:
            if (!moving) m_eMode = eNormal;
            break;
        case eRunStartBackward: case eSneakStartBackward:
            if (!moving && m_fAnimPrc > 0.1) m_eMode = eNormal;
            break;
        case eAlignForward: case eAlignLeft: case eAlignRight: case eAlignBack:
            if (moving && m_fAnimPrc > 0.25) m_eMode = eNormal;
            break;
        default:
            break;
        }
        return true;
    }

    // PC 0x61DEE0 -> 0x618A30. The first two arguments are output position/size.
    bool ZHM3MovementPrimaryMove::ChangeDimensions(float* position, float* size,
        const float* oldPosition, const float* oldSize) const
    {
        auto* hitman = Hitman();
        m_bPostureBlocked = false;
        vcpy(size, ZVector3(40.0f, 100.0f, 40.0f));
        if (hitman->IsCrouching(false)) size[1] = 60.0f;
        else if (SneakPosture(*hitman, false)) size[1] = 82.0f;
        const auto posture = [&]() { return hitman->IsCrouching(false) ? eCrouching
            : SneakPosture(*hitman, false) ? eSneaking : eStanding; };
        if (size[0] == oldSize[0] && size[1] == oldSize[1] && size[2] == oldSize[2])
        {
            m_ePosture = posture();
            return false;
        }
        vcpy(position, oldPosition);
        position[1] += size[1] - oldSize[1];
        ZMat3x3 matrix;
        mreset(matrix);
        const bool collision = m_pCollisionData->CheckSphereCollision(matrix, position, size);
        if (!collision)
            m_ePosture = posture();
        else if (size[1] >= oldSize[1])
        {
            m_bPostureBlocked = true;
            if (m_ePosture == eCrouching)
                hitman->m_CurrentStatusExtended |= 0x80020u;
            else if (m_ePosture == eSneaking)
            {
                hitman->m_CurrentStatusExtended |= 0x100000u;
                hitman->m_CurrentStatus |= 0x400u;
            }
        }
        return !collision;
    }

    // PC 0x61DF30.
    void ZHM3MovementPrimaryMove::CalcNewSpeed(const float* mat, const float* pos, float* speed, float* turn)
    {
        auto* hitman = Hitman();
        if (m_eMode != eRunStopForward)
        {
            m_lMovementStatus = hitman->m_CurrentStatus;
            m_lMovementStatusExtended = hitman->m_CurrentStatusExtended;
            m_vMovement = hitman->m_vMoveSpeed;
            m_fMovementSpeedPrc = static_cast<float>(hitman->GetMovementSpeedPrc());
        }
        const uint32_t status = m_lMovementStatus;
        vreset(speed);
        vreset(turn);
        ZVector3 direction;
        const double turnSpeed = ::fabs(hitman->m_fTurnSpeed * hitman->m_vTurnMultiplier.x * 0.017453292);
        m_pActiveAnim = nullptr;
        m_pActiveAnims = nullptr;
        if ((status & 0x20u) != 0)
        {
            turn[1] = static_cast<float>(-turnSpeed);
            m_pActiveAnims = SelectPostureAnims(m_PostureAnims[6]);
        }
        else if ((status & 0x40u) != 0)
        {
            turn[1] = static_cast<float>(turnSpeed);
            m_pActiveAnims = SelectPostureAnims(m_PostureAnims[5]);
        }
        if (hitman->IsFirstPersonCamera())
            m_pActiveAnims = SelectPostureAnims(m_PostureAnims[1]);
        if ((status & 8u) != 0)
        {
            m_pActiveAnims = SelectPostureAnims(m_PostureAnims[4]);
            vadd(direction, direction, mat + 6);
        }
        else if ((status & 0x10u) != 0)
        {
            m_pActiveAnims = SelectPostureAnims(m_PostureAnims[3]);
            vsub(direction, direction, mat + 6);
        }
        if ((status & 1u) != 0)
        {
            if ((status & 0x30000000u) != 0)
            {
                m_pActiveAnims = SelectPostureAnims(m_PostureAnims[(status & 0x10000000u) != 0 ? 11 : 12]);
                m_fMovementSpeedPrc = m_fMovementSpeedPrc <= static_cast<double>(0.8f) ? 0.0f : 1.0f;
            }
            else
                m_pActiveAnims = SelectPostureAnims(m_PostureAnims[(status & 0x10u) != 0 ? 3
                    : (status & 8u) != 0 ? 4 : (status & 4u) != 0 ? 2 : 1]);
            if ((status & 4u) != 0) vadd(direction, direction, mat);
            else vsub(direction, direction, mat);
        }
        if ((status & 0x79u) == 0)
            m_pActiveAnims = SelectPostureAnims(m_PostureAnims[0]);
        vcpy(speed, hitman->IsFirstPersonCamera() ? direction.Get() : m_vMovement.Get());
        float length = 1.0f;
        if (m_pActiveAnims)
            length = (m_pActiveAnims->m_Anims[1]->m_fSpeed - m_pActiveAnims->m_Anims[0]->m_fSpeed)
                * m_fMovementSpeedPrc + m_pActiveAnims->m_Anims[0]->m_fSpeed;
        vsetlen(speed, length);
        UpdateBanking(pos, speed, turn);
    }

    void ZHM3MovementPrimaryMove::UpdateBanking(const float* pos, const float* speed, const float* turn)
    {
        auto* hitman = Hitman();
        if (hitman->IsFirstPersonCamera() || HasCrouchStatus(*hitman) || hitman->IsAiming()
            || (hitman->m_CurrentStatus & 0x800u) != 0)
            return;
        auto* model = hitman->m_Model;
        ZVector3 sideways{-speed[2], 0.0f, speed[0]};
        const float scale = hitman->GetActualSpeed() * 0.0020000001f;
        if ((m_lMovementStatus & 0x60u) != 0 && !hitman->IsWalking() && hitman->IsRunning())
            Pull(m_fBanking, scale * turn[1], FrameDelta() * 0.80000001f);
        const double length = sideways.Length();
        if (length != 0.0)
        {
            const float multiplier = static_cast<float>(m_fBanking / length * -25.0);
            vscalar(sideways, multiplier);
            if (multiplier != 0.0f)
            {
                model->m_Banking[0] = m_fBankingMultiplier * sideways.x;
                model->m_Banking[1] = m_fBankingMultiplier * sideways.z;
            }
        }
        if (::fabs(m_fBanking) > 0.0099999998f)
        {
            const float centerHeight = hitman->m_vCenterSize.y;
            ZVector3 point = hitman->m_vMoveSpeed;
            vscalar(point, 500.0f);
            vadd(point, point, pos);
            point.y -= centerHeight;
            const float x = hitman->m_vMoveSpeed.z;
            const float z = -hitman->m_vMoveSpeed.x;
            if (x != 0.0f || z != 0.0f)
            {
                point.x += x * m_fBanking * 500.0f;
                point.z += z * m_fBanking * 500.0f;
                hitman->GetLocalPoint(point);
                const float distanceSquared = point.x * point.x + point.z * point.z;
                const float horizontal = GetAngle(point.z, point.x) - 3.1415927f;
                const float vertical = GetAngle(-::sqrtf(distanceSquared), -point.y) - 3.1415927f;
                auto& target = model->m_Targets[0];
                Pull(target.m_Weight2, 1.0f, FrameDelta() * 10.0f);
                target.m_Pos2 = ZVector3(-horizontal, vertical, 0.69999999f);
                target.m_LookAt2.m_Mode = 130;
                target.m_LookAt2.m_Speed = m_fBankingBlendSpeed;
            }
        }
    }

    // PC 0x619120.
    Animation::Header* ZHM3MovementPrimaryMove::GetTransitionAnim()
    {
        ZAnimVariationDefs* const transitions[] = {&m_StandToCrouch, &m_CrouchToStand,
            &m_RunStopForward, &m_RunStartForward, &m_RunStartBackward, &m_RunStartLeft,
            &m_RunStartRight, &m_SneakStartForward, &m_SneakStartBackward,
            &m_AlignForward, &m_AlignLeft, &m_AlignRight, &m_AlignBack, &m_DragStartForward};
        if (m_eMode < eStandToCrouchTransition || m_eMode > eDragStartForward)
        {
            ZASSERT(false);
            return nullptr;
        }
        return transitions[m_eMode - 1]->m_pHeader;
    }

    // PC 0x619040.
    void ZHM3MovementPrimaryMove::ApplyTransitionTurn(const float* mat, const float*, float* newMat, float*, float*)
    {
        mcpy(newMat, mat);
        if (m_fTurnFrames / (GetTransitionAnim()->m_Frames - 1) > m_fAnimPrc)
        {
            ZVector3 turn = m_vTransitionTurn;
            vscalar(turn, FrameDelta());
            RotateMatrix(newMat, turn);
        }
    }

    // PC 0x6190D0.
    void ZHM3MovementPrimaryMove::MoveTransition(const float* mat, const float* pos,
        float* newMat, float* newPos, float* speed, bool mirrored)
    {
        if (auto* header = GetTransitionAnim())
            GetAnimGroundMovement(header, (header->m_Frames - 1) * m_fAnimPrc,
                mat, pos, newMat, newPos, speed, mirrored);
    }

    void ZHM3MovementPrimaryMove::GetAnimGroundMovementAtPrc(Animation::Header* header,
        const float* mat, const float* pos, float* newMat, float* newPos, float* movement, bool)
    {
        // PC 0x618DC0, identical to the inherited implementation.
        GetAnimGroundMovement(header, (header->m_Frames - 1) * m_fAnimPrc,
            mat, pos, newMat, newPos, movement, false);
    }

    // PC 0x61EA70.
    Animation::Header* ZHM3MovementPrimaryMove::GetBlockedAnim(float* phase)
    {
        auto* hitman = Hitman();
        auto* header = m_StandAmbient.m_pHeader;
        if (SneakPosture(*hitman, true)) header = m_SneakAmbient.m_pHeader;
        else if ((hitman->m_CurrentStatus & 0x800u) != 0) header = m_DragAmbient.m_pHeader;
        else if (hitman->IsCrouching(true)) header = m_CrouchAmbient.m_pHeader;
        if (header)
            *phase = static_cast<float>(::fmod(g_pSysInterface->FrameTime.secs / 1024.0 * 25.0
                / static_cast<unsigned int>(header->m_Frames - 1), 1.0));
        return header;
    }

    // PC 0x61EB60.
    bool ZHM3MovementPrimaryMove::CanUseShootPose()
    {
        auto* hitman = Hitman();
        if (!hitman->IsAiming()) return false;
        if (hitman->IsInScopeMode())
        {
            m_bShootPose = false;
            return false;
        }
        if (!hitman->IsFiringWeapon()) return false;
        auto* weapon = hitman->GetRHandWeapon();
        hitman->GetRHandItem();
        return weapon && weapon->GetWeaponTemplate()->CanFireProjectiles();
    }

    // PC 0x627190.
    float ZHM3MovementPrimaryMove::GetIdleAnim(Animation::Header** header, int& mode)
    {
        auto* hitman = Hitman();
        const uint32_t status = hitman->m_CurrentStatus;
        if (!hitman->IsFirstPersonCamera() && !HasCrouchStatus(*hitman)
            && (CanUseShootPose() || m_bShootPose))
        {
            if (!m_bShootPose) m_fAnimPrc = 0.0f;
            *header = m_ShootPose.m_pHeader;
            ZASSERT(*header);
            m_fAnimPrc = static_cast<float>(::fmod(FrameDelta() * 25.0 / ((*header)->m_Frames - 1)
                + m_fAnimPrc, 1.0));
            if (hitman->IsAiming() || (m_bShootPose && hitman->HasBlockedMovementAction()))
            {
                m_bShootPose = true;
                m_ttShootPoseEnd.secs = g_pSysInterface->FrameTime.secs + 204;
            }
            else if (g_pSysInterface->FrameTime.secs > m_ttShootPoseEnd.secs)
                m_bShootPose = false;
            if (m_bShootPose)
            {
                if (hitman->GetRHandWeapon()
                    && hitman->GetRHandWeapon()->GetItemTemplate()->GetItemHands() == 2)
                    mode |= 0x8000;
                return m_fAnimPrc;
            }
        }

        ZAnimVariationDefs* ambient;
        if (!hitman->GetDialog() && HasCrouchStatus(*hitman) && (hitman->m_CurrentStatus & 0x800u) == 0)
            ambient = SneakPosture(*hitman, true) ? &m_SneakAmbient : &m_CrouchAmbient;
        else if (hitman->IsFirstPersonCamera()
            && ((status & 0x800u) == 0 || hitman->GetDialog() || (hitman->m_CurrentStatus & 0x400u) == 0))
            ambient = &m_StandAmbient;
        else
        {
            *header = nullptr;
            if ((hitman->m_CurrentStatus & 0x800u) != 0) ambient = &m_DragAmbient;
            else if (!hitman->GetDialog() && (hitman->m_CurrentStatus & 0x400u) != 0) ambient = &m_SneakAmbient;
            else ambient = &m_StandAmbient;
        }
        m_fAnimPrc = AdvanceAmbient(*ambient, *this, header, m_fAnimPrc);
        return m_fAnimPrc;
    }

    // PC 0x62AD40.
    float ZHM3MovementPrimaryMove::GetActiveAnim(Animation::Header** header, const float* mat, const float* pos,
        const float* newMat, const float* newPos, int& mode)
    {
        if (m_bMovementBlocked)
        {
            *header = GetBlockedAnim(&m_fAnimPrc);
            return m_fAnimPrc;
        }
        if (m_eMode != eNormal)
        {
            *header = GetTransitionAnim();
            if (m_bTransitionMirrored) mode = 0x8000;
            if (!*header) return 0.0f;
            m_fAnimPrc = static_cast<float>(FrameDelta() * 25.0 / ((*header)->m_Frames - 1) + m_fAnimPrc);
            if (m_fAnimPrc >= 1.0f)
            {
                m_eMode = eNormal;
                m_fAnimPrc = 1.0f;
                m_bResetAnimPrc = true;
            }
            return m_fAnimPrc;
        }
        auto* hitman = Hitman();
        const uint32_t status = hitman->m_CurrentStatus;
        if ((status & 0x100u) != 0 || ((hitman->m_CurrentStatus & 0x1E01Fu) == 0 && (status & 0x60u) != 0))
            return GetIdleAnim(header, mode);
        m_bShootPose = false;
        if (!m_pActiveAnims) return 0.0f;
        ZASSERT(m_lActiveAnim >= 0 && m_lActiveAnim < 2);
        const bool slow = SneakPosture(*hitman, true) || hitman->IsRunning();
        ZVector3 movement = m_pActiveAnims->m_Anims[slow ? 1 : 0]->m_vMovement;
        hitman->GetMovementSpeedPrc();
        *header = m_pActiveAnims->m_Anims[slow ? 1 : 0]->m_pHeader;
        if (m_bResetAnimPrc)
        {
            m_bResetAnimPrc = false;
            m_fAnimPrc = 0.0f;
            return 0.0f;
        }
        if (!slow) vscalar(movement, m_fMovementSpeedPrc + 1.0f);
        if ((hitman->m_CurrentStatus & 0x800u) != 0 && *header)
            (*header)->m_SoundIndex = 0;
        // PC 0x61E6F0 differs only in receiving the phase by reference.
        return ZMovementBaseMove::UpdateAnimPrc(*header, movement, mat, pos, newMat, newPos);
    }

    // PC 0x61ECE0.
    bool ZHM3MovementPrimaryMove::IsMovementBlocked(const float* wantedPos, const float* actualPos, const float* oldPos) const
    {
        ZVector3 start(oldPos);
        start.y = 0.0f;
        const float wanted = (ZVector3(wantedPos) - start).Length();
        const float actual = (ZVector3(actualPos) - start).Length();
        if (wanted < Epsilon && actual < Epsilon) return false;
        const float ratio = wanted <= Epsilon ? 0.0f : actual / wanted;
        return (Hitman()->m_CurrentStatus & 0x1E07Fu) != 0 && ratio < 0.2f;
    }

    // PC 0x61E850.
    void ZHM3MovementPrimaryMove::AlignTransitionToMovement(float* matrix, const float* oldPos, const float* newPos)
    {
        FrameDelta();
        ZVector3 direction = Hitman()->m_vMoveSpeed;
        ZVector3 movement = ZVector3(newPos) - ZVector3(oldPos);
        movement.y = 0.0f;
        if (movement.x * movement.x + movement.z * movement.z < 0.25f) return;
        vnorm(direction);
        vnorm(movement);
        const float dot = movement.x * direction.x + movement.y * direction.y + movement.z * direction.z;
        if (!(movement.Length() > Epsilon) || !(direction.Length() > Epsilon) || !(dot < 0.99996001f)) return;
        float angle = ::acosf(dot);
        if (angle > 0.0f) { if (angle >= 5.0f) angle = 5.0f; }
        else if (angle <= -5.0f) angle = -5.0f;
        const float factor = FrameDelta() * 10.0f >= 1.0f ? 1.0f : FrameDelta() * 10.0f;
        ZVector3 cross;
        vcross(cross, movement, direction);
        angle *= factor;
        if (!(cross.y > 0.0f)) angle = -angle;
        RotateMatrix(matrix, ZVector3(0.0f, angle, 0.0f));
        vcross(matrix, matrix + 6, matrix + 3);
        vnorm(matrix);
        vcross(matrix + 6, matrix + 3, matrix);
        vnorm(matrix + 6);
        vcross(matrix + 3, matrix, matrix + 6);
        vnorm(matrix + 3);
    }

    // PC 0x62AFA0.
    void ZHM3MovementPrimaryMove::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    {
        m_pActiveAnim = nullptr;
        const float gravityScale = FrameDelta() * 60.0f;
        if (m_eMode >= eRunStopForward && m_eMode <= eSneakStartBackward)
        {
            MoveTransition(mat, pos, newMat, newPos, speed, m_bTransitionMirrored);
            ZVector3 displacement = ZVector3(newPos) - ZVector3(pos);
            vreset(speed);
            AddGravityToSpeed(speed, gravityScale);
            vaddscalar(newPos, newPos, speed, gravityScale);
            vadd(speed, speed, displacement);
        }
        else if (m_eMode >= eAlignForward && m_eMode <= eAlignBack)
        {
            MoveTransition(mat, pos, newMat, newPos, speed, false);
            ApplyTransitionTurn(mat, pos, newMat, newPos, speed);
            vreset(speed);
            AddGravityToSpeed(speed, gravityScale);
            vaddscalar(newPos, newPos, speed, gravityScale);
        }
        else
            CalcNewPosAndSpeed(mat, pos, newMat, newPos, speed);
        if (m_eMode >= eRunStartForward && m_eMode <= eSneakStartBackward)
            AlignTransitionToMovement(newMat, pos, newPos);
        AvoidActors(pos, newPos);
        ZVector3 wanted(newPos);
        wanted.y = 0.0f;
        CheckCollision(mat, pos, newMat, newPos, speed);
        ZVector3 actual(newPos);
        actual.y = 0.0f;
        if (m_eMode < eAlignForward || m_eMode > eAlignBack)
        {
            m_bMovementBlocked = false;
            if ((Hitman()->m_CurrentStatus & 0x1E07Fu) != 0
                && IsMovementBlocked(wanted, actual, pos) && !m_bPostureBlocked)
            {
                m_bMovementBlocked = true;
                newPos[0] = pos[0];
                newPos[2] = pos[2];
                m_eMode = eNormal;
            }
        }
    }

    // PC 0x627620. Native fixed-capacity scratch lists: 15 path nodes, 20 actors.
    void ZHM3MovementPrimaryMove::AvoidActors(const float* oldPos, float* newPos)
    {
        auto* hitman = Hitman();
        const double delta = g_pSysInterface->DeltaFrameTime;
        if (hitman->m_bHMIsOnTopOfElevator || !(delta > 0.0)) return;
        const ZVector2 target{newPos[0], newPos[2]};
        ZVector2 movement{target.x - oldPos[0], target.y - oldPos[2]};
        const double distance = ::sqrt(movement.x * movement.x + movement.y * movement.y);
        const float speed = static_cast<float>(distance / delta);
        if (!(distance > 0.0)) return;
        movement.x = static_cast<float>(movement.x / distance);
        movement.y = static_cast<float>(movement.y / distance);
        auto* pathfinder = g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        PF4::ZLocation location;
        location = g_pGameData->GetPlayer(0)->m_pkBoid->m_pMetaNode->m_Location;
        PF4::ZInterface::ZResult found[15];
        ZBoid* boids[15];
        int count = pathfinder->FindNodes(location, found, 15, 100.0f, -1);
        for (int i = 0; i < count; ++i) boids[i] = found[i].pNode->m_pBoid;
        if (hitman->IsInElevator() && count < 15)
        {
            hitman->IsInElevator();
            auto* parent = ZGEOM::RefToPtr(hitman->m_rContainingElevator);
            ZHM3Actor* actors[20];
            int actorCount = 0;
            for (auto* base = parent->BaseGeom(); base; parent->RecurGetNext(&base))
            {
                if (base->IsDerivedFrom<ZHM3Actor>())
                {
                    auto* actor = static_cast<ZHM3Actor*>(base->GetGeom());
                    if (actorCount < 20 && static_cast<int>(actor->GetActorState()) == 1)
                        actors[actorCount++] = actor;
                }
            }
            for (int i = 0; i < actorCount && count < 15; ++i)
            {
                auto* boid = actors[i]->m_pkBoid;
                bool present = false;
                for (int j = 0; j < count; ++j) if (boids[j] == boid) present = true;
                if (!present) boids[count++] = boid;
            }
        }
        float scale = 1.0f;
        ZVector2 avoidance{0.0f, 0.0f};
        for (int i = 0; i < count; ++i)
        {
            const auto* boid = boids[i];
            if (!boid || boid->m_eState == eHero || boid->m_eState == eInActive || boid->m_eState == eSoftObstacle) continue;
            ZVector2 offset{boid->m_Tracker.x - target.x, boid->m_Tracker.z - target.y};
            const float projection = movement.x * offset.x + movement.y * offset.y;
            if (projection < 0.0f) continue;
            const float separation = ::sqrtf(offset.x * offset.x + offset.y * offset.y);
            ZVector2 perpendicular{offset.x - movement.x * projection, offset.y - movement.y * projection};
            if (perpendicular.x == 0.0f && perpendicular.y == 0.0f) continue;
            const float norm = ::sqrtf(perpendicular.x * perpendicular.x + perpendicular.y * perpendicular.y);
            perpendicular.x /= norm;
            perpendicular.y /= norm;
            double weight = (50.0 - separation) * 0.02;
            if (weight < 0.0) weight = 0.0;
            avoidance.x = static_cast<float>(avoidance.x - perpendicular.x * weight * 50.0);
            avoidance.y = static_cast<float>(avoidance.y - perpendicular.y * weight * 50.0);
            weight = separation * 0.02;
            if (weight > 1.0) weight = 1.0;
            if (scale >= weight) scale = static_cast<float>(weight);
        }
        if (scale < 1.0f)
        {
            if (scale < 0.40000001f) scale = 0.40000001f;
            newPos[0] = (newPos[0] - oldPos[0]) * scale + oldPos[0];
            newPos[2] = (newPos[2] - oldPos[2]) * scale + oldPos[2];
        }
        if (::fabs(avoidance.x) > 50.0) avoidance.x = avoidance.x / ::fabsf(avoidance.x) * 50.0f;
        if (::fabs(avoidance.y) > 50.0) avoidance.y = avoidance.y / ::fabsf(avoidance.y) * 50.0f;
        newPos[0] = static_cast<float>(speed * 0.02 * delta * avoidance.x + newPos[0]);
        newPos[2] = static_cast<float>(speed * 0.02 * delta * avoidance.y + newPos[2]);
    }
}
