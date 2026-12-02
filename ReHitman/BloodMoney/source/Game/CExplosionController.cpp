#include <BloodMoney/Game/CExplosionController.h>

#include <BloodMoney/Background/ZHFlow.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstdlib>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver s_projectileHit{"ProjectileHit"};
        Glacier::ZVector3 s_explosionCenter;

        // PC 0x5DCE50. PC sorts the initial target list before appending room shatter lists.
        int CompareTargets(const void* first, const void* second)
        {
            auto* a = *static_cast<Glacier::ZBaseGeom* const*>(first);
            auto* b = *static_cast<Glacier::ZBaseGeom* const*>(second);
            auto aPosition = a->m_vCen;
            auto bPosition = b->m_vCen;
            a->GetRootPoint(aPosition);
            b->GetRootPoint(bPosition);
            const auto aDelta = aPosition - s_explosionCenter;
            const auto bDelta = bPosition - s_explosionCenter;
            const double aDistance = std::sqrt(static_cast<double>(aDelta.z) * aDelta.z +
                static_cast<double>(aDelta.y) * aDelta.y + static_cast<double>(aDelta.x) * aDelta.x);
            const double bDistance = std::sqrt(static_cast<double>(bDelta.z) * bDelta.z +
                static_cast<double>(bDelta.y) * bDelta.y + static_cast<double>(bDelta.x) * bDelta.x);
            return aDistance < bDistance ? -1 : aDistance > bDistance ? 1 : 0;
        }

        void SetTableActive(Glacier::REFTAB& table, bool active)
        {
            Glacier::RefRun run;
            table.RunInitNxtRef(&run);
            for (auto ref = table.RunNxtRef(&run); run; ref = table.RunNxtRef(&run))
                if (auto* geom = Glacier::ZGEOM::RefToPtr(ref))
                {
                    if (active) geom->MakeActive();
                    else geom->MakeInactive();
                }
        }
    }

    namespace ExplosionProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZMsg> Activation{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_msgDirectActivationMessage)};
        static Glacier::RTP::ZDataProperty<float> HitPoints{
            .m_Node = {.m_Next = Activation, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_fHitPoints)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Inactivate{
            .m_Node = {.m_Next = HitPoints, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_rAfterEffectGeomsToInactivate)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Activate{
            .m_Node = {.m_Next = Inactivate, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_rAfterEffectGeomsToActivate)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ExplodedGeom{
            .m_Node = {.m_Next = Activate, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_rExplodedGeom)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> EffectGroup{
            .m_Node = {.m_Next = ExplodedGeom, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_rEffectGroup)};
        static Glacier::RTP::ZDataProperty<float> Range{
            .m_Node = {.m_Next = EffectGroup, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_fMaxRange)};
        static Glacier::RTP::ZDataProperty<float> DamageRange{
            .m_Node = {.m_Next = Range, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_fMaxDamageRange)};
        static Glacier::RTP::ZDataProperty<float> Damage{
            .m_Node = {.m_Next = DamageRange, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CExplosionController, m_fMaxDamage)};
    }

    // PC 0x5DCC50. Configuration and target fields are not initialized by this constructor.
    CExplosionController::CExplosionController()
        : m_rAfterEffectGeomsToActivate(2, 0)
        , m_rAfterEffectGeomsToInactivate(2, 0)
        , m_bExploded(false)
        , m_bExploding(false)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CExplosionController::GetProperties() const { return Info; }

    // PC slot 15 is 0x53ED30: virtual dispatch to slot 25 (Reset).
    void CExplosionController::Init2() { Reset(); }

    // PC 0x5DCB40.
    void CExplosionController::Reset()
    {
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rExplodedGeom.GetRef()))
            geom->MakeInactive();
        SetTableActive(m_rAfterEffectGeomsToActivate, false);
        SetTableActive(m_rAfterEffectGeomsToInactivate, true);
        m_pBaseGeom->MakeDynamic(true);
        DeactivateFrameUpdate();
        m_bExploded = false;
    }

    // PC 0x5DCA50.
    void CExplosionController::FinishExplosion()
    {
        m_iNumberOfTargets = 0;
        m_bExploding = false;
        m_pBaseGeom->MakeInactive();
        DeactivateFrameUpdate();
        SetTableActive(m_rAfterEffectGeomsToInactivate, false);
        SetTableActive(m_rAfterEffectGeomsToActivate, true);
    }

    // PC 0x5DCD30.
    double CExplosionController::CalculateDamage(const ZHM3Damage& damage)
    {
        auto* weapon = static_cast<Glacier::ZItemWeapon*>(Glacier::ZGEOM::RefToPtr(damage.HitInfo.rWeapon));
        ZASSERT(weapon);
        ZASSERT(weapon->GetItemTemplate());
        ZASSERT(weapon->GetItemTemplate()->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        ZASSERT(weapon->GetItemTemplate());
        auto* owner = Glacier::ZGEOM::RefToPtr(damage.HitInfo.rWeaponOwner);
        ZASSERT(owner);
        Glacier::ZVector3 ownerPosition, position;
        owner->GetRootPoint(ownerPosition);
        m_pBaseGeom->GetRootPoint(position);
        ZASSERT(weapon->GetItemTemplate());
        ZASSERT(weapon->GetItemTemplate()->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        return static_cast<ZHM3ItemTemplateWeapon*>(weapon->GetItemTemplate())->CalcDamage(
            weapon, Glacier::vdist(ownerPosition, position));
    }

    // PC 0x5DCF50.
    void CExplosionController::ActivateEffect()
    {
        auto* room = m_pBaseGeom->BaseGeom()->GetOwnerRoom();
        ZASSERT(room->IsDerivedFrom<Glacier::ZROOM>());
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pBaseGeom->GetRootTM(matrix, position);
        auto* effect = Glacier::ZGEOM::RefToPtr(m_rEffectGroup.GetRef())->DuplicateInit(
            Glacier::g_pSysInterface->m_pEngineData->m_pRoot, &matrix, &position, nullptr, false);
        effect->MakeDynamic(true);
        effect->SetAutoRoomAssign(true);
    }

    // PC 0x5DD200.
    void CExplosionController::Explode()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_LevelControl)
            game->m_LevelControl->OnObjectExplode(m_pBaseGeom);
        ActivateFrameUpdate(false);
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rExplodedGeom.GetRef()))
            geom->MakeActive();
        m_bExploding = true;
        m_iTargetCheck = 0;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pBaseGeom->GetRootTM(matrix, position);
        matrix.Reset();
        const double lift = m_fMaxRange * 0.2;
        position.y = static_cast<float>(position.y + lift);
        const Glacier::ZVector3 size(m_fMaxRange, static_cast<float>(m_fMaxRange * 0.5 + lift), m_fMaxRange);
        Glacier::ZBaseGeom* targets[30];
        auto* collision = Glacier::ZCollisionBase::s_pCollisionBase;
        const auto count = collision->GetGeomsInBox(targets, targets + 30, Glacier::GT_StdObjs,
            matrix, position, size, 2, false, true, true);
        m_iNumberOfTargets = 0;
        for (uint32_t i = 0; i < count; ++i)
            if (targets[i])
            {
                auto* geom = targets[i]->GetGeom();
                const bool linked = geom ? geom->IsDerivedFrom<Glacier::ZIKLNKOBJ>() :
                    targets[i]->IsDerivedFromStdObj(Glacier::ZIKLNKOBJ::m_Id);
                if (linked || geom->FindEvent("ExplosionController"))
                    m_pTargets[m_iNumberOfTargets++] = targets[i];
            }
        int crowdREF = 0;
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        engine->GetSceneCom()->GetVal("rCrowd", &crowdREF);
        if (crowdREF)
            static_cast<ZHFlow*>(Glacier::ZGEOM::RefToPtr(crowdREF))->ExplodeBomb(position, 500.0f);
        s_explosionCenter = m_pBaseGeom->Cen();
        m_pBaseGeom->GetRootPoint(s_explosionCenter);
        std::qsort(m_pTargets, m_iNumberOfTargets, sizeof(Glacier::ZBaseGeom*), CompareTargets);
        engine->RegisterZMsg("MSG_NOTIFYDUPLICATEGEOM", 0, __FILE__, __LINE__);
        Glacier::ZROOM* rooms[32];
        const auto roomCount = collision->GetInnerRoomsLst(rooms, rooms + 32, matrix, position, size, false);
        if (Glacier::g_pSysInterface->m_pSoundDll && roomCount)
        {
            auto soundMatrix = matrix;
            auto soundPosition = position;
            rooms[0]->GetLocalMatPos(soundMatrix, soundPosition);
            rooms[0]->AddSound3d(soundMatrix, soundPosition, 0, 14, 0, 0);
        }
        for (uint32_t i = 0; i < roomCount; ++i)
        {
            Glacier::REFTAB* shatterList = nullptr;
            const auto message = engine->RegisterZMsg("GetRoomShatterList", 0, __FILE__, __LINE__);
            m_pBaseGeom->SendCommand(rooms[i], message, &shatterList);
            if (!shatterList) continue;
            Glacier::RefRun run;
            shatterList->RunInitNxtRef(&run);
            for (auto ref = shatterList->RunNxtRef(&run); run; ref = shatterList->RunNxtRef(&run))
                if (auto* geom = Glacier::ZGEOM::RefToPtr(ref))
                {
                    if (m_iNumberOfTargets >= 30) break;
                    auto center = geom->Cen();
                    geom->GetRootPoint(center);
                    if (Glacier::vdist(position, center) <= m_fMaxRange)
                        m_pTargets[m_iNumberOfTargets++] = geom->BaseGeom();
                }
        }
        ActivateEffect();
    }

    // PC 0x5DCFE0.
    void CExplosionController::ProjectileHitEvent(float damageAmount, Glacier::COLI& collision)
    {
        ZHM3Damage damage{};
        damage.m_Coli.m_bBothSides = false;
        damage.HitInfo.pColi = &collision;
        damage.m_fBaseDamage = damageAmount;
        damage.m_eDamageType = EXPLOSIVE;
        damage.HitInfo.rWeapon = m_pBaseGeom->GetRef();
        damage.HitInfo.rWeaponOwner = m_pBaseGeom->GetRef();
        auto* target = Glacier::ZGEOM::RefToPtr(collision.ColiRef);
        if (target && target->IsDerivedFrom<Glacier::ZIKLNKOBJ>())
        {
            auto* linked = static_cast<Glacier::ZIKLNKOBJ*>(target);
            Glacier::ZVector3 hitPosition;
            const int choice = static_cast<int>(Glacier::g_pSysInterface->FRand(nullptr, 0) * 5.0);
            switch (choice)
            {
            case 0: linked->GetIKBonePos(linked->HeadBoneIndex(), hitPosition); break;
            case 1: linked->GetIKBonePos(linked->GetBoneNrFromId(24), hitPosition); break;
            case 2: linked->GetIKBonePos(linked->GetBoneNrFromId(19), hitPosition); break;
            case 3: linked->GetIKBonePos(linked->GetBoneNrFromId(9), hitPosition); break;
            case 4: linked->GetIKBonePos(linked->GetBoneNrFromId(13), hitPosition); break;
            default: break;
            }
            linked->GetRootPoint(hitPosition);
            collision.cp = hitPosition;
        }
        ZASSERT(s_projectileHit);
        m_pBaseGeom->SendCommand(collision.ColiRef, static_cast<Glacier::ZMSGID>(s_projectileHit), &damage);
    }

    // PC 0x5DD600.
    void CExplosionController::ApplyDamage(Glacier::COLI& collision)
    {
        const auto delta = collision.lp - collision.cp;
        const double length = std::sqrt(static_cast<double>(delta.z) * delta.z +
            static_cast<double>(delta.y) * delta.y + static_cast<double>(delta.x) * delta.x);
        const float distance = static_cast<float>(length);
        if (length < m_fMaxDamageRange)
            ProjectileHitEvent(m_fMaxDamage, collision);
        else if (distance < m_fMaxRange)
            ProjectileHitEvent(static_cast<float>((1.0 -
                (static_cast<double>(distance) - m_fMaxDamageRange) /
                (m_fMaxRange - m_fMaxDamageRange)) * m_fMaxDamage), collision);
    }

    // PC 0x5DD7C0. Exhaustion is checked before each target, not after the third target.
    void CExplosionController::UpdateExplosion()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pBaseGeom->GetRootTM(matrix, position);
        Glacier::ZROOM* rooms[4];
        const auto roomCount = Glacier::ZCollisionBase::s_pCollisionBase->GetInnerRoomsLst(
            rooms, rooms + 4, matrix, position, m_pBaseGeom->Size(), false);
        for (uint32_t processed = 0; processed < 3; ++processed)
        {
            if (m_iTargetCheck >= m_iNumberOfTargets)
            {
                FinishExplosion();
                return;
            }
            Glacier::COLI collision;
            auto* base = m_pTargets[m_iTargetCheck];
            auto* geom = base->GetGeom();
            ZASSERT(geom);
            auto* ownerRoom = geom->BaseGeom()->GetOwnerRoom();
            bool sameRoom = false;
            for (uint32_t i = 0; i < roomCount; ++i)
                if (rooms[i] == ownerRoom) { sameRoom = true; break; }
            collision.lp = m_pBaseGeom->Cen();
            m_pBaseGeom->GetRootPoint(collision.lp);
            Glacier::ZVector3 targetPosition;
            const bool linked = base->GetGeom() ? base->GetGeom()->IsDerivedFrom<Glacier::ZIKLNKOBJ>() :
                base->IsDerivedFromStdObj(Glacier::ZIKLNKOBJ::m_Id);
            if (linked)
            {
                auto* target = static_cast<Glacier::ZIKLNKOBJ*>(base->GetGeom());
                target->GetIKBonePos(target->PelvisBoneIndex(), targetPosition);
                target->GetRootPoint(targetPosition);
            }
            else
            {
                targetPosition = base->m_vCen;
                base->GetRootPoint(targetPosition);
            }
            collision.ln = targetPosition - collision.lp;
            bool hitTarget = sameRoom;
            if (sameRoom)
            {
                collision.ColiRef = geom->GetRef();
                collision.cp = collision.lp + collision.ln;
            }
            else
            {
                Glacier::vsetlen(collision.ln, collision.ln.Length() + 10.0f);
                const auto control = m_pBaseGeom->Control() & 2u;
                m_pBaseGeom->SetControl(0, control);
                const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                    &collision, Glacier::GT_StdObjs, 2, 0x200002, false, true);
                m_pBaseGeom->SetControl(control, 0);
                if (hit)
                {
                    Glacier::ZGEOM::RefToPtr(collision.ColiRef);
                    hitTarget = collision.ColiRef == base->GetGeom()->GetRef();
                }
            }
            if (hitTarget)
            {
                auto* currentGeom = base->GetGeom();
                const bool currentLinked = currentGeom ? currentGeom->IsDerivedFrom<Glacier::ZIKLNKOBJ>() :
                    base->IsDerivedFromStdObj(Glacier::ZIKLNKOBJ::m_Id);
                if (currentLinked || currentGeom->FindEvent("ExplosionController"))
                    ApplyDamage(collision);
            }
            ++m_iTargetCheck;
        }
    }

    // PC 0x5DDB00.
    void CExplosionController::FrameUpdate()
    {
        if (m_bExploding) UpdateExplosion();
    }

    // PC 0x5DD6D0. The attacker is temporarily excluded from the explosion query.
    int CExplosionController::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZASSERT(s_projectileHit);
        if (command == static_cast<Glacier::ZMSGID>(s_projectileHit))
        {
            if (!m_bExploded)
            {
                const auto& damage = *static_cast<const ZHM3Damage*>(data);
                m_fHitPoints = static_cast<float>(m_fHitPoints -
                    (damage.m_eDamageType == EXPLOSIVE ? damage.m_fBaseDamage : CalculateDamage(damage)));
                if (m_fHitPoints <= 0.0f)
                {
                    auto* owner = Glacier::ZGEOM::RefToPtr(damage.HitInfo.rWeaponOwner);
                    const bool restoreControl = owner && !(owner->Control() & 2u);
                    if (restoreControl) owner->SetControl(2, 0);
                    Explode();
                    if (owner && restoreControl) owner->SetControl(0, 2);
                    m_bExploded = true;
                }
            }
        }
        else if (command == m_msgDirectActivationMessage.m_Value && !m_bExploded)
        {
            Explode();
            m_bExploded = true;
        }
        return 0;
    }

    DEFINE_ROUT_CLASS_NAMED(CExplosionController, ZGEOM, ExplosionController, 48, 0,
        0x00811834, ExplosionProperties::Damage, Glacier::ZEventBase, nullptr);
}
