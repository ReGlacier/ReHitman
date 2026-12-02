#include <BloodMoney/Game/ZHM3MovementFall.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace FallProperties
    {
        using namespace Glacier::RTP;
#define FALL_PROPERTY(Type, Name, Next, Table, Member) \
        static ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = 2}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = CLASS_PROPERTY(ZHM3MovementFall, Member)}
        FALL_PROPERTY(bool, Dying, nullptr, Data_bool, m_bHMisGoingToDie);
        FALL_PROPERTY(float, Damage, Dying, Data_float, m_fDamage);
        FALL_PROPERTY(float[3], Momentum, Damage, Data_float_3, m_vInitialMomentum);
        FALL_PROPERTY(Glacier::TIMETYPE, LandingTime, Momentum, Data_TIMETYPE, m_fLandingTime);
        FALL_PROPERTY(Glacier::TIMETYPE, FallingTime, LandingTime, Data_TIMETYPE, m_fFallingTime);
        FALL_PROPERTY(float, Height, FallingTime, Data_float, m_fHeight);
        FALL_PROPERTY(bool, Landing, Height, Data_bool, m_bLanding);
        FALL_PROPERTY(bool, Falling, Landing, Data_bool, m_bFalling);
        FALL_PROPERTY(bool, Control, Falling, Data_bool, m_bHasControl);
        FALL_PROPERTY(float, DamagePerMeter, Control, Data_float, m_fDamagePerMeter);
#undef FALL_PROPERTY
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementFall, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{FallProperties::DamagePerMeter, &ZHM3MovementBaseMove::Info, nullptr}));
    ZHM3MovementFall::ZHM3MovementFall(ZHitman3* hitman, uint32_t type)
        : ZHM3MovementBaseMove(hitman, type), m_bHasControl(false), m_bFalling(false),
          m_fHeight(0.0f), m_fFallingTime{}, m_fLandingTime{}, m_vInitialMomentum{} {}
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementFall::GetProperties() const { return Info; }
    void ZHM3MovementFall::LoadSave(Glacier::ISerializerStream& stream, bool) { stream.Exchange("m_eLanding", m_eLanding); }
    float ZHM3MovementFall::GetFallStartTime() const { return static_cast<float>(m_fFallingTime.secs) * 0.0009765625f; }
    bool ZHM3MovementFall::WantControl(const float*, const float* pos, const float* speed)
    {
        if (m_bHasControl) return true;
        auto* hitman = Hitman();
        if (!hitman->GetGroundContact()
            && hitman->GetActiveMovementType() != Glacier::HM3MC_CLIMBLADDER
            && hitman->GetActiveMovementType() != Glacier::HM3MC_CLIMBDRAINPIPE)
        {
            if (m_bFalling)
            {
                if (pos[1] > m_fHeight) m_fHeight = pos[1];
            }
            else
            {
                m_bFalling = true;
                m_fHeight = pos[1];
                std::memcpy(m_vInitialMomentum, speed, sizeof(m_vInitialMomentum));
                m_vInitialMomentum[1] = 0.0f;
            }
            hitman->m_CurrentStatusExtended |= 0x400u;
            if (hitman->IsFiringWeapon()) hitman->ResetFireWeapon();
            if (hitman->IsAiming())
            {
                hitman->RemoveAimTarget(0.0f, Glacier::ZIKCALLBACK{});
            }
            return true;
        }
        m_bFalling = false;
        hitman->m_CurrentStatusExtended &= ~0x400u;
        return false;
    }
    void ZHM3MovementFall::GotControl()
    {
        auto* hitman = Hitman();
        m_fDamagePerMeter = hitman->m_fFallingDamageMultiplier * hitman->m_fHitpointsMax * 0.0043478259f;
        m_fFallingTime = Glacier::g_pSysInterface->FrameTime;
        m_bHasControl = true;
        m_bLanding = false;
        m_fDamage = 0.0f;
        m_bHMisGoingToDie = false;
    }
    bool ZHM3MovementFall::TerminateControl(bool)
    { return !m_bHasControl || (Hitman()->m_CurrentStatus & 0x40000u) != 0; }
    void ZHM3MovementFall::CalcNewSpeed(const float* mat, const float*, float* wanted, float* turn)
    {
        const uint32_t status = Hitman()->m_CurrentStatus;
        const float rotation = std::fabs(Hitman()->m_fTurnSpeed * Hitman()->m_vTurnMultiplier.x * 0.017453292f);
        Glacier::vreset(wanted);
        Glacier::vreset(turn);
        if (!m_bFalling) return;
        if (status & 0x20) turn[1] = -rotation;
        else if (status & 0x40) turn[1] = rotation;
        if (status & 8) Glacier::vadd(wanted, wanted, mat + 6);
        else if (status & 0x10) Glacier::vsub(wanted, wanted, mat + 6);
        if (status & 1)
        {
            if (status & 4) Glacier::vadd(wanted, wanted, mat);
            else Glacier::vsub(wanted, wanted, mat);
        }
        Glacier::vsetlen(wanted, m_bLanding && static_cast<uint32_t>(m_eLanding) <= 1 ? 1.5f : 4.0f);
    }
    void ZHM3MovementFall::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    {
        const float damping = std::pow(0.800000011920929f, FrameDelta() * 60.0f);
        for (int i = 0; i < 3; ++i) speed[i] *= damping;
        CalcNewPosAndSpeed(mat, pos, newMat, newPos, speed);
        CheckCollision(mat, pos, newMat, newPos, speed);
    }
    void ZHM3MovementFall::GetAnims()
    {
        m_pFallAnim = GetAnimHeaderFromVariation(FindAnimHandle("/Hero_Generic/Fall"));
        m_pLandAnim = GetAnimHeaderFromVariation(FindAnimHandle("/Hero_Generic/JumpLand"));
        m_pLandSoftAnim = GetAnimHeaderFromVariation(FindAnimHandle("/Hero_Generic/JumpLandSoft"));
    }
    float ZHM3MovementFall::GetActiveAnim(Glacier::Animation::Header** header, const float*,
        const float*, const float*, const float* newPos, int&)
    {
        // PC 0x61FE60's x87 return paths: falling returns capped seconds;
        // landing returns normalized phase. The 0.04 multiplier is native.
        auto* hitman = Hitman();
        const auto now = Glacier::g_pSysInterface->FrameTime;
        if (m_bFalling)
        {
            if (hitman->GetGroundContact())
            {
                m_bFalling = false;
                m_bLanding = true;
                m_fLandingTime = now;
                const float height = m_fHeight - newPos[1];
                const float excess = height - 400.0f > 0.0f ? height - 400.0f : 0.0f;
                const float damage = excess * m_fDamagePerMeter;
                if (damage > 0.0f)
                {
                    if (hitman->m_fHitpoints - damage <= 0.0f)
                    { m_bHMisGoingToDie = true; m_fDamage = damage; }
                    else hitman->TakeDamageBase(damage);
                    m_eLanding = 0;
                }
                else m_eLanding = height < 150.0f ? 2 : 1;
                if (height > 1.0f) hitman->PlayFootStep(Glacier::ZLNKWHANDS::eRIGHT);
            }
            if (m_bFalling)
            {
                if (newPos[1] > m_fHeight) m_fHeight = newPos[1];
                *header = m_pFallAnim;
                const float seconds = static_cast<float>(now.secs - m_fFallingTime.secs) * 0.0009765625f;
                const float frames = m_pFallAnim ? static_cast<float>(m_pFallAnim->m_Frames - 1) : 1.0f;
                const float frame = seconds * 25.0f;
                return (frame > frames ? frames : frame) * 0.04f;
            }
        }
        if (!m_bLanding) return 0.0f;
        if (m_eLanding == 0) *header = m_pLandAnim;
        else if (m_eLanding == 1) *header = m_pLandSoftAnim;
        else if (m_eLanding == 3) *header = hitman->GetAnimHeaderFromHandleName("/Die/Die");
        else { m_bHasControl = false; return hitman->GetLastAnimPrc(); }
        const float seconds = static_cast<float>(now.secs - m_fLandingTime.secs) * 0.0009765625f;
        const float frames = *header ? static_cast<float>((*header)->m_Frames - 1) : 1.0f;
        if (seconds * 25.0f > frames && m_eLanding != 3)
        {
            if (m_bHMisGoingToDie) { m_eLanding = 3; m_fLandingTime = now; }
            else m_bHasControl = false;
        }
        else if (m_eLanding == 3 && seconds * 25.0f > 4.0f)
        {
            hitman->TakeDamageBase(m_fDamage);
            m_bHasControl = false;
        }
        const float phase = seconds / frames * 25.0f;
        return phase > 1.0f ? 1.0f : phase;
    }
}
