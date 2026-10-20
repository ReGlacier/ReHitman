#include <Glacier/ZProjectile.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    STATIC_CLASS_VAR_IMPL(ZProjectile, float, m_fWarningStartRadius, 0x007FD3FC, 0.0f);
    STATIC_CLASS_VAR_IMPL(ZProjectile, float, m_fWarningAngle, 0x007FD400, 0.0f);

    namespace ProjectileProperties
    {
        // PC 0x816F18: saved-game status flags.
        static RTP::ZDataProperty<uint32_t> StatusFlag{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZProjectileBase, m_lStatusFlag)};

        // PC 0x816BF0: virtual bool can-penetrate flag (getter asserts, setter updates bit 0).
        static RTP::ZVirtualProperty<bool> CanPenetrate{
            .m_Node = {.m_Next = StatusFlag, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZProjectile::GetCanPenetrate,
            .m_Set = &ZProjectile::SetCanPenetrate};

        static RTP::ZDataProperty<int32_t> HitCount{
            .m_Node = {.m_Next = CanPenetrate, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZProjectile, m_nHitCount)};

        static RTP::ZDataProperty<float[3]> Origin{
            .m_Node = {.m_Next = HitCount, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZProjectile, m_vOrigin))};

        static RTP::ZDataProperty<float> RemFrameTime{
            .m_Node = {.m_Next = Origin, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZProjectile, m_fRemFrameTime)};

        static RTP::ZDataProperty<ZGEOMREF> LastRefHit{
            .m_Node = {.m_Next = RemFrameTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZProjectile, m_rLastRefHit))};

        static RTP::ZDataProperty<float> MaxTravelDistance{
            .m_Node = {.m_Next = LastRefHit, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZProjectile, m_fMaxTravelDistance)};

        static RTP::ZDataProperty<float> TravelDistance{
            .m_Node = {.m_Next = MaxTravelDistance, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZProjectile, m_fTravelDistance)};

        static RTP::ZDataProperty<float> MetersPerSecond{
            .m_Node = {.m_Next = TravelDistance, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZProjectile, m_fMetersPerSecond)};

        static RTP::ZDataProperty<ZGEOMREF> FlyBySound{
            .m_Node = {.m_Next = MetersPerSecond, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZProjectile, m_rFlyBySound))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZProjectile, ZGEOM, Projectile, 48, 0, 0x0080770C,
        ProjectileProperties::FlyBySound, ZProjectileBase, nullptr);

    // PC 0x540760.
    ZProjectile::ZProjectile()
        : ZProjectileBase()
        , m_rFlyBySound(0)
        , m_fMetersPerSecond(0.0f)
        , m_fTravelDistance(0.0f)
        , m_fMaxTravelDistance(0.0f)
        , m_rLastRefHit(0)
        , m_fRemFrameTime(0.0f)
        , m_vOrigin{}
        , m_nHitCount(0)
        , m_msgUnderFire(0)
    {
        m_msgUnderFire = g_pEngineData->RegisterZMsg("UnderFire", 0, __FILE__, __LINE__);
    }

    // vtbl slot 12  PC 0x5407F0
    const RTP::ZPropertyInfo& ZProjectile::GetProperties() const
    {
        return Info;
    }

    // PC 0x4636F0: the getter deliberately asserts; the property is write-only.
    void ZProjectile::GetCanPenetrate(bool&)
    {
        ZASSERT(false);
    }

    // PC 0x53EE60: setter updates status bit 0.
    void ZProjectile::SetCanPenetrate(const bool& value)
    {
        if (value)
            m_lStatusFlag |= 1u;
        else
            m_lStatusFlag &= ~1u;
    }

    // vtbl slot 37  PC 0x540800
    void ZProjectile::SetProjectileInfo(const CProjectileActivate* pInfo)
    {
        ZASSERT(pInfo);

        ZProjectileBase::SetProjectileInfo(pInfo);

        m_fMetersPerSecond = pInfo->m_fSpeed * 0.01f;
        m_fMaxTravelDistance = pInfo->m_fRange;
        m_vOrigin = ZVector3{};
        m_nHitCount = 0;

        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->GetRootPoint(m_vOrigin);
    }

    // vtbl slot 27  PC 0x540C10
    void ZProjectile::FrameUpdate()
    {
        if ((m_lStatusFlag & 8u) != 0)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->MakeInactive();
            return;
        }

        const int32_t lFrameTime = g_pSysInterface->FrameTime.secs;
        const int32_t lElapsedTicks = static_cast<int32_t>(
            static_cast<uint64_t>(m_fRemFrameTime * TIMETYPE::kTicksPerSecond));
        m_fRemFrameTime = static_cast<float>(lFrameTime) * TIMETYPE::kInvTPS;

        float fDistance = static_cast<float>(lFrameTime - lElapsedTicks) * TIMETYPE::kInvTPS
            * (m_fMetersPerSecond * 100.0f);

        ZGEOM* pLastHit = ZGEOM::RefToPtr(m_rLastRefHit);
        ZBaseGeom* pLastHitBase = pLastHit ? pLastHit->BaseGeom() : nullptr;
        const uint32_t lLastHitControl = pLastHitBase ? (pLastHitBase->m_lControl & 6u) : 0;
        if (pLastHitBase)
            pLastHitBase->SetControl(0, 6);

        while (fDistance > 0.0f)
        {
            ZASSERT(m_pBaseGeom);
            ZASSERT(m_pColi);

            ZVector3 vStart;
            m_pBaseGeom->GetRootPoint(vStart);
            ZVector3 vEnd = vStart + m_pBaseGeom->BaseGeom()->m_vCen * -fDistance;

            m_pColi->lp = vStart;
            m_pColi->ln = vEnd - vStart;
            m_pColi->t = 1.0f;
            m_pColi->m_bBothSides = true;

            const bool bHit = m_pBaseGeom->ChkLineColi(m_pColi, true);
            float fStep = fDistance;

            if (bHit)
            {
                const ZREF rHit = m_pColi->ColiRef;
                ZGEOM* pHit = ZGEOM::RefToPtr(rHit);

                if (rHit == m_rLastRefHit)
                {
                    m_rLastRefHit = rHit;
                }
                else if (pHit)
                {
                    if ((pHit->BaseGeom()->m_lControl & 4u) != 0 && (m_lStatusFlag & 1u) != 0)
                    {
                        m_rLastRefHit = rHit;
                    }
                    else
                    {
                        struct SProjectileHit
                        {
                            ZREF m_rWeaponTemplate;
                            ZProjectile* m_pProjectile;
                            int32_t m_lHitCount;
                            ZREF m_rWeapon;
                        } hit {};

                        hit.m_rWeaponTemplate = m_pWeaponTemplate ? m_pWeaponTemplate->GetRef() : 0;
                        hit.m_pProjectile = this;
                        hit.m_lHitCount = ++m_nHitCount;
                        hit.m_rWeapon = m_rWeapon;

                        ZGEOM* pDoorGeom = GetDoorGeom(pHit);
                        if (pDoorGeom)
                            m_pBaseGeom->SendCommand(pDoorGeom, m_msgProjectileHit, &hit);
                        else
                            m_pBaseGeom->SendCommand(pHit, m_msgProjectileHit, &hit);

                        if (hit.m_lHitCount)
                            m_rLastRefHit = rHit;
                        else
                            m_lStatusFlag |= 8u;
                    }
                }

                fStep = fDistance * m_pColi->t;
            }

            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SetPos(vStart + m_pBaseGeom->BaseGeom()->m_vCen * -fStep);

            fDistance -= fStep;
            m_fTravelDistance += fStep;
        }

        if (pLastHitBase)
            pLastHitBase->SetControl(lLastHitControl, 0);

        if (m_fTravelDistance > m_fMaxTravelDistance || (m_lStatusFlag & 8u) != 0)
        {
            ZASSERT(m_pBaseGeom);
            if (m_fTravelDistance >= m_pBaseGeom->BaseGeom()->m_vSize.x)
                m_lStatusFlag |= 8u;
            else
                m_pBaseGeom->MakeInactive();

            SendUnderFireWarning(m_fWarningStartRadius, m_fWarningAngle);
        }
    }

    // PC 0x53EDC0
    ZGEOM* ZProjectile::GetDoorGeom(ZGEOM* pRoot)
    {
        if (!pRoot)
            return nullptr;

        if (pRoot->FindEvent("SingleDoor") || pRoot->FindEvent("MultiDoor"))
            return pRoot;

        ZGROUP* pGroup = pRoot->BaseGeom()->ParentGroup();
        while (pGroup && pGroup != g_pEngineData->m_pRoot)
        {
            if (pGroup->FindEvent("SingleDoor") || pGroup->FindEvent("MultiDoor"))
                return pGroup;

            pGroup = pGroup->BaseGeom()->ParentGroup();
        }

        return nullptr;
    }

    // PC 0x53F580
    void ZProjectile::SendUnderFireWarning(float fStartRadius, float fAngle)
    {
        const float fMaxDistance = m_fMaxTravelDistance + 500.0f;
        const float fAngleRadians = fAngle * 0.017453292f;

        ZASSERT(m_pBaseGeom);
        ZVector3 vDirection = m_pBaseGeom->BaseGeom()->m_vSize;
        vnorm(vDirection.Get());
        vneg(vDirection.Get());

        ZMat3x3 matrix;
        createmat(matrix.data, vDirection.Get(), nullptr);

        if (!ZGEOM::RefToPtr(m_rWeapon))
            return;

        for (ZActor* pActor : g_pGameData->m_ActorsPool)
        {
            if (!pActor || pActor->GetTypeID())
                continue;

            ZMat3x3 actorMatrix;
            ZVector3 actorPosition;
            pActor->GetRootTM(actorMatrix, actorPosition);
            actorPosition.y += 100.0f;

            ZVector3 vRelative = actorPosition - m_vOrigin;
            ZVector3 vLocal = vRelative;
            vmtmul(vLocal.Get(), matrix.data);

            if (vLocal.z < 0.0f || vLocal.z > fMaxDistance)
                continue;

            const float fConeRadius = sinf(fAngleRadians) * vLocal.z + fStartRadius;
            if (fConeRadius * fConeRadius < vLocal.x * vLocal.x + vLocal.y * vLocal.y)
                continue;

            const float fDot = vdot(vRelative.Get(), vDirection.Get());
            ZVector3 vWarningPosition = m_vOrigin + vDirection * fDot;
            pActor->GetLocalPoint(vWarningPosition);

            pActor->SendCommand(m_msgWarningMessage, &vWarningPosition, nullptr);
        }
    }
}
