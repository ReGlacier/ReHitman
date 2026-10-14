#include <BloodMoney/Game/ZHM3MovementClimbVerticalLine.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZUniAssert.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace VerticalLineProperties
    {
        using namespace Glacier::RTP;
        // PC 0x80B20C..0x80B270; data offsets are relative to the serializable subobject (+4).
        static ZDataProperty<Glacier::Animation::Header*> Anim{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_Animation_Header_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbVerticalLine, m_pAnim)};
        static ZDataProperty<float> DismountNoReturn{
            .m_Node = {.m_Next = Anim, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbVerticalLine, m_fDismountNoReturn)};
        static ZDataProperty<float> ClimbPrc{
            .m_Node = {.m_Next = DismountNoReturn, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbVerticalLine, m_fClimbPrc)};
        static ZDataProperty<float> MountPrc{
            .m_Node = {.m_Next = ClimbPrc, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbVerticalLine, m_fMountPrc)};
        static ZDataProperty<float[3]> MountDismountVect{
            .m_Node = {.m_Next = MountPrc, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3MovementClimbVerticalLine, m_vMountDismountVect))};
        static ZDataProperty<float[3]> MountDismountPos{
            .m_Node = {.m_Next = MountDismountVect, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3MovementClimbVerticalLine, m_vMountDismountPos))};
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementClimbVerticalLine, Glacier::RTP::ZPropertyInfo, Info,
        (Glacier::RTP::ZPropertyInfo{VerticalLineProperties::MountDismountPos, &ZHM3MovementBaseMove::Info, nullptr}));

    ZHM3MovementClimbVerticalLine::ZHM3MovementClimbVerticalLine(ZHitman3* pHitman, uint32_t lType)
        : ZHM3MovementBaseMove(pHitman, lType), ZHM3MovementGuideTools(),
          m_eStatus(eInactive), m_fClimbPrc(0.0f), m_pAnim(nullptr)
    {
        // PC 0x61B190 leaves guide type and mount/dismount data for ClassInit2/control acquisition.
        m_pActiveAnim = nullptr;
    }
    ZHM3MovementClimbVerticalLine::~ZHM3MovementClimbVerticalLine() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementClimbVerticalLine::GetProperties() const { return Info; }

    void ZHM3MovementClimbVerticalLine::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        // PC 0x62C160; this override also supplies secondary slot 3's adjusting thunk.
        if (stream.TestStreamFilter(2))
        {
            int32_t type;
            int32_t status;
            stream.Exchange("m_eType", type);
            stream.Exchange("m_eStatus", status);
            m_eType = static_cast<ZHM3HitmanMovementGuide::EHM3GuideType>(type);
            m_eStatus = static_cast<EStatus>(status);
        }
        Glacier::RTP::cBase::LoadObject(stream);
        ZHM3MovementGuideTools::LoadObject(stream);
    }
    void ZHM3MovementClimbVerticalLine::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        // PC 0x62C210; secondary slot 4 has the same final overrider.
        if (stream.TestStreamFilter(2))
        {
            int32_t type = static_cast<int32_t>(m_eType);
            int32_t status = static_cast<int32_t>(m_eStatus);
            stream.Exchange("m_eType", type);
            stream.Exchange("m_eStatus", status);
        }
        Glacier::RTP::cBase::SaveObject(stream);
        ZHM3MovementGuideTools::SaveObject(stream);
    }

    bool ZHM3MovementClimbVerticalLine::WantControl(const float*, const float*, const float*)
    {
        // PC 0x624490.
        auto* hitman = Hitman();
        if (!hitman->CanUseMovementGuides() && !hitman->IsInScopeMode())
            return false;
        if (hitman->HasBlockedMovementAction())
            return false;
        Glacier::ZVector3 position{};
        hitman->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eAnyGuide, GetTriggerDist(), GetTriggerAngle(), nearest, nullptr);
        if (!guide || guide->m_eGuideType != m_eType || !CanMountFromTop(guide))
            return false;
        if (std::fabs(guide->m_vDismountPoint.y - position.y) <= std::fabs(guide->m_vMountPoint.y - position.y))
        {
            const bool pipe = m_eType == ZHM3HitmanMovementGuide::eDrainPipe;
            if (pipe && !(guide->m_lGuideFlags & 0x10))
                return false;
            if (!CheckMountDirection(nearest, pipe ? 0.0f : 0.70710677f, true))
                return false;
        }
        else if (hitman->IsInScopeMode() || hitman->IsDoingItemActions()
            || !CheckMountDirection(nearest, 0.70710677f, false))
        {
            return false;
        }
        ZASSERT(guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        m_pPreviousGuide = m_pActiveGuide;
        m_pActiveGuide = guide;
        hitman->GetRootPoint(position);
        const Glacier::ZVector3 below = guide->m_vMountPoint - position;
        const Glacier::ZVector3 above = guide->m_vDismountPoint - position;
        if (Glacier::vlen2(below) < Glacier::vlen2(above))
        {
            m_eStatus = eMountBelow;
            m_vMountDismountPos = guide->m_vMountPoint;
            Glacier::vaddscalar(m_vMountDismountPos, m_vMountDismountPos, guide->m_mGuide.Row(0), guide->GetAttachDist());
            OnMountBelow();
        }
        else
        {
            m_eStatus = eMountAbove;
            m_vMountDismountPos = guide->m_vDismountPoint;
            Glacier::vaddscalar(m_vMountDismountPos, m_vMountDismountPos, guide->m_mGuide.Row(0), guide->GetAttachDist());
            OnMountAbove();
        }
        m_vMountDismountVect.Reset();
        hitman->GetRootPoint(m_vMountDismountVect);
        m_vMountDismountVect -= m_vMountDismountPos;
        m_fMountPrc = 0.0f;
        return true;
    }

    void ZHM3MovementClimbVerticalLine::OnMountAbove() {} // PC 0x4715C0, genuinely empty
    void ZHM3MovementClimbVerticalLine::OnMountBelow()
    {
        // PC 0x6247F0.
        Glacier::ZVector3 direction{0.0f, 0.0f, 1.0f};
        m_pActiveGuide->GuideToWorldVect(direction);
        Glacier::ZMat3x3 matrix;
        Glacier::createmat(matrix, direction, nullptr);
        auto* animation = GetAnimMount();
        m_vMountDismountPos.y += GetMountAddHeight();
        float frame = GetAnimMountFrameRange(animation);
        if (frame <= 0.00012207031f)
            frame = static_cast<float>(animation->m_Frames - 1);
        Hitman()->ActivateAnim(animation, 1);
        Hitman()->SetActiveAnimDestination(matrix, m_vMountDismountPos, frame);
    }
    bool ZHM3MovementClimbVerticalLine::CanMountFromTop(ZHM3HitmanMovementGuide* pGuide)
    {
        // PC 0x6248E0.
        if (pGuide->m_lGuideFlags & 0x10)
            return true;
        Glacier::ZVector3 position{};
        Hitman()->GetRootPoint(position);
        return pGuide->m_vDismountPoint.y + 30.0f > position.y;
    }
    float ZHM3MovementClimbVerticalLine::GetTriggerDist() { return 60.0f; } // PC 0x61B220
    float ZHM3MovementClimbVerticalLine::GetTriggerAngle() { return 45.0f; } // PC 0x61BB00
    float ZHM3MovementClimbVerticalLine::GetTopGuideHitmanHeightDelta() { return 150.0f; } // PC 0x61B670
    float ZHM3MovementClimbVerticalLine::GetMountAddHeight() { return 0.0f; } // PC 0x6F80C0
    bool ZHM3MovementClimbVerticalLine::CanDismountDown() { return true; } // PC 0x580400
    bool ZHM3MovementClimbVerticalLine::CanDismountUp() { return true; } // PC 0x580400

    void ZHM3MovementClimbVerticalLine::GotControl()
    {
        // PC 0x624960.
        Hitman()->m_CurrentStatus |= 0x400000;
        Hitman()->DisableCollision();
        Hitman()->m_bStrafeModeActive = true;
        Hitman()->m_ForceFlags.m_bDragPosForced = false;
        auto* camera = Hitman()->m_pCameraControl;
        camera->PushCameraMode(eCameraMode_Console);
        auto* console = camera->m_pCameraConsole;
        ZASSERT(console->m_nZoomStackCount >= 0 && console->m_nZoomStackCount < 5);
        console->m_afZoomStack[console->m_nZoomStackCount++] = 0.0f;
        console->m_bFastSpring = true;
        Hitman()->DragBody(nullptr);
        m_fClimbPrc = 0.0f;
        m_fAnimPrc = 0.0f;
        m_pHitman->SetMovePoolWeight(2.0f);
        if (m_eStatus == eInactive)
            m_eStatus = eAttached;
    }
    bool ZHM3MovementClimbVerticalLine::TerminateControl(bool)
    {
        // PC 0x624AC0.
        Hitman()->m_CurrentStatus &= ~0x400000u;
        Hitman()->EnableCollision();
        Hitman()->m_bStrafeModeActive = false;
        auto* console = Hitman()->m_pCameraControl->m_pCameraConsole;
        ZASSERT(console->m_nZoomStackCount > 0 && console->m_nZoomStackCount <= 5);
        --console->m_nZoomStackCount;
        console->m_bFastSpring = false;
        if (Hitman()->IsDualWeaponInBothHands())
            Hitman()->m_DontAnimateAttachers = 0;
        return true;
    }
    void ZHM3MovementClimbVerticalLine::RemoveControl()
    {
        // PC 0x624BA0.
        Hitman()->m_pCameraControl->PopCameraMode(eCameraMode_None);
        Hitman()->m_bCameraToggleAllowed = true;
        m_pHitman->SetMovePoolWeight(1.0f);
    }
    float ZHM3MovementClimbVerticalLine::GetActiveAnim(Glacier::Animation::Header**, const float*,
        const float*, const float*, const float*, int&)
    {
        return 0.0f; // PC 0x525060 does not touch the output arguments.
    }
    void ZHM3MovementClimbVerticalLine::CalcNewSpeed(const float*, const float*, float* pWantedSpeed, float* pTurnSpeed)
    {
        // PC 0x61B4E0.
        Glacier::vreset(pWantedSpeed);
        Glacier::vreset(pTurnSpeed);
        if (m_eStatus == eClimbDown)
            Glacier::vsub(pWantedSpeed, pWantedSpeed, m_pActiveGuide->m_mGuide.Row(1));
        else if (m_eStatus == eClimbUp)
            Glacier::vadd(pWantedSpeed, pWantedSpeed, m_pActiveGuide->m_mGuide.Row(1));
        Glacier::vsetlen(pWantedSpeed, m_pActiveAnim ? m_pActiveAnim->m_fSpeed * 2.4000001f : 1.0f);
    }
    void ZHM3MovementClimbVerticalLine::GetAnimGroundMovementAtPrc(Glacier::Animation::Header* pHeader,
        const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pMovement, bool)
    {
        // PC 0x61B3A0 deliberately ignores the direction argument.
        GetAnimGroundMovement(pHeader, static_cast<float>(pHeader->m_Frames - 1) * m_fAnimPrc,
            pMat, pPos, pNewMat, pNewPos, pMovement, false);
    }
    void ZHM3MovementClimbVerticalLine::MoveMount(const float*, const float*, float*, float*, float*)
    {
        // PC 0x486310: the abstract base's mount movement is genuinely empty.
    }
    void ZHM3MovementClimbVerticalLine::MoveDismount(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        // PC 0x61B230.
        auto* animation = GetAnimDismount();
        const float step = FrameDelta() * 25.0f / static_cast<float>(animation->m_Frames - 1);
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        bool forward = true;
        if (m_fAnimPrc < m_fDismountNoReturn)
        {
            if (m_eStatus == eDismountAbove)
            {
                forward = (status & 1) && !(status & 4);
                m_fAnimPrc += forward ? step : -step;
            }
            else
            {
                ZASSERT(m_eStatus == eDismountBelow);
                forward = (status & 1) && (status & 4);
            }
        }
        else
        {
            m_fAnimPrc += step;
        }
        if (m_fAnimPrc >= 1.0f)
        {
            m_eStatus = eInactive;
            m_pPreviousGuide = m_pActiveGuide;
            m_pActiveGuide = nullptr;
        }
        else if (m_fAnimPrc <= 0.0f)
        {
            m_eStatus = eAttached;
        }
        else
        {
            GetAnimGroundMovementAtPrc(GetAnimDismount(), pMat, pPos, pNewMat, pNewPos, pNewSpeed, forward);
            return;
        }
        std::memcpy(pNewMat, pMat, sizeof(Glacier::ZMat3x3));
        Glacier::vcpy(pNewPos, pPos);
    }
    void ZHM3MovementClimbVerticalLine::MoveLeanFall(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        // PC 0x625160.
        auto* animation = m_eStatus == eLean ? GetAnimLean() : GetAnimFall();
        float step = FrameDelta() * 25.0f / static_cast<float>(animation->m_Frames - 1);
        if (m_eStatus == eLean)
        {
            m_fAnimPrc += (Hitman()->m_CurrentStatusExtended & 0x800) || m_fAnimPrc >= 0.80000001f ? step : -step;
            if (m_fAnimPrc >= 0.5f)
            {
                m_eStatus = eFall;
                m_fAnimPrc = 0.0f;
                animation = GetAnimFall();
                step = FrameDelta() * 25.0f / static_cast<float>(animation->m_Frames - 1);
            }
            else if (m_fAnimPrc <= 0.0f)
            {
                m_eStatus = eAttached;
                std::memcpy(pNewMat, pMat, sizeof(Glacier::ZMat3x3));
                Glacier::vcpy(pNewPos, pPos);
                return;
            }
        }
        if (m_eStatus == eFall)
        {
            m_fAnimPrc += step;
            if (m_fAnimPrc >= 1.0f)
            {
                m_fAnimPrc = 0.0f;
                m_eStatus = eInactive;
                m_pPreviousGuide = m_pActiveGuide;
                m_pActiveGuide = nullptr;
                std::memcpy(pNewMat, pMat, sizeof(Glacier::ZMat3x3));
                Glacier::vcpy(pNewPos, pPos);
                return;
            }
        }
        GetAnimGroundMovementAtPrc(animation, pMat, pPos, pNewMat, pNewPos, pNewSpeed, true);
    }
    void ZHM3MovementClimbVerticalLine::CalcDismountPosVect()
    {
        // PC 0x61B3F0.
        const float distance = m_pActiveGuide->GetAttachDist();
        if (m_eStatus == eDismountBelow)
        {
            m_vMountDismountPos = m_pActiveGuide->m_vMountPoint;
            Glacier::vaddscalar(m_vMountDismountPos, m_vMountDismountPos, m_pActiveGuide->m_mGuide.Row(0), -distance);
            Glacier::vaddscalar(m_vMountDismountVect, m_vMountDismountPos, m_pActiveGuide->m_mGuide.Row(0), distance * 1.5f);
        }
        else
        {
            m_vMountDismountPos = m_pActiveGuide->m_vDismountPoint;
            Glacier::vaddscalar(m_vMountDismountPos, m_vMountDismountPos, m_pActiveGuide->m_mGuide.Row(0), distance);
            Glacier::vaddscalar(m_vMountDismountVect, m_vMountDismountPos, m_pActiveGuide->m_mGuide.Row(0), distance * -2.5f);
        }
        m_vMountDismountVect -= m_vMountDismountPos;
    }
    void ZHM3MovementClimbVerticalLine::PullHitmanMatrixTowardGuideZAxis(float* pMat, const float* pSourceMat)
    {
        // PC 0x61B560 and normalization 0x428BB0.
        Glacier::ZVector3 direction;
        Glacier::vangpul(direction, pSourceMat, m_pActiveGuide->m_mGuide.Row(0), FrameDelta() * 25.0f * 0.34906587f);
        direction.y = 0.0f;
        Glacier::createmat(pMat, direction, nullptr);
        Glacier::vcross(pMat, pMat + 6, pMat + 3);
        Glacier::vnorm(pMat);
        Glacier::vcross(pMat + 6, pMat + 3, pMat);
        Glacier::vnorm(pMat + 6);
        Glacier::vcross(pMat + 3, pMat, pMat + 6);
        Glacier::vnorm(pMat + 3);
    }

    void ZHM3MovementClimbVerticalLine::Move(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        // PC 0x624C10. Several PC exits deliberately leave speed untouched.
        if (!m_pActiveGuide)
        {
            std::memcpy(pNewMat, pMat, sizeof(Glacier::ZMat3x3));
            Glacier::vcpy(pNewPos, pPos);
            Glacier::vsub(pNewSpeed, pNewPos, pPos);
            return;
        }
        const float delta = FrameDelta();
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        const bool up = (status & 1) && !(status & 4);
        const bool down = (status & 1) && (status & 4);
        if ((Hitman()->m_CurrentStatusExtended & 0x800) && !up && m_eStatus == eAttached)
        {
            m_eStatus = eLean;
            InitAnimGroundMovement(nullptr, 0.0f);
            m_fAnimPrc = 0.0f;
        }
        else if (m_eStatus >= eAttached && m_eStatus <= eClimbDown)
        {
            if (up)
                m_eStatus = eClimbUp;
            else if (down)
                m_eStatus = eClimbDown;
        }
        switch (m_eStatus)
        {
        case eMountBelow:
            std::memcpy(pNewMat, pMat, sizeof(Glacier::ZMat3x3));
            Glacier::vcpy(pNewPos, pPos);
            m_eStatus = eAttached;
            return;
        case eMountAbove:
            MoveMount(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
            break;
        case eDismountBelow:
        case eDismountAbove:
            MoveDismount(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
            break;
        case eLean:
        case eFall:
            MoveLeanFall(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
            break;
        default:
        {
            Glacier::ZVector3 turn;
            CalcNewSpeed(pMat, pPos, pNewSpeed, turn);
            Glacier::vaddscalar(pNewPos, pPos, pNewSpeed, delta * 25.0f);
            Glacier::ZVector3 local{pNewPos};
            SubtractCenterOffset(local);
            m_pActiveGuide->WorldToGuidePos(local);
            if (m_eStatus == eClimbDown && m_pActiveGuide->m_vUsableMin.y - 1.0f > local.y)
            {
                m_fMountPrc = 0.0f;
                local.y = m_pActiveGuide->m_vUsableMin.y;
                local.z = 45.0f;
                m_pActiveGuide->GuideToWorldPos(local);
                AddCenterOffset(local);
                Glacier::vcpy(pNewPos, local);
                if (CanDismountDown())
                {
                    m_eStatus = eInactive;
                    m_fDismountNoReturn = 1.0f;
                    m_pPreviousGuide = m_pActiveGuide;
                    m_pActiveGuide = nullptr;
                    std::memcpy(pNewMat, pMat, sizeof(Glacier::ZMat3x3));
                    return;
                }
            }
            else if (m_eStatus == eClimbUp
                && m_pActiveGuide->m_vUsableMax.y - GetTopGuideHitmanHeightDelta() < local.y)
            {
                if (CanDismountUp())
                {
                    m_eStatus = eDismountAbove;
                    CalcDismountPosVect();
                    m_fAnimPrc = 0.0f;
                    auto* animation = GetAnimDismount();
                    m_fDismountNoReturn = GetAnimMountFrameRange(animation) / static_cast<float>(animation->m_Frames - 1);
                    InitAnimGroundMovement(nullptr, 0.0f);
                    MoveDismount(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
                }
                // PC calls the virtual even though its return is unused, then restores input position.
                GetTopGuideHitmanHeightDelta();
                m_fMountPrc = 0.0f;
                Glacier::vcpy(pNewPos, pPos);
            }
            else
            {
                m_pActiveGuide->GuideToWorldPos(local);
                AddCenterOffset(local);
                Glacier::vcpy(pNewPos, local);
            }
            break;
        }
        }
        if (m_pActiveGuide && m_eStatus >= eAttached && m_eStatus <= eClimbDown)
            PullHitmanMatrixTowardGuideZAxis(pNewMat, pMat);
        if (m_eStatus >= eAttached && m_eStatus <= eClimbDown)
        {
            Glacier::ZVector3 local{pNewPos};
            m_pActiveGuide->WorldToGuidePos(local);
            const float factor = std::min(FrameDelta() * 10.0f, 1.0f);
            local.x += (m_pActiveGuide->m_vGuideSize.x * 0.5f - local.x) * factor;
            local.z += (m_pActiveGuide->GetAttachDist() - local.z) * std::min(FrameDelta() * 10.0f, 1.0f);
            m_pActiveGuide->GuideToWorldPos(local);
            Glacier::vcpy(pNewPos, local);
        }
    }
}
