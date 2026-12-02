#include <BloodMoney/Game/ZHM3MovementJumpBalcony.h>
#include <BloodMoney/Game/ZHM3MovementMath.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraPositional.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace BalconyProperties
    {
        using namespace Glacier::RTP;
#define BALCONY_PROPERTY(Type, Name, Next, Table, Member) \
        static ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = 2}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = CLASS_PROPERTY(ZHM3MovementJumpBalcony, Member)}
        BALCONY_PROPERTY(Glacier::Animation::Header*, Anim, nullptr, Data_Animation_Header_ptr, m_pAnim);
        BALCONY_PROPERTY(float, NoReturn, Anim, Data_float, m_fNoReturnFramePrc);
        BALCONY_PROPERTY(float, ContactPrc, NoReturn, Data_float, m_fContactFramePrc);
        BALCONY_PROPERTY(float, Contact, ContactPrc, Data_float, m_fContactFrame);
        BALCONY_PROPERTY(int32_t, Count, Contact, Data_int, m_iCameraCount);
        BALCONY_PROPERTY(bool, FirstPerson, Count, Data_bool, m_bInitial1stPerson);
        BALCONY_PROPERTY(bool, Forward, FirstPerson, Data_bool, m_bForward);
        BALCONY_PROPERTY(float[3], Camera2, Forward, Data_float_3, m_vCameraPos2);
        BALCONY_PROPERTY(float[3], Camera1, Camera2, Data_float_3, m_vCameraPos1);
        BALCONY_PROPERTY(float[3], Position, Camera1, Data_float_3, m_vBalcony);
        BALCONY_PROPERTY(float[9], Matrix, Position, Data_float_9, m_mBalcony);
#undef BALCONY_PROPERTY
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementJumpBalcony, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{BalconyProperties::Matrix, &ZHM3MovementBaseMove::Info, nullptr}));
    ZHM3MovementJumpBalcony::ZHM3MovementJumpBalcony(ZHitman3* hitman, uint32_t type)
        : ZHM3MovementBaseMove(hitman, type), ZHM3MovementGuideTools(), m_pAnim(nullptr) {}
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementJumpBalcony::GetProperties() const { return Info; }
    bool ZHM3MovementJumpBalcony::WantControl(const float*, const float*, const float* speed)
    {
        if (m_pActiveGuide && m_pActiveGuide->m_eGuideType == ZHM3HitmanMovementGuide::eJumpBalcony) return true;
        auto* hitman = Hitman();
        if (!hitman->CanUseMovementGuides()) return false;
        if (hitman->IsRunning() && !StoreHitmanLastSpeed(hitman, speed)) return false;
        if (!hitman->IsRunning() && !IsPlayerMovingStoodStill(hitman, speed)) return false;
        if (hitman->HasBlockedMovementAction() || hitman->IsDoingItemActions()) return false;
        auto position = hitman->BaseGeom()->m_vCen;
        hitman->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eJumpBalcony, 51.0f, 45.0f, nearest, nullptr);
        if (!guide || !CheckMountDirection(nearest, 0.70710677f, false)) return false;
        ZASSERT(guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        SetActiveGuide(guide);
        CalcBalconyMatPos(nearest);
        return true;
    }
    void ZHM3MovementJumpBalcony::CalcBalconyMatPos(const Glacier::ZVector3&)
    {
        Glacier::ZVector3 local{};
        Hitman()->GetRootPoint(local);
        m_pActiveGuide->WorldToGuidePos(local);
        auto facing = m_pActiveGuide->m_mGuide.Row(0);
        if (local.z <= 0.0f) facing = facing * -1.0f;
        Glacier::createmat(m_mBalcony, facing, m_pActiveGuide->m_mGuide.Row(1));
        const auto destination = local.z <= 0.0f ? m_pActiveGuide->m_vDismountPoint : m_pActiveGuide->m_vMountPoint;
        std::memcpy(m_vBalcony, destination.Get(), sizeof(m_vBalcony));
        auto camera = destination;
        m_pActiveGuide->WorldToGuidePos(camera);
        camera.y += 150.0f;
        m_pActiveGuide->GuideToWorldPos(camera);
        std::memcpy(m_vCameraPos1, camera.Get(), sizeof(m_vCameraPos1));
        camera = local.z >= 0.0f ? m_pActiveGuide->m_vDismountPoint : m_pActiveGuide->m_vMountPoint;
        m_pActiveGuide->WorldToGuidePos(camera);
        camera.y += 150.0f;
        m_pActiveGuide->GuideToWorldPos(camera);
        std::memcpy(m_vCameraPos2, camera.Get(), sizeof(m_vCameraPos2));
    }
    void ZHM3MovementJumpBalcony::GotControl()
    {
        InitAnimGroundMovement(nullptr, 0.0f);
        m_fAnimPrc = 0.0f;
        m_iCameraCount = 0;
        m_bInitial1stPerson = Hitman()->IsFirstPersonCamera();
        if (m_bInitial1stPerson) Hitman()->m_pCameraControl->PushCameraMode(eCameraMode_Console);
        m_pHitman->SetMovePoolWeight(2.0f);
        Hitman()->DisableDualWeaponAttachAnimation();
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = true;
    }
    bool ZHM3MovementJumpBalcony::TerminateControl(bool)
    { Hitman()->RestoreDualWeaponAttachAnimation(); return true; }
    void ZHM3MovementJumpBalcony::RemoveControl()
    {
        if (m_iCameraCount > 0) Hitman()->m_pCameraControl->PopCameraMode(eCameraMode_None);
        if (m_bInitial1stPerson) Hitman()->m_pCameraControl->PopCameraMode(eCameraMode_None);
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = false;
        m_pHitman->SetMovePoolWeight(1.0f);
    }
    void ZHM3MovementJumpBalcony::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = true;
        if (!m_pActiveGuide)
        {
            std::memcpy(newMat, mat, sizeof(float) * 9);
            std::memcpy(newPos, pos, sizeof(float) * 3);
            Glacier::vsub(speed, newPos, pos);
            return;
        }
        auto direction = Glacier::ZVector3(m_mBalcony) * -1.0f;
        m_bForward = CheckDirection(direction, 0.70710677f);
        GetAnimGroundMovementAtPrc(m_pAnim, mat, pos, newMat, newPos, speed, true);
        if (m_fAnimPrc <= m_fContactFramePrc && m_bForward)
        {
            Glacier::ZMat3x3 from, to, result;
            std::memcpy(from.data, newMat, sizeof(from.data));
            std::memcpy(to.data, m_mBalcony, sizeof(to.data));
            const float factor = FrameDelta() * 10.0f <= 1.0f ? FrameDelta() * 10.0f : 1.0f;
            MovementMath::InterpolateMatrix(result, from, to, factor);
            std::memcpy(newMat, result.data, sizeof(result.data));
        }
        if (m_fAnimPrc < m_fNoReturnFramePrc || m_iCameraCount)
        {
            if (m_fAnimPrc >= 0.5f && m_iCameraCount == 1)
            {
                m_iCameraCount = 2;
                AllignCameraColi();
                Glacier::ZVector3 position(m_vCameraPos1);
                Hitman()->m_pCameraControl->SetPositionalCameraPositionPos(position);
            }
        }
        else InitializeCamera();
    }
    float ZHM3MovementJumpBalcony::GetActiveAnim(Glacier::Animation::Header** header,
        const float*, const float*, const float*, const float*, int&)
    {
        *header = m_pAnim;
        const float step = FrameDelta() * 25.0f / static_cast<float>(m_pAnim->m_Frames - 1);
        m_fAnimPrc += m_bForward || m_fAnimPrc >= m_fNoReturnFramePrc ? step : -step;
        if (m_fAnimPrc >= 1.0f || m_fAnimPrc < 0.0f)
        {
            m_fAnimPrc = m_fAnimPrc < 0.0f ? 0.0f : m_fAnimPrc > 1.0f ? 1.0f : m_fAnimPrc;
            SetActiveGuide(nullptr);
        }
        return m_fAnimPrc;
    }
    void ZHM3MovementJumpBalcony::GetAnims()
    {
        m_pAnim = GetAnimHeaderFromVariation(FindAnimHandle("/Hero_Generic/JumpBalcony"));
        if (m_pAnim)
        {
            m_fContactFrame = GetContactFrame(m_pAnim);
            m_fContactFramePrc = m_fContactFrame / static_cast<float>(m_pAnim->m_Frames - 1);
            m_fNoReturnFramePrc = m_fContactFramePrc;
        }
    }
    void ZHM3MovementJumpBalcony::AllignCameraColi()
    {
        if (m_iCameraCount != 1 && m_iCameraCount != 2) return;
        float* target = m_iCameraCount == 1 ? m_vCameraPos2 : m_vCameraPos1;
        Glacier::ZVector3 root{};
        Hitman()->GetRootPoint(root);
        Glacier::COLI collision;
        collision.lp = root;
        collision.ln = Glacier::ZVector3(target) - root;
        collision.m_bBothSides = true;
        if (Glacier::ZROOT->ChkLineColi(&collision, Glacier::GT_StdObjs, 6, 0x200002, true, false))
        {
            auto direction = collision.cp - root;
            const float distance = direction.Length();
            Glacier::vnorm(direction);
            direction = direction * (distance - 10.0f);
            auto position = root + direction;
            std::memcpy(target, position.Get(), sizeof(float) * 3);
        }
    }
    void ZHM3MovementJumpBalcony::InitializeCamera()
    {
        m_iCameraCount = 1;
        AllignCameraColi();
        Glacier::ZVector3 focus{}, position(m_vCameraPos2);
        auto* hitman = Hitman();
        hitman->m_pCameraControl->SetAndActivatePositionalCamera(position, focus);
        hitman->m_pCameraControl->m_pCameraPositional->m_pLookAtGeom = hitman;
    }
}
