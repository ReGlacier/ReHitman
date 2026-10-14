#include <BloodMoney/Game/ZHM3MovementClimbThroughWindow.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace
    {
        // PC 0x437DF0, angular vector interpolation used by matrix interpolation 0x4380F0.
        void InterpolateDirection(Glacier::ZVector3& result, const Glacier::ZVector3& from,
            const Glacier::ZVector3& to, float factor)
        {
            Glacier::ZVector3 source = from;
            float sourceLength = source.Length();
            if (sourceLength < 0.0000099999997f)
            {
                source = Glacier::ZVector3{1.0f, 0.0f, 0.0f};
                sourceLength = 1.0f;
            }
            const float targetLength = to.Length();
            Glacier::ZMat3x3 basis;
            Glacier::vnorm(basis.Row(2), to);
            Glacier::vnorm(source);
            Glacier::vcross(basis.Row(1), source, basis.Row(2));
            if (basis.Row(1).Length() < 0.001f)
            {
                const Glacier::ZVector3 axis = basis.Row(2).y < 0.1f
                    ? Glacier::ZVector3{1.0f, 0.0f, 0.0f} : Glacier::ZVector3{0.0f, 1.0f, 0.0f};
                Glacier::vcross(basis.Row(1), axis, basis.Row(2));
            }
            Glacier::vcross(basis.Row(0), basis.Row(1), basis.Row(2));
            Glacier::vnorm(basis.Row(1));
            Glacier::vnorm(basis.Row(0));
            Glacier::ZVector3 local;
            Glacier::vmtmul(local, source, basis);
            float angle = Glacier::GetAngle(local.x, local.z);
            if (angle < 0.0f)
                angle += 6.2831855f;
            if (angle > 3.1415927f)
                angle -= 6.2831855f;
            const Glacier::ZVector3 rotation{0.0f, angle * factor, 0.0f};
            Glacier::vrot(local, rotation);
            Glacier::vmmul(result, local, basis);
            Glacier::vscalar(result, (targetLength - sourceLength) * factor + sourceLength);
        }
        void InterpolateMatrix(Glacier::ZMat3x3& result, const Glacier::ZMat3x3& from,
            const Glacier::ZMat3x3& to, float factor)
        {
            // PC 0x4380F0: nlerp for acute axes, angular interpolation for opposing axes.
            if (factor < 0.00012207031f)
            {
                result = from;
                return;
            }
            if (factor > 0.99987793f)
            {
                result = to;
                return;
            }
            if (Glacier::vdot(from.Row(0), to.Row(0)) <= 0.0f
                || Glacier::vdot(from.Row(1), to.Row(1)) <= 0.0f)
            {
                InterpolateDirection(result.Row(0), from.Row(0), to.Row(0), factor);
                if (Glacier::vnorm(result.Row(0)) >= 0.00012207031f)
                {
                    Glacier::vpul(result.Row(1), from.Row(1), to.Row(1), factor);
                    if (Glacier::vnorm(result.Row(1)) >= 0.00012207031f)
                    {
                        Glacier::vcross(result.Row(2), result.Row(1), result.Row(0));
                        if (Glacier::vnorm(result.Row(2)) >= 0.00012207031f)
                        {
                            Glacier::vcross(result.Row(1), result.Row(0), result.Row(2));
                            return;
                        }
                    }
                }
                result = from;
            }
            else
            {
                Glacier::vpul(result.Row(0), from.Row(0), to.Row(0), factor);
                Glacier::vpul(result.Row(1), from.Row(1), to.Row(1), factor);
                Glacier::vcross(result.Row(2), result.Row(1), result.Row(0));
                Glacier::vnorm(result.Row(2));
                Glacier::vnorm(result.Row(1));
                Glacier::vcross(result.Row(0), result.Row(2), result.Row(1));
            }
        }
    }
    namespace ThroughWindowProperties
    {
        using namespace Glacier::RTP;
        // PC 0x80B0B4..0x80B17C, in PC linked-list order; all names null and filters 2.
        static ZDataProperty<float> TurnPrc{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_fTurnPrc)};
        static ZDataProperty<float[9]> OriginalFacing{
            .m_Node = {.m_Next = TurnPrc, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_mOriginalFacing))};
        static ZDataProperty<Glacier::Animation::Header*> Anim{
            .m_Node = {.m_Next = OriginalFacing, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_Animation_Header_ptr,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_pAnim)};
        static ZDataProperty<bool> Reverse{
            .m_Node = {.m_Next = Anim, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_bReverse)};
        static ZDataProperty<float[3]> SerializedPoint{
            .m_Node = {.m_Next = Reverse, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_vCameraPos2))};
        static ZDataProperty<float[3]> CameraPosition{
            .m_Node = {.m_Next = SerializedPoint, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_vCameraPosition))};
        static ZDataProperty<float[3]> DestinationPosition{
            .m_Node = {.m_Next = CameraPosition, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_vDestination))};
        static ZDataProperty<float[9]> DestinationMatrix{
            .m_Node = {.m_Next = DestinationPosition, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_mDestination))};
        static ZDataProperty<float[3]> StartPosition{
            .m_Node = {.m_Next = DestinationMatrix, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_vStart))};
        static ZDataProperty<float[9]> StartMatrix{
            .m_Node = {.m_Next = StartPosition, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_mStart))};
        static ZDataProperty<float> AlignPrc{
            .m_Node = {.m_Next = StartMatrix, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbThroughWindow, m_fAlignPrc)};
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementClimbThroughWindow, Glacier::RTP::ZPropertyInfo, Info,
        (Glacier::RTP::ZPropertyInfo{ThroughWindowProperties::AlignPrc, &ZHM3MovementBaseMove::Info, nullptr}));

    ZHM3MovementClimbThroughWindow::ZHM3MovementClimbThroughWindow(ZHitman3* pHitman, uint32_t lType)
        : ZHM3MovementBaseMove(pHitman, lType), ZHM3MovementGuideTools(),
          m_eStatus(eInactive), m_bReverse(false), m_pAnim(nullptr)
    {
        m_pActiveAnim = nullptr; // PC 0x61AAA0; remaining state is initialized on control acquisition/GetAnims.
    }
    ZHM3MovementClimbThroughWindow::~ZHM3MovementClimbThroughWindow() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementClimbThroughWindow::GetProperties() const { return Info; }
    void ZHM3MovementClimbThroughWindow::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        // PC 0x629F50; no base/secondary serializer call in this body.
        int32_t status = static_cast<int32_t>(m_eStatus);
        stream.Exchange("m_eStatus", status);
        m_eStatus = static_cast<EStatus>(status);
    }

    bool ZHM3MovementClimbThroughWindow::WantControl(const float* pMat, const float* pPos, const float* pSpeed)
    {
        // PC 0x62B770; the register-only apparent arguments are decompiler artifacts.
        if (m_eStatus != eInactive)
            return true;
        auto* hitman = Hitman();
        if (!hitman->CanUseMovementGuides() || hitman->HasBlockedMovementAction() || hitman->IsDoingItemActions())
            return false;
        if (hitman->GetActiveMovementType() != Glacier::HM3MC_WALLHUG)
        {
            // PC 0x621610 tests the OLD stored 3D squared speed before replacing it.
            const bool wasMoving = Glacier::vlen2(m_vHitmanLastSpeed) > 0.00012207031f;
            const bool isMoving = StoreHitmanLastSpeed(hitman, pSpeed);
            if (!wasMoving || !isMoving)
                return false;
        }
        Glacier::ZVector3 position = hitman->BaseGeom()->m_vCen;
        hitman->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eWindow, 70.0f, 180.0f, nearest, nullptr);
        if (!guide)
            return false;
        ZASSERT(guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        Glacier::ZVector3 direction = guide->m_mGuide.Row(0);
        Glacier::ZVector3 local{};
        hitman->GetRootPoint(local);
        guide->WorldToGuidePos(local);
        if (local.z > 0.0f)
            Glacier::vscalar(direction, -1.0f);
        if (!CheckDirection(direction, 0.57357645f))
            return false;
        const bool fromLedge = hitman->GetActiveMovementType() == Glacier::HM3MC_WALLHUG;
        if (fromLedge)
        {
            Glacier::ZVector3 ledgePosition{};
            hitman->GetRootPoint(ledgePosition);
            guide->WorldToGuidePos(ledgePosition);
            if (guide->m_vGuideSize.x + 15.0f < std::fabs(ledgePosition.x))
                return false;
            guide->GuideToWorldPos(ledgePosition);
            Glacier::ZVector3 normal;
            m_pActiveGuide->GetRootNormal(normal);
            Glacier::ZVector3 unusedEnd;
            Glacier::vaddscalar(unusedEnd, ledgePosition, normal, 100.0f);
            Glacier::vscalar(normal, -1.0f);
            Glacier::vnorm(normal);
            Glacier::createmat(m_mOriginalFacing, normal, nullptr);
            hitman->m_pCameraControl->PopCameraMode(eCameraMode_Console);
        }
        m_pPreviousGuide = m_pActiveGuide;
        m_pActiveGuide = guide;
        m_eStatus = eAlign;
        m_pAnim = m_pWindowLow && guide->BaseGeom()->m_vSize.y <= 30.0f ? m_pWindowLow : m_pWindowIn;
        m_mStart = pMat;
        m_vStart = pPos;
        SubtractCenterOffset(m_vStart);
        CalcWindowMatPos();
        m_fAlignPrc = 0.0f;
        if (fromLedge)
        {
            if (hitman->IsCollisionEnabled())
                hitman->DisableCollision();
            InitAnimGroundMovement(m_pWindowIn180, 0.0f);
            m_eStatus = eTurn;
            m_fAlignPrc = 1.0f;
            m_fTurnPrc = 0.0f;
        }
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = true;
        ZASSERT(m_pAnim != nullptr);
        return true;
    }

    void ZHM3MovementClimbThroughWindow::CalcWindowMatPos()
    {
        // PC 0x629D50.
        const bool large = m_pActiveGuide->m_vGuideSize.x > 50.000122f;
        Glacier::ZVector3 local{};
        Hitman()->GetRootPoint(local);
        m_pActiveGuide->WorldToGuidePos(local);
        Glacier::ZVector3 direction = m_pActiveGuide->m_mGuide.Row(0);
        if (local.z <= 0.0f)
            Glacier::vscalar(direction, -1.0f);
        Glacier::createmat(m_mDestination, direction, m_pActiveGuide->m_mGuide.Row(1));
        m_vDestination = local.z > 0.0f ? m_pActiveGuide->m_vMountPoint : m_pActiveGuide->m_vDismountPoint;
        if (m_pAnim == m_pWindowLow)
        {
            m_pActiveGuide->WorldToGuidePos(m_vDestination);
            m_vDestination.z = m_vDestination.z > 0.0f ? 40.0f : -40.0f;
            m_pActiveGuide->GuideToWorldPos(m_vDestination);
        }
        if (large)
            CalcLargeWindowProperties();
        m_vCameraPosition = Glacier::ZVector3{0.0f, 50.0f, local.z <= 0.0f ? 175.0f : -175.0f};
        m_pActiveGuide->GuideToWorldPos(m_vCameraPosition);
        Glacier::ZVector3 focus = m_pActiveGuide->m_vGuideOrigin;
        focus.y += 50.0f;
        Hitman()->m_pCameraControl->SetAndActivatePositionalCamera(m_vCameraPosition, focus);
    }
    bool ZHM3MovementClimbThroughWindow::CheckForWindowFrame(float* pGuidePos)
    {
        // PC 0x61AB30, static-only line probe with both sides enabled.
        Glacier::ZVector3 start{0.0f, 30.0f, 0.0f};
        Glacier::ZVector3 end{m_pActiveGuide->m_vGuideSize.x + 15.0f, 30.0f, 0.0f};
        if (pGuidePos[0] < 0.0f)
            end.x *= -1.0f;
        m_pActiveGuide->GuideToWorldPos(start);
        m_pActiveGuide->GuideToWorldPos(end);
        Glacier::COLI collision;
        collision.lp = start;
        collision.ln = end - start;
        collision.m_bBothSides = true;
        return Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 127, 0x200002, true, false);
    }
    void ZHM3MovementClimbThroughWindow::CalcLargeWindowProperties()
    {
        // PC 0x623660; comparisons verified against PC instructions, not decompiler x87 flag artifacts.
        Glacier::ZVector3 destination = m_vDestination;
        m_pActiveGuide->WorldToGuidePos(destination);
        Glacier::ZVector3 player{};
        Hitman()->GetRootPoint(player);
        m_pActiveGuide->WorldToGuidePos(player);
        const bool frame = CheckForWindowFrame(player);
        m_bReverse = false;
        const bool front = player.z > 0.0f;
        destination = front ? m_pActiveGuide->m_vMountPoint : m_pActiveGuide->m_vDismountPoint;
        m_pActiveGuide->WorldToGuidePos(destination);
        const float distance = std::fabs(player.x);
        const bool center = std::fabs(destination.x) - distance >= distance;
        if (center)
            destination.x = 0.0f;
        if (!frame && !center)
            destination.x += front ? -20.0f : 20.0f;
        const bool oppositeSide = front ? player.x < 0.0f : player.x > 0.0f;
        bool suitcaseMirror = false;
        if (oppositeSide)
        {
            destination.x *= -1.0f;
            if (!center)
            {
                m_bReverse = true;
                suitcaseMirror = Hitman()->IsCarryingSuitcase(false);
                if (suitcaseMirror && frame)
                    destination.x += front ? 20.0f : -20.0f;
            }
        }
        if (frame && !center && !suitcaseMirror)
        {
            m_pAnim = m_pWindowIn;
        }
        else
        {
            m_pAnim = m_pPassObstacle;
            destination.z += destination.z <= 0.0f ? -20.0f : 20.0f;
        }
        if (m_pWindowLow && m_pActiveGuide->BaseGeom()->m_vSize.y < 30.0f)
        {
            m_pAnim = m_pWindowLow;
            m_bReverse = false;
            destination.z = destination.z > 0.0f ? 40.0f : -40.0f;
        }
        m_pActiveGuide->GuideToWorldPos(destination);
        m_vDestination = destination;
    }

    void ZHM3MovementClimbThroughWindow::GotControl()
    {
        // PC 0x6239D0.
        Hitman()->m_bCameraToggleAllowed = false;
        Hitman()->DragBody(nullptr);
        m_pHitman->SetMovePoolWeight(2.0f);
        if (Hitman()->IsDualWeaponInBothHands())
            Hitman()->m_DontAnimateAttachers = 1;
        Hitman()->m_DontAnimateAttachers = Hitman()->IsCarryingSuitcase(false) ? 0 : m_bReverse ? 2 : 1;
        Hitman()->m_bLandingOnLedge = false;
        if (m_eStatus == eTurn && Hitman()->IsCollisionEnabled())
            Hitman()->DisableCollision();
    }
    bool ZHM3MovementClimbThroughWindow::TerminateControl(bool)
    {
        // PC 0x623B70.
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = false;
        m_bReverse = false;
        if (Hitman()->IsDualWeaponInBothHands())
            Hitman()->m_DontAnimateAttachers = 0;
        Hitman()->m_DontAnimateAttachers = 0;
        return true;
    }
    void ZHM3MovementClimbThroughWindow::RemoveControl()
    {
        // PC 0x623BE0; ledge movement is existing shared foundation data, not a raw-offset write.
        m_eStatus = eInactive;
        Hitman()->EnableCollision();
        m_pHitman->SetMovePoolWeight(1.0f);
        Glacier::ZVector3 position{};
        Hitman()->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eLedge, 50.0f, 180.0f, nearest, nullptr);
        if (guide)
        {
            m_pPreviousGuide = m_pActiveGuide;
            m_pActiveGuide = guide;
            static_cast<ZHM3MovementHugWall*>(Hitman()->GetMovement(Glacier::HM3MC_WALLHUG))->m_eStatus = eAttached;
            Hitman()->m_bLandingOnLedge = true;
        }
        Hitman()->m_pCameraControl->PopCameraMode(eCameraMode_None);
        Hitman()->m_bCameraToggleAllowed = true;
    }
    void ZHM3MovementClimbThroughWindow::AnimEnd(Glacier::Animation::ActiveAnimation* pAnimation)
    {
        // PC 0x61AC20.
        if (pAnimation->header == m_pWindowIn180)
            m_eStatus = eAlign;
        else if (pAnimation->header == m_pPassObstacle || pAnimation->header == m_pWindowLow || pAnimation->header == m_pWindowIn)
            m_eStatus = eInactive;
    }
    float ZHM3MovementClimbThroughWindow::GetActiveAnim(Glacier::Animation::Header** ppHeader,
        const float*, const float*, const float*, const float*, int&)
    {
        // PC 0x61AC60: lMode is deliberately unchanged.
        if (m_eStatus != eTurn)
        {
            *ppHeader = nullptr;
            return 1.0f;
        }
        m_fTurnPrc += FrameDelta() * (25.0f / static_cast<float>(m_pWindowIn180->m_Frames - 1));
        *ppHeader = m_pWindowIn180;
        if (m_fTurnPrc <= 1.0f)
            return m_fTurnPrc;
        m_eStatus = eAlign;
        return 1.0f;
    }
    void ZHM3MovementClimbThroughWindow::GetAnims()
    {
        // PC 0x61ACF0, including the exact lookup order.
        m_pWindowIn = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/WindowIn"));
        m_pPassObstacle = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PassObstacle_100_Right_Walk"));
        m_pWindowLow = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/Window_Low"));
        m_pWindowIn180 = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/WindowIn_180"));
    }
    void ZHM3MovementClimbThroughWindow::Move(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        // PC 0x623D70. Alignment leaves speed untouched; only turning/no-guide exits assign it.
        if (!m_pActiveGuide)
        {
            std::memcpy(pNewMat, pMat, sizeof(Glacier::ZMat3x3));
            Glacier::vcpy(pNewPos, pPos);
            Glacier::vsub(pNewSpeed, pNewPos, pPos);
            return;
        }
        Glacier::ZVector3 position;
        if (m_eStatus == eTurn)
        {
            Glacier::vpul(position, m_vStart, m_vDestination, m_fTurnPrc);
            Glacier::ZVector3 original = m_mOriginalFacing.Row(0);
            Glacier::ZVector3 direction = m_mDestination.Row(0);
            Glacier::vnorm(original);
            Glacier::vnorm(direction);
            const float degrees = std::min(std::fabs(std::acos(Glacier::vdot(direction, original)) * 57.295776f), 179.99988f);
            const Glacier::ZVector3 rotation{0.0f, degrees * m_fTurnPrc * 0.017453292f, 0.0f};
            Glacier::vcpy(direction, original);
            Glacier::vrot(direction, rotation);
            Glacier::createmat(pNewMat, direction, nullptr);
            AddCenterOffset(position);
            Glacier::vcpy(pNewPos, position);
            Glacier::vsub(pNewSpeed, pNewPos, pPos);
        }
        else
        {
            Glacier::vpul(position, m_vStart, m_vDestination, m_fAlignPrc);
            Glacier::ZMat3x3 matrix;
            InterpolateMatrix(matrix, m_mStart, m_mDestination, m_fAlignPrc);
            std::memcpy(pNewMat, matrix.Get(), sizeof(matrix));
            AddCenterOffset(position);
            Glacier::vcpy(pNewPos, position);
            if (m_eStatus == eAlign && m_fAlignPrc >= 1.0f)
            {
                m_eStatus = eClimb;
                ZASSERT(m_pAnim != nullptr);
                Hitman()->ActivateAnim(m_pAnim, m_bReverse ? 36865 : 4097);
                if (Hitman()->IsCollisionEnabled())
                    Hitman()->DisableCollision();
            }
            m_fAlignPrc += FrameDelta() * 8.0f;
        }
    }
}
