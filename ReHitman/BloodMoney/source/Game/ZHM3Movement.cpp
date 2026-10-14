#include <BloodMoney/Game/ZHM3Movement.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstring>

namespace Hitman
{
    // PC 0x80AA80: no own properties, super = ZMovementBaseMove, no name string.
    STATIC_CLASS_VAR_IMPL(ZHM3MovementBaseMove, Glacier::RTP::ZPropertyInfo, Info, 0x80AA80,
            (Glacier::RTP::ZPropertyInfo{nullptr, &Glacier::ZMovementBaseMove::Info, nullptr}));
    ZHM3HitmanMovementGuide* ZHM3MovementGuideTools::m_pActiveGuide = nullptr;   // PC 0x9B1124
    ZHM3HitmanMovementGuide* ZHM3MovementGuideTools::m_pPreviousGuide = nullptr; // PC 0x9B1128

    ZHM3MovementBaseMove::ZHM3MovementBaseMove(Glacier::ZPlayer* pPlayer, uint32_t lType)
        : Glacier::ZMovementBaseMove(pPlayer, lType)
    {
    }

    ZHM3MovementBaseMove::~ZHM3MovementBaseMove() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3MovementBaseMove::GetProperties() const
    {
        return Info;
    }

    ZHitman3* ZHM3MovementBaseMove::Hitman() const
    {
        // PC 0x61D1F0 performs the masked geom class check before returning m_pPlayer.
        ZASSERT(m_pPlayer->IsDerivedFrom<ZHitman3>());
        return static_cast<ZHitman3*>(m_pPlayer);
    }

    void ZHM3MovementBaseMove::GetAnimGroundMovementAtPrc(Glacier::Animation::Header* pHeader,
        const float* pMat, const float* pPos, float* pNewMat, float* pNewPos,
        float* pMovement, bool)
    {
        // PC 0x618DC0 ignores the final argument and passes false to slot 36.
        const float frame = static_cast<float>(pHeader->m_Frames - 1) * m_fAnimPrc;
        GetAnimGroundMovement(pHeader, frame, pMat, pPos, pNewMat, pNewPos, pMovement, false);
    }

    void ZHM3MovementBaseMove::AddCenterOffset(Glacier::ZVector3& vPos) const
    {
        // PC 0x61D220.
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        Glacier::ZVector3 unused;
        Hitman()->GetRootMatPos(matrix, unused);
        Glacier::vaddscalar(vPos, vPos, matrix.data + 3, Hitman()->GetCenterHeight());
    }

    void ZHM3MovementBaseMove::SubtractCenterOffset(Glacier::ZVector3& vPos) const
    {
        // PC 0x61D2A0.
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        Glacier::ZVector3 unused;
        Hitman()->GetRootMatPos(matrix, unused);
        Glacier::vaddscalar(vPos, vPos, matrix.data + 3, -Hitman()->GetCenterHeight());
    }

    float ZHM3MovementBaseMove::GetAnimMountFrameRange(const Glacier::Animation::Header* pHeader)
    {
        // PC 0x618D00; negative/missing metadata frames are not replaced here.
        if (!pHeader)
            return 0.0f;
        const float begin = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            pHeader->m_MetaDataOffset, 1, nullptr));
        return static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            pHeader->m_MetaDataOffset, 5, nullptr)) - begin;
    }

    float ZHM3MovementBaseMove::GetContactFrame(Glacier::Animation::Header* header) const
    {
        return GetAnimMountFrameRange(header);
    }

    float ZHM3MovementBaseMove::GetJumpContactFrame(Glacier::Animation::Header* header) const
    {
        // PC 0x618D60, independently confirmed metadata value 6 instead of value 5.
        if (!header)
            return 0.0f;
        const float begin = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            header->m_MetaDataOffset, 1, nullptr));
        return static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            header->m_MetaDataOffset, 6, nullptr)) - begin;
    }

    void ZHM3MovementBaseMove::GetNearestWorldPosToGeom(Glacier::ZGEOM* geom, Glacier::ZVector3& position) const
    {
        // PC 0x618C20 receives a geom-local point despite the original debug name.
        const auto* base = geom->BaseGeom();
        position -= base->m_vCen;
        for (int i = 0; i != 3; ++i)
        {
            float& value = position.Get()[i];
            const float extent = base->m_vSize.Get()[i];
            if (std::fabs(value) > extent)
                value = value < 0.0f ? -extent : extent;
        }
        position += base->m_vCen;
    }

    bool ZHM3MovementBaseMove::CheckColi(Glacier::ZVector3& position, Glacier::ZVector3& direction) const
    {
        // PC 0x618E10.
        Glacier::COLI coli;
        coli.lp = position;
        coli.ln = direction;
        coli.m_bBothSides = false;
        const bool collision = Glacier::ZROOT->ChkLineColi(&coli, Glacier::GT_StdObjs,
            255, 0x200002, true, false);
        if (collision)
            Glacier::ZGEOM::RefToPtr(coli.ColiRef);
        return collision;
    }

    void ZHM3MovementBaseMove::ClampPointToGuideBox(const ZHM3HitmanMovementGuide& guide,
        Glacier::ZVector3& vPos)
    {
        // PC 0x618C20 uses the base geom box, not the guide's usable limits.
        const auto* base = guide.BaseGeom();
        vPos -= base->m_vCen;
        for (int i = 0; i != 3; ++i)
        {
            const float extent = base->m_vSize.Get()[i];
            float& component = vPos.Get()[i];
            if (std::fabs(component) > extent)
                component = component < 0.0f ? -extent : extent;
        }
        vPos += base->m_vCen;
    }

    ZHM3MovementGuideTools::ZHM3MovementGuideTools()
        : m_pHitman(static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3)
        , m_vHitmanLastSpeed{}
    {
        // This reset is repeated by every PC derived constructor; the pointers are shared globals.
        m_pActiveGuide = nullptr;
        m_pPreviousGuide = nullptr;
    }

    ZHM3HitmanMovementGuide* ZHM3MovementGuideTools::CheckMoveToNewGuide(
        Glacier::ZVector3& vDirection, float fDistance)
    {
        // PC 0x619A20.
        Glacier::ZVector3 position = vDirection;
        m_pHitman->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eAnyGuide, fDistance, 45.0f, nearest, m_pActiveGuide);
        if (!guide)
            return nullptr;
        nearest = position;
        guide->WorldToGuidePos(nearest);
        return guide->IsLocalGuidePosValid(nearest, 5.0f) ? guide : nullptr;
    }

    void ZHM3MovementGuideTools::AttachToGuidePlayAnim(ZHM3HitmanMovementGuide* pGuide,
        Glacier::Animation::Header* pHeader, float* pMat, float* pPos,
        const float* pSourceMat, const float* pSourcePos)
    {
        // PC 0x619B70 deliberately activates the animation before replacing the shared guide.
        m_pHitman->ActivateAnim(pHeader, 1);
        SetActiveGuideFromTo(pGuide, pMat, pPos, pSourceMat, pSourcePos);
    }

    void ZHM3MovementGuideTools::AttachToGuidePlayAnimMatPos(ZHM3HitmanMovementGuide* pGuide,
        Glacier::Animation::Header* pHeader, float* pMat, float* pPos,
        const float* pSourceMat, const float* pSourcePos, float* pTargetMat, float* pTargetPos)
    {
        // PC 0x619B10 calls secondary slot 1 virtually.
        AttachToGuidePlayAnim(pGuide, pHeader, pMat, pPos, pSourceMat, pSourcePos);
        m_pHitman->SetActiveAnimDestination(pTargetMat, pTargetPos, static_cast<float>(pHeader->m_Frames - 1));
    }

    void ZHM3MovementGuideTools::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        // PC 0x62BFC0: the references are raw UInt32 properties, not ExchangeREF records.
        if (!stream.TestStreamFilter(2))
            return;
        uint32_t ref;
        stream.Exchange("m_pActiveGuide", ref);
        m_pActiveGuide = static_cast<ZHM3HitmanMovementGuide*>(Glacier::ZGEOM::RefToPtr(ref));
        stream.Exchange("m_pPreviousGuide", ref);
        m_pPreviousGuide = static_cast<ZHM3HitmanMovementGuide*>(Glacier::ZGEOM::RefToPtr(ref));
        stream.ExchangeArray("m_vHitmanLastSpeed", m_vHitmanLastSpeed.Get(), 3);
    }

    void ZHM3MovementGuideTools::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        // PC 0x62C090.
        if (!stream.TestStreamFilter(2))
            return;
        uint32_t ref = m_pActiveGuide ? m_pActiveGuide->GetRef() : 0;
        stream.Exchange("m_pActiveGuide", ref);
        ref = m_pPreviousGuide ? m_pPreviousGuide->GetRef() : 0;
        stream.Exchange("m_pPreviousGuide", ref);
        stream.ExchangeArray("m_vHitmanLastSpeed", m_vHitmanLastSpeed.Get(), 3);
    }

    bool ZHM3MovementGuideTools::StoreHitmanLastSpeed(ZHitman3*, const float* pSpeed)
    {
        // PC 0x6199D0. The hitman argument is unused; Y is stored but not tested.
        m_vHitmanLastSpeed = pSpeed;
        return pSpeed[0] * pSpeed[0] + pSpeed[2] * pSpeed[2] >= 0.00012207031f;
    }

    bool ZHM3MovementGuideTools::IsPlayerMoving(ZHitman3* hitman, const float* speed)
    {
        return StoreHitmanLastSpeed(hitman, speed);
    }

    bool ZHM3MovementGuideTools::IsPlayerMovingStoodStill(ZHitman3*, const float* speed)
    {
        // PC 0x621610: instruction verification resolves the missing decompiler x87 flags.
        const float previousLengthSquared = m_vHitmanLastSpeed.x * m_vHitmanLastSpeed.x
            + m_vHitmanLastSpeed.y * m_vHitmanLastSpeed.y + m_vHitmanLastSpeed.z * m_vHitmanLastSpeed.z;
        m_vHitmanLastSpeed = speed;
        return !(previousLengthSquared > 0.00012207031f)
            && speed[0] * speed[0] + speed[2] * speed[2] >= 0.00012207031f;
    }

    void ZHM3MovementGuideTools::SetActiveGuide(ZHM3HitmanMovementGuide* guide)
    {
        m_pPreviousGuide = m_pActiveGuide;
        m_pActiveGuide = guide;
    }

    void ZHM3MovementGuideTools::SetActiveGuideFromTo(ZHM3HitmanMovementGuide* guide, float* mat, float* pos,
        const float* sourceMat, const float* sourcePos)
    {
        // PC 0x619AD0, also inlined by 0x619B70 after animation activation.
        SetActiveGuide(guide);
        std::memcpy(mat, sourceMat, sizeof(float) * 9);
        std::memcpy(pos, sourcePos, sizeof(float) * 3);
    }

    bool ZHM3MovementGuideTools::CheckDirection(const Glacier::ZVector3& vDirection, float fMinimumDot) const
    {
        // PC 0x619BC0.
        Glacier::ZVector3 speed = m_pHitman->m_vMoveSpeed;
        if (speed.Length() < 0.00012207031f)
            return false;
        Glacier::ZVector3 direction = vDirection;
        Glacier::vnorm(direction);
        Glacier::vnorm(speed);
        return direction.x * speed.x + direction.y * speed.y + direction.z * speed.z >= fMinimumDot;
    }

    bool ZHM3MovementGuideTools::CheckMountDirection(const Glacier::ZVector3& vPosition,
        float fMinimumDot, bool bDismount) const
    {
        // PC 0x621690: unlike CheckDirection, this dot test does not normalize the stored speed.
        if (!m_pHitman->GetGroundContact())
            return false;
        const Glacier::ZVector3 speed = m_pHitman->m_vMoveSpeed;
        if (speed.Length() < 0.00012207031f)
            return false;
        if ((m_pHitman->IsFirstPersonCamera() || m_pHitman->IsInScopeMode()) && !bDismount)
        {
            Glacier::ZVector3 cameraDirection{0.0f, 0.0f, 1.0f};
            auto* camera = m_pHitman->m_pCameraControl->m_pBaseGeom;
            ZASSERT(camera != nullptr);
            camera->GetRootVect(cameraDirection);
            if (cameraDirection.x * speed.x + cameraDirection.z * speed.z < 0.0871557f)
                return false;
        }
        Glacier::ZVector3 position{};
        m_pHitman->GetRootPoint(position);
        Glacier::ZVector3 direction = vPosition - position;
        direction.y = 0.0f;
        Glacier::vnorm(direction);
        return direction.x * speed.x + direction.y * speed.y + direction.z * speed.z >= fMinimumDot;
    }
}
