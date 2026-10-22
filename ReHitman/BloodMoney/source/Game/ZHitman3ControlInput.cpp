#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        constexpr float InputEpsilon = 0.0001220703125f;
        constexpr float FacingAlignment = 0.99996001f;
        Glacier::Action::ZHandle Stick1h("Stick1h"); // PC 0x9B1134
        Glacier::Action::ZHandle Stick1v("Stick1v"); // PC 0x9B1140
        Glacier::Action::ZHandle Stick2h("Stick2h"); // PC 0x9B114C
        Glacier::Action::ZHandle Stick2v("Stick2v"); // PC 0x9B1158
        Glacier::Action::ZHandle MoveVer("MoveVer"); // PC 0x9B1164
        Glacier::Action::ZHandle MoveHor("MoveHor"); // PC 0x9B1170
        Glacier::Action::ZHandle TurnHor("TurnHor"); // PC 0x9B117C
        Glacier::Action::ZHandle TurnVer("TurnVer"); // PC 0x9B1188
        Glacier::Action::ZHandle CrouchSneak("CrouchSneak");
        Glacier::Action::ZHandle LeanOutLeftShoot("LeanOutLeftShoot");
        Glacier::Action::ZHandle LeanOutRightShoot("LeanOutRightShoot");
        Glacier::Action::ZHandle LeanOutLeft("LeanOutLeft");
        Glacier::Action::ZHandle LeanOutRight("LeanOutRight");
        Glacier::Action::ZHandle Run("Run");
        Glacier::Action::ZHandle MovementIncrease("MovementIncrease");
        Glacier::Action::ZHandle MovementDecrease("MovementDecrease");
        Glacier::Action::ZHandle FireWeapon("FireWeapon");
        Glacier::Action::ZHandle FireWeapon2("FireWeapon2");
        Glacier::Action::ZHandle FireWeapon2b("FireWeapon2b");
        Glacier::Action::ZHandle ReloadWeapon("ReloadWeapon");
        Glacier::Action::ZHandle DropBody("DropBody");
        Glacier::Action::ZHandle CancelExit("CancelExit");
        Glacier::Action::ZHandle DropItem("DropItem");
        Glacier::Action::ZHandle ThrowItem("ThrowItem");
        Glacier::Action::ZHandle PickupItem("PickupItem");
        Glacier::Action::ZHandle UseAction("UseAction");
        Glacier::Action::ZHandle ToggleCamera("ToggleCamera");
        Glacier::Action::ZHandle CameraZoomIn("CameraZoomIn");
        Glacier::Action::ZHandle CameraZoomOut("CameraZoomOut");
        Glacier::Action::ZHandle CameraZoom("CameraZoom");

        int32_t InputHalfSecondDeadline(float time)
        {
            // PC converts to 64-bit ticks, then compares only the low signed 32 bits.
            const int64_t ticks = static_cast<int64_t>((static_cast<double>(time) + 0.5) * 1024.0);
            return static_cast<int32_t>(static_cast<uint32_t>(ticks));
        }

        ZHitman3* GetHitman()
        {
            return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        }

        Glacier::ZVector2 GetTurnSensitivity()
        {
            Glacier::g_pSysInterface->GetConfiguration();
            return {
                Glacier::CConfiguration::m_bInvertHorizontal[0]
                    ? -Glacier::CConfiguration::m_fMouseSpeed : Glacier::CConfiguration::m_fMouseSpeed,
                Glacier::CConfiguration::m_bInvertVertical[0]
                    ? -Glacier::CConfiguration::m_fMouseSpeed : Glacier::CConfiguration::m_fMouseSpeed};
        }

        void CheckZoomTurnFactor()
        {
            if (g_fHitmanControlZoomTurnFactor > 1.0f || g_fHitmanControlZoomTurnFactor < 0.1f)
                g_fHitmanControlZoomTurnFactor = 1.0f;
        }

        void ReadMouseMove(Glacier::ZVector2& move)
        {
            move.x = MoveHor.Analog();
            move.y = MoveVer.Analog();
            if (!GetHitman()->ZHM3InputControl::m_bActive)
                move = {};
        }

        void GetPolar(const Glacier::ZVector2& vector, float& length, float& angle)
        {
            const double magnitude = ::sqrt(static_cast<double>(vector.x) * vector.x
                + static_cast<double>(vector.y) * vector.y);
            length = static_cast<float>(magnitude);
            if (::fabs(magnitude) > InputEpsilon)
                angle = static_cast<float>(::atan2(vector.x / magnitude, vector.y / magnitude));
            else
                angle = 0.0f;
        }

        void GetNegatedCameraVector(Glacier::ZVector3& vector)
        {
            // PC 0x62D060 requires the main camera but tolerates a missing subcamera.
            auto* subCamera = GetHitman()->m_pCameraControl->m_pActiveSubCamera;
            if (subCamera)
            {
                subCamera->GetCameraRotVector(vector);
                vector.y = 0.0f;
                Glacier::vneg(vector);
            }
        }

        double GetForwardDot(const Glacier::ZVector3& direction)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::mreset(matrix.data);
            Glacier::ZVector3 position;
            GetHitman()->GetRootTM(matrix, position);
            return static_cast<double>(matrix.data[0]) * direction.x
                + static_cast<double>(matrix.data[1]) * direction.y + static_cast<double>(matrix.data[2]) * direction.z;
        }

        float ClampSpeed(float speed)
        {
            if (speed >= 0.0f)
                return speed <= 1.0f ? speed : 1.0f;
            return 0.0f;
        }

        float GetStickSpeed(float length, float nonRunningSpeed)
        {
            // PC 0x5ED330: dragging a body disables the running-speed ramp.
            if ((GetHitman()->m_CurrentStatus & 0x800u) != 0)
                return nonRunningSpeed;
            const double excess = static_cast<double>(length) - 0.60000002f;
            return ClampSpeed(static_cast<float>((excess > 0.0 ? excess : 0.0) * 2.5000002f));
        }
    }

    void ZHM3InputControl::UpdateBaseMovementsPC() // PC 0x6179B0
    {
        m_Movements.m_bLeanLeftShoot = LeanOutLeftShoot.Digital();
        m_Movements.m_bLeanRightShoot = LeanOutRightShoot.Digital();
        m_Movements.m_bLeanLeft = LeanOutLeft.Digital();
        m_Movements.m_bLeanRight = LeanOutRight.Digital();
        m_Movements.m_bCrouchSneak = CrouchSneak.Digital();
        m_Movements.m_bRun = Run.Digital();
        m_Movements.m_bMovementIncrease = MovementIncrease.Digital();
        m_Movements.m_bMovementDecrease = MovementDecrease.Digital();
    }

    void ZHM3InputControl::UpdateBaseMovementsConsole() // PC 0x617A80
    {
        m_Movements.m_bLeanLeftShoot = LeanOutLeftShoot.Digital();
        m_Movements.m_bLeanRightShoot = LeanOutRightShoot.Digital();
        m_Movements.m_bLeanLeft = LeanOutLeft.Digital();
        m_Movements.m_bLeanRight = LeanOutRight.Digital();
        m_Movements.m_bCrouchSneak = CrouchSneak.Digital();
        m_Movements.m_bMovementIncrease = false;
        m_Movements.m_bMovementDecrease = false;
    }

    void ZHM3InputControl::Update() // PC 0x617CD0, shared tail 0x617B10
    {
        m_Camera.m_bToggleCamera = ToggleCamera.Digital();
        m_Camera.m_bCameraZoomIn = CameraZoomIn.Digital();
        m_Camera.m_bCameraZoomOut = CameraZoomOut.Digital();
        m_Camera.m_bCameraZoom = CameraZoom.Digital();
        if (Glacier::g_pSysInterface->m_bUseGameController)
            UpdateBaseMovementsConsole();
        else
            UpdateBaseMovementsPC();

        const bool wasThrowing = m_bThrowItem;
        m_Weapons.m_bFire = FireWeapon.Digital();
        m_Weapons.m_bFire2 = FireWeapon2.Digital();
        if (!m_Weapons.m_bFire2)
            m_Weapons.m_bFire2 = FireWeapon2b.Digital();
        m_Weapons.m_bReload = ReloadWeapon.Digital();
        m_bDropBody = DropBody.Digital();
        m_bCancelExit = CancelExit.Digital();
        m_bDropItem = DropItem.Digital();
        m_bThrowItem = ThrowItem.Digital();
        m_bPickupItem = PickupItem.Digital();
        m_bUseAction = UseAction.Digital();

        if (!Glacier::g_pSysInterface->m_bUseGameController)
            return;

        auto* hitman = GetHitman();
        if (hitman)
        {
            if (hitman->IsInCutsequence())
                m_fCutSeqTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime);
            const int32_t deadline = InputHalfSecondDeadline(m_fCutSeqTime);
            if (m_fCutSeqTime == 0.0f || Glacier::g_pSysInterface->FrameTime.secs >= deadline)
                m_fCutSeqTime = 0.0f;
            else
            {
                m_bDropBody = false;
                m_bDropItem = false;
            }
        }

        if (!m_bThrowItem)
        {
            m_fThrowTime = 0.0f;
            return;
        }
        if (wasThrowing || m_fThrowTime != 0.0f)
        {
            const int32_t deadline = InputHalfSecondDeadline(m_fThrowTime);
            if (m_fThrowTime != 0.0f && Glacier::g_pSysInterface->FrameTime.secs > deadline)
            {
                m_bThrowItem = true;
                return;
            }
        }
        else
            m_fThrowTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime);
        m_bThrowItem = false;
    }

    ZHitman3ControlMouseStrafe::ZHitman3ControlMouseStrafe(ZHM3MovementControl* control)
        : ZHitman3ControlMouseBase(control)
    {
    }

    void ZHitman3ControlMouseStrafe::Update() // PC 0x62D830
    {
        UpdateTurn();
        UpdateMove();
    }

    void ZHitman3ControlMouseStrafe::SetHitmanMovementStatus() // PC 0x62CAA0
    {
        ZHitman3ControlBase::SetHitmanMovementStatus();
    }

    void ZHitman3ControlMouseStrafe::SetTurnSpeed(float speed) // PC 0x62CC80
    {
        const float delta = Glacier::g_pSysInterface->DeltaFrameTime;
        const float boundedDelta = delta > 1.0f ? 1.0f : delta < 0.001f ? 0.001f : delta;
        GetHitman()->m_fTurnSpeed = static_cast<float>(static_cast<double>(0.01f) / boundedDelta * speed);
    }

    void ZHitman3ControlMouseStrafe::GetCameraVector(Glacier::ZVector3& vector)
    {
        GetNegatedCameraVector(vector);
    }

    float ZHitman3ControlMouseStrafe::GetRecoilScaleX() { return 5.0f; } // PC 0x62CA80
    float ZHitman3ControlMouseStrafe::GetRecoilScaleY() { return 3.0f; } // PC 0x62CA90

    void ZHitman3ControlMouseStrafe::UpdateTurn() // PC 0x62CAB0
    {
        const auto sensitivity = GetTurnSensitivity();
        CheckZoomTurnFactor();
        Glacier::ZVector2 turn{
            TurnHor.Analog() * g_fHitmanControlZoomTurnFactor * sensitivity.x * 0.18000001f,
            TurnVer.Analog() * g_fHitmanControlZoomTurnFactor * sensitivity.y * 0.050000001f};
        g_fHitmanControlTurnX = TurnHor.Analog();
        g_fHitmanControlTurnY = TurnVer.Analog();
        if (!GetHitman()->ZHM3InputControl::m_bActive)
            turn = {};
        SetTurn(turn);
        // The native pop esi changes the stack offsets before the negative test:
        // both comparisons test the recoil-adjusted horizontal turn, not sensitivity.
        if (turn.x > InputEpsilon)
            GetHitman()->m_CurrentStatus |= 0x40u;
        else if (turn.x < -InputEpsilon)
            GetHitman()->m_CurrentStatus |= 0x20u;
    }

    void ZHitman3ControlMouseStrafe::UpdateMove() // PC 0x62CC20
    {
        ReadMouseMove(m_vMove);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 vector;
        CalcSetMoveSpeedFromVect(matrix, vector, m_vMove);
    }

    ZHitman3ControlMouse::ZHitman3ControlMouse(ZHM3MovementControl* control)
        : ZHitman3ControlMouseBase(control)
        , ZHitman3ControlTurnCalcFacingBase(control)
    {
        // PC 0x62CCF0 does not initialize the length/angle scratch fields.
    }

    void ZHitman3ControlMouse::Update() // PC 0x62D840
    {
        SetTurnSpeed(0.0f);
        ReadMouseMove(m_vMove);
        GetPolar(m_vMove, m_fMoveLength, m_fMoveAngle);
        if (m_fMoveLength >= 0.5f)
            m_fMoveLength = 0.5f;
        if (m_pControl->m_bDisableMovement)
        {
            m_vMove = {};
            m_fMoveLength = 0.0f;
        }
        UpdateTurn();
        if (g_iHitmanMouseUpdateCamera)
        {
            auto* subCamera = GetHitman()->m_pCameraControl->m_pActiveSubCamera;
            if (subCamera)
            {
                subCamera->UpdateInput();
                Glacier::ZVector2 turn{};
                SetTurn(turn);
            }
        }
    }

    void ZHitman3ControlMouse::UpdateTurn() // PC 0x62CD50
    {
        const auto sensitivity = GetTurnSensitivity();
        Glacier::ZVector2 turn{
            TurnHor.Analog() * sensitivity.x * 0.050000001f,
            TurnVer.Analog() * sensitivity.y * 0.050000001f};
        if (!GetHitman()->ZHM3InputControl::m_bActive)
            turn = {};
        SetTurn(turn);
    }

    void ZHitman3ControlMouse::SetTurn(Glacier::ZVector2& turn) // PC 0x62CF60 thunk
    {
        ZHitman3ControlBase::SetTurn(turn);
    }

    void ZHitman3ControlMouse::SetStrafeMovementStatus() // PC 0x62CE10
    {
        auto* hitman = GetHitman();
        if (m_vMove.y > InputEpsilon)
            hitman->m_CurrentStatus |= 1u;
        else if (m_vMove.y < -InputEpsilon)
            hitman->m_CurrentStatus |= 5u;
        if (m_vMove.x < -InputEpsilon)
            hitman->m_CurrentStatus |= 8u;
        else if (m_vMove.x > InputEpsilon)
            hitman->m_CurrentStatus |= 0x10u;
        Glacier::ZVector3 direction;
        GetCameraVector(direction);
        CalcFacing(direction, FacingAlignment);
    }

    void ZHitman3ControlMouse::UpdateIdleFacing() // PC 0x62CEB0
    {
        if (GetHitman()->IsAiming() || GetTurnHitmanFaceCameraDirection())
        {
            const float alignment = GetTurnHitmanFaceCameraDirection() ? 0.96600002f : -0.34202f;
            Glacier::ZVector3 direction;
            GetCameraVector(direction);
            if (GetForwardDot(direction) < alignment)
                CalcFacing(direction, FacingAlignment);
        }
    }

    void ZHitman3ControlMouse::SetHitmanMovementStatus() // PC 0x62D950
    {
        m_pControl->m_vMoveSpeed = Glacier::ZVector3(0.0f);
        if (m_pControl->m_bStrafeModeActive)
        {
            SetStrafeMovementStatus();
            return;
        }
        if (m_fMoveLength < InputEpsilon)
        {
            UpdateIdleFacing();
            return;
        }
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 vector;
        CalcSetMoveSpeedFromVect(matrix, vector, m_vMove);
        Glacier::ZVector3 direction = vector;
        Glacier::vneg(direction);
        if (m_pControl->m_bNoTurnStrafeMode)
        {
            SetNoTurnStrafeStatus(direction);
            return;
        }
        if (GetTurnHitmanFaceCameraDirection())
            AdjustFacingToMovement(m_vMove, direction);
        else if (!Glacier::vzero(vector))
            GetHitman()->m_CurrentStatus |= 1u;
        CalcFacing(direction, FacingAlignment);
        if (GetForwardDot(direction) < m_pControl->m_fTurnToWalkAngle)
            GetHitman()->m_CurrentStatus &= ~1u;
    }

    ZHitman3ControlConsoleStrafe::ZHitman3ControlConsoleStrafe(ZHM3MovementControl* control)
        : ZHitman3ControlBase(control)
    {
    }

    void ZHitman3ControlConsoleStrafe::SetTurn(Glacier::ZVector2& turn) // PC 0x62D0A0
    {
        const float multiplier = Glacier::g_pSysInterface->GetTimeMultiplier();
        const double scale = multiplier >= 1.0f ? 1.0 : 1.0 / multiplier;
        turn.x = static_cast<float>(scale * 2.5 * turn.x);
        ZHitman3ControlBase::SetTurn(turn);
    }

    void ZHitman3ControlConsoleStrafe::GetCameraVector(Glacier::ZVector3& vector)
    {
        GetNegatedCameraVector(vector);
    }

    void ZHitman3ControlConsoleStrafe::UpdateTurn() // PC 0x62DAB0
    {
        m_pControl->m_fMovementSpeedPrc = GetStickSpeed(m_fMoveLength, 0.60000002f);
        if (m_fTurnAngle > 0.78539819f && m_fTurnAngle < 2.3561945f)
            GetHitman()->m_CurrentStatus |= 0x40u;
        if (m_fTurnAngle < -0.78539819f && m_fTurnAngle > -2.3561945f)
            GetHitman()->m_CurrentStatus |= 0x20u;
        SetTurn(m_vStickTurn);
    }

    void ZHitman3ControlConsoleStrafe::Update() // PC 0x62E1A0 / 0x62CF70
    {
        m_vStickMove.x = Stick1h.Analog();
        m_vStickMove.y = Stick1v.Analog();
        if (!GetHitman()->ZHM3InputControl::m_bActive)
            m_vStickMove = {};
        GetPolar(m_vStickMove, m_fMoveLength, m_fMoveAngle);
        const auto sensitivity = GetTurnSensitivity();
        CheckZoomTurnFactor();
        m_vStickTurn.x = Stick2h.Analog() * g_fHitmanControlZoomTurnFactor * sensitivity.x;
        m_vStickTurn.y = Stick2v.Analog() * g_fHitmanControlZoomTurnFactor * sensitivity.y;
        g_fHitmanControlTurnX = Stick2h.Analog();
        g_fHitmanControlTurnY = Stick2v.Analog();
        if (!GetHitman()->ZHM3InputControl::m_bActive)
            m_vStickTurn = {};
        GetPolar(m_vStickTurn, m_fTurnLength, m_fTurnAngle);
        UpdateTurn();
        // Preserve the native asymmetric angular gates (including the negative
        // horizontal sector, which does not also test Stick1h's magnitude).
        if ((m_vStickMove.x > InputEpsilon && m_fMoveAngle > 0.39269909f && m_fMoveAngle < 2.7488937f)
            || (m_fMoveAngle < -0.39269909f && m_fMoveAngle > -2.7488937f))
            m_vMove.x = m_vStickMove.x;
        else
            m_vMove.x = 0.0f;
        if ((m_vStickMove.y > InputEpsilon && m_fMoveAngle < 1.1780972f && m_fMoveAngle > -1.1780972f)
            || m_fMoveAngle < -1.9634955f || m_fMoveAngle > 1.9634955f)
            m_vMove.y = -m_vStickMove.y;
        else
            m_vMove.y = 0.0f;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 vector;
        CalcSetMoveSpeedFromVect(matrix, vector, m_vMove);
    }

    ZHitman3ControlConsole::ZHitman3ControlConsole(ZHM3MovementControl* control)
        : ZHitman3ControlBase(control)
        , ZHitman3ControlTurnCalcFacingBase(control)
        , m_ttLastTurn(0)
    {
    }

    void ZHitman3ControlConsole::Update() // PC 0x62DBB0
    {
        m_vStickMove.x = Stick1h.Analog();
        m_vStickMove.y = -Stick1v.Analog();
        if (!GetHitman()->ZHM3InputControl::m_bActive)
            m_vStickMove = {};
        GetPolar(m_vStickMove, m_fMoveLength, m_fMoveAngle);
        m_vMove = m_vStickMove;
        m_pControl->m_fMovementSpeedPrc = GetStickSpeed(m_fMoveLength, 0.5f);
        UpdateTurn();
    }

    void ZHitman3ControlConsole::UpdateTurn() // PC 0x62D160
    {
        const auto sensitivity = GetTurnSensitivity();
        Glacier::ZVector2 turn{Stick2h.Analog() * sensitivity.x, Stick2v.Analog() * sensitivity.y};
        auto* hitman = GetHitman();
        if (!hitman->ZHM3InputControl::m_bActive
            && (!hitman->m_pCameraControl || hitman->m_pCameraControl->m_eActiveMode != eCameraMode_HideCloset))
            turn = {};
        SetTurn(turn);
    }

    void ZHitman3ControlConsole::SetTurn(Glacier::ZVector2& turn) // PC 0x62D3E0
    {
        turn.y *= 0.80000001f;
        ZHitman3ControlBase::SetTurn(turn);
    }

    void ZHitman3ControlConsole::UpdateIdleFacing() // PC 0x62D330
    {
        if (GetHitman()->IsAiming() || GetTurnHitmanFaceCameraDirection())
        {
            const float alignment = GetTurnHitmanFaceCameraDirection() ? 0.96600002f : -0.34202f;
            Glacier::ZVector3 direction;
            GetCameraVector(direction);
            if (GetForwardDot(direction) < alignment)
                CalcFacing(direction, FacingAlignment);
        }
    }

    void ZHitman3ControlConsole::SetStrafeMovementStatus() // PC 0x62DCE0
    {
        if (m_fMoveLength < InputEpsilon)
        {
            m_ttLastTurn.secs = 0;
            UpdateIdleFacing();
            return;
        }
        auto* hitman = GetHitman();
        if (m_fMoveAngle > -0.95993114f && m_fMoveAngle < 0.95993114f)
            hitman->m_CurrentStatus |= 1u;
        else if (m_fMoveAngle < -2.1816616f || m_fMoveAngle > 2.1816616f)
            hitman->m_CurrentStatus |= 5u;
        if (m_fMoveAngle >= 0.61086524f && m_fMoveAngle < 2.5307274f)
            hitman->m_CurrentStatus |= 0x10u;
        else if (m_fMoveAngle <= -0.61086524f && m_fMoveAngle > -2.5307274f)
            hitman->m_CurrentStatus |= 8u;
        auto* subCamera = hitman->m_pCameraControl->m_pActiveSubCamera;
        if (subCamera)
        {
            Glacier::ZVector3 direction;
            subCamera->GetCameraRotVector(direction);
            direction.y = 0.0f;
            CalcFacing(direction, FacingAlignment);
        }
    }

    void ZHitman3ControlConsole::SetHitmanMovementStatus() // PC 0x62E370
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 vector;
        CalcSetMoveSpeedFromVect(matrix, vector, m_vMove);
        if (m_pControl->m_bStrafeModeActive)
        {
            SetStrafeMovementStatus();
            return;
        }
        if (m_fMoveLength < InputEpsilon)
        {
            m_ttLastTurn.secs = 0;
            UpdateIdleFacing();
            return;
        }
        Glacier::ZVector3 direction = vector;
        Glacier::vneg(direction);
        if (m_pControl->m_bNoTurnStrafeMode)
        {
            SetNoTurnStrafeStatus(direction);
            return;
        }
        if (GetTurnHitmanFaceCameraDirection())
            AdjustFacingToMovement(m_vMove, direction);
        GetHitman()->m_CurrentStatus |= 1u;
        CalcFacing(direction, FacingAlignment);
        if (GetForwardDot(direction) < m_pControl->m_fTurnToWalkAngle)
            GetHitman()->m_CurrentStatus &= ~1u;
    }
}
