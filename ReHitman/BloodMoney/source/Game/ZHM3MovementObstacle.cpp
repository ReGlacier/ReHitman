#include <BloodMoney/Game/ZHM3MovementObstacle.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace ObstacleProperties
    {
        using namespace Glacier::RTP;
#define OBSTACLE_PROPERTY(Owner, Type, Name, Next, Table, Member) \
        static ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = 2}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = CLASS_PROPERTY(Owner, Member)}
        OBSTACLE_PROPERTY(ZHM3MovementPassObstacle, int32_t, Sequence, nullptr, Data_int, m_iActiveAnimSequenceId);
        OBSTACLE_PROPERTY(ZHM3MovementPassObstacle, Glacier::Animation::Header*, PassAnim, Sequence, Data_Animation_Header_ptr, m_pAnim);
        OBSTACLE_PROPERTY(ZHM3MovementPassObstacle, bool, Active, PassAnim, Data_bool, m_bActive);
        OBSTACLE_PROPERTY(ZHM3MovementScaleWall, Glacier::Animation::Header*, ScaleAnim, nullptr, Data_Animation_Header_ptr, m_pAnim);
        OBSTACLE_PROPERTY(ZHM3MovementScaleWall, float, Frame, ScaleAnim, Data_float, m_fAnimDestFrame);
        OBSTACLE_PROPERTY(ZHM3MovementScaleWall, float[9], Matrix, Frame, Data_float_9, m_mAnimDest);
        OBSTACLE_PROPERTY(ZHM3MovementScaleWall, float[3], Position, Matrix, Data_float_3, m_vAnimDest);
        OBSTACLE_PROPERTY(ZHM3MovementScaleWall, float, Height, Position, Data_float, m_fGuideTriggerHeight);
#undef OBSTACLE_PROPERTY
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementPassObstacle, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{ObstacleProperties::Active, &ZHM3MovementBaseMove::Info, nullptr}));
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementScaleWall, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{ObstacleProperties::Height, &ZHM3MovementBaseMove::Info, nullptr}));
    namespace
    {
        // PC shared 0x524D00 / 0x524D50, also used by the classic animation movement.
        void AnimatedMove(ZHM3MovementBaseMove& movement, const float* mat, const float* pos,
            float* newMat, float* newPos, float* speed)
        {
            movement.m_pActiveAnim = nullptr;
            movement.CalcNewPosAndSpeed(mat, pos, newMat, newPos, speed);
            movement.CheckCollision(mat, pos, newMat, newPos, speed);
        }
        float ActiveAnimation(ZHM3MovementBaseMove& movement, Glacier::Animation::Header** header,
            const float* mat, const float* pos, const float* newMat, const float* newPos)
        {
            if (!movement.m_pActiveAnim) return 0.0f;
            *header = movement.m_pActiveAnim->m_pHeader;
            return movement.UpdateAnimPrc(*header, movement.m_pActiveAnim->m_vMovement.Get(), mat, pos, newMat, newPos);
        }
    }
    ZHM3MovementPassObstacle::ZHM3MovementPassObstacle(ZHitman3* hitman, uint32_t type)
        : ZHM3MovementBaseMove(hitman, type), ZHM3MovementGuideTools(), m_bActive(false), m_pAnim(nullptr)
    { m_pActiveAnim = nullptr; }
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementPassObstacle::GetProperties() const { return Info; }
    bool ZHM3MovementPassObstacle::WantControl(const float*, const float*, const float* speed)
    {
        if (m_bActive) return true;
        auto* hitman = Hitman();
        if (!hitman->CanUseMovementGuides() || !StoreHitmanLastSpeed(hitman, speed)
            || hitman->HasBlockedMovementAction() || hitman->IsDoingItemActions()) return false;
        auto position = hitman->BaseGeom()->m_vCen;
        hitman->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::ePassObstacle, 51.0f, 45.0f, nearest, nullptr);
        if (!guide || !CheckMountDirection(nearest, 0.70710677f, false)) return false;
        ZASSERT(guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        SetActiveGuide(guide);
        Glacier::ZVector3 root{};
        hitman->GetRootPoint(root);
        const float height = nearest.y - root.y;
        if (height < 45.0f) return false;
        if (height < 90.0f) m_pAnim = m_pAnimPassRight40cm;
        else if (height < 150.0f)
        {
            const bool side = IsPassingOnRightSide(nearest);
            if (hitman->IsRunning()) m_pAnim = side ? m_pAnimPassLeftRun : m_pAnimPassRightRun;
            else m_pAnim = side ? m_pAnimPassLeftWalk : m_pAnimPassRightWalk;
        }
        else if (height > 150.0f) { SetActiveGuide(nullptr); return false; }
        SetupAnimAndDest(guide, nearest);
        m_bActive = true;
        return true;
    }
    bool ZHM3MovementPassObstacle::IsPassingOnRightSide(const Glacier::ZVector3& position) const
    {
        auto local = position;
        m_pActiveGuide->WorldToGuidePos(local);
        return (local.z > 0.0f && local.x < 0.0f) || (local.z < 0.0f && local.x > 0.0f);
    }
    void ZHM3MovementPassObstacle::SetupAnimAndDest(ZHM3HitmanMovementGuide* guide, const Glacier::ZVector3& nearest)
    {
        auto* hitman = Hitman();
        Glacier::ZVector3 root{};
        hitman->GetRootPoint(root);
        auto displacement = nearest - root;
        displacement.y = 0.0f;
        const float distance = std::sqrt(displacement.x * displacement.x + displacement.z * displacement.z);
        auto momentum = hitman->m_vMoveSpeed;
        ZASSERT(momentum.Length() > 0.00012207031f);
        Glacier::ZMat3x3 matrix;
        auto facing = displacement * -1.0f;
        Glacier::createmat(matrix.data, facing, nullptr);
        Glacier::vsetlen(momentum, distance);
        auto target = root + momentum;
        guide->GetLocalPoint(target);
        GetNearestWorldPosToGeom(guide, target);
        guide->GetRootPoint(target);
        auto* animation = hitman->ActivateAnim(m_pAnim, 4097);
        m_iActiveAnimSequenceId = animation->sequenceId;
        float frame = GetContactFrame(m_pAnim);
        if (frame < 1.0f)
            frame = m_pAnim == m_pAnimPassRightRun || m_pAnim == m_pAnimPassLeftRun ? 8.0f : 15.0f;
        hitman->SetActiveAnimDestination(matrix.data, target.Get(), frame);
    }
    void ZHM3MovementPassObstacle::GotControl()
    {
        m_bActive = true;
        auto* hitman = Hitman();
        hitman->m_pCameraControl->m_pCameraConsole->m_bFastSpring = true;
        hitman->DragBody(nullptr);
        m_pHitman->SetMovePoolWeight(2.0f);
        hitman->DisableDualWeaponAttachAnimation();
    }
    bool ZHM3MovementPassObstacle::TerminateControl(bool)
    { Hitman()->RestoreDualWeaponAttachAnimation(); return true; }
    void ZHM3MovementPassObstacle::RemoveControl()
    {
        m_bActive = false;
        Hitman()->m_pCameraControl->m_pCameraConsole->m_bFastSpring = false;
        m_pHitman->SetMovePoolWeight(1.0f);
    }
    void ZHM3MovementPassObstacle::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    { AnimatedMove(*this, mat, pos, newMat, newPos, speed); }
    float ZHM3MovementPassObstacle::GetActiveAnim(Glacier::Animation::Header** header, const float* mat,
        const float* pos, const float* newMat, const float* newPos, int&)
    { return ActiveAnimation(*this, header, mat, pos, newMat, newPos); }
    void ZHM3MovementPassObstacle::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    { if (animation->sequenceId == m_iActiveAnimSequenceId) m_bActive = false; }
    void ZHM3MovementPassObstacle::GetAnims()
    {
        m_pAnimPassLeftRun = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PassObstacle_100_Left_Run"));
        m_pAnimPassLeftWalk = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PassObstacle_100_Left_Walk"));
        m_pAnimPassRightRun = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PassObstacle_100_Right_Run"));
        m_pAnimPassRightWalk = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PassObstacle_100_Right_Walk"));
        m_pAnimPassRight40cm = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PassObstacle_50_Left_Run"));
    }

    ZHM3MovementScaleWall::ZHM3MovementScaleWall(ZHitman3* hitman, uint32_t type)
        : ZHM3MovementBaseMove(hitman, type), ZHM3MovementGuideTools(), m_eStatus(0), m_pAnim(nullptr)
    { m_pActiveAnim = nullptr; }
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementScaleWall::GetProperties() const { return Info; }
    void ZHM3MovementScaleWall::LoadSave(Glacier::ISerializerStream& stream, bool) { stream.Exchange("m_eStatus", m_eStatus); }
    bool ZHM3MovementScaleWall::WantControl(const float*, const float*, const float* speed)
    {
        if (m_eStatus) return true;
        auto* hitman = Hitman();
        if (!hitman->CanUseMovementGuides() || !StoreHitmanLastSpeed(hitman, speed)
            || hitman->HasBlockedMovementAction() || hitman->IsDoingItemActions()) return false;
        Glacier::ZVector3 position{}, nearest;
        hitman->GetRootPoint(position);
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eScaleWall, 60.0f, 45.0f, nearest, nullptr);
        if (!guide || !CheckMountDirection(nearest, 0.70710677f, false)) return false;
        ZASSERT(guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        guide->WorldToGuidePos(position);
        const auto size = guide->m_vGuideSize;
        const float height = size.y + size.y;
        if (size.x + size.x < std::fabs(position.x) || size.z + size.z > std::fabs(position.z)
            || std::fabs(position.y + height) >= 10.0f) return false;
        m_fGuideTriggerHeight = height;
        SetActiveGuide(guide);
        CalcStartPos(position);
        return true;
    }
    void ZHM3MovementScaleWall::CalcStartPos(const Glacier::ZVector3& local)
    {
        if (m_fGuideTriggerHeight > 90.0f && m_fGuideTriggerHeight < 110.0f) m_pAnim = m_pAnimPullUpWall100;
        else if (m_fGuideTriggerHeight > 170.0f && m_fGuideTriggerHeight < 190.0f) m_pAnim = m_pAnimPullUpWall180;
        else m_pAnim = m_pAnimPullUpWall230;
        m_fAnimDestFrame = GetJumpContactFrame(m_pAnim);
        if (m_fAnimDestFrame < 0.00012207031f) m_fAnimDestFrame = m_pAnim == m_pAnimPullUpWall100 ? 5.0f : 16.0f;
        const auto size = m_pActiveGuide->m_vGuideSize;
        auto clamp = [](float value, float low, float high) { return value < low ? low : value >= high ? high : value; };
        Glacier::ZVector3 target(clamp(local.x, 30.0f - size.x, size.x - 30.0f), 0.0f,
            clamp(local.z, 30.0f - size.z, size.z - 30.0f));
        Glacier::ZVector3 direction{};
        if (std::fabs(local.x) < size.x || std::fabs(local.z) >= size.z)
            direction.z = local.z >= 0.0f ? 1.0f : -1.0f;
        else
        {
            ZASSERT(false);
            direction.x = local.x >= 0.0f ? 1.0f : -1.0f;
        }
        Glacier::vsetlen(direction, 40.0f);
        target += direction;
        target.y -= m_pAnim == m_pAnimPullUpWall100 ? 100.0f : 170.0f;
        m_pActiveGuide->GuideToWorldPos(target);
        std::memcpy(m_vAnimDest, target.Get(), sizeof(m_vAnimDest));
        m_pActiveGuide->GuideToWorldVect(direction);
        Glacier::createmat(m_mAnimDest, direction, nullptr);
        Glacier::vcross(m_mAnimDest, m_mAnimDest + 6, m_mAnimDest + 3);
        Glacier::vnorm(m_mAnimDest);
        Glacier::vcross(m_mAnimDest + 6, m_mAnimDest + 3, m_mAnimDest);
        Glacier::vnorm(m_mAnimDest + 6);
        Glacier::vcross(m_mAnimDest + 3, m_mAnimDest, m_mAnimDest + 6);
    }
    void ZHM3MovementScaleWall::GotControl()
    {
        auto* hitman = Hitman();
        hitman->ActivateAnim(m_pAnim, 4097);
        hitman->SetActiveAnimDestination(m_mAnimDest, m_vAnimDest, m_fAnimDestFrame);
        hitman->m_pCameraControl->PushCameraMode(eCameraMode_Console);
        auto* camera = hitman->m_pCameraControl->m_pCameraConsole;
        ZASSERT(camera->m_nZoomStackCount < 5);
        camera->m_afZoomStack[camera->m_nZoomStackCount++] = 0.0f;
        camera->m_bFastSpring = true;
        hitman->m_bCameraToggleAllowed = false;
        hitman->DragBody(nullptr);
        m_pHitman->SetMovePoolWeight(2.0f);
        hitman->DisableDualWeaponAttachAnimation();
    }
    bool ZHM3MovementScaleWall::TerminateControl(bool)
    {
        auto* camera = Hitman()->m_pCameraControl->m_pCameraConsole;
        ZASSERT(camera->m_nZoomStackCount > 0 && camera->m_nZoomStackCount <= 5);
        --camera->m_nZoomStackCount;
        Hitman()->RestoreDualWeaponAttachAnimation();
        return true;
    }
    void ZHM3MovementScaleWall::RemoveControl()
    {
        m_eStatus = 0;
        auto* hitman = Hitman();
        hitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        hitman->m_pCameraControl->m_pCameraConsole->m_bFastSpring = false;
        hitman->m_bCameraToggleAllowed = true;
        m_pHitman->SetMovePoolWeight(1.0f);
    }
    void ZHM3MovementScaleWall::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    { AnimatedMove(*this, mat, pos, newMat, newPos, speed); }
    float ZHM3MovementScaleWall::GetActiveAnim(Glacier::Animation::Header** header, const float* mat,
        const float* pos, const float* newMat, const float* newPos, int&)
    { return ActiveAnimation(*this, header, mat, pos, newMat, newPos); }
    void ZHM3MovementScaleWall::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    { if (animation->header == m_pAnim) m_eStatus = 0; }
    void ZHM3MovementScaleWall::GetAnims()
    {
        m_pAnimPullUpWall230 = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/Wall230_Up"));
        m_pAnimPullUpWall180 = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/Wall180_Up"));
        m_pAnimJumpDownWall230 = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/Wall230_Down"));
        m_pAnimJumpDownWall180 = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/Wall230_Down"));
        m_pAnimPullUpWall100 = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/Climb_Wall100_Over"));
    }
}
