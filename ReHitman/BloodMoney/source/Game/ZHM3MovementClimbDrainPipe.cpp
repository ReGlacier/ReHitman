#include <BloodMoney/Game/ZHM3MovementClimbDrainPipe.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <utility>

namespace Hitman
{
    namespace
    {
        template<auto Member>
        using PropertyValue = std::remove_reference_t<decltype(std::declval<ZHM3MovementClimbDrainPipe>().*Member)>;

        template<auto Member>
        void ExchangeProperty(Glacier::RTP::ZDataProperty<PropertyValue<Member>>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            stream.Exchange(property->m_Node.m_Name, static_cast<ZHM3MovementClimbDrainPipe&>(object).*Member);
        }

        template<auto Member>
        auto MakeProperty(Glacier::RTP::cNode* next)
        {
            using Property = Glacier::RTP::ZDataProperty<PropertyValue<Member>>;
            static Glacier::RTP::tVirtualTable<Property> table{&ExchangeProperty<Member>, &ExchangeProperty<Member>};
            return Property{{next, nullptr, 2}, &table, nullptr};
        }

        auto GotControlReset = MakeProperty<&ZHM3MovementClimbDrainPipe::m_lGotControlReset>(nullptr);
        auto DismountToLedge = MakeProperty<&ZHM3MovementClimbDrainPipe::m_bDismountToLedge>(GotControlReset);
    }

    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementClimbDrainPipe, Glacier::RTP::ZPropertyInfo, Info,
        (Glacier::RTP::ZPropertyInfo{DismountToLedge, &ZHM3MovementClimbVerticalLine::Info, nullptr}));

    ZHM3MovementClimbDrainPipe::ZHM3MovementClimbDrainPipe(ZHitman3* pHitman, uint32_t lType)
        : ZHM3MovementClimbVerticalLine(pHitman, lType)
    {
        m_PipeUp.m_hAnim.iIndex = -1;
        m_PipeUp.m_pHeader = nullptr;
        m_PipeUp.SetAnimProperties();
    }

    ZHM3MovementClimbDrainPipe::~ZHM3MovementClimbDrainPipe() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3MovementClimbDrainPipe::GetProperties() const { return Info; }

    void ZHM3MovementClimbDrainPipe::ClassInit2()
    {
        m_eType = ZHM3HitmanMovementGuide::eDrainPipe;
    }

    bool ZHM3MovementClimbDrainPipe::WantControl(const float* pMat, const float* pPos, const float* pSpeed)
    {
        if (m_pActiveGuide && m_pActiveGuide->m_eGuideType == ZHM3HitmanMovementGuide::eDrainPipe)
            return true;
        return ZHM3MovementClimbVerticalLine::WantControl(pMat, pPos, pSpeed);
    }

    void ZHM3MovementClimbDrainPipe::GotControl()
    {
        ZHM3MovementClimbVerticalLine::GotControl();
        Hitman()->PrepareHandsForGuideMovement();
        m_lGotControlReset = 0;
        if (m_eStatus == eMountAbove)
        {
            m_fAnimPrc = 0.0f;
            InitAnimGroundMovement(nullptr, 0.0f);
        }
    }

    void ZHM3MovementClimbDrainPipe::RemoveControl()
    {
        ZHM3MovementClimbVerticalLine::RemoveControl();
        m_bDismountToLedge = false;
    }

    void ZHM3MovementClimbDrainPipe::GetAnims()
    {
        m_PipeUp.m_hAnim = FindAnimHandle("/Climb/PipeUp");
        m_PipeUp.m_pHeader = m_PipeUp.m_hAnim.IsValid()
            ? m_pPlayer->GetAnimHeaderFromVariation(m_PipeUp.m_hAnim,
                m_pPlayer->m_iAnimVariationFlags & 0xFF,
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) : nullptr;
        m_PipeUp.SetAnimProperties();
        m_pPipeToLedgeRight = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PipeToLedge_Right"));
        m_pPipeToLedgeLeft = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PipeToLedge_Left"));
        m_pPipeToRoof = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PipeToRoof"));
        m_pPipeToLedge = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PipeToLedge"));
        m_pPipeLean = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PipeLean"));
        m_pPipeToFall = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PipeToFall"));
        m_pPipeMount = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/PipeMount"));
        m_pRoofToPipe = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/RoofToPipe"));
    }

    float ZHM3MovementClimbDrainPipe::GetActiveAnim(Glacier::Animation::Header** ppHeader,
        const float*, const float* pPos, const float*, const float* pWantedSpeed, int&)
    {
        *ppHeader = m_PipeUp.m_pHeader;
        switch (m_eStatus)
        {
        case eMountBelow:
        case eDismountBelow:
            return 0.0f;
        case eMountAbove:
            m_fAnimPrc += FrameDelta() * 25.0f / static_cast<float>(m_pRoofToPipe->m_Frames - 1);
            if (m_fAnimPrc >= 1.0f)
            {
                m_fAnimPrc = 1.0f;
                m_eStatus = eAttached;
            }
            *ppHeader = m_pRoofToPipe;
            return m_fAnimPrc;
        case eDismountAbove:
            *ppHeader = GetAnimDismount();
            return m_fAnimPrc;
        case eLean:
            *ppHeader = GetAnimLean();
            return m_fAnimPrc;
        case eFall:
            *ppHeader = GetAnimFall();
            return m_fAnimPrc;
        default:
        {
            // PC slot 22 uses argument five as the destination position, despite the base parameter name.
            const Glacier::ZVector3 displacement = Glacier::ZVector3{pWantedSpeed} - Glacier::ZVector3{pPos};
            float phase = m_fAnimPrc;
            if (displacement.y != 0.0f)
            {
                float distance = displacement.Length();
                if (displacement.y < 0.0f)
                    distance = -distance;
                phase += distance / m_PipeUp.m_vMovement.Length();
            }
            m_fAnimPrc = std::fmod(phase, 1.0f);
            if (m_fAnimPrc < 0.0f)
                m_fAnimPrc = 1.0f - m_fAnimPrc;
            return m_fAnimPrc;
        }
        }
    }

    void ZHM3MovementClimbDrainPipe::Move(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        if (!m_pActiveGuide)
        {
            std::memcpy(pNewMat, pMat, sizeof(float) * 9);
            std::memcpy(pNewPos, pPos, sizeof(float) * 3);
            Glacier::vsub(pNewSpeed, pNewPos, pPos);
            return;
        }

        const uint32_t status = m_pPlayer->m_CurrentStatus;
        const bool moveRight = (status & 0x08) != 0;
        const bool moveLeft = !moveRight && (status & 0x10) != 0;
        if (moveRight || moveLeft)
        {
            Glacier::ZVector3 direction{moveRight ? 70.0f : -70.0f, 0.0f, 0.0f};
            auto* guide = ZHM3MovementGuideTools::CheckMoveToNewGuide(direction, 60.0f);
            if (guide && guide->m_eGuideType == ZHM3HitmanMovementGuide::eLedge)
            {
                Glacier::ZVector3 target{moveRight ? 70.0f : -70.0f, 0.0f, 0.0f};
                Hitman()->GetRootPoint(target);
                guide->GetNearestMountPos(target, true);
                Glacier::ZVector3 normal{guide->m_mGuide.data};
                Glacier::vneg(normal);
                Glacier::ZMat3x3 matrix;
                Glacier::createmat(matrix, normal, nullptr);
                AttachToGuidePlayAnimMatPos(guide, moveRight ? m_pPipeToLedgeRight : m_pPipeToLedgeLeft,
                    pNewMat, pNewPos, pMat, pPos, matrix, target);
                return;
            }
            // PC's left branch returns without ordinary climbing when the found guide is not a ledge.
            if (moveLeft && guide)
                return;
        }
        else
        {
            m_pActiveAnim = m_eStatus == eDismountAbove ? nullptr : &m_PipeUp;
        }

        if (m_eStatus == eMountAbove)
        {
            std::memcpy(pNewMat, pMat, sizeof(float) * 9);
            std::memcpy(pNewPos, pPos, sizeof(float) * 3);
            m_eStatus = eAttached;
        }
        else
        {
            ZHM3MovementClimbVerticalLine::Move(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
            if (m_eStatus == eClimbUp || m_eStatus == eClimbDown)
                m_eStatus = eAttached;
        }
    }

    void ZHM3MovementClimbDrainPipe::OnMountAbove()
    {
        Glacier::ZVector3 direction{0.0f, 0.0f, 1.0f};
        m_pActiveGuide->GuideToWorldVect(direction);
        Glacier::ZMat3x3 matrix;
        Glacier::createmat(matrix, direction, nullptr);
        m_vMountDismountPos = m_pActiveGuide->m_vDismountPoint;
        m_vMountDismountPos.y += 25.0f;
        Glacier::vscalar(direction, -15.0f);
        m_vMountDismountPos += direction;
        direction = Glacier::ZVector3{0.0f, 0.0f, -1.0f};
        m_pActiveGuide->GuideToWorldVect(direction);
        Glacier::createmat(matrix, direction, nullptr);
        Hitman()->ActivateAnim(m_pRoofToPipe, 4097);
        Hitman()->SetActiveAnimDestination(matrix, m_vMountDismountPos, 5.0f);
    }

    void ZHM3MovementClimbDrainPipe::MoveMount(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        const float step = FrameDelta() * 25.0f;
        if (m_eStatus == eMountBelow)
        {
            Glacier::ZVector3 position{};
            Hitman()->GetRootPoint(position);
            Glacier::vsub(pNewSpeed, m_vMountDismountPos, position);
            float distance = Glacier::vnorm(pNewSpeed);
            if (distance <= 1.0f)
                distance = 1.0f;
            Glacier::vsetlen(pNewSpeed, distance);
            Glacier::vscalar(pNewSpeed, step);
            Glacier::vadd(pNewPos, pPos, pNewSpeed);
            m_fMountPrc += Glacier::ZVector3{pNewSpeed}.Length() / m_vMountDismountVect.Length();
            if (m_fMountPrc >= 1.0f)
            {
                m_eStatus = eAttached;
                m_fClimbPrc = 0.0f;
            }
        }
        else
        {
            GetAnimGroundMovementAtPrc(m_pRoofToPipe, pMat, pPos, pNewMat, pNewPos, pNewSpeed, true);
            Glacier::ZVector3 position{pNewPos};
            m_pActiveGuide->WorldToGuidePos(position);
            const float delta = FrameDelta() >= 1.0f ? 1.0f : FrameDelta();
            position.x += delta * (m_pActiveGuide->m_vGuideSize.x * 0.5f - position.x);
            if (m_fAnimPrc >= 0.5f)
                position.z += delta * (20.0f - position.z);
            m_pActiveGuide->GuideToWorldPos(position);
            std::memcpy(pNewPos, position.Get(), sizeof(float) * 3);
        }
    }

    void ZHM3MovementClimbDrainPipe::MoveDismount(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        ZHM3MovementClimbVerticalLine::MoveDismount(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
    }

    bool ZHM3MovementClimbDrainPipe::CanMountFromTop(ZHM3HitmanMovementGuide* pGuide)
    {
        if (!ZHM3MovementClimbVerticalLine::CanMountFromTop(pGuide))
            return false;
        Glacier::ZVector3 position{};
        Hitman()->GetRootPoint(position);
        m_pActiveGuide->WorldToGuidePos(position);
        return position.z >= -35.0f;
    }

    bool ZHM3MovementClimbDrainPipe::CanDismountDown()
    {
        return (m_pActiveGuide->m_lGuideFlags & 0x08) != 0;
    }

    bool ZHM3MovementClimbDrainPipe::CanDismountUp()
    {
        m_bDismountToLedge = false;
        if ((m_pActiveGuide->m_lGuideFlags & 0x04) != 0)
            return true;
        Glacier::ZVector3 position{0.0f, 215.0f, 0.0f};
        Hitman()->GetRootPoint(position);
        Glacier::ZVector3 nearest;
        auto* guide = m_pHitman->m_pMovementGuideList->GetNearestGuide(position,
            ZHM3HitmanMovementGuide::eLedge, 50.0f, 45.0f, nearest, m_pActiveGuide);
        if (!guide)
            return false;
        guide->WorldToGuidePos(position);
        // PC 0x62624C/0x626270 reject Y <= either limit; the max-Y comparison is intentionally asymmetric.
        if (position.x <= guide->m_vUsableMin.x || position.y <= guide->m_vUsableMin.y
            || position.x >= guide->m_vUsableMax.x || position.y <= guide->m_vUsableMax.y)
            return false;
        m_bDismountToLedge = true;
        return true;
    }

    float ZHM3MovementClimbDrainPipe::GetTriggerDist() { return 80.0f; }
    float ZHM3MovementClimbDrainPipe::GetTopGuideHitmanHeightDelta() { return 112.0f; }
    Glacier::Animation::Header* ZHM3MovementClimbDrainPipe::GetAnimDismount()
    {
        return m_bDismountToLedge ? m_pPipeToLedge : m_pPipeToRoof;
    }
    Glacier::Animation::Header* ZHM3MovementClimbDrainPipe::GetAnimMount() { return m_pPipeMount; }
    Glacier::Animation::Header* ZHM3MovementClimbDrainPipe::GetAnimLean() { return m_pPipeLean; }
    Glacier::Animation::Header* ZHM3MovementClimbDrainPipe::GetAnimFall() { return m_pPipeToFall; }
}
