#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHitman3.h>

#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>


namespace Hitman
{
    namespace
    {
        ZHM3MovementHumanShield::EStatus GetWeaponMovementAnimState(ZHitman3* pHitman)
        {
            const Glacier::ZMovementBase* pMovement = pHitman->GetMovement(Glacier::HM3MC_HUMANSHIELD);
            if (!pMovement || pMovement->m_lType != Glacier::HM3MC_HUMANSHIELD)
            {
                return ZHM3MovementHumanShield::eNormal;
            }

            return static_cast<const ZHM3MovementHumanShield*>(pMovement)->m_eStatus;
        }
    }

    ZHM3Camera* ZHM3CameraBase::m_pMainCamera = nullptr;

    ZHM3CameraBase::ZHM3CameraBase(ZHM3Camera* pMainCamera)
    {
        m_fAngleYaw = 0.0f;
        m_fAnglePitch = 0.0f;
        m_fAngleRoll = 0.0f;
        m_pMainCamera = pMainCamera;
        m_vPoseOffset.Reset();
    }

    void ZHM3CameraBase::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
        {
            ZHM3CameraBaseFunc::LoadSaveRotAngles(stream);
        }

        Glacier::RTP::cBase::LoadObject(stream);
    }

    void ZHM3CameraBase::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
        {
            ZHM3CameraBaseFunc::LoadSaveRotAngles(stream);
        }

        Glacier::RTP::cBase::SaveObject(stream);
    }

    void ZHM3CameraBase::Activate()
    {
    }

    void ZHM3CameraBase::Deactivate()
    {
    }

    void ZHM3CameraBase::UpdateInput()
    {
    }

    void ZHM3CameraBase::AddPoseOffset(Glacier::Vector3& vOffset)
    {
        // PC 0x5E13F0. Only applied while the hitman is in the weapon-aim movement states.
        const ZHM3GameData* pGameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
        ZHitman3* pHitman = pGameData->m_Hitman3;
        if (!pHitman)
        {
            return;
        }

        const int eMovementType = pHitman->GetActiveMovementType();
        if (eMovementType != 3 && eMovementType != 9)
        {
            return;
        }

        if (pHitman->HasCameraPoseOverride())
        {
            const ZHM3MovementHumanShield::EStatus eAnimState = GetWeaponMovementAnimState(pHitman);
            if (eAnimState == ZHM3MovementHumanShield::eReloadDown
                || eAnimState == ZHM3MovementHumanShield::eReload)
            {
                Glacier::vpul(m_vPoseOffset, m_vPoseOffset, Glacier::Vector3(0.0f, -12.0f, 0.0f), 0.025f);
                Glacier::v3add(vOffset, m_vPoseOffset);
                return;
            }
        }

        if (pHitman->IsCrouching(true))
        {
            Glacier::vpul(m_vPoseOffset, m_vPoseOffset, Glacier::Vector3(0.0f, -32.0f, 0.0f), 0.025f);
        }
        else if (pHitman->IsSneaking())
        {
            Glacier::vpul(m_vPoseOffset, m_vPoseOffset, Glacier::Vector3(0.0f, -12.0f, 0.0f), 0.025f);
        }
        else if (m_vPoseOffset.Length() != 0.0f)
        {
            Glacier::vpul(m_vPoseOffset, m_vPoseOffset, Glacier::Vector3(0.0f, 0.0f, 0.0f), 0.04f);
        }

        Glacier::v3add(vOffset, m_vPoseOffset);
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3CameraBase::GetProperties() const
    {
        return Info;
    }

    Glacier::ZGEOM* ZHM3CameraBase::CameraGeom()
    {
        // PC 0x5E1240: the ZCAMERA geom attached to the main camera controller.
        ZASSERT(m_pMainCamera != nullptr);
        ZASSERT(m_pMainCamera->m_pBaseGeom != nullptr);
        ZASSERT((m_pMainCamera->m_pBaseGeom->GetObjectId() & Glacier::ZCAMERA::m_Mask) == Glacier::ZCAMERA::m_Id);
        return m_pMainCamera->m_pBaseGeom;
    }

    void ZHM3CameraBase::ReadTurnInput(Glacier::Vector3& vTurn)
    {
        // PC 0x5E12C0: the mouse/gamepad look delta is stored on the hitman (ZHitman3 + 0x78C/0x790).
        if (m_pMainCamera)
        {
            const ZHM3GameData* pGameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
            const ZHitman3* pHitman = pGameData->m_Hitman3;
            const Glacier::ZVector2 vInput = pHitman->GetCameraTurnInput();
            vTurn.x = vInput.x;
            vTurn.y = vInput.y;
            vTurn.z = 0.0f;
        }
        else
        {
            vTurn.Reset();
        }
    }

    void ZHM3CameraBase::GetCameraFocalPoint(Glacier::Vector3& vFocalPoint, bool bApplyPoseOffset)
    {
        // PC 0x5E12F0.
        if (!m_pMainCamera || !m_pMainCamera->FollowGeom())
        {
            vFocalPoint.Reset();
            return;
        }

        Glacier::ZGEOM* pFollowGeom = m_pMainCamera->FollowGeom();
        if (pFollowGeom->IsDerivedFrom<Glacier::ZIKLNKOBJ>())
        {
            m_pMainCamera->GetFollowGeomRootPoint(vFocalPoint, bApplyPoseOffset);

            if (m_pMainCamera->m_eActiveMode == eCameraMode_Console)
            {
                pFollowGeom->GetLocalPoint(vFocalPoint);
                vFocalPoint.y -= 15.0f;
                pFollowGeom->GetRootPoint(vFocalPoint);
            }

            AddPoseOffset(vFocalPoint);
        }
        else
        {
            vFocalPoint.Reset();
            pFollowGeom->GetRootPoint(vFocalPoint);
        }
    }
}

namespace Hitman
{
    namespace cProperties
    {
        // PC ZHM3CameraBase::Info @0x808A0C: four anonymous filter-2 properties.
        static Glacier::RTP::ZDataProperty<float> Roll{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__11,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraBase, m_fAngleRoll)
        };

        static Glacier::RTP::ZDataProperty<float> Pitch{
            .m_Node = {.m_Next = &Roll.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__11,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraBase, m_fAnglePitch)
        };

        static Glacier::RTP::ZDataProperty<float> Yaw{
            .m_Node = {.m_Next = &Pitch.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__11,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraBase, m_fAngleYaw)
        };

        static Glacier::RTP::ZDataProperty<float[3]> PoseOffset{
            .m_Node = {.m_Next = &Yaw.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = VirtualTable_DP__12,
            .m_Offset = reinterpret_cast<float (*)[3]>(
                offsetof(ZHM3CameraBase, m_vPoseOffset) - Glacier::RTP::SerializableSubobjectDelta<ZHM3CameraBase>())
        };
    }

    STATIC_CLASS_VAR_IMPL(ZHM3CameraBase, Glacier::RTP::ZPropertyInfo, Info, 0x00808A0C, (Glacier::RTP::ZPropertyInfo{
        .First = &cProperties::PoseOffset.m_Node,
        .Super = &Glacier::RTP::cBase::Info,
        .Name = nullptr
    }));
}
