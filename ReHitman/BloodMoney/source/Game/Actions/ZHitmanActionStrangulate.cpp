#include <BloodMoney/Game/Actions/ZHitmanActionStrangulate.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    bool CheckWeaponActionSpace(ZHitman3& owner, bool reverse, bool side, bool diagonal);
    namespace
    {
        ZHM3MovementKillTargetAnimLineup* Movement(ZHitman3* owner)
        { return static_cast<ZHM3MovementKillTargetAnimLineup*>(owner->GetMovement(Glacier::HM3MC_KILLTARGETLINEUP)); }
        void Align(ZHM3MovementKillTargetAnimLineup& movement, float z)
        {
            Glacier::mreset(movement.m_mAlign);
            Glacier::vset(movement.m_vAlign, 0.0f, 0.0f, z);
            movement.m_bUseHitmanTargetAlign = true;
        }
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
        bool BodyPose(const ZHM3Actor& actor)
        { return static_cast<int>(actor.m_eBodyPosition) == 1 || static_cast<int>(actor.m_eBodyPosition) == 2; }
    }
    ZHitmanActionStrangulate::ZHitmanActionStrangulate(ZHitman3* owner, ZHM3ItemTemplateWeapon* weaponTemplate)
        : ZLnkAction(0x10000007), m_pOwner(owner), m_pWeaponTemplate(weaponTemplate), m_pActor(nullptr)
        , m_pAnimation(nullptr), m_pTighten(nullptr), m_pMiss(nullptr), m_StartTime(0), m_ReleaseTime(0), m_bFlag(false)
    {
        ZASSERT(owner);
        owner->m_bTighteningFiberWire = false;
    }
    const char* ZHitmanActionStrangulate::Name() const { return "ZHitmanActionStrangulate"; }
    bool ZHitmanActionStrangulate::CallBack() { return true; } // PC slot 3 -> 0x580400
    bool ZHitmanActionStrangulate::Execute()
    {
        ZASSERT(m_pTighten && m_pAnimation && m_pMiss);
        m_StartTime = Glacier::g_pSysInterface->FrameTime;
        m_iLastFrame = m_pTighten->m_Frames - 1;
        m_iState = 0;
        auto* item = m_pOwner->GetRHandItem();
        m_pOwner->SendCommand(item->GetRef(), Message("MSG_ACTIVATEPIANOWIRE"), nullptr);
        return true;
    }
    void ZHitmanActionStrangulate::Terminate()
    {
        m_pOwner->m_bTighteningFiberWire = false;
        if (m_iState == 2)
        {
            auto* item = m_pOwner->GetRHandItem();
            m_pOwner->SendCommand(item->GetRef(), Message("MSG_DEACTIVATEPIANOWIRE"), nullptr);
        }
        if (m_iState == 0 || m_iState == 2)
        {
            m_pOwner->m_Actions.m_bStrangulating = false;
            m_pOwner->m_Actions.m_bInjecting = false;
            m_pOwner->m_Actions.m_bPunching = false;
            m_pOwner->m_Actions.m_bPushing = false;
            m_pOwner->m_pCurrentVictim = nullptr;
        }
    }
    bool ZHitmanActionStrangulate::CanStrangle() const
    {
        if (!m_pActor) return false;
        auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        if (level && !level->OnHitmanMayStrangulateTarget(m_pActor)) return false;
        if (std::fabs(m_pActor->GetAngleToObject(m_pOwner->GetRef())) < 120.0f) return false;
        Glacier::ZMat3x3 hero, actor;
        Glacier::ZVector3 from, to;
        m_pOwner->GetRootTM(hero, from);
        m_pActor->GetRootTM(actor, to);
        Glacier::vsub(to, to, from);
        Glacier::vnorm(to);
        from = hero.XAxis();
        Glacier::vnorm(from);
        Glacier::vscalar(from, -1.0f);
        const float dot = from.x * to.x + from.y * to.y + from.z * to.z;
        return std::fabs(std::acos(dot) * 57.295776f) <= 45.0f;
    }
    bool ZHitmanActionStrangulate::IsHighTarget() const
    {
        if (!m_pActor) return false;
        Glacier::ZVector3 position;
        m_pActor->GetIKBonePos(m_pActor->HeadBoneIndex(), position);
        m_pActor->GetRootPoint(position);
        m_pOwner->GetLocalPoint(position);
        return position.y > 180.0f;
    }
    Glacier::Animation::Header* ZHitmanActionStrangulate::SelectNormalAnimation(const char*& targetName)
    {
        const char* costume = m_pActor->BaseGeom()->ParentGroup()->Name();
        if (!Glacier::striwcmp(costume ? costume : "<NONAME>", "assassincostumemale*"))
        { targetName = "/Die/Knife_Costume"; return m_pOwner->m_pAnimGarrot_Costume; }
        if (CheckWeaponActionSpace(*m_pOwner, false, false, false))
        { targetName = "/Die/Garotte_02"; return m_pOwner->m_pAnimGarrot_02; }
        if (CheckWeaponActionSpace(*m_pOwner, true, false, false))
        { targetName = "/Die/Garotte_01"; return m_pOwner->m_pAnimGarrot_01; }
        Glacier::Animation::Header* animation = nullptr;
        switch (m_pOwner->m_iStrangleCount)
        {
        case 0: targetName = "/Die/Garotte_01"; animation = m_pOwner->m_pAnimGarrot_01; break;
        case 1: targetName = "/Die/Garotte_02"; animation = m_pOwner->m_pAnimGarrot_02; break;
        case 2:
            if (CheckWeaponActionSpace(*m_pOwner, true, true, false))
            { targetName = "/Die/Garotte_01"; animation = m_pOwner->m_pAnimGarrot_01; }
            else
            { targetName = "/Die/Garotte_03"; animation = m_pOwner->m_pAnimGarrot_03; }
            break;
        default: break;
        }
        if (++m_pOwner->m_iStrangleCount > 2) m_pOwner->m_iStrangleCount = 0;
        return animation;
    }
    bool ZHitmanActionStrangulate::Update()
    {
        m_pOwner->m_bTighteningFiberWire = false;
        if (m_iState) return m_iState != 2;
        m_pOwner->m_bTighteningFiberWire = true;
        if (m_pOwner->IsInventoryItemUseBlocked())
        { m_iState = 2; return false; }
        if (m_pOwner->IsFiringWeapon())
        {
            auto* animation = m_pCrouchTighten && m_pOwner->IsCrouching(true) ? m_pCrouchTighten : m_pTighten;
            double fraction = (Glacier::g_pSysInterface->FrameTime.secs - m_StartTime.secs) * 0.0009765625
                / (static_cast<double>(m_iLastFrame) * 0.039999999);
            if (fraction >= 1.0) fraction = 1.0;
            m_pOwner->SetBoneFrameBlend(animation, static_cast<float>(fraction), m_pTighten->m_BlendFrames * 0.039999999f, false, 256);
            if (fraction > 0.5)
            {
                m_pOwner->m_Actions.m_bStrangulating = true;
                m_pOwner->m_pCurrentVictim = m_pActor;
            }
            return true;
        }
        m_pOwner->m_ttLastAttackTime = Glacier::g_pSysInterface->FrameTime;
        m_pActor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_pOwner->m_rNearestFrontEnemy));
        ZASSERT(!m_pActor || m_pActor->IsDerivedFrom<ZHM3Actor>());
        m_ReleaseTime = Glacier::g_pSysInterface->FrameTime;
        auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        const bool allowed = !level || level->CanHitmanFiberWireTarget(m_pActor);
        if (!m_pActor || !CanStrangle() || m_pActor->m_ActorSpeciesValue || m_pActor->IsSleeping()
            || m_pActor->m_Flags.m_bNearDeath || m_pActor->IsUnconscious() || !allowed)
        {
            m_iState = 2;
            m_iLastFrame = m_pMiss->m_Frames - 1;
            return false;
        }
        const bool quick = (m_pOwner->m_CurrentStatus & 0x70000000) || m_pActor->IsOnStairs();
        const bool frontBlocked = CheckWeaponActionSpace(*m_pOwner, false, false, false);
        const bool backBlocked = CheckWeaponActionSpace(*m_pOwner, true, false, false);
        bool blocked = frontBlocked | backBlocked;
        if (BodyPose(*m_pActor)) blocked = false;
        m_pActor->m_Flags.m_bLeaveBloodTrail = false;
        auto* movement = Movement(m_pOwner);
        movement->m_bForce3rdPersonOnEnter = true;
        const auto weaponTemplate = m_pWeaponTemplate->GetRef();
        if (BodyPose(*m_pActor))
        {
            if (static_cast<int>(m_pActor->m_eBodyPosition) == 2)
            {
                m_iState = 3;
                movement->m_bKillTarget = true;
                movement->ActivateMovement(m_pOwner->m_pAnimStrangleQuick, m_pActor, weaponTemplate,
                    static_cast<Glacier::Animation::Header*>(nullptr), ZHM3MovementKillTargetAnimLineup::eQuickRagdoll);
            }
            else
            {
                m_iState = 4;
                Align(*movement, -140.0f);
                movement->m_bKillTarget = true;
                movement->ActivateMovement(m_pOwner->m_pAnimGarrot_Chair, m_pActor, weaponTemplate,
                    m_pActor->GetAnimHeaderFromHandleName("/Die/Garotte_Sit"), ZHM3MovementKillTargetAnimLineup::eChair);
            }
        }
        else
        {
            bool needsQuick = quick || blocked;
            if (!needsQuick)
            {
                m_pAnimation = SelectNormalAnimation(m_psTargetAnimation);
                m_iState = 1;
                Align(*movement, -50.0f);
                if (movement->ActivateMovement(m_pAnimation, m_pActor, weaponTemplate,
                        m_psTargetAnimation, ZHM3MovementKillTargetAnimLineup::eNormal))
                {
                    m_pOwner->m_Actions.m_bStrangulating = true;
                    m_pOwner->m_pCurrentVictim = m_pActor;
                    return false;
                }
                needsQuick = true;
            }
            if (needsQuick)
            {
                m_iState = 3;
                const bool high = IsHighTarget();
                Align(*movement, -40.0f);
                movement->m_bKillTarget = true;
                movement->ActivateMovement(high ? m_pOwner->m_pAnimStrangleQuickHigh : m_pOwner->m_pAnimStrangleQuick,
                    m_pActor, weaponTemplate, static_cast<Glacier::Animation::Header*>(nullptr),
                    high ? ZHM3MovementKillTargetAnimLineup::eQuickHigh : ZHM3MovementKillTargetAnimLineup::eQuickRagdoll);
            }
        }
        m_pOwner->m_Actions.m_bStrangulating = true;
        m_pOwner->m_pCurrentVictim = m_pActor;
        return false;
    }
}
