#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/CEaseInOut.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementPrimaryMove.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatus, 0x3D8);
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusExtended, 0xB64);
    RE_VERIFY_OFFSET(ZHitman3, m_LastStatusExtended, 0xB68);
    RE_VERIFY_OFFSET(ZHitman3, m_ttCrouchSneakStartTime, 0xF94);
    RE_VERIFY_OFFSET(ZHitman3, m_Actions, 0x102C);
    RE_VERIFY_OFFSET(ZHitman3, m_ForceFlags, 0x1048);
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusBuffer, 0x121C);
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusExtendedBuffer, 0x1258);
    RE_VERIFY_OFFSET(ZHitman3, m_bTighteningFiberWire, 0x1439);
    RE_VERIFY_OFFSET(ZHitman3, m_bAutoCrouchWhenTighteningFiberWire, 0x143B);

    namespace
    {
        // PC 0x62D400. The off transition runs at twice the on-transition rate.
        void UpdateTurnEase(CEaseInOut& ease)
        {
            const float target = ease.m_bActive ? ease.m_fValueOn : ease.m_fValueOff;
            if (::fabs(static_cast<double>(ease.m_fValue) - target) < 0.0001220703125)
                return;

            double step = static_cast<double>(Glacier::g_pSysInterface->DeltaFrameTime) * ease.m_fDiff;
            const bool offBelowOn = ease.m_fValueOff < ease.m_fValueOn;
            if (ease.m_bActive)
            {
                if (!offBelowOn)
                    step = -step;
            }
            else
            {
                step += step;
                if (offBelowOn)
                    step = -step;
            }

            const float next = static_cast<float>(ease.m_fValue + step);
            // Keep the native comparison order, including its endpoint choices.
            if (offBelowOn)
            {
                const float upper = next < ease.m_fValueOn ? next : ease.m_fValueOn;
                if (!(upper > ease.m_fValueOff))
                    ease.m_fValue = ease.m_fValueOff;
                else
                    ease.m_fValue = next < ease.m_fValueOn ? next : ease.m_fValueOn;
            }
            else
            {
                const float upper = next < ease.m_fValueOff ? next : ease.m_fValueOff;
                if (!(upper > ease.m_fValueOn))
                    ease.m_fValue = ease.m_fValueOn;
                else
                    ease.m_fValue = next < ease.m_fValueOff ? next : ease.m_fValueOff;
            }
        }


        // PC 0x5EB1E0; an unordered input follows the negative-input branch.
        void SetMovementSpeedPrc(ZHM3MovementControl& control, float value)
        {
            if (value >= 0.0f)
                control.m_fMovementSpeedPrc = value <= 1.0f ? value : 1.0f;
            else
                control.m_fMovementSpeedPrc = 0.0f;
        }

        // PC 0x5ED0A0, after the status histories have already been captured.
        void UpdatePrimaryMovementStatus(ZHitman3& hitman)
        {
            auto* movement = static_cast<ZHM3MovementPrimaryMove*>(
                hitman.GetMovement(static_cast<Glacier::ZHM3MOVEMENTS>(3)));
            ZASSERT(movement);
            if (movement->m_bPostureBlocked)
            {
                if (movement->m_ePosture == ZHM3MovementPrimaryMove::eCrouching)
                    hitman.m_CurrentStatusExtended |= 0x80000u;
                if (movement->m_bPostureBlocked && movement->m_ePosture == ZHM3MovementPrimaryMove::eSneaking)
                    hitman.m_CurrentStatusExtended |= 0x100000u;
            }
        }
    }

    // PC primary vtable slot 380: 0x79147C -> 0x5F87E0 (tail at 0x5ED0F0).
    void ZHitman3::ControlBody()
    {
        const bool cutsequence = IsInCutsequence();
        m_CurrentStatus &= 0xFFFE1A00u;

        if (cutsequence)
        {
            m_CurrentStatusExtended &= 0xFFFFFFC3u;
            if (m_AimTarget.IsEnabled())
                RemoveAimTarget(0.0f, Glacier::ZIKCALLBACK{});
            ResetFireWeapon();
        }
        else
        {
            m_CurrentStatusExtended &= 0xFFE7F7C3u;

            // PC 0x62D650: easing precedes the current control's Update even
            // when player controls are locked or movement itself is disabled.
            UpdateTurnEase(*m_pTurnEaseInOut);
            if (m_pCurrentControl)
                m_pCurrentControl->Update();

            if (!ControlsEnabled() || (m_CurrentStatus & 0x200u) != 0)
            {
                if (m_ForceFlags.m_bForceCrouch)
                    m_CurrentStatusExtended |= 0x800u;
            }
            else
            {
                // PC 0x62C340.
                if (!m_bDisableMovement && m_pCurrentControl)
                    m_pCurrentControl->SetHitmanMovementStatus();

                const bool autoCrouch = m_bTighteningFiberWire && m_bAutoCrouchWhenTighteningFiberWire;
                const bool crouch = ((ZHM3InputControl::m_bActive && ZHM3InputControl::m_Movements.m_bCrouchSneak) || autoCrouch)
                    && !m_pHumanShieldTarget && (m_CurrentStatus & 0x800u) == 0;
                const bool crouchSneak = autoCrouch
                    && Glacier::ZGEOM::RefToPtr(m_rNearestFrontEnemy)
                    && m_fNearestEnemyFaceHitmanAngle > 135.0f;

                // The return value is unused natively; preserve the virtual call.
                Glacier::g_pGameData->GetStats().GetIntensity();
                if (crouch)
                {
                    if (autoCrouch && !Glacier::g_pSysInterface->m_bUseGameController
                        && (m_CurrentStatus & 0x1E01Fu) != 0)
                    {
                        float speed;
                        if (GetMovementSpeedPrc() <= 1.0)
                        {
                            if (GetMovementSpeedPrc() >= static_cast<double>(0.8f))
                            {
                                const double remaining = 1.0 - GetMovementSpeedPrc();
                                float increment = static_cast<float>(remaining);
                                if (remaining > 0.0001220703125)
                                    increment *= Glacier::g_pSysInterface->DeltaFrameTime;
                                speed = static_cast<float>(GetMovementSpeedPrc() + increment);
                            }
                            else
                                speed = 0.8f;
                        }
                        else
                            speed = 1.0f;
                        SetMovementSpeedPrc(*this, speed);
                    }
                    if ((m_LastStatusExtended & 0x800u) == 0)
                        m_ttCrouchSneakStartTime = Glacier::g_pSysInterface->FrameTime;
                    m_CurrentStatusExtended |= 0x800u;
                    if (crouchSneak)
                        m_CurrentStatus |= 0x400u;
                }

                if ((m_CurrentStatus & 0x1E07Fu) == 0)
                    m_CurrentStatus |= 0x100u;
                if ((m_CurrentStatus & 0x1E07Fu) == 0 && m_MovementLast.m_bIsCrouchSneaking)
                    m_CurrentStatus |= 0x80u;

                if (m_pCameraControl->m_eActiveMode == eCameraMode_Binocular
                    || (IsInScopeMode() && !m_bFakeScopeMode))
                {
                    const float limit = Glacier::g_pSysInterface->DeltaFrameTime * 0.3f;
                    if (GetMovementSpeedPrc() > limit)
                        SetMovementSpeedPrc(*this, limit);
                }
            }
        }

        if ((cutsequence || (m_CurrentStatus & 2u) != 0 || (m_CurrentStatusExtended & 0x10u) != 0)
            && (m_CurrentStatus & 0x800u) != 0)
            DragBody(nullptr);

        if (m_Actions.m_bSneaking)
        {
            if ((m_CurrentStatus & 2u) != 0 || (m_CurrentStatusExtended & 0x20u) != 0)
                m_Actions.m_bSneaking = false;
            else
                m_CurrentStatus |= 0x400u;
        }

        // Native forward copies overlap by one word. The final word in each
        // buffer is replaced immediately, so only fourteen old words survive.
        for (unsigned int i = 0; i < 14; ++i)
            m_CurrentStatusBuffer[i] = m_CurrentStatusBuffer[i + 1];
        for (unsigned int i = 0; i < 14; ++i)
            m_CurrentStatusExtendedBuffer[i] = m_CurrentStatusExtendedBuffer[i + 1];
        m_CurrentStatusBuffer[14] = m_CurrentStatus;
        m_CurrentStatusExtendedBuffer[14] = m_CurrentStatusExtended;

        UpdatePrimaryMovementStatus(*this);
        // PC 0x62C330 is unconditional with respect to the movement-disable byte.
        if (m_pCurrentControl)
            m_pCurrentControl->UpdateMovementSpeedMult();

        if ((m_CurrentStatusExtended & 0x800u) != 0)
        {
            if ((Glacier::ZGEOM::RefToPtr(m_rNearestFrontEnemy) && m_fNearestEnemyFaceHitmanAngle > 135.0f)
                || (!Glacier::g_pSysInterface->m_bUseGameController
                    && ZHM3InputControl::m_bActive && ZHM3InputControl::m_Movements.m_bCrouchSneak
                    && (m_CurrentStatus & 0x1E01Fu) != 0)
                || m_fMovementSpeedPrc > 0.8f)
                m_CurrentStatus |= 0x400u;
            else
                m_CurrentStatusExtended |= 0x20u;
        }
        else
        {
            m_CurrentStatusExtended &= ~0x20u;
            m_CurrentStatus &= ~0x400u;
        }
    }
}
