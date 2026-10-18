#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>
#include <cmath>

namespace Hitman
{
    // PC 0x65AFB0. Vector storage is not explicitly written by the PC constructor.
    ZHM3SegmentedLineColi::ZHM3SegmentedLineColi()
        : m_fColiUpdateTime(0)
        , m_fDynamicTestDistance(4000.0f)
        , m_bWorkColiStatic(false)
        , m_bWorkColiDynamic(true)
        , m_bAlternateDynamicStatic(true)
        , m_lTryingToHitCount(0)
        , m_fColiLength(1.0e38f)
        , m_pColiGeom(nullptr)
        , m_pWorkColiGeom(nullptr)
    {
    }

    // PC 0x65AFE0: one quarter of the dynamic-test distance per static segment.
    void ZHM3SegmentedLineColi::Update()
    {
        m_fDynamicTestDistance = m_fDynamicTestDistance >= 4000.0f ? 4000.0f : m_fDynamicTestDistance;
        Glacier::COLI coli;
        Glacier::ZVector3 segment;
        Glacier::vsub(segment, m_vEnd, m_vStart);
        Glacier::vsetlen(segment, m_fDynamicTestDistance * 0.25f);
        coli.ln = segment;
        Glacier::vscalar(segment, static_cast<float>(m_lTryingToHitCount));
        Glacier::vadd(coli.lp, m_vStart, segment);

        if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                &coli, Glacier::GT_StdObjs, 2, -1, m_bWorkColiStatic, m_bWorkColiDynamic))
        {
            m_vColiPos = coli.cp;
            m_pWorkColiGeom = Glacier::ZGEOM::RefToPtr(coli.ColiRef);
            Glacier::ZVector3 edge1, edge2;
            Glacier::vsub(edge1, coli.vP2, coli.vP1);
            Glacier::vsub(edge2, coli.vP3, coli.vP1);
            Glacier::vcross(m_vColiNormal, edge2, edge1);
            Glacier::vnorm(m_vColiNormal);
            m_pWorkColiGeom->GetRootVect(m_vColiNormal);
            m_lTryingToHitCount = 0;
            if (m_bAlternateDynamicStatic)
            {
                m_bWorkColiStatic = false;
                m_bWorkColiDynamic = true;
            }
            m_fColiLength = Glacier::vdist(m_vColiPos, m_vStart);
        }
        else
        {
            if (m_bWorkColiStatic || !m_bAlternateDynamicStatic)
            {
                if (m_lTryingToHitCount == 3)
                {
                    m_lTryingToHitCount = 0;
                    m_pWorkColiGeom = nullptr;
                }
                else
                    ++m_lTryingToHitCount;
            }
            Glacier::vsub(segment, m_vEnd, m_vStart);
            Glacier::vsetlen(segment, m_fColiLength);
            Glacier::vadd(m_vColiPos, m_vStart, segment);
            if (m_bAlternateDynamicStatic)
            {
                m_bWorkColiStatic = !m_bWorkColiStatic;
                m_bWorkColiDynamic = !m_bWorkColiDynamic;
            }
        }

        if (m_pWorkColiGeom)
            m_pColiGeom = m_pWorkColiGeom;
        else if (m_lTryingToHitCount == 3)
        {
            m_vColiPos = m_vEnd;
            m_fColiLength = Glacier::vdist(m_vEnd, m_vStart);
            m_pColiGeom = nullptr;
        }
        else
        {
            Glacier::vsub(segment, m_vEnd, m_vStart);
            Glacier::vsetlen(segment, m_fColiLength);
            Glacier::vadd(m_vColiPos, m_vStart, segment);
        }
        m_fColiUpdateTime = Glacier::g_pSysInterface->FrameTime;
    }

    // PC 0x62E4C0: do not initialize the hand records, ammo counters, or preserved flag bits.
    ZHM3WeaponsControl::ZHM3WeaponsControl()
        : m_ttLastAttackTime(0)
        , m_pAimLastTarget(nullptr)
        , m_fTargetDistance(0.0f)
    {
        m_Flags.m_bFireLock = false;
        m_Flags.m_bFireTargetCallBackWait = false;
        m_Flags.m_bFireWeapon = false;
        m_Flags.m_bFireWeapon2 = false;
        m_Flags.m_bLastFireWeapon = false;
        m_Flags.m_bFireWeaponRelease = false;
        m_Flags.m_bFireWeaponTap = false;
        m_Flags.m_bReloadWeapon = false;
        m_Flags.m_bReloadCausedByEmptyWeapon = false;
        m_Flags.m_bHumanShieldAimModeActive = false;
        m_Flags.m_bEnableWeaponUse = true;
        m_DualFlags.m_bDualActionEnabled = false;
        m_DualFlags.m_bDualActionAutoEnabled = false;
        m_msgGetInventoryListPtr = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_GETINVENTORYLISTPTR", 0, __FILE__, __LINE__);
        m_pSegAimColi = ZUniMemory::New<ZHM3SegmentedLineColi>();
        ZASSERT(m_pSegAimColi);
        m_pSegAimColi->m_bAlternateDynamicStatic = false;
        m_pSegAimColi->m_bWorkColiDynamic = true;
        m_pSegAimColi->m_bWorkColiStatic = true;
    }

    // PC 0x62E5A0, called by ZHitman3's destructor (0x600D60).
    ZHM3WeaponsControl::~ZHM3WeaponsControl()
    {
        ZUniMemory::Delete(m_pSegAimColi);
    }

    void ZHM3WeaponsControl::Init()
    {
        m_pHitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
    }

    void ZHM3WeaponsControl::ControlRecoil()
    {
        if (auto* right = Glacier::geom_cast<ZHM3ItemWeapon>(m_pHitman->GetRHandItem()))
            right->UpdateRecoil();
        if (auto* left = Glacier::geom_cast<ZHM3ItemWeapon>(m_pHitman->GetLHandItem()))
            left->UpdateRecoil();
    }

    // PC 0x62F4B0: suppress self/shield collision while testing the camera ray.
    void ZHM3WeaponsControl::UpdateAimColi()
    {
        if (m_pSegAimColi->m_fColiUpdateTime.secs == Glacier::g_pSysInterface->FrameTime.secs)
            return;
        auto* camera = m_pHitman->m_pCameraControl;
        ZASSERT(camera->m_pBaseGeom);
        auto* cameraGeom = camera->m_pBaseGeom;
        auto* base = m_pHitman->BaseGeom();
        const uint32_t selfControl = base->m_lControl & 2;
        base->SetControl(0, selfControl);
        auto* shield = m_pHitman->m_pHumanShieldTarget;
        uint32_t shieldControl = 0;
        if (shield)
        {
            shieldControl = shield->BaseGeom()->m_lControl & 2;
            shield->BaseGeom()->SetControl(0, shieldControl);
        }
        Glacier::ZVector3 from(0.0f), to(0.0f, 0.0f, 10000.0f);
        cameraGeom->GetRootPoint(from);
        cameraGeom->GetRootPoint(to);
        if (!m_pHitman->IsInScopeMode())
        {
            Glacier::ZVector3 focalPoint, delta;
            camera->GetCameraFocalPoint(focalPoint);
            Glacier::vsub(delta, focalPoint, from);
            const float distanceSquared = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            Glacier::vsub(delta, to, from);
            Glacier::vnorm(delta);
            Glacier::vsetlen(delta, std::sqrt(distanceSquared));
            Glacier::vadd(from, delta);
        }
        m_pSegAimColi->m_vStart = from;
        m_pSegAimColi->m_vEnd = to;
        m_pSegAimColi->Update();
        base->SetControl(selfControl, 0);
        if (shield)
            shield->BaseGeom()->SetControl(shieldControl, 0);
    }

    void ZHM3WeaponsControl::UpdateAimingAtTarget()
    {
        auto* target = m_pSegAimColi->m_pColiGeom;
        if (!target)
            m_pAimLastTarget = nullptr;
        else if (m_pHitman->m_AimTarget.IsEnabled() && m_pAimLastTarget != target)
        {
            if (auto* base = target->BaseGeom())
            {
                // PC performs this type query but both branches store the same target.
                (void)base->IsDerivedFrom<Glacier::ZIKLNKOBJ>();
                m_pAimLastTarget = target;
            }
        }
    }

    void ZHM3WeaponsControl::GetPushCheckPoints(Glacier::ZGEOM* actor, Glacier::ZVector3& from,
        Glacier::ZVector3& to, int32_t& direction)
    {
        Glacier::ZMat3x3 mat;
        Glacier::mreset(mat);
        actor->GetMatPos(mat, from);
        to = from;
        const float angle = actor->GetAngleToObject(m_pHitman);
        const double absoluteAngle = std::fabs(angle);
        if (!(absoluteAngle >= 45.0))
        {
            to.z += 190.0f;
            direction = 2;
        }
        else if (absoluteAngle > 135.0)
        {
            to.z -= 190.0f;
            direction = 3;
        }
        else if (angle > 135.0f || angle < 45.0f)
        {
            to.x -= 160.0f;
            direction = 0;
        }
        else
        {
            to.x += 160.0f;
            direction = 1;
        }
        actor->GetRootMatPos(mat, to);
        actor->GetRootPoint(from);
        to.y += 110.0f;
        from.y += 110.0f;
    }

    bool ZHM3WeaponsControl::FallCheck(ZHM3Actor* actor, int32_t& direction)
    {
        Glacier::ZVector3 from, to;
        GetPushCheckPoints(actor, from, to, direction);
        Glacier::COLI coli;
        coli.lp = from;
        Glacier::vsub(coli.ln, to, from);
        auto* base = actor->BaseGeom();
        const uint32_t control = base->m_lControl & 0x22;
        base->SetControl(0, control);
        const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &coli, Glacier::GT_StdObjs, 34, 0x200002, true, false);
        base->SetControl(control, 0);
        if (hit)
            return false;
        coli.lp = to;
        coli.t = 1.0f;
        coli.ln = Glacier::ZVector3(0.0f, -200.0f, 0.0f);
        return !Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &coli, Glacier::GT_StdObjs, 34, 0x200002, true, false);
    }
}
