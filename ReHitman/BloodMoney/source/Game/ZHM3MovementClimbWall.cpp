#include <BloodMoney/Game/ZHM3MovementClimbWall.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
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
    using Glacier::ZVector3;

    namespace
    {
        void CopyMatPos(float* mat, float* pos, const float* sourceMat, const float* sourcePos)
        {
            std::memcpy(mat, sourceMat, sizeof(float) * 9);
            std::memcpy(pos, sourcePos, sizeof(float) * 3);
        }

        bool CarryingSuitcase(ZHitman3* hitman)
        {
            auto* item = hitman->GetLHandItem();
            return item && hitman->IsItemSuitcase(item, false);
        }

        void ConstructVariation(Glacier::ZAnimVariationDefs& variation)
        {
            variation.m_hAnim.iIndex = -1;
            variation.m_pHeader = nullptr;
            variation.SetAnimProperties();
        }

        void ResolveVariation(ZHM3MovementClimbWall& movement, Glacier::ZAnimVariationDefs& variation,
            const char* name)
        {
            variation.m_hAnim = movement.FindAnimHandle(name);
            variation.m_pHeader = variation.m_hAnim.IsValid()
                ? movement.Hitman()->GetAnimHeaderFromVariation(variation.m_hAnim,
                                    static_cast<uint8_t>(movement.Hitman()->m_iAnimVariationFlags),
                                    Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) : nullptr;
            variation.SetAnimProperties();
        }
    }

    namespace ClimbWallProperties
    {
        using namespace Glacier::RTP;

        static void ExchangeDestination(cNode*, Glacier::ISerializerStream* stream,
            Glacier::ZSerializableBase* object)
        {
            auto& movement = static_cast<ZHM3MovementClimbWall&>(*object);
            stream->ExchangeArray(nullptr, movement.m_vDestination.Get(), 3);
        }
        static void ExchangeMatrix(cNode*, Glacier::ISerializerStream* stream,
            Glacier::ZSerializableBase* object)
        {
            auto& movement = static_cast<ZHM3MovementClimbWall&>(*object);
            stream->ExchangeArray(nullptr, movement.m_mDestination.data, 9);
        }
        static void ExchangeGuidePosition(cNode*, Glacier::ISerializerStream* stream,
            Glacier::ZSerializableBase* object)
        {
            auto& movement = static_cast<ZHM3MovementClimbWall&>(*object);
            stream->ExchangeArray(nullptr, movement.m_vGuidePosition.Get(), 3);
        }
        static cVirtualTable DestinationTable{ExchangeDestination, ExchangeDestination};
        static cVirtualTable MatrixTable{ExchangeMatrix, ExchangeMatrix};
        static cVirtualTable GuidePositionTable{ExchangeGuidePosition, ExchangeGuidePosition};
        static cProperty Destination{{nullptr, nullptr, 2}, &DestinationTable};
        static cProperty Matrix{{&Destination.m_Node, nullptr, 2}, &MatrixTable};
        static cProperty GuidePosition{{&Matrix.m_Node, nullptr, 2}, &GuidePositionTable};
    }

    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementClimbWall, Glacier::RTP::ZPropertyInfo, Info,
        (Glacier::RTP::ZPropertyInfo{&ClimbWallProperties::GuidePosition.m_Node, &ZHM3MovementBaseMove::Info, nullptr}));

    ZHM3MovementClimbWall::ZHM3MovementClimbWall(Glacier::ZPlayer* player, uint32_t type)
        : ZHM3MovementBaseMove(player, type), ZHM3MovementGuideTools(),
          m_vGuidePosition{}, m_eClimbStatus(eInactive), m_eMovementStatus(eNoMovement)
    {
        Glacier::ZAnimVariationDefs* variations[]{&m_FenceUp, &m_FenceDown, &m_FenceLeft,
            &m_FenceLeftDown, &m_FenceLeftUp, &m_FenceRight, &m_FenceRightDown, &m_FenceRightUp,
            &m_Mount, &m_UBMount, &m_Unmount, &m_LedgeUp, &m_FenceLean, &m_FenceToFall, &m_RoofToFence};
        for (auto* variation : variations)
            ConstructVariation(*variation);
        m_pActiveAnim = nullptr;
    }

    ZHM3MovementClimbWall::~ZHM3MovementClimbWall() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3MovementClimbWall::GetProperties() const
    {
        return Info;
    }

    void ZHM3MovementClimbWall::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        int32_t status = m_eClimbStatus;
        stream.Exchange("m_eClimbStatus", status);
        m_eClimbStatus = static_cast<EClimbStatus>(status);
        status = m_eMovementStatus;
        stream.Exchange("m_eMovementStatus", status);
        m_eMovementStatus = static_cast<EMovementStatus>(status);
    }

    void ZHM3MovementClimbWall::GetAnims()
    {
        ResolveVariation(*this, m_FenceUp, "/Climb/FenceUp");
        ResolveVariation(*this, m_FenceDown, "/Climb/FenceDown");
        ResolveVariation(*this, m_FenceLeft, "/Climb/FenceLeft");
        ResolveVariation(*this, m_FenceLeftDown, "/Climb/FenceLeftDown");
        ResolveVariation(*this, m_FenceLeftUp, "/Climb/FenceLeftUp");
        ResolveVariation(*this, m_FenceRight, "/Climb/FenceRight");
        ResolveVariation(*this, m_FenceRightDown, "/Climb/FenceRightDown");
        ResolveVariation(*this, m_FenceRightUp, "/Climb/FenceRightUp");
        ResolveVariation(*this, m_Mount, "/Climb/Mount");
        ResolveVariation(*this, m_UBMount, "/Climb/UB_Mount");
        ResolveVariation(*this, m_Unmount, "/Climb/UnMount");
        ResolveVariation(*this, m_LedgeUp, "/Climb/LedgeUp");
        ResolveVariation(*this, m_FenceLean, "/Climb/FenceLean");
        ResolveVariation(*this, m_FenceToFall, "/Climb/FenceToFall");
        ResolveVariation(*this, m_RoofToFence, "/Climb/Roof_To_Fence");
        m_pFenceToRoof = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/FenceToRoof"));
        m_pUBFenceUp = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceUp");
        m_pUBFenceDown = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceDown");
        m_pUBFenceLeft = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceLeft");
        m_pUBFenceLeftUp = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceLeftUp");
        m_pUBFenceLeftDown = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceLeftDown");
        m_pUBFenceRight = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceRight");
        m_pUBFenceRightUp = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceRightUp");
        m_pUBFenceRightDown = Hitman()->GetAnimHeaderFromHandleName("/Climb/UB_FenceRightDown");
    }

    bool ZHM3MovementClimbWall::CheckMovementStart(const float* speed)
    {
        // PC 0x621610 tests the previous full vector against zero, then stores the new vector.
        const bool wasMoving = m_vHitmanLastSpeed.x * m_vHitmanLastSpeed.x +
            m_vHitmanLastSpeed.y * m_vHitmanLastSpeed.y + m_vHitmanLastSpeed.z * m_vHitmanLastSpeed.z > 0.0f;
        const bool moving = StoreHitmanLastSpeed(Hitman(), speed);
        return !wasMoving && moving;
    }

    bool ZHM3MovementClimbWall::WantControl(const float*, const float*, const float* speed)
    {
        if (m_pActiveGuide && m_pActiveGuide->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall)
            return true;
        auto* hitman = Hitman();
        if (!hitman->CanUseMovementGuides() && !hitman->IsInScopeMode())
            return false;
        if (hitman->HasBlockedMovementAction())
            return false;
        ZVector3 position{};
        hitman->GetRootPoint(position);
        ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eClimbWall, 51.0f, 45.0f, nearest, nullptr);
        if (!guide)
            return false;
        ZVector3 local = position;
        guide->WorldToGuidePos(local);
        bool fromRoof = false;
        if (local.z < 0.0f)
        {
            fromRoof = CanMountFromRoof(*guide);
            if (!fromRoof || local.z < -30.0f || !CheckMountDirection(nearest, 0.25881904f, true))
                return false;
        }
        else
        {
            if (std::fabs(local.y) > 40.0f)
                return false;
            if (hitman->IsRunning() && !StoreHitmanLastSpeed(hitman, speed))
                return false;
            if (!hitman->IsRunning() && !CheckMovementStart(speed))
                return false;
            if (hitman->IsInScopeMode() || hitman->IsDoingItemActions() ||
                !CheckMountDirection(nearest, 0.70710677f, false))
                return false;
        }
        AttachToWall(guide, true);
        m_fAnimPrc = 0.0f;
        if (m_eClimbStatus != eInactive)
        {
            ZASSERT(false);
            return true;
        }
        if (fromRoof)
        {
            m_eClimbStatus = eMountFromRoof;
            CalculateRoofMountDestination();
            hitman->ActivateAnim(m_RoofToFence.m_pHeader, 1);
            hitman->SetActiveAnimDestination(m_mDestination.data, m_vDestination.Get(), 3.0f);
        }
        else
        {
            m_eClimbStatus = eAttached;
            hitman->ActivateAnim(m_Mount.m_pHeader, 4097);
            hitman->SetActiveAnimDestination(m_mDestination.data, m_vDestination.Get(),
                static_cast<float>(m_Mount.m_pHeader->m_Frames - 1));
            hitman->PrepareHandsForGuideMovement();
            if (CarryingSuitcase(hitman))
                hitman->ActivateAnim(m_UBMount.m_pHeader, 6145);
        }
        hitman->m_pCameraControl->PushCameraMode(eCameraMode_Console);
        hitman->m_bCameraToggleAllowed = false;
        if (m_eClimbStatus != eMountFromRoof)
        {
            hitman->m_bMountingWallFromBelow = true;
            return false;
        }
        return true;
    }

    void ZHM3MovementClimbWall::GotControl()
    {
        auto* hitman = Hitman();
        hitman->m_CurrentStatus |= 0x400000u;
        hitman->DisableCollision();
        hitman->m_bStrafeModeActive = true;
        hitman->m_pCameraControl->m_pCameraConsole->m_bFastSpring = true;
        hitman->DragBody(nullptr);
        hitman->PrepareHandsForGuideMovement();
        hitman->m_bMountingWallFromBelow = false;
        m_pHitman->SetMovePoolWeight(2.0f);
        if (m_eClimbStatus == eMountFromRoof || m_eClimbStatus == eResumeFromRoof)
        {
            m_fAnimPrc = 0.0f;
            InitAnimGroundMovement(nullptr, 0.0f);
            m_pActiveAnim = &m_FenceDown;
            m_eMovementStatus = eNoMovement;
            if (m_eClimbStatus == eResumeFromRoof)
            {
                hitman->m_pCameraControl->PushCameraMode(eCameraMode_Console);
                hitman->m_bCameraToggleAllowed = false;
                m_eClimbStatus = eMountFromRoof;
                m_fAnimPrc = 0.3f;
            }
        }
    }

    bool ZHM3MovementClimbWall::TerminateControl(bool)
    {
        auto* hitman = Hitman();
        hitman->m_CurrentStatus &= ~0x400000u;
        hitman->EnableCollision();
        hitman->m_bStrafeModeActive = false;
        m_eClimbStatus = eInactive;
        m_eMovementStatus = eNoMovement;
        m_pActiveAnim = nullptr;
        if (hitman->IsDualWeaponInBothHands())
            hitman->m_DontAnimateAttachers = 0;
        return true;
    }

    void ZHM3MovementClimbWall::RemoveControl()
    {
        auto* hitman = Hitman();
        hitman->m_pCameraControl->m_pCameraConsole->m_bFastSpring = false;
        hitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        hitman->m_bCameraToggleAllowed = true;
        m_pHitman->SetMovePoolWeight(1.0f);
    }

    void ZHM3MovementClimbWall::CalcNewSpeed(const float*, const float*, float* wantedSpeed, float* turnSpeed)
    {
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        ZVector3 speed{};
        std::fill_n(turnSpeed, 3, 0.0f);
        const ZVector3 horizontal{m_pActiveGuide->m_mGuide.data[6],
            m_pActiveGuide->m_mGuide.data[7], m_pActiveGuide->m_mGuide.data[8]};
        const ZVector3 vertical{m_pActiveGuide->m_mGuide.data[3],
            m_pActiveGuide->m_mGuide.data[4], m_pActiveGuide->m_mGuide.data[5]};
        if ((status & 8u) != 0)
        {
            m_pActiveAnim = &m_FenceLeft;
            speed += horizontal;
            m_eMovementStatus = eLeft;
        }
        else if ((status & 0x10u) != 0)
        {
            m_pActiveAnim = &m_FenceRight;
            speed -= horizontal;
            m_eMovementStatus = eRight;
        }
        if ((status & 1u) != 0)
        {
            if ((status & 4u) != 0)
            {
                m_pActiveAnim = &m_FenceDown;
                speed -= vertical;
                m_eMovementStatus = eDown;
                if ((status & 0x10u) != 0)
                {
                    m_pActiveAnim = &m_FenceRightDown;
                    m_eMovementStatus = eRightDown;
                }
                else if ((status & 8u) != 0)
                {
                    m_pActiveAnim = &m_FenceLeftDown;
                    m_eMovementStatus = eLeftDown;
                }
            }
            else
            {
                m_pActiveAnim = &m_FenceUp;
                speed += vertical;
                m_eMovementStatus = eUp;
                if ((status & 0x10u) != 0)
                {
                    m_pActiveAnim = &m_FenceRightUp;
                    m_eMovementStatus = eRightUp;
                }
                else if ((status & 8u) != 0)
                {
                    m_pActiveAnim = &m_FenceLeftUp;
                    m_eMovementStatus = eLeftUp;
                }
            }
        }
        if (!m_pActiveAnim)
            m_pActiveAnim = &m_FenceUp;
        Glacier::vsetlen(speed.Get(), m_pActiveAnim ? m_pActiveAnim->m_fSpeed * 2.4000001f : 1.0f);
        std::memcpy(wantedSpeed, speed.Get(), sizeof(float) * 3);
    }

    float ZHM3MovementClimbWall::UpdateClimbAnimPrc(Glacier::Animation::Header*, const float* movement,
        const float*, const float* pos, const float* newMat, const float* newPos, bool wrap)
    {
        ZVector3 direction = movement;
        const float length = Glacier::vnorm(direction);
        if (length != 0.0f)
        {
            ZVector3 displacement = ZVector3(newPos) - ZVector3(pos);
            Glacier::vmtmul(displacement.Get(), newMat);
            const float advance = displacement.Length() / length;
            const float next = m_fAnimPrc + advance;
            CheckGroundContact(m_fAnimPrc, next);
            m_fAnimPrc += advance;
        }
        if (wrap)
        {
            m_fAnimPrc = std::fmod(m_fAnimPrc, 1.0f);
            if (m_fAnimPrc < 0.0f)
                m_fAnimPrc += 1.0f;
        }
        return m_fAnimPrc;
    }

    float ZHM3MovementClimbWall::GetActiveAnim(Glacier::Animation::Header** header, const float* mat,
        const float* pos, const float* newMat, const float* newPos, int&)
    {
        switch (m_eClimbStatus)
        {
        case eExitToRoof:
            *header = m_pFenceToRoof;
            return m_fAnimPrc;
        case eAttached:
            if (!m_pActiveAnim)
                return 0.0f;
            *header = m_pActiveAnim->m_pHeader;
            return UpdateClimbAnimPrc(*header, m_pActiveAnim->m_vMovement.Get(), mat, pos, newMat, newPos, true);
        case eLean:
            *header = m_FenceLean.m_pHeader;
            return m_fAnimPrc;
        case eFall:
            *header = m_FenceToFall.m_pHeader;
            return m_fAnimPrc;
        default:
            return 1.0f;
        }
    }

    Glacier::Animation::Header* ZHM3MovementClimbWall::GetCurrentUBAnim(uint32_t*)
    {
        if (!CarryingSuitcase(Hitman()) || m_eClimbStatus == eExitToRoof)
            return nullptr;
        switch (m_eMovementStatus)
        {
        case eUp: return m_pUBFenceUp;
        case eDown: return m_pUBFenceDown;
        case eLeft: return m_pUBFenceLeft;
        case eLeftUp: return m_pUBFenceLeftUp;
        case eLeftDown: return m_pUBFenceLeftDown;
        case eRight: return m_pUBFenceRight;
        case eRightUp: return m_pUBFenceRightUp;
        case eRightDown: return m_pUBFenceRightDown;
        default: return nullptr;
        }
    }

    void ZHM3MovementClimbWall::AttachToWall(ZHM3HitmanMovementGuide* guide, bool calculateDestination)
    {
        ZASSERT(guide && guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        m_pPreviousGuide = m_pActiveGuide;
        m_pActiveGuide = guide;
        m_vGuidePosition.Reset();
        Hitman()->GetRootPoint(m_vGuidePosition);
        guide->GetLocalPoint(m_vGuidePosition);
        ClampPointToGuideBox(*guide, m_vGuidePosition);
        guide->GetRootPoint(m_vGuidePosition);
        guide->WorldToGuidePos(m_vGuidePosition);
        m_vGuidePosition.z = 0.0f;
        if (calculateDestination)
            CalculateMountDestination();
    }

    bool ZHM3MovementClimbWall::CanMountFromRoof(const ZHM3HitmanMovementGuide& guide) const
    {
        ZVector3 position{};
        Hitman()->GetRootPoint(position);
        guide.WorldToGuidePos(position);
        if (position.z > 0.0f || position.x < 0.0f || position.x > guide.m_vGuideSize.x ||
            std::fabs(position.y - guide.m_vGuideSize.y) > 30.0f)
            return false;
        ZVector3 target = position;
        target.z = 0.0f;
        guide.GuideToWorldPos(position);
        guide.GuideToWorldPos(target);
        Glacier::COLI collision;
        collision.lp = position;
        collision.ln = target - position;
        collision.m_bBothSides = true;
        return !Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 32, -1, true, false);
    }

    void ZHM3MovementClimbWall::CalculateRoofMountDestination()
    {
        ZASSERT(m_pActiveGuide != nullptr);
        auto* guide = m_pActiveGuide;
        ZVector3 position{};
        Hitman()->GetRootPoint(position);
        guide->WorldToGuidePos(position);
        position.z = -15.0f;
        position.y = guide->m_vGuideSize.y + 25.0f;
        if (position.x < guide->m_vUsableMin.x)
            position.x = guide->m_vUsableMin.x;
        if (position.x > guide->m_vUsableMax.x)
            position.x = guide->m_vUsableMax.x;
        guide->GuideToWorldPos(position);
        m_vDestination = position;
        ZVector3 direction{0.0f, 0.0f, -1.0f};
        guide->GuideToWorldVect(direction);
        Glacier::createmat(m_mDestination.data, direction.Get(), nullptr);
    }

    void ZHM3MovementClimbWall::CalculateMountDestination()
    {
        ZVector3 position{};
        Hitman()->GetRootPoint(position);
        auto* guide = m_pActiveGuide;
        ZVector3 offset{0.0f, guide->m_vUsableMin.y + 1.0f, guide->GetAttachDist()};
        guide->GuideToWorldVect(offset);
        guide->GetLocalPoint(position);
        ClampPointToGuideBox(*guide, position);
        guide->GetRootPoint(position);
        guide->WorldToGuidePos(position);
        if (position.x > guide->m_vUsableMax.x)
            position.x = guide->m_vUsableMax.x;
        if (position.x < guide->m_vUsableMin.x)
            position.x = guide->m_vUsableMin.x;
        guide->GuideToWorldPos(position);
        m_vDestination = position + offset;
        ZVector3 direction{guide->m_mGuide.data[0], 0.0f, guide->m_mGuide.data[2]};
        Glacier::createmat(m_mDestination.data, direction.Get(), nullptr);
        Glacier::ZMat3x3 unused;
        Glacier::mreset(unused);
        ZVector3 unusedPosition;
                Hitman()->GetRootMatPos(unused, unusedPosition);
    }

    bool ZHM3MovementClimbWall::CanExitToRoof() const
    {
        ZVector3 position{0.0f, 180.0f, 0.0f};
        Hitman()->GetRootPoint(position);
        ZVector3 direction{0.0f, 50.0f, 0.0f};
        if (ZHM3HitmanMovementGuide::CheckColi(position, direction))
            return false;
        position += direction;
        direction = m_pActiveGuide->m_mGuide.data;
        Glacier::vsetlen(direction.Get(), -50.0f);
        if (ZHM3HitmanMovementGuide::CheckColi(position, direction))
            return false;
        position += direction;
        direction = ZVector3{0.0f, -50.0f, 0.0f};
        return ZHM3HitmanMovementGuide::CheckColi(position, direction);
    }

    bool ZHM3MovementClimbWall::HasFallDistance() const
    {
        ZVector3 position{};
        Hitman()->GetRootPoint(position);
        Glacier::COLI collision;
        collision.lp = position;
        collision.ln = ZVector3{0.0f, -100.0f, 0.0f};
        collision.m_bBothSides = true;
        if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 32, 0x200002, true, false))
            return (collision.cp - collision.lp).Length() > 70.0f;
        return true;
    }

    void ZHM3MovementClimbWall::CorrectRoofLanding(const float*, const float* pos,
        float*, float* newPos, float* newSpeed)
    {
        const float frames = static_cast<float>(m_pFenceToRoof->m_Frames - 1);
        if (frames * m_fAnimPrc < 63.0f)
            return;
        Glacier::ZMat3x3 matrix;
        ZVector3 center;
        Hitman()->GetCenterMatPos(matrix.data, center.Get());
        Glacier::COLI collision;
        collision.lp = center;
        collision.ln = ZVector3{0.0f, -200.0f, 0.0f};
        center += collision.ln;
        collision.m_bBothSides = false;
        if (!Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 255, 0x200002, true, false))
            return;
        ZVector3 origin{};
        Hitman()->GetRootPoint(origin);
        float correction = collision.cp.y - origin.y;
        if (std::fabs(correction) <= 0.00012207031f)
            Hitman()->SetGroundContact(true);
        else
        {
            const float remaining = frames - frames * m_fAnimPrc;
            if (remaining > 0.0f)
                correction /= remaining;
            newPos[1] += correction;
            if (remaining == 0.0f)
                Hitman()->SetGroundContact(true);
        }
        Glacier::vsub(newSpeed, newPos, pos);
    }

    void ZHM3MovementClimbWall::SwitchGuide(ZHM3HitmanMovementGuide* guide, float* mat, float* pos,
        const float* sourceMat, const float* sourcePos)
    {
        m_pPreviousGuide = m_pActiveGuide;
        m_pActiveGuide = guide;
        CopyMatPos(mat, pos, sourceMat, sourcePos);
    }

    void ZHM3MovementClimbWall::AttachHugWallFromBelow(ZHM3HitmanMovementGuide* guide)
    {
        // PC 0x5F1E80 selects movement 11; 0x622F20 performs this nonvirtual transition.
        auto* movement = static_cast<ZHM3MovementHugWall*>(Hitman()->GetMovement(Glacier::HM3MC_WALLHUG));
        m_pPreviousGuide = m_pActiveGuide;
        m_pActiveGuide = guide;
        auto* hitman = movement->Hitman();
        hitman->ActivateAnim(movement->m_pMountFromWallBelow, 4097);
        ZVector3 position{};
        hitman->GetRootPoint(position);
        guide->GetNearestMountPos(position, false);
        guide->WorldToGuidePos(position);
        position.z += 50.0f;
        guide->GuideToWorldPos(position);
        Glacier::ZMat3x3 matrix = guide->m_mGuide;
        const float frame = GetAnimMountFrameRange(movement->m_pMountFromWallBelow);
        position.y -= 185.0f;
        hitman->SetActiveAnimDestination(matrix.data, position.Get(), frame);
    }

    void ZHM3MovementClimbWall::MoveAttached(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        // PC recursively re-enters after a horizontal wall switch. A loop preserves
        // every recomputation without growing the stack or imposing a new guide limit.
        for (;;)
        {
            ZVector3 speed;
            ZVector3 turn;
            CalcNewSpeed(mat, pos, speed.Get(), turn.Get());
            std::memcpy(newSpeed, speed.Get(), sizeof(float) * 3);
            Glacier::vscalar(speed.Get(), FrameDelta() * 25.0f);
            const ZVector3 target = ZVector3(pos) + speed;
            CopyMatPos(newMat, newPos, mat, target.Get());
            ZVector3 local{};
            Hitman()->GetRootPoint(local);
            auto* guide = m_pActiveGuide;
            guide->GetLocalPoint(local);
            ClampPointToGuideBox(*guide, local);
            guide->GetRootPoint(local);
            local = newPos;
            SubtractCenterOffset(local);
            guide->WorldToGuidePos(local);

            const bool right = m_eMovementStatus == eRight || m_eMovementStatus == eRightUp ||
                m_eMovementStatus == eRightDown;
            const bool left = m_eMovementStatus == eLeft || m_eMovementStatus == eLeftUp ||
                m_eMovementStatus == eLeftDown;
            if (right && local.x < guide->m_vUsableMin.x)
            {
                ZVector3 direction{-30.0f, 0.0f, 0.0f};
                auto* next = CheckMoveToNewGuide(direction, 60.0f);
                if (next)
                {
                    if (local.x < guide->m_vGuideMin.x)
                    {
                        if (next->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall)
                        {
                            AttachToWall(next, false);
                            continue;
                        }
                        SwitchGuide(next, newMat, newPos, mat, pos);
                        return;
                    }
                }
                else
                    local.x = guide->m_vUsableMin.x;
            }
            else if (left && local.x > guide->m_vUsableMax.x)
            {
                ZVector3 direction{30.0f, 0.0f, 0.0f};
                auto* next = CheckMoveToNewGuide(direction, 60.0f);
                if (next)
                {
                    if (local.x > guide->m_vGuideMax.x)
                    {
                        if (next->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall)
                            AttachToWall(next, false);
                        else
                        {
                            m_pPreviousGuide = m_pActiveGuide;
                            m_pActiveGuide = next;
                        }
                        continue;
                    }
                }
                else
                    local.x = guide->m_vUsableMax.x;
            }

            const bool down = m_eMovementStatus == eDown || m_eMovementStatus == eLeftDown ||
                m_eMovementStatus == eRightDown;
            const bool up = m_eMovementStatus == eUp || m_eMovementStatus == eRightUp ||
                m_eMovementStatus == eLeftUp;
            if (down && local.y < guide->m_vUsableMin.y)
            {
                ZVector3 search{0.0f, -30.0f, 0.0f};
                Hitman()->GetRootPoint(search);
                ZVector3 nearest;
                auto* next = m_pHitman->m_pMovementGuideList->GetNearestGuide(search,
                    ZHM3HitmanMovementGuide::eAnyGuide, 51.0f, 45.0f, nearest, m_pActiveGuide);
                if (next && next->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall)
                {
                    if (local.y < guide->m_vGuideMin.y)
                    {
                        SwitchGuide(next, newMat, newPos, mat, pos);
                        return;
                    }
                }
                else
                {
                    local.y = guide->m_vUsableMin.y;
                    m_eClimbStatus = eUnmount;
                    Hitman()->ActivateAnim(m_Unmount.m_pHeader, 4097);
                    m_eClimbStatus = eInactive;
                    m_fAnimPrc = 0.0f;
                    m_pPreviousGuide = m_pActiveGuide;
                    m_pActiveGuide = nullptr;
                    CopyMatPos(newMat, newPos, mat, pos);
                    return;
                }
            }
            else if (up && local.y > guide->m_vUsableMax.y)
            {
                ZVector3 search{0.0f, 215.0f, 0.0f};
                Hitman()->GetRootPoint(search);
                ZVector3 nearest;
                auto* next = m_pHitman->m_pMovementGuideList->GetNearestGuide(search,
                    ZHM3HitmanMovementGuide::eAnyGuide, 51.0f, 45.0f, nearest, m_pActiveGuide);
                bool valid = next && next->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall;
                if (next && !valid)
                {
                    nearest = search;
                    next->WorldToGuidePos(nearest);
                    valid = next->IsLocalGuidePosValid(nearest, 5.0f);
                }
                if (valid)
                {
                    if (next->m_eGuideType == ZHM3HitmanMovementGuide::eLedge)
                    {
                        m_eClimbStatus = eInactive;
                        m_fAnimPrc = 0.0f;
                        SwitchGuide(nullptr, newMat, newPos, mat, pos);
                        AttachHugWallFromBelow(next);
                        return;
                    }
                    if (next->m_eGuideType == ZHM3HitmanMovementGuide::eClimbWall &&
                        local.y >= guide->m_vGuideMax.y)
                    {
                        SwitchGuide(next, newMat, newPos, mat, pos);
                        return;
                    }
                }
                else
                {
                    if (CanExitToRoof())
                    {
                        m_eClimbStatus = eExitToRoof;
                        local.y = guide->m_vUsableMax.y;
                        InitAnimGroundMovement(nullptr, 0.0f);
                        m_fAnimPrc = 0.0f;
                    }
                    else
                        local.y = guide->m_vUsableMax.y;
                }
            }
            const float difference = m_pActiveGuide->GetAttachDist() - local.z;
            local.z += std::min(FrameDelta() * 10.0f, 1.0f) * difference;
            m_pActiveGuide->GuideToWorldPos(local);
            AddCenterOffset(local);
            std::memcpy(newPos, local.Get(), sizeof(float) * 3);
            return;
        }
    }

    void ZHM3MovementClimbWall::MoveLeanFall(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        auto* header = m_eClimbStatus == eLean ? m_FenceLean.m_pHeader : m_FenceToFall.m_pHeader;
        float advance = FrameDelta() * 25.0f / static_cast<float>(header->m_Frames - 1);
        if (m_eClimbStatus == eLean)
        {
            if ((Hitman()->m_CurrentStatusExtended & 0x800u) != 0 || m_fAnimPrc >= 0.8f)
                m_fAnimPrc += advance;
            else
                m_fAnimPrc -= advance;
            if (m_fAnimPrc < 0.5f)
            {
                if (m_fAnimPrc <= 0.0f)
                {
                    m_eClimbStatus = eAttached;
                    CopyMatPos(newMat, newPos, mat, pos);
                    return;
                }
            }
            else
            {
                if (!HasFallDistance())
                {
                    m_fAnimPrc = 0.0f;
                    m_eClimbStatus = eInactive;
                    SwitchGuide(nullptr, newMat, newPos, mat, pos);
                    return;
                }
                header = m_FenceToFall.m_pHeader;
                m_eClimbStatus = eFall;
                m_fAnimPrc = 0.0f;
                advance = FrameDelta() * 25.0f / static_cast<float>(header->m_Frames - 1);
            }
        }
        if (m_eClimbStatus == eFall)
        {
            m_fAnimPrc += advance;
            if (m_fAnimPrc >= 1.0f)
            {
                m_fAnimPrc = 0.0f;
                m_eClimbStatus = eInactive;
                SwitchGuide(nullptr, newMat, newPos, mat, pos);
                return;
            }
        }
        GetAnimGroundMovementAtPrc(header, mat, pos, newMat, newPos, newSpeed, true);
    }

    void ZHM3MovementClimbWall::MoveExitToRoof(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        m_fAnimPrc += FrameDelta() * 25.0f / static_cast<float>(m_pFenceToRoof->m_Frames - 1);
        if (m_fAnimPrc >= 1.0f)
        {
            m_fAnimPrc = 1.0f;
            m_eClimbStatus = eInactive;
            m_eMovementStatus = eNoMovement;
            m_pActiveGuide = nullptr;
        }
        GetAnimGroundMovementAtPrc(m_pFenceToRoof, mat, pos, newMat, newPos, newSpeed, true);
        CorrectRoofLanding(mat, pos, newMat, newPos, newSpeed);
    }

    void ZHM3MovementClimbWall::Move(const float* mat, const float* pos,
        float* newMat, float* newPos, float* newSpeed)
    {
        if (!m_pActiveGuide)
        {
            CopyMatPos(newMat, newPos, mat, pos);
            Glacier::vsub(newSpeed, newPos, pos);
            return;
        }
        if (m_eClimbStatus == eMountFromRoof)
        {
            CopyMatPos(newMat, newPos, mat, pos);
            m_eClimbStatus = eAttached;
            return;
        }
        const uint32_t status = Hitman()->m_CurrentStatus;
        const bool forward = (status & 1u) != 0 && (status & 4u) == 0;
        const bool backward = (status & 1u) != 0 && (status & 4u) != 0;
        bool sideways = (status & 0x18u) != 0;
        if (backward || !forward)
            sideways = false;
        if ((Hitman()->m_CurrentStatusExtended & 0x800u) != 0 && !forward && !sideways &&
            m_eClimbStatus == eAttached)
        {
            m_eClimbStatus = eLean;
            InitAnimGroundMovement(nullptr, 0.0f);
            m_fAnimPrc = 0.0f;
        }
        if (m_eClimbStatus == eExitToRoof)
            MoveExitToRoof(mat, pos, newMat, newPos, newSpeed);
        else if (m_eClimbStatus == eLean || m_eClimbStatus == eFall)
            MoveLeanFall(mat, pos, newMat, newPos, newSpeed);
        else
            MoveAttached(mat, pos, newMat, newPos, newSpeed);
    }
}
