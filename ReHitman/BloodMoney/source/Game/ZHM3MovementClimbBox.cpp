#include <BloodMoney/Game/ZHM3MovementClimbBox.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/RTP/VirtualTables.h>

#include <Glacier/ZUniAssert.h>
#include <cmath>


namespace Hitman
{
    namespace ClimbBoxProperties
    {
        using namespace Glacier::RTP;

        static ZDataProperty<int32_t> Sequence{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbBox, m_lSequenceId)};
        static ZDataProperty<bool> Active{
            .m_Node = {.m_Next = Sequence, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementClimbBox, m_bActive)};

    }

    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementClimbBox, Glacier::RTP::ZPropertyInfo, Info,
        (Glacier::RTP::ZPropertyInfo{ClimbBoxProperties::Active, &ZHM3MovementBaseMove::Info, nullptr}));

    ZHM3MovementClimbBox::ZHM3MovementClimbBox(Glacier::ZPlayer* player, uint32_t type)
        : ZHM3MovementBaseMove(player, type), ZHM3MovementGuideTools(),
          m_bActive(false), m_pSelectedHeader(nullptr), m_lSequenceId(0)
    {
        m_pActiveAnim = nullptr;
    }

    ZHM3MovementClimbBox::~ZHM3MovementClimbBox() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3MovementClimbBox::GetProperties() const
    {
        return Info;
    }

    bool ZHM3MovementClimbBox::TerminateControl(bool)
    {
        if (Hitman()->IsDualWeaponInBothHands())
            Hitman()->m_DontAnimateAttachers = 0;
        return true;
    }

    bool ZHM3MovementClimbBox::WantControl(const float*, const float*, const float* speed)
    {
        if (m_bActive)
            return true;
        auto* hitman = Hitman();
        if (!hitman->CanUseMovementGuides())
            return false;
        if (!StoreHitmanLastSpeed(hitman, speed) || hitman->HasBlockedMovementAction() ||
            hitman->IsDoingItemActions())
            return false;

        Glacier::ZVector3 position = hitman->BaseGeom()->m_vCen;
        hitman->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eClimbBox, 51.0f, 45.0f, nearest, nullptr);
        if (!guide || !CheckMountDirection(nearest, 0.70710677f, false))
            return false;

        Glacier::ZVector3 origin{};
        hitman->GetRootPoint(origin);
        const float height = nearest.y - origin.y;
        if (!(height >= 45.0f && height <= 150.0f))
            return false;
        if (height >= 45.0f && height < 95.0f)
            m_pSelectedHeader = m_pTableOn;
        else if (height >= 95.0f && height < 150.0f)
            m_pSelectedHeader = m_pTableOn;
        // PC accepts exactly 150 without replacing the previously selected header.
        ZASSERT(guide->IsDerivedFrom<ZHM3HitmanMovementGuide>());
        m_pPreviousGuide = m_pActiveGuide;
        m_pActiveGuide = guide;
        m_bActive = true;
        CalculateDestination(nearest);
        return true;
    }

    void ZHM3MovementClimbBox::CalculateDestination(const Glacier::ZVector3& nearestPoint)
    {
        Glacier::ZVector3 origin{};
        Hitman()->GetRootPoint(origin);
        Glacier::ZVector3 difference = nearestPoint - origin;
        difference.y = 0.0f;
        const float distance = std::sqrt(difference.x * difference.x + difference.z * difference.z);
        Glacier::ZVector3 movement = Hitman()->m_vMoveSpeed;
        ZASSERT(!(movement.Length() <= 0.00012207031f));
        Glacier::ZVector3 facing = movement;
        Glacier::vnorm(facing);
        Glacier::vscalar(facing.Get(), -1.0f);
        Glacier::createmat(m_mDestination.data, facing.Get(), nullptr);
        Glacier::vsetlen(movement.Get(), distance + 25.0f);
        m_vDestination = origin + movement;
        auto* guide = m_pActiveGuide;
        guide->GetLocalPoint(m_vDestination);
        ClampPointToGuideBox(*guide, m_vDestination);
        guide->GetRootPoint(m_vDestination);
        m_fDestinationFrame = GetAnimMountFrameRange(m_pSelectedHeader);
    }

    void ZHM3MovementClimbBox::GotControl()
    {
        m_bActive = true;
        auto* hitman = Hitman();
        hitman->DragBody(nullptr);
        auto* animation = hitman->ActivateAnim(m_pSelectedHeader, 4097);
        hitman->SetActiveAnimDestination(m_mDestination.data, m_vDestination.Get(), m_fDestinationFrame);
        m_lSequenceId = animation->sequenceId;
        m_pHitman->SetMovePoolWeight(2.0f);
        if (hitman->IsDualWeaponInBothHands())
            hitman->m_DontAnimateAttachers = 1;
    }

    void ZHM3MovementClimbBox::RemoveControl()
    {
        m_bActive = false;
        m_pHitman->SetMovePoolWeight(1.0f);
    }

    void ZHM3MovementClimbBox::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        if (animation->sequenceId == m_lSequenceId)
            m_bActive = false;
    }

    void ZHM3MovementClimbBox::GetAnims()
    {
        m_pTableOn = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/TableOn"));
    }

}
