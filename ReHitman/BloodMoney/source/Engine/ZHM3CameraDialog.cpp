#include <BloodMoney/Engine/ZHM3CameraDialog.h>

#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHitman3.h>

namespace Hitman
{
    namespace
    {
        bool IsDialogHitmanFirstPersonCamera(const ZHitman3& hitman)
        {
            // PC vslot +0x540 = 0x5F17C0. ZHitman3 currently inherits the
            // always-false ZLNKWHANDS implementation, so reproduce its PC test here.
            const ZHM3Camera* pCamera = hitman.m_pCameraControl;
            if (!pCamera)
            {
                return false;
            }
            const ECameraMode eMode = pCamera->m_eActiveMode;
            return eMode == eCameraMode_1stPerson || eMode == eCameraMode_Scope
                || eMode == eCameraMode_Binocular;
        }

        // PC 0x5E7720. The five rays are independent: the native box query resets
        // its fraction on every call, rather than accumulating the nearest hit.
        float CheckDialogCameraPath(Glacier::Vector3& vResult, const Glacier::Vector3& vFrom,
            const Glacier::Vector3& vTo, float fRadius)
        {
            Glacier::Vector3 vDirection;
            Glacier::vsub(vDirection, vTo, vFrom);
            const float fLength = vDirection.Length() + fRadius;
            Glacier::vsetlen(vDirection, fLength);

            Glacier::Matrix3x3 mMat;
            Glacier::createmat(mMat, vDirection, nullptr);
            Glacier::Vector3 vCenter;
            Glacier::vscalar(vCenter, vDirection, 0.5f);
            Glacier::vadd(vCenter, vFrom);
            const Glacier::Vector3 vSize(fRadius, fRadius, fLength * 0.5f);
            Glacier::Vector3 vRight, vUp;
            Glacier::vscalar(vRight, &mMat.data[6], fRadius);
            Glacier::vscalar(vUp, &mMat.data[3], fRadius);

            char aCollisionBuffer[51200];
            Glacier::ZCollisionBase* pCollision = Glacier::ZCollisionBase::s_pCollisionBase;
            Glacier::ZCollisionBox* pBox = pCollision->LockCollisionBox(aCollisionBuffer, sizeof(aCollisionBuffer));
            pBox->SetBox(mMat, vCenter, vSize);
            pBox->GetStrips(32);

            Glacier::SExtendedImpactInfo impact;
            Glacier::Vector3 vRayFrom = vFrom;
            pBox->CalcLineCollision(&impact, vRayFrom, vDirection, true);
            const float fCenterFraction = impact.fPercent;

            Glacier::vadd(vRayFrom, vRight);
            impact.fPercent = 1.0f;
            pBox->CalcLineCollision(&impact, vRayFrom, vDirection, true);
            Glacier::vsub(vRayFrom, vRight);
            Glacier::vsub(vRayFrom, vRight);
            impact.fPercent = 1.0f;
            pBox->CalcLineCollision(&impact, vRayFrom, vDirection, true);
            Glacier::vadd(vRayFrom, vRight);
            Glacier::vadd(vRayFrom, vUp);
            impact.fPercent = 1.0f;
            pBox->CalcLineCollision(&impact, vRayFrom, vDirection, true);
            Glacier::vsub(vRayFrom, vUp);
            Glacier::vsub(vRayFrom, vUp);
            impact.fPercent = 1.0f;
            pBox->CalcLineCollision(&impact, vRayFrom, vDirection, true);
            pCollision->UnlockCollisionBox(pBox);
            Glacier::vadd(vRayFrom, vUp);

            float fResultFraction = impact.fPercent;
            if (fCenterFraction == impact.fPercent)
            {
                fResultFraction -= fRadius / fLength;
            }
            Glacier::vscalar(vDirection, fResultFraction);
            Glacier::vadd(vResult, vFrom, vDirection);
            return impact.fPercent;
        }

        // PC 0x5E7A20: shoulder offset, quarter-FOV yaw, then up to five
        // ten-unit forward steps until both actors have an unobstructed path.
        float FindDialogCameraPosition(Glacier::Vector3& vPos, Glacier::Matrix3x3& mMat,
            const Glacier::Vector3& vFrom, const Glacier::Vector3& vTo, bool bRight)
        {
            Glacier::Vector3 vDirection;
            Glacier::vsub(vDirection, vTo, vFrom);
            Glacier::Matrix3x3 mBetweenActors;
            Glacier::createmat(mBetweenActors, vDirection, nullptr);
            Glacier::Vector3 vOffset;
            Glacier::vscalar(vOffset, &mBetweenActors.data[6], bRight ? 60.0f : -60.0f);
            Glacier::Vector3 vCameraPos;
            Glacier::vadd(vCameraPos, vFrom, vOffset);
            Glacier::vscalar(vOffset, mBetweenActors.data, -40.0f);
            Glacier::vadd(vCameraPos, vOffset);

            ZASSERT(ZHM3CameraBase::m_pMainCamera->m_pBaseGeom != nullptr);
            const auto* pCamera = static_cast<const Glacier::ZCAMERA*>(ZHM3CameraBase::m_pMainCamera->m_pBaseGeom);
            const Glacier::Vector3 vTurn(0.0f, pCamera->FOV * (bRight ? -0.25f : 0.25f), 0.0f);
            Glacier::vsub(vDirection, vTo, vCameraPos);
            Glacier::vrot(vDirection, vTurn);
            Glacier::Vector3 vLookAt;
            Glacier::vadd(vLookAt, vDirection, vCameraPos);
            Glacier::vsub(vDirection, vLookAt, vCameraPos);
            Glacier::createmat(mMat, vDirection, nullptr);
            vPos = vCameraPos;

            Glacier::Vector3 vStep;
            Glacier::vscalar(vStep, mMat.data, 10.0f);
            int nStep = 0;
            for (; nStep != 5; ++nStep)
            {
                Glacier::Vector3 vCollisionPos;
                const float fFromFraction = CheckDialogCameraPath(vCollisionPos, vPos, vFrom, 10.0f);
                const float fToFraction = CheckDialogCameraPath(vCollisionPos, vPos, vTo, 10.0f);
                if (fFromFraction == 1.0f && fToFraction == 1.0f)
                {
                    break;
                }
                Glacier::vadd(vPos, vStep);
            }
            return (50.0f - static_cast<float>(10 * nStep)) * 0.02f;
        }
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3CameraDialog::GetProperties() const
    {
        return Info;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC Info chain root 0x80CC10, walk order: 0x80CC10 (base ref) -> 0x80CBFC ->
        // 0x80CBE8 -> 0x80CBD4 -> 0x80CBC0 -> 0x80CBAC -> 0x80CB98 -> 0x80CB84 ->
        // 0x80CB70 -> 0x80CB5C -> 0x80CB48 -> 0x80CB34 -> 0x80CB20 -> 0x80CB0C ->
        // 0x80CAF8 -> 0x80CAE4 (end). Node names are null on PC, filter 2. The
        // base-class chain node is expressed through ZPropertyInfo::Super here.
        static Glacier::RTP::ZDataProperty<float> Blend4{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend4)};

        static Glacier::RTP::ZDataProperty<float> Blend3{
            .m_Node = {.m_Next = Blend4, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend3)};

        static Glacier::RTP::ZDataProperty<float> Blend2{
            .m_Node = {.m_Next = Blend3, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend2)};

        static Glacier::RTP::ZDataProperty<float> Blend1{
            .m_Node = {.m_Next = Blend2, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend1)};

        static Glacier::RTP::ZDataProperty<float[3]> LookPos{
            .m_Node = {.m_Next = Blend1, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vReversePos))};

        static Glacier::RTP::ZDataProperty<float[3]> Pos{
            .m_Node = {.m_Next = LookPos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPos))};

        static Glacier::RTP::ZDataProperty<float[9]> EndMat{
            .m_Node = {.m_Next = Pos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3CameraDialog, m_mReverseMat))};

        static Glacier::RTP::ZDataProperty<float[9]> StartMat{
            .m_Node = {.m_Next = EndMat, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3CameraDialog, m_mMat))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint4{
            .m_Node = {.m_Next = StartMat, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint4))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint3{
            .m_Node = {.m_Next = PathPoint4, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint3))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint2{
            .m_Node = {.m_Next = PathPoint3, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint2))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint1{
            .m_Node = {.m_Next = PathPoint2, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint1))};

        // PC 0x6A13C0 -> 0x6A10F0 exchanges actor REFs, not owned strings.
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Speaker{
            .m_Node = {.m_Next = PathPoint1, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3CameraDialog, m_rSpeaker))};

        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Listener{
            .m_Node = {.m_Next = Speaker, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3CameraDialog, m_rListener))};

        static Glacier::RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = Listener, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_bActive)};
    }

    STATIC_CLASS_VAR_IMPL(
        ZHM3CameraDialog,
        Glacier::RTP::ZPropertyInfo,
        Info,
        0x80CC10,
        (Glacier::RTP::ZPropertyInfo {
            .First = cProperties::Active,
            .Super = &ZHM3CameraBase::Info,
            .Name = nullptr
        }));
#   pragma endregion

    ZHM3CameraDialog::ZHM3CameraDialog(ZHM3Camera* pMainCamera)
        : ZHM3CameraBase(pMainCamera)
        , m_rListener(0)
        , m_rSpeaker(0)
    {
    }

    void ZHM3CameraDialog::CalculateCameraPlacement()
    {
        auto* pListener = static_cast<Glacier::ZIKLNKOBJ*>(Glacier::ZGEOM::RefToPtr(m_rListener));
        auto* pSpeaker = static_cast<Glacier::ZIKLNKOBJ*>(Glacier::ZGEOM::RefToPtr(m_rSpeaker));
        if (!pListener || !pSpeaker)
        {
            return;
        }

        Glacier::Matrix3x3 mListenerNeck, mSpeakerNeck;
        Glacier::Vector3 vListener, vSpeaker;
        pListener->GetIKBoneMatPos(pListener->NeckBoneIndex(), mListenerNeck, vListener);
        pSpeaker->GetIKBoneMatPos(pSpeaker->NeckBoneIndex(), mSpeakerNeck, vSpeaker);

        ZHitman3* pHitman = Glacier::geom_cast<ZHitman3>(pListener);
        Glacier::Vector3* pHitmanNeck = pHitman ? &vListener : nullptr;
        if (auto* pSpeakerHitman = Glacier::geom_cast<ZHitman3>(pSpeaker))
        {
            pHitman = pSpeakerHitman;
            pHitmanNeck = &vSpeaker;
        }
        if (pHitmanNeck && pHitman
            && (IsDialogHitmanFirstPersonCamera(*pHitman) || (pHitman->m_CurrentStatusExtended & 0x800u) != 0))
        {
            *pHitmanNeck = Glacier::Vector3(-1.0f, 154.0f, -1.0f);
            pHitman->m_CurrentStatusExtended &= ~0x800u;
        }

        const Glacier::Vector3 vNeckOffset(0.0f, 10.0f, 0.0f);
        Glacier::vadd(vListener, vNeckOffset);
        Glacier::vadd(vSpeaker, vNeckOffset);
        pListener->GetRootPoint(vListener);
        pSpeaker->GetRootPoint(vSpeaker);

        Glacier::Vector3 vBetweenActors;
        Glacier::vsub(vBetweenActors, vSpeaker, vListener);
        Glacier::Matrix3x3 mBetweenActors;
        Glacier::createmat(mBetweenActors, vBetweenActors, nullptr);
        float fRightBias = 0.0f;
        float fLeftBias = 0.0f;
        if (Glacier::vdot(&mBetweenActors.data[6], vListener) >= 0.0f)
        {
            fLeftBias = -0.5f;
        }
        else
        {
            fRightBias = -0.5f;
        }

        Glacier::Vector3 vRightPos, vRightReversePos, vLeftPos, vLeftReversePos;
        Glacier::Matrix3x3 mRightMat, mRightReverseMat, mLeftMat, mLeftReverseMat;
        const float fRightScore = FindDialogCameraPosition(vRightPos, mRightMat, vListener, vSpeaker, true);
        const float fRightReverseScore = FindDialogCameraPosition(vRightReversePos, mRightReverseMat, vSpeaker, vListener, false);
        const float fRightPairScore = fRightReverseScore < fRightScore ? fRightReverseScore : fRightScore;
        const float fLeftScore = FindDialogCameraPosition(vLeftPos, mLeftMat, vListener, vSpeaker, false);
        const float fLeftReverseScore = FindDialogCameraPosition(vLeftReversePos, mLeftReverseMat, vSpeaker, vListener, true);
        const float fLeftPairScore = fLeftReverseScore < fLeftScore ? fLeftReverseScore : fLeftScore;
        if (fRightPairScore >= 0.0f || fLeftPairScore >= 0.0f)
        {
            if (fRightPairScore + fRightBias <= fLeftPairScore + fLeftBias)
            {
                m_vPos = vLeftPos;
                m_vReversePos = vLeftReversePos;
                m_mMat = mLeftMat;
                m_mReverseMat = mLeftReverseMat;
            }
            else
            {
                m_vPos = vRightPos;
                m_vReversePos = vRightReversePos;
                m_mMat = mRightMat;
                m_mReverseMat = mRightReverseMat;
            }
        }
        else
        {
            Glacier::vsub(vBetweenActors, vListener, vSpeaker);
            m_vPos = vSpeaker;
            Glacier::createmat(m_mMat, vBetweenActors, nullptr);
            Glacier::Vector3 vOffset;
            Glacier::vscalar(vOffset, m_mMat.data, 20.0f);
            Glacier::vadd(m_vPos, vOffset);
            Glacier::vsub(vBetweenActors, vSpeaker, vListener);
            m_vReversePos = vListener;
            Glacier::createmat(m_mReverseMat, vBetweenActors, nullptr);
            Glacier::vscalar(vOffset, m_mReverseMat.data, 20.0f);
            Glacier::vadd(m_vReversePos, vOffset);
        }
    }

    void ZHM3CameraDialog::SwapActors(bool bRecalculate)
    {
        const Glacier::ZREF oldSpeaker = m_rSpeaker;
        m_rSpeaker = m_rListener;
        m_rListener = oldSpeaker;
        if (bRecalculate)
        {
            CalculateCameraPlacement();
        }
    }

    void ZHM3CameraDialog::Update()
    {
        // PC slot 5 = 0x4715C0 (empty stub).
    }

    void ZHM3CameraDialog::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
    {
        // PC 0x5E76F0 reports the prepared current shot without interpolation.
        vPos = m_vPos;
        mMat = m_mMat;
    }

    void ZHM3CameraDialog::Activate()
    {
        // PC 0x5E7660: mark active and push the 81.0 FOV (PushFOV stores the previous one).
        m_bActive = true;
        m_pMainCamera->PushFOV(81.0f);
    }

    void ZHM3CameraDialog::Deactivate()
    {
        // PC 0x5E3900 (ICF-folded with ZHM3Camera1stPerson::Deactivate): restore the FOV
        // and clear the flag.
        m_pMainCamera->PopFOV();
        m_bActive = false;
    }
}
