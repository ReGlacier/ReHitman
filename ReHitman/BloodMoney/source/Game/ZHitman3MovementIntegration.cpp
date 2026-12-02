#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementPrimaryMove.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_rDragTarget, 0x3D4);
    RE_VERIFY_OFFSET(ZHitman3, m_fMovementSpeedPrc, 0x7A8);
    RE_VERIFY_OFFSET(ZHitman3, m_iOnFirstPersonModeForceThirdPersonModeCount, 0xFF5);
    RE_VERIFY_OFFSET(ZHitman3, m_bCameraToggleAllowed, 0x104D);
    RE_VERIFY_OFFSET(ZHitman3, m_BloodTrailStartFlag, 0x1354);
    RE_VERIFY_OFFSET(ZHitman3, m_LastUpdateBloodTrails, 0x1364);
    RE_VERIFY_OFFSET(ZHitman3, m_NextWaitTimeBloodTrails, 0x1368);
    RE_VERIFY_OFFSET(ZHitman3, m_iNumTrailsInCurrentTrail, 0x136C);
    RE_VERIFY_OFFSET(ZHitman3, m_fCurrentTrailSize, 0x1370);
    RE_VERIFY_OFFSET(ZHitman3, m_bMatPosForced, 0x13C0);
    RE_VERIFY_OFFSET(ZHitman3, m_vForcePos, 0x13C4);
    RE_VERIFY_OFFSET(ZHitman3, m_mForceMat, 0x13D0);
    RE_VERIFY_OFFSET(ZHM3GameData, m_LevelControl, 0xA48);
    RE_VERIFY_OFFSET(ZHM3GameData, m_pTrailControl, 0x6A28);
    RE_VERIFY_OFFSET(ZHM3Actor, m_Flags, 0xA3C);

    // PC 0x5F1E90. Preserve the virtual lookup and its native base-pointer return type.
    Glacier::ZMovementBase* ZHitman3::GetMovementOnTable()
    {
        return GetMovement(Glacier::HM3MC_M13TABLE);
    }

    // PC 0x5F81A0. Only DragBody's non-null branch calls this initializer.
    void ZHitman3::StartDragBodyBloodTrail()
    {
        auto* actor = Glacier::ZGEOM::RefToPtr(m_rDragTarget);
        ZASSERT(actor && actor->IsDerivedFrom<ZHM3Actor>());
        if (static_cast<ZHM3Actor*>(actor)->m_Flags.m_bLeaveBloodTrail)
        {
            // PC 0x5DC680 is mislabeled DeactivateElement by IDA: it advances the
            // current trail and deactivates its five entries, i.e. NextTrail.
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pTrailControl->NextTrail();
            m_LastUpdateBloodTrails = Glacier::g_pSysInterface->FrameTime;
            const double random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
            m_iNumTrailsInCurrentTrail = 5;
            m_fCurrentTrailSize = 45.0f;
            m_BloodTrailStartFlag = true;
            m_NextWaitTimeBloodTrails = static_cast<float>(random * 3.0 + 2.0);
        }
    }

    // PC primary slot 343: 0x7913E8 -> 0x5FC040.
    void ZHitman3::DragBody(Glacier::ZGEOM* body)
    {
        if (!body && m_rDragTarget)
        {
            m_bCameraToggleAllowed = true;
            if (m_iOnFirstPersonModeForceThirdPersonModeCount)
            {
                ZASSERT(m_iOnFirstPersonModeForceThirdPersonModeCount == 1);
                --m_iOnFirstPersonModeForceThirdPersonModeCount;
                m_pCameraControl->PopCameraMode(eCameraMode_None);
            }
        }

        Glacier::ZPlayer::DragBody(body);
        if (body)
        {
            StartDragBodyBloodTrail();
            m_fMovementSpeedPrc = 0.0f;
            if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
                level->HitmanDragBody(body);
        }
        else
            m_iNumTrailsInCurrentTrail = 0;
    }

    // PC primary slot 385: 0x791490 -> 0x5F86D0.
    void ZHitman3::MovementControl(float* matrix, float* position, float* newMatrix, float* newPosition)
    {
        auto* primary = static_cast<ZHM3MovementPrimaryMove*>(GetMovement(static_cast<Glacier::ZHM3MOVEMENTS>(3)));
        ZASSERT(primary);
        double banking = primary->m_fBanking;
        const double step = Glacier::g_pSysInterface->DeltaFrameTime * 0.5;
        if (banking <= 0.0)
        {
            if (banking < 0.0)
            {
                banking += step;
                if (banking > 0.0)
                    banking = 0.0;
            }
        }
        else
        {
            banking -= step;
            if (banking < 0.0)
                banking = 0.0;
        }
        primary->m_fBanking = static_cast<float>(banking);

        Glacier::ZPlayer::MovementControl(matrix, position, newMatrix, newPosition);
        if (m_bMatPosForced)
        {
            Glacier::mcpy(matrix, m_mForceMat);
            Glacier::vcpy(position, m_vForcePos);
            Glacier::mcpy(newMatrix, m_mForceMat);
            Glacier::vcpy(newPosition, m_vForcePos);
            m_bMatPosForced = false;
        }
    }
}
