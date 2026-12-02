#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace KillProperties
    {
        using namespace Glacier::RTP;
#define KILL_PROPERTY(Type, Name, Next, Table, Member, Filter) \
        static ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = CLASS_PROPERTY(ZHM3MovementKillTargetAnimLineup, Member)}
        KILL_PROPERTY(float[3], BloodDir, nullptr, Data_float_3, m_vBloodSpurtDir, 2);
        KILL_PROPERTY(float, BloodFrame, BloodDir, Data_float, m_fBloodStartFrame, 2);
        KILL_PROPERTY(int32_t, BloodType, BloodFrame, Data_int, m_eBloodSpurtType, 2);
        KILL_PROPERTY(int32_t, BloodBone, BloodType, Data_int, m_eBloodSpurtBone, 2);
        static ZDataProperty<Glacier::ZGEOMREF> Weapon{{BloodBone, nullptr, 2}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3MovementKillTargetAnimLineup, m_rWeaponTemplate))};
        KILL_PROPERTY(float, SoundFrame, Weapon, Data_float, m_fSoundStartFrame, 2);
        KILL_PROPERTY(bool, SoundPlayed, SoundFrame, Data_bool, m_bKillSoundPlayed, 2);
        KILL_PROPERTY(float[3], OldPelvis, SoundPlayed, Data_float_3, m_vOldPelvisPos, 2);
        KILL_PROPERTY(float[3], AlignPosition, OldPelvis, Data_float_3, m_vAlign, 2);
        KILL_PROPERTY(float[9], AlignMatrix, AlignPosition, Data_float_9, m_mAlign, 2);
        KILL_PROPERTY(float[3], P3, AlignMatrix, Data_float_3, mp3, 2);
        KILL_PROPERTY(float[3], P2, P3, Data_float_3, mp2, 2);
        KILL_PROPERTY(float[3], P1, P2, Data_float_3, mp1, 2);
        KILL_PROPERTY(float[3], P0, P1, Data_float_3, mp0, 2);
        KILL_PROPERTY(bool, Calculated, P0, Data_bool, m_bCalc, 2);
        KILL_PROPERTY(float, NailingTime, Calculated, Data_float, m_fNailingTime, 2);
        KILL_PROPERTY(bool, Nail, NailingTime, Data_bool, m_bNailVictimAss, 2);
        KILL_PROPERTY(float, Distance, Nail, Data_float, m_fDistToAlignPos, 1);
        KILL_PROPERTY(float, AlignEnd, Distance, Data_float, m_fAlignEndKey, 2);
        KILL_PROPERTY(float, TargetPhase, AlignEnd, Data_float, m_fTargetAlignPrc, 2);
        KILL_PROPERTY(float, HitmanPhase, TargetPhase, Data_float, m_fHitmanAlignPrc, 2);
        KILL_PROPERTY(bool, ForceThird, HitmanPhase, Data_bool, m_bForce3rdPersonOnEnter, 2);
        KILL_PROPERTY(bool, CheckDistance, ForceThird, Data_bool, m_bCheckForDistToAlignPos, 2);
        KILL_PROPERTY(bool, Unconscious, CheckDistance, Data_bool, m_bUnconsciousInsteadOfKill, 2);
        KILL_PROPERTY(bool, Kill, Unconscious, Data_bool, m_bKillTarget, 2);
        KILL_PROPERTY(bool, MoveAlign, Kill, Data_bool, m_bMoveAlignTargetToHitman, 2);
        KILL_PROPERTY(bool, AlignTarget, MoveAlign, Data_bool, m_bAlignTargetToHitman, 2);
        KILL_PROPERTY(bool, UseAlign, AlignTarget, Data_bool, m_bUseHitmanTargetAlign, 2);
        // Native TIMETYPE properties exchange signed Int32 ticks, not a new serializer overload.
        KILL_PROPERTY(int32_t, RagdollTime, UseAlign, Data_int, m_ttTargetRagdollTime.secs, 2);
        KILL_PROPERTY(int32_t, SafeEnd, RagdollTime, Data_int, m_ttSafeStrangleEndTime.secs, 2);
        KILL_PROPERTY(int32_t, SafeStart, SafeEnd, Data_int, m_ttSafeStrangleStartTime.secs, 2);
        KILL_PROPERTY(Glacier::Animation::Header*, TargetAnimation, SafeStart, Data_Animation_Header_ptr, m_pAnimTarget, 2);
        KILL_PROPERTY(Glacier::Animation::Header*, Animation, TargetAnimation, Data_Animation_Header_ptr, m_pAnim, 2);
        static void ExchangeTarget(ZDataProperty<ZHM3Actor*>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& owner = static_cast<ZHM3MovementKillTargetAnimLineup&>(object);
            Glacier::ZGEOM* target = owner.m_pTarget;
            stream.Exchange(property->m_Node.m_Name, target);
            ZASSERT(!target || target->IsDerivedFrom<ZHM3Actor>());
            owner.m_pTarget = static_cast<ZHM3Actor*>(target);
        }
        static tVirtualTable<ZDataProperty<ZHM3Actor*>> TargetTable{ExchangeTarget, ExchangeTarget};
        static ZDataProperty<ZHM3Actor*> Target{{Animation, nullptr, 2}, &TargetTable, nullptr};
        KILL_PROPERTY(bool, ForceRagdoll, Target, Data_bool, m_bForceTargetRagdoll, 2);
        KILL_PROPERTY(bool, Released, ForceRagdoll, Data_bool, m_bRagdollReleased, 2);
        KILL_PROPERTY(bool, Active, Released, Data_bool, m_bActive, 2);
#undef KILL_PROPERTY
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementKillTargetAnimLineup, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{KillProperties::Active, &ZHM3MovementBaseMove::Info, nullptr}));
    ZHM3MovementKillTargetAnimLineup::ZHM3MovementKillTargetAnimLineup(ZHitman3* hitman, uint32_t type)
        : ZHM3MovementBaseMove(hitman, type), m_bActive(false), m_bRagdollReleased(false),
          m_bForceTargetRagdoll(false), m_pHitman(hitman), m_pTarget(nullptr), m_pAnim(nullptr),
          m_pAnimTarget(nullptr), m_ttSafeStrangleStartTime{}, m_ttSafeStrangleEndTime{}, m_ttTargetRagdollTime{},
          m_pBoneAnim(nullptr), m_iActiveAnimSequenceId(0), m_bUseHitmanTargetAlign(false),
          m_bAlignTargetToHitman(false), m_bKillTarget(true), m_bForce3rdPersonOnEnter(false),
          m_eBloodSpurtBone(0), m_eBloodSpurtType(0) {}
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementKillTargetAnimLineup::GetProperties() const { return Info; }
    bool ZHM3MovementKillTargetAnimLineup::WantControl(const float*, const float*, const float*)
    {
        if (m_bForceTargetRagdoll && !m_bRagdollReleased)
        { m_bForceTargetRagdoll = false; ForceTargetRagdoll(); }
        return m_bActive;
    }
    bool ZHM3MovementKillTargetAnimLineup::TerminateControl(bool) { return !m_bActive; }
    bool ZHM3MovementKillTargetAnimLineup::ActivateMovement(Glacier::Animation::Header* animation,
        ZHM3Actor* target, uint32_t weaponTemplate, const char* targetName, EKillType type)
    { return ActivateMovement(animation, target, weaponTemplate, target->GetAnimHeaderFromHandleName(targetName), type); }
    bool ZHM3MovementKillTargetAnimLineup::ActivateMovement(Glacier::Animation::Header* animation,
        ZHM3Actor* target, uint32_t weaponTemplate, Glacier::Animation::Header* targetAnimation, EKillType type)
    {
        m_eKillType = type;
        m_pTarget = target;
        ZASSERT(target);
        if (type == eNormal && CheckVictimColi(false)) return false;
        m_rWeaponTemplate = weaponTemplate;
        m_bActive = true;
        m_pAnim = animation;
        m_pAnimTarget = targetAnimation;
        m_ttSafeStrangleStartTime.secs = 0;
        m_bForceTargetRagdoll = false;
        m_bUnconsciousInsteadOfKill = false;
        m_bCheckForDistToAlignPos = true;
        m_fAlignEndKey = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(animation->m_MetaDataOffset, 14, nullptr));
        if (m_fAlignEndKey <= 0.0f) m_fAlignEndKey = 5.0f;
        m_fHitmanAlignPrc = m_fAlignEndKey / static_cast<float>(animation->m_Frames - 1);
        m_fTargetAlignPrc = m_fHitmanAlignPrc * 0.5f;
        m_bKillSoundPlayed = false;
        m_fSoundStartFrame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(animation->m_MetaDataOffset, 9, nullptr));
        if (m_fSoundStartFrame == -1.0f) m_fSoundStartFrame = 1.0f;
        if (m_eBloodSpurtBone)
        {
            m_fBloodStartFrame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(animation->m_MetaDataOffset, 15, nullptr));
            if (m_fBloodStartFrame == -1.0f)
            {
                m_fBloodStartFrame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(animation->m_MetaDataOffset, 5, nullptr));
                if (m_fBloodStartFrame == -1.0f) m_eBloodSpurtBone = 0;
            }
        }
        Hitman()->m_bCameraToggleAllowed = false;
        if (m_bForce3rdPersonOnEnter) Hitman()->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }
    void ZHM3MovementKillTargetAnimLineup::SetupBloodSpurt(int bone, int type, const float* direction)
    {
        m_eBloodSpurtBone = bone;
        m_eBloodSpurtType = type;
        std::memcpy(m_vBloodSpurtDir, direction, sizeof(m_vBloodSpurtDir));
    }
    float ZHM3MovementKillTargetAnimLineup::GetActiveAnim(Glacier::Animation::Header** header,
        const float*, const float*, const float*, const float*, int&)
    {
        *header = m_pAnim;
        m_fAnimPrc += FrameDelta() * 25.0f / static_cast<float>(m_pAnim->m_Frames - 1);
        if (m_fAnimPrc >= 1.0f)
        {
            if (!m_bKillTarget) m_bNailVictimAss = false;
            if (m_bNailVictimAss)
            {
                if (m_fNailingTime == -1.0f)
                    m_fNailingTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;
                if (static_cast<int32_t>((m_fNailingTime + 1.0f) * 1024.0f) > Glacier::g_pSysInterface->FrameTime.secs)
                {
                    m_fAnimPrc = 0.99987793f;
                    NailDownVictim();
                    m_AnimationSoundEvents.Update(m_fAnimPrc);
                    return m_fAnimPrc;
                }
                ReleaseNailedVictim();
            }
            m_fAnimPrc = 0.99987793f;
            m_bActive = false;
        }
        m_AnimationSoundEvents.Update(m_fAnimPrc);
        return m_fAnimPrc;
    }
    void ZHM3MovementKillTargetAnimLineup::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        Glacier::RTP::cBase::LoadObject(stream);
        if (stream.TestStreamFilter(2))
        {
            int32_t type;
            stream.Exchange("m_eKillType", type);
            m_eKillType = static_cast<EKillType>(type);
            stream.Exchange("m_iActiveAnimSequenceId", m_iActiveAnimSequenceId);
        }
    }
    void ZHM3MovementKillTargetAnimLineup::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        Glacier::RTP::cBase::SaveObject(stream);
        if (stream.TestStreamFilter(2))
        {
            int32_t type = m_eKillType;
            stream.Exchange("m_eKillType", type);
            stream.Exchange("m_iActiveAnimSequenceId", m_iActiveAnimSequenceId);
        }
    }
    bool ZHM3MovementKillTargetAnimLineup::PostLoad(Glacier::ISerializerStream& stream)
    { return !stream.TestStreamFilter(2); }
    bool ZHM3MovementKillTargetAnimLineup::PostProcess(uint32_t filter, uint32_t)
    {
        if (filter == 2 && m_iActiveAnimSequenceId && m_pTarget)
            m_pBoneAnim = m_pTarget->IsAnimationRunning(m_iActiveAnimSequenceId);
        return true;
    }
}
