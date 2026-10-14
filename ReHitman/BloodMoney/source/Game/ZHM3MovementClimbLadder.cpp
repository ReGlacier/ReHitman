#include <BloodMoney/Game/ZHM3MovementClimbLadder.h>

#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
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
        using PropertyValue = std::remove_reference_t<decltype(std::declval<ZHM3MovementClimbLadder>().*Member)>;

        template<auto Member>
        void ExchangeProperty(Glacier::RTP::ZDataProperty<PropertyValue<Member>>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            stream.Exchange(property->m_Node.m_Name, static_cast<ZHM3MovementClimbLadder&>(object).*Member);
        }

        template<auto Member>
        auto MakeProperty(Glacier::RTP::cNode* next)
        {
            using Property = Glacier::RTP::ZDataProperty<PropertyValue<Member>>;
            static Glacier::RTP::tVirtualTable<Property> table{&ExchangeProperty<Member>, &ExchangeProperty<Member>};
            return Property{{next, nullptr, 2}, &table, nullptr};
        }

        auto TogglePressed = MakeProperty<&ZHM3MovementClimbLadder::m_bTogglePressed>(nullptr);
        auto ProbeGround = MakeProperty<&ZHM3MovementClimbLadder::m_bProbeGround>(TogglePressed);
        auto ClimbHalfCycle = MakeProperty<&ZHM3MovementClimbLadder::m_lClimbHalfCycle>(ProbeGround);
        auto AmbientPrc = MakeProperty<&ZHM3MovementClimbLadder::m_fAmbientPrc>(ClimbHalfCycle);
    }

    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementClimbLadder, Glacier::RTP::ZPropertyInfo, Info,
        (Glacier::RTP::ZPropertyInfo{AmbientPrc, &ZHM3MovementClimbVerticalLine::Info, nullptr}));

    ZHM3MovementClimbLadder::ZHM3MovementClimbLadder(ZHitman3* pHitman, uint32_t lType)
        : ZHM3MovementClimbVerticalLine(pHitman, lType)
    {
        m_LadderClimb.m_hAnim.iIndex = -1;
        m_LadderClimb.m_pHeader = nullptr;
        m_LadderClimb.SetAnimProperties();
    }

    ZHM3MovementClimbLadder::~ZHM3MovementClimbLadder() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3MovementClimbLadder::GetProperties() const { return Info; }

    void ZHM3MovementClimbLadder::ClassInit2()
    {
        ZHM3MovementClimbVerticalLine::ClassInit2();
        m_eType = ZHM3HitmanMovementGuide::eLadder;
    }

    bool ZHM3MovementClimbLadder::WantControl(const float* pMat, const float* pPos, const float* pSpeed)
    {
        if (m_pActiveGuide && m_pActiveGuide->m_eGuideType == ZHM3HitmanMovementGuide::eLadder)
            return true;
        return ZHM3MovementClimbVerticalLine::WantControl(pMat, pPos, pSpeed);
    }

    void ZHM3MovementClimbLadder::GotControl()
    {
        ZHM3MovementClimbVerticalLine::GotControl();
        Hitman()->PrepareHandsForGuideMovement();
        m_lClimbHalfCycle = 0;
        m_bProbeGround = true;
        m_bTogglePressed = false;
        m_fAmbientPrc = 0.0f;
    }

    bool ZHM3MovementClimbLadder::TerminateControl(bool bAbort)
    {
        m_eStatus = eInactive;
        if (Hitman()->IsDualWeaponInBothHands())
            Hitman()->m_DontAnimateAttachers = 0;
        return ZHM3MovementClimbVerticalLine::TerminateControl(bAbort);
    }

    void ZHM3MovementClimbLadder::GetAnims()
    {
        m_LadderClimb.m_hAnim = FindAnimHandle("/Climb/LadderClimb");
        m_LadderClimb.m_pHeader = m_LadderClimb.m_hAnim.IsValid()
            ? m_pPlayer->GetAnimHeaderFromVariation(m_LadderClimb.m_hAnim,
                m_pPlayer->m_iAnimVariationFlags & 0xFF,
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) : nullptr;
        m_LadderClimb.SetAnimProperties();
        m_pLadderLeave = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/LadderLeave"));
        m_pLadderMount = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/LadderMount"));
        m_pLookLeftRight = GetAnimHeaderFromVariation(FindAnimHandle("/Movement/Ambient/UB_Look_Left_Right"));
        m_pLadderLean = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/LadderLean"));
        m_pLadderToFall = GetAnimHeaderFromVariation(FindAnimHandle("/Climb/LadderToFall"));
    }

    float ZHM3MovementClimbLadder::GetActiveAnim(Glacier::Animation::Header** ppHeader,
        const float*, const float* pPos, const float*, const float* pWantedSpeed, int&)
    {
        bool restoreAttached = false;
        const bool pressed = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->IsLadderTogglePressed();
        if (m_bTogglePressed)
        {
            if (!pressed)
            {
                if (m_eStatus == eAttached)
                {
                    restoreAttached = true;
                    m_eStatus = eClimbUp;
                }
                m_bTogglePressed = false;
            }
        }
        else if (pressed)
        {
            m_bTogglePressed = true;
        }

        switch (m_eStatus)
        {
        case eMountBelow:
            *ppHeader = m_pLadderMount;
            m_fAnimPrc = m_fMountPrc;
            break;
        case eMountAbove:
            *ppHeader = m_pLadderLeave;
            m_fAnimPrc = 1.0f - m_fMountPrc;
            break;
        case eDismountBelow:
            *ppHeader = m_pLadderMount;
            m_fAnimPrc = 1.0f - m_fMountPrc;
            break;
        case eDismountAbove:
            *ppHeader = m_pLadderLeave;
            break;
        case eAttached:
            *ppHeader = m_pLookLeftRight;
            m_fAmbientPrc = std::fmod(FrameDelta() * 25.0f
                / static_cast<float>(m_pLookLeftRight->m_Frames - 1) + m_fAmbientPrc, 1.0f);
            if (m_fAmbientPrc < 0.0f)
                m_fAmbientPrc = 0.0f;
            else if (m_fAmbientPrc > 1.0f)
                m_fAmbientPrc = 1.0f;
            return m_fAmbientPrc;
        case eLean:
            *ppHeader = GetAnimLean();
            break;
        case eFall:
            *ppHeader = GetAnimFall();
            break;
        default:
        {
            *ppHeader = m_LadderClimb.m_pHeader;
            const Glacier::ZVector3 displacement = Glacier::ZVector3{pWantedSpeed} - Glacier::ZVector3{pPos};
            m_fClimbPrc = std::fmod(displacement.y / m_LadderClimb.m_vMovement.Length() + m_fClimbPrc, 1.0f);
            // PC uses 1 - the negative remainder, not 1 + remainder.
            if (m_fClimbPrc < 0.0f)
                m_fClimbPrc = 1.0f - m_fClimbPrc;
            m_fAmbientPrc = 0.0f;
            m_fAnimPrc = m_fClimbPrc;
            break;
        }
        }
        if (restoreAttached)
            m_eStatus = eAttached;
        return m_fAnimPrc;
    }

    void ZHM3MovementClimbLadder::Move(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        const float first = m_fClimbPrc - 0.33000001f;
        const float second = m_fClimbPrc - 0.68000001f;
        m_pActiveAnim = &m_LadderClimb;
        if (m_eStatus == eClimbUp)
        {
            if (m_lClimbHalfCycle == 0 && first > 0.0f && second < 0.0f)
            {
                m_lClimbHalfCycle = 1;
                m_eStatus = eAttached;
            }
            if (m_lClimbHalfCycle == 1 && second > 0.0f)
            {
                m_lClimbHalfCycle = 0;
                m_eStatus = eAttached;
            }
        }
        else if (m_eStatus == eClimbDown)
        {
            if (m_lClimbHalfCycle == 0 && first < 0.0f)
            {
                m_lClimbHalfCycle = 1;
                m_eStatus = eAttached;
            }
            if (m_lClimbHalfCycle == 1 && second < 0.0f && first > 0.0f)
            {
                m_lClimbHalfCycle = 0;
                m_eStatus = eAttached;
            }
        }

        if (m_eStatus != eMountBelow && m_eStatus != eMountAbove && m_bProbeGround)
        {
            m_bProbeGround = false;
            Glacier::COLI collision;
            collision.t = 1.0f;
            collision.m_bBothSides = true;
            const Glacier::ZVector3 offsets[]{
                {0.0f, 0.0f, 10.0f}, {3.0f, 0.0f, 0.0f}};
            for (const auto& offset : offsets)
            {
                collision.lp = m_pActiveGuide->BaseGeom()->m_vPos - offset;
                collision.ln = Glacier::ZVector3{0.0f, -40.0f, 0.0f};
                collision.lp -= collision.ln;
                if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                    &collision, Glacier::GT_StdObjs, 6, -1, true, true))
                {
                    // PC 0x5049D0 stores the contact material, not the hit-geom reference.
                    m_pPlayer->m_ContactMaterialDescID = Glacier::TMaterialDescID{
                        static_cast<int>(collision.m_iColiMaterialDescId ? collision.m_iColiMaterialDescId : 1u)};
                    break;
                }
            }
        }
        ZHM3MovementClimbVerticalLine::Move(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
    }

    void ZHM3MovementClimbLadder::OnMountBelow()
    {
        Glacier::ZVector3 direction{0.0f, 0.0f, 1.0f};
        m_pActiveGuide->GuideToWorldVect(direction);
        Glacier::ZMat3x3 matrix;
        Glacier::createmat(matrix, direction, nullptr);
        Glacier::ZVector3 position{};
        Hitman()->GetRootPoint(position);
        m_pActiveGuide->WorldToGuidePos(position);
        int32_t rung = static_cast<int32_t>(static_cast<int64_t>(
            (m_pActiveGuide->m_vGuideMax.y - position.y) * 0.039999999f));
        rung -= (rung & 1) == 0 ? 2 : 1;
        if (rung <= 0)
            rung = 0;
        m_pActiveGuide->WorldToGuidePos(m_vMountDismountPos);
        m_vMountDismountPos.y = m_pActiveGuide->m_vGuideMax.y - static_cast<float>(rung) * 25.0f;
        m_pActiveGuide->GuideToWorldPos(m_vMountDismountPos);
        auto* animation = GetAnimMount();
        float frame = GetAnimMountFrameRange(animation);
        if (frame <= 0.00012207031f)
            frame = static_cast<float>(animation->m_Frames - 1);
        Hitman()->ActivateAnim(animation, 1);
        Hitman()->SetActiveAnimDestination(matrix, m_vMountDismountPos, frame);
    }

    void ZHM3MovementClimbLadder::MoveMount(const float* pMat, const float*,
        float* pNewMat, float* pNewPos, float*)
    {
        if (m_eStatus != eMountAbove)
            return;
        Glacier::ZVector3 displacement;
        Glacier::ZVector3 position;
        if (m_fMountPrc >= 0.30000001f)
        {
            displacement = Glacier::ZVector3{0.0f, 150.0f, 0.0f};
            const float length = Glacier::vnorm(displacement);
            Glacier::vscalar(displacement, (m_fMountPrc - 0.30000001f) * length * 1.4285715f);
            position = m_vMountDismountPos - displacement;
        }
        else
        {
            displacement = m_vMountDismountVect;
            const float length = Glacier::vnorm(displacement);
            Glacier::vscalar(displacement, (1.0f - m_fMountPrc * 3.3333333f) * length);
            position = m_vMountDismountPos + displacement;
        }
        AddCenterOffset(position);
        std::memcpy(pNewPos, position.Get(), sizeof(float) * 3);
        m_fMountPrc += FrameDelta() * 0.5f;
        if (m_fMountPrc >= 1.0f)
        {
            m_eStatus = eAttached;
            m_fClimbPrc = 0.99000001f;
        }
        PullHitmanMatrixTowardGuideZAxis(pNewMat, pMat);
    }

    void ZHM3MovementClimbLadder::MoveDismount(const float* pMat, const float* pPos,
        float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        ZHM3MovementClimbVerticalLine::MoveDismount(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
    }

    float ZHM3MovementClimbLadder::GetTriggerDist() { return 80.0f; }
    float ZHM3MovementClimbLadder::GetMountAddHeight() { return 30.0f; }
    Glacier::Animation::Header* ZHM3MovementClimbLadder::GetAnimDismount() { return m_pLadderLeave; }
    Glacier::Animation::Header* ZHM3MovementClimbLadder::GetAnimMount() { return m_pLadderMount; }
    Glacier::Animation::Header* ZHM3MovementClimbLadder::GetAnimLean() { return m_pLadderLean; }
    Glacier::Animation::Header* ZHM3MovementClimbLadder::GetAnimFall() { return m_pLadderToFall; }
}
