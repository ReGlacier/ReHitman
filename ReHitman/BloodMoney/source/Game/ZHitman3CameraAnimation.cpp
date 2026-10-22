#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    STATIC_GLOBAL_CLASS_INSTANCE(Glacier::ZVector3, g_PelvisUpDown);

    namespace
    {
        STATIC_GLOBAL_VAR(int32_t, ForceDefaultPelvisPlacement, 0x9B0E88, 0);
        STATIC_GLOBAL_VAR(float, FirstPersonSpineOffset, 0x8019B0, -18.0f);


        float QuaternionLength(const Glacier::ZQuat& quaternion)
        {
            return std::sqrt(quaternion.i * quaternion.i + quaternion.j * quaternion.j
                + quaternion.k * quaternion.k + quaternion.w * quaternion.w);
        }
    }

    // PC slot 142, 0x5EC6F0.
    void ZHitman3::LocalStateIK()
    {
        if (!IsFirstPersonCamera())
        {
            m_Model->m_PelvisPlacement.m_Quat.i = -2.0f;
            m_Model->m_PelvisPlacementWeight = 0.0f;
            return;
        }

        Glacier::ZMat3x3 cameraMatrix;
        Glacier::ZVector3 cameraPosition;
        GetCameraOrientation(cameraMatrix.data, cameraPosition);
        const float phase = m_fPelvisBobPhase;
        const float amplitude = m_fPelvisBobAmplitude;
        auto* weapon = GetRHandWeapon();
        Glacier::ZVector3 pelvis = m_fPelvisUpDown;
        Glacier::ZVector3 wanted;
        bool useDefault = ForceDefaultPelvisPlacement || !weapon;
        if (!useDefault)
        {
            ZASSERT(m_pActionDispatcher);
            auto* queue = static_cast<Glacier::ZLnkActionQueue*>(m_pActionDispatcher);
            useDefault = queue->CheckActionQueueForId(12);
            if (!useDefault)
            {
                ZASSERT(m_pActionDispatcher);
                useDefault = static_cast<Glacier::ZLnkActionQueue*>(m_pActionDispatcher)->CheckActionQueueForId(13);
            }
        }
        if (useDefault)
            wanted = g_PelvisUpDown;
        else
        {
            auto* itemTemplate = static_cast<ZHM3ItemTemplateWeapon*>(weapon->GetItemTemplate());
            wanted = Glacier::ZVector3(itemTemplate->m_PelvisUpDown,
                itemTemplate->m_PelvisFrontBack, itemTemplate->m_PelvisLeftRight);
        }

        const Glacier::ZVector3 difference = wanted - pelvis;
        const float distanceSquared = difference.x * difference.x + difference.y * difference.y + difference.z * difference.z;
        const float step = Glacier::g_pSysInterface->DeltaFrameTime * 60.0f;
        if (distanceSquared != 0.0f)
        {
            if (step * step < distanceSquared)
                Glacier::vaddscalar(pelvis, pelvis, difference, step / std::sqrt(distanceSquared));
            else
                pelvis = wanted;
            m_fPelvisUpDown = pelvis;
        }

        Glacier::ZMat3x3 placementMatrix;
        placementMatrix.XAxis() = cameraMatrix.YAxis();
        placementMatrix.YAxis() = cameraMatrix.XAxis() * -1.0f;
        placementMatrix.ZAxis() = cameraMatrix.ZAxis();
        const auto& rootBone = m_Model->m_Bones[0];
        Glacier::vmtmul(placementMatrix.XAxis(), rootBone._Mat);
        Glacier::vmtmul(placementMatrix.YAxis(), rootBone._Mat);
        Glacier::vmtmul(placementMatrix.ZAxis(), rootBone._Mat);
        Glacier::ZQuat placementQuaternion;
        Glacier::mattoquat(placementQuaternion, placementMatrix);
        Glacier::ZVector3 placementPosition = cameraPosition - rootBone._Pos;
        Glacier::vmtmul(placementPosition, rootBone._Mat);
        Glacier::vaddscalar(placementPosition, placementPosition, placementMatrix.XAxis(), m_fPelvisUpDown.x);
        Glacier::vaddscalar(placementPosition, placementPosition, placementMatrix.YAxis(), m_fPelvisUpDown.z);
        Glacier::vaddscalar(placementPosition, placementPosition, placementMatrix.ZAxis(), m_fPelvisUpDown.y);
        ZASSERT(amplitude >= 0.0f && amplitude < 10.0f);
        Glacier::vaddscalar(placementPosition, placementPosition, placementMatrix.XAxis(),
            static_cast<float>(std::sin(static_cast<double>(phase)) * amplitude));
        Glacier::vaddscalar(placementPosition, placementPosition, placementMatrix.YAxis(),
            static_cast<float>(std::sin(static_cast<double>(phase) * 0.5) * amplitude));
        m_Model->m_PelvisPlacement.m_Quat = placementQuaternion;
        m_Model->m_PelvisPlacement.m_Pos = placementPosition;
        m_Model->m_PelvisPlacementWeight = 1.0f;
        ZASSERT(QuaternionLength(m_Model->m_PelvisPlacement.m_Quat) < 1.2f);
        ZASSERT(QuaternionLength(m_Model->m_PelvisPlacement.m_Quat) > 0.8f);
        auto* state = m_Model->m_State;
        state->m_Floats[2] -= FirstPersonSpineOffset / m_Model->m_ScaleInfo.m_HipScale;
        state->m_Floats[7] -= FirstPersonSpineOffset;
        state->m_Floats[12] -= FirstPersonSpineOffset;
        Glacier::qmul(m_Model->m_PelvisPlacement.m_Quat, m_Model->m_PelvisPlacement.m_Quat, state->m_Quats[1]);
        ZASSERT(QuaternionLength(m_Model->m_PelvisPlacement.m_Quat) < 1.2f);
        ZASSERT(QuaternionLength(m_Model->m_PelvisPlacement.m_Quat) > 0.8f);
    }

    // PC slot 152, 0x5F7500.
    bool ZHitman3::GetAttachedGeomMatPos(const Glacier::ZBaseGeom* attached, float* matrix, float* position) const
    {
        const auto mode = m_pCameraControl->m_eActiveMode;
        if (mode != eCameraMode_Scope && mode != eCameraMode_Binocular)
            return Glacier::ZLNKOBJ::GetAttachedGeomMatPos(attached, matrix, position);
        ZASSERT(m_pCameraControl->m_pBaseGeom);
        Glacier::ZMat3x3 resultMatrix;
        Glacier::ZVector3 resultPosition;
        m_pCameraControl->m_pBaseGeom->GetRootTM(resultMatrix, resultPosition);
        GetLocalMatPos(resultMatrix, resultPosition);
        std::memcpy(matrix, resultMatrix.data, sizeof(resultMatrix.data));
        std::memcpy(position, resultPosition.Get(), sizeof(resultPosition));
        return true;
    }

    // PC slot 184, 0x5F0F80. Instruction bytes use camera +0xC8 (not IDA's +0xCC).
    void ZHitman3::AnimEnd(Glacier::Animation::ActiveAnimation* animation, int control)
    {
        if (m_CurrentStatus & 0x40000u)
            return;
        if (m_pCameraControl->m_dwSnapFlags
            && m_pCameraControl->m_dwSnapFlags == static_cast<uint32_t>(animation->sequenceId))
            m_pCameraControl->PopCameraMode(eCameraMode_None);
        Glacier::ZPlayer::AnimEnd(animation, control);
    }

    // PC slot 190, 0x600EE0.
    bool ZHitman3::WantBloodOnHit() const
    {
        return !IsFirstPersonCamera();
    }

    // PC slot 193, 0x5EFBE0.
    void ZHitman3::CalcAnimRemapNames()
    {
        Glacier::ZPlayer::CalcAnimRemapNames();
        GetAnims();
    }

    // PC slots 216/217, 0x5F7B30/0x5F7B80; all four callback words participate.
    int32_t ZHitman3::IKCallBackToId(Glacier::ZIKCALLBACK callback)
    {
        const auto aim = ZHM3WeaponsControl::GetAimCallback();
        if (std::memcmp(&callback, &aim, sizeof(callback)) == 0)
            return 2;
        return Glacier::ZIKLNKOBJ::IKCallBackToId(callback);
    }

    Glacier::ZIKCALLBACK ZHitman3::IKCallBackFromId(int id)
    {
        return id == 2 ? ZHM3WeaponsControl::GetAimCallback() : Glacier::ZIKLNKOBJ::IKCallBackFromId(id);
    }

    // PC slot 372, 0x5EC6D0: +0x7DB bit 4 is the weapon-control aim-mode bit.
    bool ZHitman3::HumanShieldLockSpineToHero()
    {
        return m_pHumanShieldTarget && ZHM3WeaponsControl::m_Flags.m_bHumanShieldAimModeActive;
    }

    // PC slot 379, 0x5EF760.
    void ZHitman3::CalcBonesFromMotion(const float* matrix, const float* position,
        const float* newMatrix, const float* newPosition)
    {
        if (!GetGroundAnimation() || (GetBoneControl(0) & 0x20) != 0)
        {
            Glacier::Animation::Header* headers[2]{};
            int mode = 0;
            const float frame = GetActiveMovement()->GetActiveAnim(headers, matrix, position, newMatrix, newPosition, mode);
            bool reversed = false;
            bool wrapped = false;
            bool changedFrame = false;
            const bool changedHeaders = static_cast<const void*>(headers[0]) != m_pLastUseAnims[0]
                || static_cast<const void*>(headers[1]) != m_pLastUseAnims[1];
            if (changedHeaders)
                m_bAnimSoundStartet = false;
            else if (std::fabs(frame - GetLastAnimPrc()) > 0.5f)
            {
                reversed = m_bPlayedReverse;
                wrapped = true;
                m_bAnimSoundStartet = false;
            }
            else if (GetLastAnimPrc() > frame)
            {
                reversed = true;
                changedFrame = true;
            }
            else if (GetLastAnimPrc() < frame)
                changedFrame = true;
            else
            {
                if (frame == GetLastAnimPrc() && m_bAnimSoundStartet)
                    StopAnimSound((headers[0]->m_Mask & 8) == 0, 0, false);
                m_bAnimSoundStartet = false;
            }

            auto startSound = [&] {
                auto* header = headers[0];
                StartAnimSound(header->m_SoundIndex, (header->m_Mask & 8) == 0, nullptr,
                    static_cast<float>(header->m_Frames - 1) * frame, reversed, 0);
            };
            if ((reversed != m_bPlayedReverse || (changedFrame && !m_bAnimSoundStartet)) && headers[0])
            {
                startSound();
                m_bAnimSoundStartet = true;
            }
            m_bPlayedReverse = reversed;
            if (!m_bAnimSoundStartet && changedHeaders && headers[0])
            {
                startSound();
                m_bAnimSoundStartet = true;
            }
            m_pLastUseAnims[0] = reinterpret_cast<int*>(headers[0]);
            m_pLastUseAnims[1] = reinterpret_cast<int*>(headers[1]);
            if (!m_bAnimSoundStartet && wrapped && headers[0])
                startSound();
            SetLastAnimPrc(frame);

            if (!headers[0])
                headers[0] = m_pRemLastAnim;
            if (headers[0] && (m_CurrentStatus & 0x40000u) == 0)
            {
                if (m_pRemLastAnim != headers[0])
                {
                    m_fRemLastAnimStartTime = m_pRemLastAnim
                        ? static_cast<float>(Glacier::g_pSysInterface->FrameTime) : -1000.0f;
                    m_pRemLastAnim = headers[0];
                }
                if (headers[1])
                {
                    const float blendTime = headers[0]->m_BlendFrames * 0.039999999f;
                    const float speed = static_cast<float>(GetMovementSpeedPrc());
                    SetDualFrame(headers[0], frame, headers[1], frame, speed, blendTime);
                }
                else
                {
                    const float multiplier = IsFirstPersonCamera() ? 1.5f : 1.0f;
                    const float blend = GetActiveMovement()->BlendInSpeed(headers[0]) * multiplier;
                    SetBoneFrameBlend(headers[0], frame, blend, false, static_cast<uint32_t>(mode));
                }
                if (!GetActiveMovement()->DisableUpperBody())
                    SetActiveUpperBody(frame);
            }
        }
        // PC 0x5EFB3E/0x5EFB4A/0x5EFB58: slots 358, 225, 358.
        const bool controlsWereEnabled = ControlsEnabled();
        UpdateCurrentLnkAction();
        m_bControlGotDisabled = controlsWereEnabled && !ControlsEnabled();
    }

    // PC slot 395, 0x5EEB60: local camera matrix, but root-space position.
    void ZHitman3::GetCameraOrientation(float* matrix, float* position)
    {
        auto* camera = m_pCameraControl->m_pActiveSubCamera;
        auto* geom = camera->CameraGeom();
        std::memcpy(matrix, geom->BaseGeom()->m_mMat.data, sizeof(Glacier::ZMat3x3));
        Glacier::ZVector3 rootPosition(0.0f);
        camera->CameraGeom()->GetRootPoint(rootPosition);
        std::memcpy(position, rootPosition.Get(), sizeof(rootPosition));
    }
}
