#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Game/CEaseInOut.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <cmath>

namespace Hitman
{
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(float, g_fHitmanControlTurnX, 0x009B112C, 0.0f);
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(float, g_fHitmanControlTurnY, 0x009B1130, 0.0f);
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(float, g_fHitmanControlZoomTurnFactor, 0x00802B20, 1.0f);
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(int32_t, g_iHitmanMouseUpdateCamera, 0x00802B1C, 1);

    namespace
    {
        constexpr float InputEpsilon = 0.0001220703125f;

        ZHitman3* GetHitman()
        {
            return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        }

        // PC 0x5ED330 and 0x5ED070, respectively. The latter is distinct from
        // the existing IsCrouching(bool), whose native body is 0x5ECFF0.
        bool CanRun(const ZHitman3& hitman)
        {
            return (hitman.m_CurrentStatus & 0x800u) == 0;
        }

        bool HasCrouchSneakStatus(const ZHitman3& hitman)
        {
            return (hitman.m_CurrentStatusExtended & 0x180800u) != 0;
        }
    }

    ZHitman3ControlBase::ZHitman3ControlBase(ZHM3MovementControl* control)
        : m_pControl(control)
    {
        // Inlined by all four native concrete constructors.
        g_fHitmanControlTurnY = 0.0f;
        g_fHitmanControlTurnX = 0.0f;
        g_fHitmanControlZoomTurnFactor = 1.0f;
    }

    void ZHitman3ControlBase::Activate() {} // PC 0x4715C0

    // PC 0x62C470.
    void ZHitman3ControlBase::SetHitmanMovementStatus()
    {
        auto* hitman = GetHitman();
        const bool run = hitman->ZHM3InputControl::m_bActive
            && hitman->ZHM3InputControl::m_Movements.m_bRun && CanRun(*hitman);
        if (m_vMove.y > InputEpsilon)
        {
            hitman->m_CurrentStatus |= 1u;
            if (run)
                hitman->m_CurrentStatus |= 2u;
        }
        else if (m_vMove.y < -InputEpsilon)
        {
            hitman->m_CurrentStatus |= 5u;
            if (run)
                hitman->m_CurrentStatus |= 2u;
        }
        if (m_vMove.x < -InputEpsilon)
        {
            hitman->m_CurrentStatus |= 8u;
            if (run)
            {
                hitman->m_CurrentStatus |= 2u;
                if (::fabs(m_vMove.y) <= InputEpsilon)
                    hitman->m_CurrentStatusExtended |= 4u;
            }
        }
        if (m_vMove.x > InputEpsilon)
        {
            hitman->m_CurrentStatus |= 0x10u;
            if (run)
            {
                hitman->m_CurrentStatus |= 2u;
                if (::fabs(m_vMove.y) <= InputEpsilon)
                    hitman->m_CurrentStatusExtended |= 8u;
            }
        }
    }

    // PC 0x62C5E0. Recoil is applied even when the turn input itself is zero.
    void ZHitman3ControlBase::SetTurn(Glacier::ZVector2& turn)
    {
        if (ZHM3MovementControl::UseGameController())
        {
            const float length = ::sqrtf(turn.x * turn.x + turn.y * turn.y);
            auto* ease = m_pControl->m_pTurnEaseInOut;
            if (length == 0.0f)
                ease->m_bActive = false;
            else
            {
                turn.x *= ease->m_fValue;
                turn.y *= ease->m_fValue;
                ease->m_bActive = true;
            }
        }
        Glacier::ZVector2 recoil{GetRecoilScaleX(), GetRecoilScaleY()};
        if (ZHM3MovementControl::UseGameController())
        {
            recoil.x *= 0.5f;
            recoil.y *= 0.5f;
        }
        GetHitman()->ZHM3WeaponsControl::AddRecoil(turn, recoil);
        m_pControl->m_vTurn.x = m_pControl->m_vTurnMultiplier.x * turn.x;
        m_pControl->m_vTurn.y = m_pControl->m_vTurnMultiplier.y * turn.y;
        SetTurnSpeed(::fabsf(turn.x));
    }

    void ZHitman3ControlBase::SetTurnSpeed(float speed) // PC 0x62C710
    {
        GetHitman()->m_fTurnSpeed = speed;
    }

    float* ZHitman3ControlBase::GetMove() { return &m_vMove.x; } // PC 0x464F00

    bool ZHitman3ControlBase::GetTurnHitmanFaceCameraDirection() // PC 0x62C730
    {
        auto* hitman = GetHitman();
        return hitman->IsAiming() || hitman->CurrentLnkActionId() == 0x10000004u
            || m_pControl->m_bForceFaceCamera || hitman->m_pHumanShieldTarget;
    }

    void ZHitman3ControlBase::GetCameraVector(Glacier::ZVector3& vector) // PC 0x62C6C0
    {
        auto* camera = GetHitman()->m_pCameraControl;
        if (!camera)
            vector = Glacier::ZVector3(0.0f);
        else if (camera->m_pActiveSubCamera)
        {
            camera->m_pActiveSubCamera->GetCameraRotVector(vector);
            vector.y = 0.0f;
        }
    }

    // PC 0x62D670. The native direction transform is followed by normalization
    // and negation, so it intentionally discards the input vector's magnitude.
    void ZHitman3ControlBase::CalcSetMoveSpeedFromVect(
        Glacier::ZMat3x3& matrix, Glacier::ZVector3& vector, Glacier::ZVector2& input)
    {
        Glacier::ZVector3 camera;
        GetCameraVector(camera);
        Glacier::createmat(matrix.data, camera, nullptr);
        vector = Glacier::ZVector3(input.x, 0.0f, input.y);
        Glacier::vmmul(vector, matrix.data);
        Glacier::vnorm(vector);
        Glacier::vneg(vector);
        m_pControl->m_vMoveSpeed = vector;
    }

    void ZHitman3ControlBase::UpdateMovementSpeedMult() {} // PC 0x4715C0
    float ZHitman3ControlBase::GetRecoilScaleX() { return 1.0f; } // PC 0x483050
    float ZHitman3ControlBase::GetRecoilScaleY() { return 1.0f; } // PC 0x483050
    // All six native controller tables use nullsub_4 for these two slots.
    void ZHitman3ControlBase::LoadObject(Glacier::IInputSerializerStream&) {}
    void ZHitman3ControlBase::SaveObject(Glacier::IOutputSerializerStream&) {}

    ZHitman3ControlMouseBase::ZHitman3ControlMouseBase(ZHM3MovementControl* control)
        : ZHitman3ControlBase(control)
        , m_iMovementSpeedStep(0)
    {
    }

    void ZHitman3ControlMouseBase::Update() {} // PC 0x4715C0

    void ZHitman3ControlMouseBase::Activate() // PC 0x62CA50
    {
        m_iMovementSpeedStep = static_cast<int32_t>(m_pControl->GetMovementSpeedPrc() * 4.0);
        m_fWantedMovementSpeedPrc = 0.0f;
    }

    void ZHitman3ControlMouseBase::SetMovementSpeedPrc(float speed) // PC 0x62C2E0
    {
        if (speed >= 0.0f)
            m_pControl->m_fMovementSpeedPrc = speed <= 1.0f ? speed : 1.0f;
        else
            m_pControl->m_fMovementSpeedPrc = 0.0f;
    }

    void ZHitman3ControlMouseBase::UpdateMovementSpeedMult() // PC 0x62D6F0
    {
        auto* hitman = GetHitman();
        if (!CanRun(*hitman))
        {
            m_iMovementSpeedStep = 0;
            return;
        }
        const uint32_t extended = hitman->m_CurrentStatusExtended;
        const bool crouchMoving = (HasCrouchSneakStatus(*hitman)
                && (hitman->m_CurrentStatus & 0x1E01Fu) != 0 && (extended & 0x80000u) == 0)
            || (extended & 0x100000u) != 0;
        m_fWantedMovementSpeedPrc = !Glacier::g_pSysInterface->m_bUseGameController
            && ((hitman->ZHM3InputControl::m_bActive && hitman->ZHM3InputControl::m_Movements.m_bRun
                && !HasCrouchSneakStatus(*hitman)) || crouchMoving) ? 1.0f : 0.0f;
        float difference = static_cast<float>(m_fWantedMovementSpeedPrc - m_pControl->GetMovementSpeedPrc());
        if (difference > InputEpsilon)
            difference = static_cast<float>(static_cast<double>(difference) * Glacier::g_pSysInterface->DeltaFrameTime * 3.0);
        else if (difference < -InputEpsilon)
            difference = static_cast<float>(static_cast<double>(difference) * Glacier::g_pSysInterface->DeltaFrameTime * 8.0);
        SetMovementSpeedPrc(static_cast<float>(m_pControl->GetMovementSpeedPrc() + difference));
    }

    ZHitman3ControlTurnCalcFacingBase::ZHitman3ControlTurnCalcFacingBase(ZHM3MovementControl* control)
        : m_pHitman(control ? static_cast<ZHitman3*>(control) : nullptr)
    {
    }

    // PC 0x62C790. This mixin has no vptr; its sole field is the owner pointer.
    void ZHitman3ControlTurnCalcFacingBase::CalcFacing(Glacier::ZVector3& direction, float alignment)
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pHitman->GetRootTM(matrix, position);
        Glacier::vnorm(direction);
        const double forwardDot = static_cast<double>(matrix.data[0]) * direction.x
            + static_cast<double>(matrix.data[1]) * direction.y + static_cast<double>(matrix.data[2]) * direction.z;
        const float dot = static_cast<float>(forwardDot);
        if (forwardDot >= alignment)
        {
            m_pHitman->m_fTurnSpeed = 0.0f;
            return;
        }
        const float angle = dot > 1.0f ? 0.0f : dot < -1.0f ? 3.1415927f : ::acosf(dot);
        Glacier::ZVector3 cross;
        Glacier::vcross(cross, matrix.data, direction);
        m_pHitman->m_CurrentStatus |= cross.y > 0.0f ? 0x40u : 0x20u;
        float turnSpeed = angle * 6.2831855f;
        if (cross.y > 0.0f)
            turnSpeed = -turnSpeed;
        m_pHitman->m_fTurnSpeed = turnSpeed;
        if (dot < -0.38268343f && !m_pHitman->IsAiming())
            m_pHitman->m_CurrentStatusExtended |= turnSpeed > 0.0f ? 0x4000u : 0x8000u;
        else if (dot < 0.38266999f)
            m_pHitman->m_CurrentStatusExtended |= turnSpeed >= InputEpsilon ? 0x10000u : 0x20000u;
    }

    void ZHitman3ControlTurnCalcFacingBase::AdjustFacingToMovement(
        const Glacier::ZVector2& input, Glacier::ZVector3& direction) // PC 0x62C950
    {
        float angle = Glacier::GetAngle(input.y, -input.x);
        if (angle > 3.1415927f)
            angle = angle - 3.1415927f - 3.1415927f;
        const float absoluteAngle = ::fabsf(angle);
        if (absoluteAngle <= 0.78539819f)
            m_pHitman->m_CurrentStatus |= 1u;
        if (absoluteAngle >= 2.3561945f)
        {
            Glacier::vneg(direction);
            m_pHitman->m_CurrentStatus |= 5u;
        }
        if (angle > 0.78539819f && angle < 2.3561945f)
        {
            const float x = direction.x;
            direction.x = direction.z;
            direction.z = -x;
            m_pHitman->m_CurrentStatus |= 8u;
        }
        else if (angle < -0.78539819f && angle > -2.3561945f)
        {
            const float x = direction.x;
            direction.x = -direction.z;
            direction.z = x;
            m_pHitman->m_CurrentStatus |= 0x10u;
        }
    }

    void ZHitman3ControlTurnCalcFacingBase::SetNoTurnStrafeStatus(
        const Glacier::ZVector3& direction) // PC 0x62D220
    {
        auto* hitman = GetHitman();
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position, cross;
        hitman->GetRootTM(matrix, position);
        const float dot = matrix.data[0] * direction.x + matrix.data[1] * direction.y + matrix.data[2] * direction.z;
        Glacier::vcross(cross, matrix.data, direction);
        if (dot > 0.38266999f)
            hitman->m_CurrentStatus |= 1u;
        else if (dot < -0.38268343f)
            hitman->m_CurrentStatus |= 5u;
        if (dot < 0.92390001f && dot > -0.9238795f)
            hitman->m_CurrentStatus |= cross.y > 0.0f ? 0x10u : 8u;
    }
}
