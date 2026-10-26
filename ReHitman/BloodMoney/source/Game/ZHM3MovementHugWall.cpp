#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3MovementClimbWall.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace HugWallProperties
    {
        using namespace Glacier::RTP;
        static ZDataProperty<bool> Moving{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementHugWall, m_bIsMoving)};
        static ZDataProperty<bool> Halfway{
            .m_Node = {.m_Next = Moving, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementHugWall, m_bDismountHalfway)};
        static ZDataProperty<float> NoReturn{
            .m_Node = {.m_Next = Halfway, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementHugWall, m_fDismountNoReturn)};
        static ZDataProperty<float> Ambient{
            .m_Node = {.m_Next = NoReturn, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementHugWall, m_fAnimPrcAmbient)};
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementHugWall, Glacier::RTP::ZPropertyInfo, Info,
        (Glacier::RTP::ZPropertyInfo{HugWallProperties::Ambient, &ZHM3MovementBaseMove::Info, nullptr}));

    namespace
    {
        void CopyTransform(float* newMat, float* newPos, const float* mat, const float* pos)
        {
            std::memcpy(newMat, mat, sizeof(float) * 9);
            std::memcpy(newPos, pos, sizeof(float) * 3);
        }
        void NormalizeMatrix(float* matrix)
        {
            Glacier::vcross(matrix, matrix + 6, matrix + 3);
            Glacier::vnorm(matrix);
            Glacier::vcross(matrix + 6, matrix + 3, matrix);
            Glacier::vnorm(matrix + 6);
            Glacier::vcross(matrix + 3, matrix, matrix + 6);
        }
        // PC 0x621D90; kept here so the climbing owner's implementation is untouched.
        void MountWallFromLedge(ZHM3MovementClimbWall& wall, ZHM3HitmanMovementGuide* guide,
            const float* mat, const float* pos, float* newMat, float* newPos)
        {
            auto* hitman = wall.Hitman();
            Glacier::ZVector3 target{};
            hitman->GetRootPoint(target);
            guide->WorldToGuidePos(target);
            target.y = guide->m_vGuideSize.y + 25.0f;
            target.z = 0.0f;
            guide->GuideToWorldPos(target);
            Glacier::ZVector3 direction(0.0f, 0.0f, -1.0f);
            guide->GuideToWorldVect(direction);
            Glacier::ZMat3x3 matrix;
            Glacier::createmat(matrix.data, direction, nullptr);
            wall.AttachToGuidePlayAnim(guide, wall.m_RoofToFence.m_pHeader, newMat, newPos, mat, pos);
            hitman->SetActiveAnimDestination(matrix.data, target.Get(), 3.0f);
            wall.m_eMovementStatus = ZHM3MovementClimbWall::eNoMovement;
            wall.m_eClimbStatus = ZHM3MovementClimbWall::eResumeFromRoof;
        }
    }

    // PC 0x61A090. Headers and phases not explicitly reset by PC remain untouched.
    ZHM3MovementHugWall::ZHM3MovementHugWall(Glacier::ZPlayer* player, uint32_t type)
        : ZHM3MovementBaseMove(player, type), ZHM3MovementGuideTools(),
          m_eStatus(eInactive), m_bIsMoving(false)
    {
        Glacier::ZAnimVariationDefs* variations[]{&m_pMoveLeft, &m_pMoveRight, &m_pMoveAmbient,
            &m_pMoveDismount, &m_pAnimDismountLedgeLeft, &m_pAnimDismountLedgeRight,
            &m_pAnimDismountForwardLean, &m_pAnimDismountForwardLeanFall,
            &m_pAnimMountLedge90DegLeft, &m_pAnimMountLedge90DegRight};
        for (auto* variation : variations)
        {
            variation->m_hAnim = Glacier::ZAnimVariationHandle();
            variation->m_pHeader = nullptr;
            variation->SetAnimProperties();
        }
        m_pActiveAnim = nullptr;
    }
    ZHM3MovementHugWall::~ZHM3MovementHugWall() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementHugWall::GetProperties() const { return Info; }
    void ZHM3MovementHugWall::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        int32_t status = m_eStatus;
        stream.Exchange("m_eStatus", status);
        m_eStatus = static_cast<ELedgeStatus>(status);
    }

    void ZHM3MovementHugWall::GetAnims()
    {
        auto resolve = [this](Glacier::ZAnimVariationDefs& variation, const char* name)
        {
            variation.m_hAnim = FindAnimHandle(name);
            variation.m_pHeader = variation.m_hAnim.IsValid()
                            ? GetAnimHeaderFromVariation(variation.m_hAnim) : nullptr;
            variation.SetAnimProperties();
        };
        resolve(m_pMoveLeft, "/Climb/LedgeLeft");
        resolve(m_pMoveRight, "/Climb/LedgeRight");
        resolve(m_pMoveAmbient, "/Movement/Ambient/UB_Look_Left_Right");
        resolve(m_pMoveDismount, "/Movement/Walk/Forward");
        resolve(m_pAnimDismountLedgeLeft, "/Climb/Ledge_Off_Left");
        resolve(m_pAnimDismountLedgeRight, "/Climb/Ledge_Off_Right");
        resolve(m_pAnimMountLedge90DegLeft, "/Climb/LedgeRight_Corner_Back");
        resolve(m_pAnimMountLedge90DegRight, "/Climb/LedgeLeft_Corner_Back");
        m_pAnimLedgeToPipeLeft = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/LedgeToPipe_Right"));
        m_pAnimLedgeToPipeRight = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/LedgeToPipe_Left"));
        m_pMountFromWallBelow = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/LedgeUp"));
        resolve(m_pAnimDismountForwardLean, "/Climb/Ledge_Lean");
        resolve(m_pAnimDismountForwardLeanFall, "/Climb/LedgeToFall");
    }

    bool ZHM3MovementHugWall::WantControl(const float*, const float*, const float*)
    {
        if (m_pActiveGuide && m_pActiveGuide->m_eGuideType == ZHM3HitmanMovementGuide::eLedge)
            return true;
        auto* hitman = Hitman();
        if ((hitman->m_CurrentStatus & 0x400000u) || !hitman->CanUseMovementGuides())
            return false;
        Glacier::ZVector3 position{};
        hitman->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eAnyGuide, 80.0f, 45.0f, nearest, nullptr);
        if (!guide || guide->m_eGuideType != ZHM3HitmanMovementGuide::eLedge
            || !CheckMountDirection(nearest, 0.70710677f, false))
            return false;
        ZASSERT(guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        m_eStatus = eAttached;
        SetActiveGuide(guide);
        m_pActiveAnim = &m_pMoveAmbient;
        return true;
    }

    void ZHM3MovementHugWall::GotControl()
    {
        auto* hitman = Hitman();
        hitman->m_CurrentStatus |= 0x400000u;
        hitman->m_bNoTurnStrafeMode = true;
        hitman->DisableCollision();
        hitman->m_pCameraControl->PushCameraMode(eCameraMode_Console);
        hitman->m_bCameraToggleAllowed = false;
        auto* camera = hitman->m_pCameraControl->m_pCameraConsole;
        ZASSERT(camera->m_nZoomStackCount < 5);
        camera->m_afZoomStack[camera->m_nZoomStackCount++] = 0.0f;
        hitman->DragBody(nullptr);
        hitman->DisableDualWeaponAttachAnimation();
        m_fAnimPrc = 0.0f;
        m_fAnimPrcAmbient = 0.0f;
        m_pHitman->SetMovePoolWeight(2.0f);
    }

    bool ZHM3MovementHugWall::TerminateControl(bool)
    {
        auto* hitman = Hitman();
        hitman->m_CurrentStatus &= ~0x400000u;
        hitman->m_bNoTurnStrafeMode = false;
        hitman->EnableCollision();
        m_eStatus = eInactive;
        hitman->RestoreDualWeaponAttachAnimation();
        return true;
    }

    void ZHM3MovementHugWall::RemoveControl()
    {
        auto* hitman = Hitman();
        hitman->m_pCameraControl->PopCameraMode(eCameraMode_Console);
        hitman->m_bCameraToggleAllowed = true;
        auto* camera = hitman->m_pCameraControl->m_pCameraConsole;
        ZASSERT(camera->m_nZoomStackCount > 0 && camera->m_nZoomStackCount <= 5);
        --camera->m_nZoomStackCount;
        m_pHitman->SetMovePoolWeight(1.0f);
    }

    void ZHM3MovementHugWall::AttachFromWallBelow(ZHM3HitmanMovementGuide* guide)
    {
        // PC 0x622F20: world Y correction comes after guide-local Z correction.
        SetActiveGuide(guide);
        auto* hitman = Hitman();
        hitman->ActivateAnim(m_pMountFromWallBelow, 4097);
        Glacier::ZVector3 target{};
        hitman->GetRootPoint(target);
        guide->GetNearestMountPos(target, false);
        guide->WorldToGuidePos(target);
        target.z += 50.0f;
        guide->GuideToWorldPos(target);
        const Glacier::ZMat3x3 matrix = guide->m_mGuide;
        const float contact = GetContactFrame(m_pMountFromWallBelow);
        target.y -= 185.0f;
        hitman->SetActiveAnimDestination(matrix.data, target.Get(), contact);
    }

    void ZHM3MovementHugWall::CalcNewSpeed(const float*, const float*, float* speed, float* turn)
    {
        Glacier::vreset(speed);
        Glacier::vreset(turn);
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        if (status & 8)
        {
            m_pActiveAnim = &m_pMoveLeft;
            Glacier::vsub(speed, speed, m_pActiveGuide->m_mGuide.Row(2));
        }
        else if (status & 0x10)
        {
            m_pActiveAnim = &m_pMoveRight;
            Glacier::vadd(speed, speed, m_pActiveGuide->m_mGuide.Row(2));
        }
        else
            m_pActiveAnim = &m_pMoveAmbient;
        Glacier::vsetlen(speed, m_pActiveAnim ? m_pActiveAnim->m_fSpeed * 2.4000001f : 1.0f);
        speed[1] = 0.0f;
    }

    float ZHM3MovementHugWall::GetActiveAnim(Glacier::Animation::Header** header, const float* mat,
        const float* pos, const float* newMat, const float* newPos, int&)
    {
        *header = m_pActiveAnim->m_pHeader;
        if (m_eStatus == eDismountRight || m_eStatus == eDismountLeft || m_eStatus == eDismountForward
            || m_eStatus == eMountLedge90DegLeft || m_eStatus == eMountLedge90DegRight)
            return m_fAnimPrc;
        if (*header == m_pMoveAmbient.m_pHeader)
        {
            m_fAnimPrcAmbient = std::fmod(m_fAnimPrcAmbient + FrameDelta() * 25.0f
                / static_cast<float>((*header)->m_Frames - 1), 1.0f);
            return m_fAnimPrcAmbient;
        }
        return UpdateAnimPrc(*header, m_pActiveAnim->m_vMovement.Get(), mat, pos, newMat, newPos);
    }

    void ZHM3MovementHugWall::GetAnimGroundMovementAtPrc(Glacier::Animation::Header* header,
        const float* mat, const float* pos, float* newMat, float* newPos, float* speed, bool)
    {
        GetAnimGroundMovement(header, static_cast<float>(header->m_Frames - 1) * m_fAnimPrc,
            mat, pos, newMat, newPos, speed, false);
    }

    void ZHM3MovementHugWall::MoveSideDismount(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        // PC 0x61A1C0.
        if (m_eStatus == eDismountRight) m_pActiveAnim = &m_pAnimDismountLedgeRight;
        else if (m_eStatus == eDismountLeft) m_pActiveAnim = &m_pAnimDismountLedgeLeft;
        auto* header = m_pActiveAnim->m_pHeader;
        const float step = FrameDelta() * 25.0f / static_cast<float>(header->m_Frames - 1);
        bool forward = true;
        if (m_fAnimPrc < m_fDismountNoReturn)
        {
            Glacier::ZVector3 direction(m_pActiveGuide->m_mGuide.Row(2));
            if (m_eStatus == eDismountRight) direction = direction * -1.0f;
            forward = CheckDirection(direction, 0.81915206f);
        }
        m_fAnimPrc += forward || m_fAnimPrc >= m_fDismountNoReturn ? step : -step;
        if ((m_bDismountHalfway && m_fAnimPrc >= m_fDismountNoReturn)
            || (!m_bDismountHalfway && m_fAnimPrc >= 1.0f))
        {
            m_eStatus = eInactive;
            SetActiveGuide(nullptr);
            CopyTransform(newMat, newPos, mat, pos);
        }
        else if (m_fAnimPrc > 0.0f)
            GetAnimGroundMovementAtPrc(header, mat, pos, newMat, newPos, newSpeed, forward);
        else
        {
            m_eStatus = eAttached;
            CopyTransform(newMat, newPos, mat, pos);
        }
    }

    void ZHM3MovementHugWall::MoveCorner(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        // PC 0x61A390.
        if (m_eStatus == eMountLedge90DegLeft) m_pActiveAnim = &m_pAnimMountLedge90DegLeft;
        else if (m_eStatus == eMountLedge90DegRight) m_pActiveAnim = &m_pAnimMountLedge90DegRight;
        auto* header = m_pActiveAnim->m_pHeader;
        ZASSERT(header);
        m_fAnimPrc += FrameDelta() * 25.0f / static_cast<float>(header->m_Frames - 1);
        if (m_fAnimPrc >= 1.0f) { m_fAnimPrc = 1.0f; m_eStatus = eAttached; }
        GetAnimGroundMovementAtPrc(header, mat, pos, newMat, newPos, newSpeed, true);
        if (m_eStatus == eAttached) m_fAnimPrc = 0.0f;
    }

    void ZHM3MovementHugWall::MoveLeanFall(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        // PC 0x622D80 deliberately samples the lean header even during the fall branch.
        auto* header = m_pAnimDismountForwardLean.m_pHeader;
        const float step = FrameDelta() * 25.0f / static_cast<float>(header->m_Frames - 1);
        if (m_eStatus == eDismountForward)
        {
            m_pActiveAnim = &m_pAnimDismountForwardLean;
            m_fAnimPrc += m_fAnimPrc >= m_fDismountNoReturn || Hitman()->IsCrouching(true)
                || m_fAnimPrc >= 0.80000001f ? step : -step;
            if (m_fAnimPrc >= 0.99900001f) { m_eStatus = eDismountForwardFall; m_fAnimPrc = 0.0f; }
            else if (m_fAnimPrc <= 0.0f)
            {
                m_fAnimPrc = 0.0f;
                m_eStatus = eAttached;
                CopyTransform(newMat, newPos, mat, pos);
                return;
            }
        }
        else if (m_eStatus == eDismountForwardFall)
        {
            m_pActiveAnim = &m_pAnimDismountForwardLeanFall;
            m_fAnimPrc += step;
            if (m_fAnimPrc >= 1.0f)
            {
                m_fAnimPrc = 0.0f;
                m_eStatus = eInactive;
                SetActiveGuideFromTo(nullptr, newMat, newPos, mat, pos);
                return;
            }
        }
        GetAnimGroundMovementAtPrc(header, mat, pos, newMat, newPos, newSpeed, true);
    }

    void ZHM3MovementHugWall::CorrectGroundPosition(float* position)
    {
        // PC 0x623050.
        Glacier::COLI collision;
        collision.lp = position;
        SubtractCenterOffset(collision.lp);
        collision.lp.y += 50.0f;
        collision.ln = Glacier::ZVector3(0.0f, -100.0f, 0.0f);
        collision.m_bBothSides = false;
        if (Glacier::ZROOT->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, 0x200002, true, false))
        {
            AddCenterOffset(collision.cp);
            std::memcpy(position, collision.cp.Get(), sizeof(float) * 3);
        }
    }

    void ZHM3MovementHugWall::Move(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        // PC 0x628CE0, structured equivalent of the original side-join branches.
        if (!m_pActiveGuide)
        {
            CopyTransform(newMat, newPos, mat, pos);
            Glacier::vsub(newSpeed, newPos, pos);
            return;
        }
        const float movementStep = FrameDelta() * 25.0f;
        Glacier::ZVector3 turn;
        CalcNewSpeed(mat, pos, newSpeed, turn.Get());
        Glacier::vaddscalar(newPos, pos, newSpeed, movementStep);
        if (m_eStatus == eDismountForward || m_eStatus == eDismountForwardFall)
        { MoveLeanFall(mat, pos, newMat, newPos, newSpeed); return; }
        if (m_eStatus == eDismountRight || m_eStatus == eDismountLeft)
        { MoveSideDismount(mat, pos, newMat, newPos, newSpeed); return; }
        if (m_eStatus == eMountLedge90DegLeft || m_eStatus == eMountLedge90DegRight)
        { MoveCorner(mat, pos, newMat, newPos, newSpeed); return; }

        Glacier::ZVector3 root{};
        Hitman()->GetRootPoint(root);
        const Glacier::ZVector3 oldRoot = root;
        m_pActiveGuide->GetLocalPoint(root);
        GetNearestWorldPosToGeom(m_pActiveGuide, root);
        m_pActiveGuide->GetRootPoint(root);
        Glacier::ZVector3 nearestDisplacement = root - oldRoot;
        (void)nearestDisplacement;
        Glacier::ZVector3 local(newPos);
        SubtractCenterOffset(local);
        m_pActiveGuide->WorldToGuidePos(local);
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        const bool moving = !Glacier::vzero(newSpeed);
        if (!moving)
        {
            if ((status & 1) && !(status & 4))
            {
                Glacier::ZVector3 probe(0.0f, 0.0f, -50.0f), nearest;
                Hitman()->GetRootPoint(probe);
                auto* wallGuide = m_pHitman->m_pMovementGuideList->GetNearestGuide(probe,
                    ZHM3HitmanMovementGuide::eClimbWall, 60.0f, 45.0f, nearest, m_pActiveGuide);
                if (wallGuide && wallGuide->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall)
                {
                    nearest.Reset();
                    Hitman()->GetRootPoint(nearest);
                    wallGuide->WorldToGuidePos(nearest);
                    if (nearest.x >= wallGuide->m_vUsableMin.x && nearest.x <= wallGuide->m_vUsableMax.x)
                    {
                        auto* wall = static_cast<ZHM3MovementClimbWall*>(Hitman()->GetMovement(Glacier::HM3MC_CLIMBWALL));
                        MountWallFromLedge(*wall, wallGuide, mat, pos, newMat, newPos);
                        return;
                    }
                }
            }
            if (m_bIsMoving)
            {
                m_bIsMoving = false;
                if (auto* header = m_pActiveAnim->m_pHeader)
                    m_pPlayer->StopAnimSound(((~(header->m_Mask >> 3)) & 1) != 0, 0, false);
            }
        }
        else
        {
            const bool left = local.x < m_pActiveGuide->m_vUsableMin.x && (status & 8);
            const bool right = local.x > m_pActiveGuide->m_vUsableMax.x && (status & 0x10);
            if (left || right)
            {
                Glacier::ZVector3 direction(left ? 60.0f : -60.0f, 0.0f, left ? 0.0f : -25.0f);
                auto* next = CheckMoveToNewGuide(direction, 60.0f);
                if (next && next->m_eGuideType != ZHM3HitmanMovementGuide::eLedge)
                {
                    if (next->m_eGuideType == ZHM3HitmanMovementGuide::eDrainPipe)
                    {
                        Glacier::ZVector3 target(left ? 60.0f : -60.0f, 0.0f, left ? 0.0f : -25.0f);
                        Hitman()->GetRootPoint(target);
                        next->GetNearestMountPos(target, true);
                        bool attach = true;
                        if (left)
                        {
                            Glacier::ZVector3 origin{};
                            Hitman()->GetRootPoint(origin);
                            auto displacement = target - origin;
                            displacement.y = 0.0f;
                            attach = Glacier::vlen2(displacement) < 3600.0f;
                        }
                        if (attach)
                        {
                            Glacier::ZMat3x3 matrix;
                            Glacier::createmat(matrix.data, next->m_mGuide.Row(0), nullptr);
                            AttachToGuidePlayAnimMatPos(next,
                                left ? m_pAnimLedgeToPipeRight : m_pAnimLedgeToPipeLeft,
                                newMat, newPos, mat, pos, matrix.data, target.Get());
                            m_eStatus = eDismountToDrainPipe;
                            return;
                        }
                    }
                    else if ((left && local.x < m_pActiveGuide->m_vGuideMin.x)
                        || (right && local.x > m_pActiveGuide->m_vGuideMax.x))
                    {
                        local.x = left ? m_pActiveGuide->m_vGuideMin.x : m_pActiveGuide->m_vGuideMax.x;
                        SetActiveGuideFromTo(next, newMat, newPos, mat, pos);
                        return;
                    }
                }
                else
                {
                    Glacier::ZVector3 endpoint(left ? m_pActiveGuide->m_vGuideMin.x : m_pActiveGuide->m_vGuideMax.x,
                        m_pActiveGuide->m_vGuideMin.y, 0.0f), nearest;
                    m_pActiveGuide->GuideToWorldPos(endpoint);
                    auto* ledge = m_pHitman->m_pMovementGuideList->GetNearestGuide(endpoint,
                        ZHM3HitmanMovementGuide::eLedge, 51.0f, 180.0f, nearest, m_pActiveGuide);
                    if (ledge)
                    {
                        Glacier::ZVector3 cross;
                        Glacier::vcross(cross, m_pActiveGuide->m_mGuide.Row(0), ledge->m_mGuide.Row(0));
                        if ((left && cross.y > 0.0f) || (right && cross.y < 0.0f))
                        {
                            Glacier::ZVector3 target(left ? ledge->m_vGuideMin.x : ledge->m_vGuideMax.x,
                                ledge->m_vGuideMin.y, 0.0f);
                            ledge->GuideToWorldPos(target);
                            AddCenterOffset(target);
                            std::memcpy(newPos, target.Get(), sizeof(float) * 3);
                        }
                        else
                        {
                            m_eStatus = left ? eMountLedge90DegRight : eMountLedge90DegLeft;
                            InitAnimGroundMovement(nullptr, 0.0f);
                        }
                        m_fAnimPrc = 0.0f;
                        m_fDismountNoReturn = 0.45f;
                        SetActiveGuideFromTo(ledge, newMat, newPos, mat, pos);
                        return;
                    }
                    const uint32_t flags = m_pActiveGuide->m_lGuideFlags;
                    if (flags & (left ? 1u : 2u))
                    {
                        m_eStatus = left ? eDismountRight : eDismountLeft;
                        InitAnimGroundMovement(left ? m_pAnimDismountLedgeLeft.m_pHeader : m_pAnimDismountLedgeRight.m_pHeader, 0.0f);
                        m_fAnimPrc = 0.0f;
                        m_fDismountNoReturn = 0.45f;
                        m_bDismountHalfway = (flags & (left ? 0x200u : 0x100u)) != 0;
                        MoveSideDismount(mat, pos, newMat, newPos, newSpeed);
                        return;
                    }
                    local.x = left ? m_pActiveGuide->m_vUsableMin.x : m_pActiveGuide->m_vUsableMax.x;
                }
            }
            if (!m_bIsMoving)
            {
                m_bIsMoving = true;
                if (auto* header = m_pActiveAnim->m_pHeader)
                    m_pPlayer->StartAnimSound(header->m_SoundIndex, ((~(header->m_Mask >> 3)) & 1) != 0,
                        nullptr, static_cast<float>(header->m_Frames - 1) * m_fAnimPrc, false, 0);
            }
        }
        m_pActiveGuide->GuideToWorldPos(local);
        AddCenterOffset(local);
        std::memcpy(newPos, local.Get(), sizeof(float) * 3);
        if (m_eStatus > eInactive && m_eStatus <= eMounting)
        {
            m_pActiveGuide->WorldToGuidePos(local);
            const float blend = FrameDelta() * 10.0f >= 1.0f ? 1.0f : FrameDelta() * 10.0f;
            local.z += blend * (m_pActiveGuide->GetAttachDist() - local.z);
            m_pActiveGuide->GuideToWorldPos(local);
            std::memcpy(newPos, local.Get(), sizeof(float) * 3);
        }
        Glacier::ZVector3 facing, target(m_pActiveGuide->m_mGuide.Row(0));
        target = target * -1.0f;
        Glacier::vangpul(facing, mat, target, movementStep * 0.34906587f);
        facing.y = 0.0f;
        Glacier::createmat(newMat, facing, nullptr);
        NormalizeMatrix(newMat);
        CorrectGroundPosition(newPos);
    }
}
