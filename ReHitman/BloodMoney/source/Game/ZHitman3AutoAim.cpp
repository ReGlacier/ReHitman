#include <BloodMoney/Game/ZHitman3AutoAim.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    ZHitman3AutoAim::ZHitman3AutoAim()
        : m_pTrackObjects(nullptr)
        , m_pTarget(nullptr)
    {
        m_vTargetScreenPosition = Glacier::ZVector3(0.0f);
    }

    void ZHitman3AutoAim::Init()
    {
        m_pTrackObjects = Glacier::ZLIST::m_TrackLinkObjectsInstance;
        ZASSERT(m_pTrackObjects);
        m_pCamera = Glacier::geom_cast<Glacier::ZCAMERA>(Glacier::ZGEOM::RefToPtr(
            Glacier::g_pSysInterface->WindowFirst->GetCamera(0)));
        ZASSERT(m_pCamera);
    }

    bool ZHitman3AutoAim::GetScreenCoord(Glacier::ZGEOM* target, Glacier::ZVector3& coordinate)
    {
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 position, center;
        target->GetRootTM(mat, position);
        Glacier::vmmul(center, target->BaseGeom()->m_vCen, mat);
        Glacier::vadd(center, position);
        m_pCamera->GetLocalPoint(center);
        if (center.z < 0.0f)
            return false;
        const float distanceSquared = center.x * center.x + center.y * center.y + center.z * center.z;
        Glacier::ZVector2 projected;
        m_pCamera->Proj2D(&projected, &center);
        // PC 0x631A80 deliberately publishes view-space X/Y, not the discarded projection.
        coordinate.x = center.x;
        coordinate.y = center.y;
        coordinate.z = std::sqrt(distanceSquared);
        return true;
    }

    bool ZHitman3AutoAim::IsCoordInBounds(const Glacier::ZVector3& coordinate) const
    {
        // PC out-of-bounds tail 0x631B87 returns false; it is not a separate STL function.
        return !(coordinate.x > 40.0f || coordinate.x < -40.0f
            || coordinate.y > 80.0f || coordinate.y < -80.0f);
    }

    bool ZHitman3AutoAim::CheckLOS(Glacier::ZBaseGeom* target, const Glacier::ZVector3&)
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* currentHit = hitman->m_pSegAimColi->m_pColiGeom;
        if (currentHit && currentHit == target->GetGeom())
            return true;
        auto* camera = Glacier::geom_cast<Glacier::ZCAMERA>(Glacier::ZGEOM::RefToPtr(
            Glacier::g_pSysInterface->WindowFirst->GetCamera(0)));
        ZASSERT(camera);
        Glacier::ZVector3 from(0.0f), to;
        camera->GetRootPoint(from);
        if (auto* linked = Glacier::geom_cast<Glacier::ZLNKWHANDS>(target->GetGeom()))
        {
            linked->GetIKBonePos(linked->NeckBoneIndex(), to);
            linked->GetRootPoint(to);
            to.y -= 20.0f;
        }
        else
        {
            to = target->m_vCen;
            target->GetRootPoint(to);
        }
        Glacier::ZVector3 delta;
        Glacier::vsub(delta, to, from);
        Glacier::COLI coli;
        coli.lp = from;
        // PC calls three-argument vaddscalar (0x428130) with a zero destination.
        Glacier::vscalar(coli.ln, delta, 50.0f);
        auto* base = hitman->BaseGeom();
        const uint32_t control = base->m_lControl & 2;
        base->SetControl(0, control);
        const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &coli, Glacier::GT_StdObjs, 2, -1, true, true);
        base->SetControl(control, 0);
        return !hit || coli.ColiRef == target->GetGeom()->GetRef();
    }

    void ZHitman3AutoAim::CheckSetAsTarget(Glacier::ZBaseGeom* target, const Glacier::ZVector3& coordinate)
    {
        if (m_Excluded.Find(&target) != -1)
            return;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        Glacier::ZVector3 position(0.0f), player(0.0f), delta;
        target->GetRootPoint(position);
        hitman->GetRootPoint(player);
        Glacier::ZMat3x3 mat;
        mat.Reset();
        ZASSERT(hitman->m_pCameraControl->m_pBaseGeom);
        hitman->m_pCameraControl->m_pBaseGeom->BaseGeom()->GetRootMat(mat);
        Glacier::vsub(delta, position, player);
        Glacier::vmtmul(delta, mat);
        if (delta.z >= 0.0f && Glacier::vdist(position, player) <= 4000.0f)
        {
            const float screenDistance = std::sqrt(coordinate.x * coordinate.x + coordinate.y * coordinate.y);
            if (screenDistance <= m_fTargetScreenDistance && CheckLOS(target, coordinate))
            {
                m_vTargetScreenPosition = coordinate;
                m_pTarget = target;
                m_fTargetScreenDistance = screenDistance;
            }
        }
    }

    void ZHitman3AutoAim::Update()
    {
        if (!m_pTrackObjects)
            return;
        m_pTarget = nullptr;
        m_fTargetScreenDistance = 1.0e38f;
        Glacier::ZBaseGeom* visible[128];
        const uint32_t count = Glacier::IDraw::Instance()->GetVisibleBoneObjects(visible, 128);
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        Glacier::ZVector3 coordinate;
        for (uint32_t i = 0; i < count; ++i)
        {
            auto* base = visible[i];
            if (!base || (base->m_lControl & 0x200000))
                continue;
            auto* geom = base->GetGeom();
            if (geom->IsDerivedFrom<ZHitman3>())
                continue;
            auto* actor = Glacier::geom_cast<ZHM3Actor>(geom);
            if (actor && actor->GetActorState() && !actor->m_ActorSpeciesValue && actor->GetAutoAimTarget()
                && hitman->m_pHumanShieldTarget != actor && GetScreenCoord(actor, coordinate) && IsCoordInBounds(coordinate))
                CheckSetAsTarget(base, coordinate);
        }
        const uint32_t candidates = m_Candidates.Count();
        for (uint32_t i = 0; i < candidates; ++i)
        {
            auto* base = *m_Candidates.Get(i);
            ZASSERT(base);
            if (GetScreenCoord(base->GetGeom(), coordinate) && IsCoordInBounds(coordinate))
                CheckSetAsTarget(base, coordinate);
        }
    }
}
