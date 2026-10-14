#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace ShieldProperties
    {
        using namespace Glacier::RTP;
        static ZDataProperty<bool> ReloadFocal{{nullptr, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZHM3MovementHumanShield, m_bReloadFocalStackPushed)};
        static ZDataProperty<bool> Resume{{ReloadFocal, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZHM3MovementHumanShield, m_bTerminateResumeFromZombieState)};
        static ZDataProperty<bool> Center{{Resume, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZHM3MovementHumanShield, m_bCenterHitmanToCamera)};
        static ZDataProperty<float> TargetPhase{{Center, nullptr, 2}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZHM3MovementHumanShield, m_fTargetAnimPrc)};
        static ZDataProperty<float> AmbientPhase{{TargetPhase, nullptr, 2}, &VirtualTables::Data_float,
            CLASS_PROPERTY(ZHM3MovementHumanShield, m_fAmbientAnimPrc)};
        static void ExchangeTarget(ZDataProperty<ZHM3Actor*>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& owner = static_cast<ZHM3MovementHumanShield&>(object);
            Glacier::ZGEOM* target = owner.m_pTarget;
            stream.Exchange(property->m_Node.m_Name, target);
            ZASSERT(!target || target->IsDerivedFrom<ZHM3Actor>());
            owner.m_pTarget = static_cast<ZHM3Actor*>(target);
        }
        static tVirtualTable<ZDataProperty<ZHM3Actor*>> TargetTable{ExchangeTarget, ExchangeTarget};
        static ZDataProperty<ZHM3Actor*> Target{{AmbientPhase, nullptr, 2}, &TargetTable, nullptr};
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementHumanShield, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{ShieldProperties::Target, &ZHM3MovementBaseMove::Info, nullptr}));
    namespace
    {
        void CopyTransform(const float* mat, const float* pos, float* newMat, float* newPos)
        { std::memcpy(newMat, mat, sizeof(float) * 9); std::memcpy(newPos, pos, sizeof(float) * 3); }
        void PushFocal(ZHitman3* hitman, float value)
        {
            auto* camera = hitman->m_pCameraControl->m_pCameraConsole;
            ZASSERT(camera->m_nFocalStackCount < 5);
            camera->m_afFocalLenStack[camera->m_nFocalStackCount++] = value;
        }
        void PopFocal(ZHitman3* hitman)
        {
            auto* camera = hitman->m_pCameraControl->m_pCameraConsole;
            ZASSERT(camera->m_nFocalStackCount > 0 && camera->m_nFocalStackCount <= 5);
            --camera->m_nFocalStackCount;
        }
        float TurnAngle(ZHitman3* hitman)
        { return std::fabs(hitman->m_fTurnSpeed * hitman->m_vTurnMultiplier.x * 0.017453292f); }
        Glacier::Animation::Header* VictimAnim(ZHM3Actor* actor, const char* name)
        {
            const auto handle = actor->GetAnimVariationHandle(name);
            return actor->GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(actor->m_iAnimVariationFlags),
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        }
        void VictimFrame(ZHM3Actor* target, Glacier::Animation::Header* animation, float phase)
        {
            target->ResetFrameAnims();
            target->SetBoneFrameBlend(animation, phase, animation->m_BlendFrames * 0.04f, false, 0);
        }
    }
    ZHM3MovementHumanShield::ZHM3MovementHumanShield(ZHitman3* hitman, uint32_t type)
        : ZHM3MovementBaseMove(hitman, type), m_pTarget(nullptr), m_bCenterHitmanToCamera(false)
    {
        Glacier::ZAnimVariationDefs* variations[]{&m_StandAmbient, &m_AnimAimTurnRight,
            &m_AnimAimTurnLeft, &m_AnimAimWalkForward, &m_AnimKnockoutTarget};
        for (auto* variation : variations)
        {
            variation->m_hAnim.iIndex = -1;
            variation->m_pHeader = nullptr;
            variation->SetAnimProperties();
        }
        GetAnims(); // PC 0x627BF0 resolves these immediately, before the first ClassInit2.
    }
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementHumanShield::GetProperties() const { return Info; }
    void ZHM3MovementHumanShield::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        int32_t status = m_eStatus;
        stream.Exchange("m_eStatus", status);
        m_eStatus = static_cast<EStatus>(status);
    }
    bool ZHM3MovementHumanShield::WantControl(const float*, const float*, const float*)
    {
        auto* hitman = Hitman();
        if (!(hitman->m_CurrentStatusExtended & 0x2000u)) return false;
        bool grounded = hitman->GetGroundContact();
        if (!grounded)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 center{};
            hitman->GetRootCenter(matrix, center);
            Glacier::COLI collision;
            collision.lp = center;
            collision.ln = Glacier::ZVector3(0.0f, -180.0f, 0.0f);
            collision.m_bBothSides = true;
            grounded = Glacier::ZROOT->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, -1, true, true);
        }
        if (grounded) return static_cast<int>(hitman->m_pHumanShieldTarget->GetActorState()) == 1;
        Glacier::ZVector3 position{};
        hitman->GetRootPoint(position);
        hitman->m_pHumanShieldTarget->OnPushed(position.Get(), true, true);
        return false;
    }
    void ZHM3MovementHumanShield::GotControl()
    {
        auto* hitman = Hitman();
        m_pTarget = hitman->m_pHumanShieldTarget;
        m_fTargetAnimPrc = 0.0f;
        m_fAmbientAnimPrc = 0.0f;
        PushFocal(hitman, 100.0f);
        hitman->SetMovePoolWeight(2.0f);
        m_eStatus = eNormal;
        m_bTerminateResumeFromZombieState = true;
        hitman->m_Flags.m_bHumanShieldAimModeActive = true;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = true;
        m_bReloadFocalStackPushed = false;
    }
    void ZHM3MovementHumanShield::RemoveControl()
    {
        auto* hitman = Hitman();
        PopFocal(hitman);
        if (m_bReloadFocalStackPushed) PopFocal(hitman);
        hitman->OnFirstPersonModeForceThirdPersonModeLeave();
        if (m_bTerminateResumeFromZombieState) m_pTarget->SendCommand(2353, nullptr, nullptr);
        hitman->SetMovePoolWeight(1.0f);
        hitman->m_Flags.m_bHumanShieldAimModeActive = false;
        hitman->m_ttLastAttackTime = Glacier::g_pSysInterface->FrameTime;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = false;
    }
    bool ZHM3MovementHumanShield::TerminateControl(bool)
    {
        auto* hitman = Hitman();
        hitman->m_CurrentStatusExtended &= ~0x2000u;
        hitman->SetHumanShieldTarget(nullptr);
        hitman->m_Flags.m_bHumanShieldAimModeActive = false;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = false;
        return true;
    }
    void ZHM3MovementHumanShield::CalcNewSpeed(const float* mat, const float*, float* wanted, float* turn)
    {
        auto* hitman = Hitman();
        const uint32_t status = hitman->m_CurrentStatus;
        Glacier::vreset(wanted);
        Glacier::vreset(turn);
        Glacier::ZVector3 input{};
        const float angle = TurnAngle(hitman);
        m_pActiveAnim = nullptr;
        if (status & 0x20) { turn[1] = -angle; m_pActiveAnim = &m_Animations[13]; }
        else if (status & 0x40) { turn[1] = angle; m_pActiveAnim = &m_Animations[14]; }
        if (status & 8) { m_pActiveAnim = &m_Animations[9]; Glacier::vadd(input, input, mat + 6); }
        else if (status & 0x10) { m_pActiveAnim = &m_Animations[10]; Glacier::vsub(input, input, mat + 6); }
        if (status & 1)
        {
            if (status & 4) { m_pActiveAnim = &m_Animations[8]; Glacier::vadd(input, input, mat); }
            else { m_pActiveAnim = hitman->IsAiming() ? &m_AnimAimWalkForward : &m_Animations[7]; Glacier::vsub(input, input, mat); }
        }
        if (!(status & 0x79u)) m_pActiveAnim = &m_StandAmbient;
        const auto value = hitman->IsFirstPersonCamera() ? input : hitman->m_vMoveSpeed;
        std::memcpy(wanted, value.Get(), sizeof(float) * 3);
        Glacier::vsetlen(wanted, m_pActiveAnim ? m_pActiveAnim->m_fSpeed * 1.2f : 1.0f);
    }
    float ZHM3MovementHumanShield::GetActiveAnim(Glacier::Animation::Header** header,
        const float* mat, const float* pos, const float* newMat, const float* newPos, int&)
    {
        if (m_eStatus >= eEnterAim && m_eStatus <= eTurnRightAim) return GetActiveAnimAimMode(header);
        if (m_eStatus >= eReloadDown && m_eStatus <= eReloadUp) return GetActiveAnimReload(header);
        if (m_eStatus == eKnockout)
        {
            Hitman()->m_Flags.m_bHumanShieldAimModeActive = false;
            *header = m_AnimKnockoutTarget.m_pHeader;
            m_fAnimPrc += FrameDelta() * 25.0f / static_cast<float>((*header)->m_Frames - 1);
            if (m_fAnimPrc >= 1.0f)
            {
                m_eStatus = eNormal;
                Hitman()->m_CurrentStatusExtended &= ~0x2000u;
                Hitman()->SetHumanShieldTarget(nullptr);
                m_pTarget->SendCommand(2349, nullptr, nullptr);
            }
            VictimFrame(m_pTarget, VictimAnim(m_pTarget, "/Human_Shield/KnockOut"), m_fAnimPrc);
            return m_fAnimPrc;
        }
        if (!m_pActiveAnim) return 0.0f;
        *header = m_pActiveAnim->m_pHeader;
        if (*header == m_Animations[13].m_pHeader || *header == m_Animations[14].m_pHeader)
        {
            m_fAnimPrc = std::fmod(m_fAnimPrc + TurnAngle(Hitman()), 1.0f);
            if (m_fAnimPrc < 0.0f) m_fAnimPrc += 1.0f;
        }
        else UpdateAnimPrc(*header, m_pActiveAnim->m_vMovement.Get(), mat, pos, newMat, newPos);
        float phase = m_fAnimPrc;
        const char* victimName;
        if (*header == m_Animations[7].m_pHeader || *header == m_AnimAimWalkForward.m_pHeader) victimName = "/Human_Shield/Walk_Forward";
        else if (*header == m_Animations[8].m_pHeader) victimName = "/Human_Shield/Walk_Backwards";
        else if (*header == m_Animations[13].m_pHeader) victimName = "/Human_Shield/Turn_Left_90";
        else if (*header == m_Animations[14].m_pHeader) victimName = "/Human_Shield/Turn_Right_90";
        else if (*header == m_Animations[10].m_pHeader) victimName = "/Human_Shield/Walk_Right";
        else if (*header == m_Animations[9].m_pHeader) victimName = "/Human_Shield/Walk_Left";
        else
        {
            m_fAmbientAnimPrc = std::fmod(m_fAmbientAnimPrc + FrameDelta() * 25.0f
                / static_cast<float>((*header)->m_Frames - 1), 1.0f);
            phase = m_fAmbientAnimPrc;
            victimName = "/Human_Shield/Ambient";
        }
        auto* victimAnimation = VictimAnim(m_pTarget, victimName);
        m_pTarget->ResetFrameAnims();
        if (victimAnimation) m_pTarget->SetBoneFrameBlend(victimAnimation, phase,
            victimAnimation->m_BlendFrames * 0.04f, false, 0);
        return phase;
    }
    float ZHM3MovementHumanShield::GetActiveAnimAimMode(Glacier::Animation::Header** header)
    {
        // PC 0x620A60 really begins with INT3; this is not a missing-body guard.
        ZASSERT(false);
        const bool moving = (Hitman()->m_CurrentStatus & 0x19u) != 0;
        Glacier::Animation::Header* victimAnimation = nullptr;
        const float step = FrameDelta() * 25.0f;
        if (m_eStatus == eEnterAim || m_eStatus == eExitAim)
        {
            *header = m_pAnimEnterAimMode;
            victimAnimation = VictimAnim(m_pTarget, "/Human_Shield/Aim_Start");
            const float delta = step / static_cast<float>((*header)->m_Frames - 1);
            m_fAnimPrc += m_eStatus == eExitAim && moving ? -delta : delta;
            if (m_fAnimPrc >= 1.0f)
            { m_fAnimPrc = 1.0f; m_eStatus = eStandAim; Hitman()->m_Flags.m_bHumanShieldAimModeActive = true; }
            else if (m_eStatus == eExitAim && m_fAnimPrc <= 0.0f)
            { m_fAnimPrc = 0.0f; m_eStatus = eNormal; Hitman()->m_Flags.m_bHumanShieldAimModeActive = false; }
        }
        else if (m_eStatus == eStandAim)
        {
            *header = m_pAnimExitAimMode;
            m_fAnimPrc = 1.0f;
            victimAnimation = VictimAnim(m_pTarget, "/Human_Shield/Aim_Start");
        }
        else if (m_eStatus == eTurnLeftAim || m_eStatus == eTurnRightAim)
        {
            const bool left = m_eStatus == eTurnLeftAim;
            *header = left ? m_AnimAimTurnLeft.m_pHeader : m_AnimAimTurnRight.m_pHeader;
            victimAnimation = VictimAnim(m_pTarget, left ? "/Human_Shield/Turn_Left_90" : "/Human_Shield/Turn_Right_90");
            m_fAnimPrc += TurnAngle(Hitman());
            const float end = static_cast<float>((*header)->m_Frames - 1);
            if (m_fAnimPrc > end) m_fAnimPrc = end;
            if (m_fAnimPrc >= 1.0f) { m_fAnimPrc = 1.0f; m_eStatus = eStandAim; }
        }
        if (m_eStatus != eStandAim) VictimFrame(m_pTarget, victimAnimation, m_fAnimPrc);
        return m_fAnimPrc;
    }
    float ZHM3MovementHumanShield::GetActiveAnimReload(Glacier::Animation::Header** header)
    {
        Glacier::Animation::Header* victimAnimation = nullptr;
        if (m_eStatus == eReloadDown) { *header = m_pAnimReloadDown; victimAnimation = VictimAnim(m_pTarget, "/Human_Shield/Reload_Down"); }
        else if (m_eStatus == eReload)
        {
            victimAnimation = VictimAnim(m_pTarget, "/Human_Shield/Reload_Down");
            VictimFrame(m_pTarget, victimAnimation, 0.99987793f);
            if (Hitman()->CurrentLnkActionId() != 13) { m_eStatus = eReloadUp; m_fAnimPrc = 0.0f; return 0.99987793f; }
            *header = m_pAnimReloadAmbient;
        }
        else if (m_eStatus == eReloadUp) { *header = m_pAnimReloadUp; victimAnimation = VictimAnim(m_pTarget, "/Human_Shield/Reload_Up"); }
        m_fAnimPrc += FrameDelta() * 25.0f / static_cast<float>((*header)->m_Frames - 1);
        if (m_fAnimPrc >= 1.0f)
        {
            if (m_eStatus == eReloadDown)
            {
                m_eStatus = eReload;
                Hitman()->ReloadWeapon(Hitman()->GetRHandWeapon(), true);
                m_fAnimPrc = 0.99987793f;
            }
            else if (m_eStatus == eReload) m_fAnimPrc = std::fmod(m_fAnimPrc, 1.0f);
            else if (m_eStatus == eReloadUp)
            {
                m_eStatus = eNormal;
                m_fAnimPrc = 0.99987793f;
                PopFocal(Hitman());
                Hitman()->m_Flags.m_bHumanShieldAimModeActive = true;
                m_bReloadFocalStackPushed = false;
            }
        }
        if (m_eStatus != eReload) VictimFrame(m_pTarget, victimAnimation, m_fAnimPrc);
        return m_fAnimPrc;
    }
    void ZHM3MovementHumanShield::ActivateReload()
    {
        if (m_eStatus == eNormal || (m_eStatus > eExitAim && m_eStatus <= eTurnRightAim))
        {
            m_eStatus = eReloadDown;
            m_fAnimPrc = 0.0f;
            Hitman()->m_Flags.m_bHumanShieldAimModeActive = false;
            PushFocal(Hitman(), 150.0f);
            m_bReloadFocalStackPushed = true;
        }
    }
    void ZHM3MovementHumanShield::UpdateCrossHairStatus()
    {
        auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD;
        switch (m_eStatus)
        {
        case eNormal: case eEnterAim: case eStandAim: case eTurnLeftAim: case eTurnRightAim:
            osd->m_bForceHideCrosshair = false; break;
        case eExitAim: case eKnockout: case eReloadDown: case eReload: case eReloadUp:
            osd->m_bForceHideCrosshair = true;
            Hitman()->m_Flags.m_bHumanShieldAimModeActive = false; break;
        }
    }
    void ZHM3MovementHumanShield::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    {
        UpdateCrossHairStatus();
        if (m_eStatus == eKnockout)
        { GetAnimGroundMovementAtPrc(m_AnimKnockoutTarget.m_pHeader, mat, pos, newMat, newPos, speed, true); return; }
        if (m_eStatus == eNormal) ZHM3MovementBaseMove::Move(mat, pos, newMat, newPos, speed);
        else if (m_eStatus == eEnterAim || m_eStatus == eExitAim || IsReloading()) CopyTransform(mat, pos, newMat, newPos);
        else if (m_eStatus >= eStandAim && m_eStatus <= eTurnRightAim) MoveHumanShieldAim(mat, pos, newMat, newPos, speed);
        auto* target = Hitman()->m_pHumanShieldTarget;
        Glacier::ZMat3x3 matrix;
        std::memcpy(matrix.data, newMat, sizeof(matrix.data));
        Glacier::ZVector3 position(newPos);
        SubtractCenterOffset(position);
        target->MoveToMatPos(matrix.data, position.Get());
        target->m_pkBoid->m_Tracker = position;
    }
    void ZHM3MovementHumanShield::MoveHumanShieldAim(const float* mat, const float* pos,
        float* newMat, float* newPos, float* speed)
    {
        const uint32_t status = Hitman()->m_CurrentStatus;
        if (((status & 0x19u) && m_eStatus == eStandAim) || m_eStatus == eExitAim)
        {
            Hitman()->m_Flags.m_bHumanShieldAimModeActive = false;
            m_eStatus = eExitAim;
            CopyTransform(mat, pos, newMat, newPos);
            return;
        }
        auto* camera = Hitman()->m_pCameraControl->m_pActiveSubCamera;
        if (!camera) return;
        Glacier::ZVector3 direction;
        camera->GetCameraRotVector(direction);
        direction.y = 0.0f;
        if (m_eStatus == eStandAim)
        {
            if (!m_bCenterHitmanToCamera)
            {
                const float dot = direction.z * mat[2] + direction.x * mat[0];
                if (std::acos(dot) * 57.295776f > 90.0f) m_bCenterHitmanToCamera = true;
                std::memcpy(newMat, mat, sizeof(float) * 9);
            }
        }
        else if (m_eStatus > eStandAim && m_eStatus <= eTurnRightAim)
            GetAnimGroundMovementAtPrc(m_eStatus == eTurnLeftAim ? m_AnimAimTurnLeft.m_pHeader : m_AnimAimTurnRight.m_pHeader,
                mat, pos, newMat, newPos, speed, true);
        if (m_bCenterHitmanToCamera)
        {
            Glacier::ZVector3 facing;
            Glacier::vangpul(facing, mat, direction, FrameDelta() * 25.0f * 0.34906587f);
            facing.y = 0.0f;
            Glacier::createmat(newMat, facing, nullptr);
            Glacier::vcross(newMat, newMat + 6, newMat + 3);
            Glacier::vnorm(newMat);
            Glacier::vcross(newMat + 6, newMat + 3, newMat);
            Glacier::vnorm(newMat + 6);
            Glacier::vcross(newMat + 3, newMat, newMat + 6);
            if (std::acos(Glacier::vdot(direction, newMat)) * 57.295776f < 5.0f) m_bCenterHitmanToCamera = false;
        }
        std::memcpy(newPos, pos, sizeof(float) * 3);
    }
    void ZHM3MovementHumanShield::GetAnims()
    {
        auto resolve = [this](Glacier::ZAnimVariationDefs& variation, const char* name)
        {
            variation.m_hAnim = FindAnimHandle(name);
            variation.m_pHeader = variation.m_hAnim.IsValid() ? GetAnimHeaderFromVariation(variation.m_hAnim) : nullptr;
            variation.SetAnimProperties();
        };
        resolve(m_Animations[7], "/Human_Shield/Walk_Forward");
        resolve(m_Animations[8], "/Human_Shield/Walk_Backwards");
        resolve(m_Animations[9], "/Human_Shield/Walk_Left");
        resolve(m_Animations[10], "/Human_Shield/Walk_Right");
        resolve(m_Animations[13], "/Human_Shield/Turn_Left_90");
        resolve(m_Animations[14], "/Human_Shield/Turn_Right_90");
        resolve(m_StandAmbient, "/Human_Shield/Ambient");
        resolve(m_AnimAimWalkForward, "/Human_Shield/Walk_Forward");
        resolve(m_AnimAimTurnRight, "/Human_Shield/Turn_Right_90");
        resolve(m_AnimAimTurnLeft, "/Human_Shield/Turn_Left_90");
        resolve(m_AnimKnockoutTarget, "/Human_Shield/KnockOut");
        m_pAnimEnterAimMode = Hitman()->GetAnimHeaderFromHandleName("/Human_Shield/Aim_Start");
        m_pAnimExitAimMode = Hitman()->GetAnimHeaderFromHandleName("/Human_Shield/Aim_Start");
        m_pAnimReloadDown = Hitman()->GetAnimHeaderFromHandleName("/Human_Shield/Reload_Down");
        m_pAnimReloadUp = Hitman()->GetAnimHeaderFromHandleName("/Human_Shield/Reload_Up");
        m_pAnimReloadAmbient = Hitman()->GetAnimHeaderFromHandleName("/Human_Shield/Reload_Ambient");
    }
}
