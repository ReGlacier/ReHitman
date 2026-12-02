#include <Glacier/EventBase/ZCollisionDamage.h>

#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>

#include <cmath>

namespace Glacier
{
    namespace
    {
        ZMessageResolver g_msgActivate("Activate");
        ZMessageResolver g_msgDeactivate("Deactivate");
    }

    namespace CollisionDamageProperties
    {
        static RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZCollisionDamage, m_bActive)};

        static RTP::ZDataProperty<float> MovementDamageMultiplier{
            .m_Node = {.m_Next = Active, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCollisionDamage, m_fMovementDamageMultiplier)};

        static RTP::ZDataProperty<float> Damage{
            .m_Node = {.m_Next = MovementDamageMultiplier, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZCollisionDamage, m_fDamage)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZCollisionDamage, ZGEOM, CollisionDamage, 48, 0,
        0x815700, CollisionDamageProperties::Damage, ZEventBase, nullptr);

    // Avoid value-initialization clearing the allocation header written by ZEventBuffer.
    ZCollisionDamage::ZCollisionDamage()
    {
    }

    const RTP::ZPropertyInfo& ZCollisionDamage::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZCollisionDamage::GetEventPriority()
    {
        return PRIORITY_AboveNormal;
    }

    // PC 0x5BB0C0, native slot 15 (Init2, not Init).
    void ZCollisionDamage::Init2()
    {
        if (!m_bActive)
            DeactivateFrameUpdate();
        m_vLastPosition = {};
        GetGeom()->GetRootPoint(m_vLastPosition);
    }

    int ZCollisionDamage::Command(ZMSGID command, ZDATA)
    {
        if (command == static_cast<ZMSGID>(g_msgActivate))
            ActivateFrameUpdate(false);
        else if (command == static_cast<ZMSGID>(g_msgDeactivate))
            DeactivateFrameUpdate();
        return 0;
    }

    // PC 0x5BB100. The decompiler misidentifies the 0x90-byte damage packet as COLI.
    bool ZCollisionDamage::ApplyDamage(ZLNKWHANDS* target, uint32_t bodyPart)
    {
        float damage = m_fDamage;
        if (m_fMovementDamageMultiplier > 0.0f)
        {
            ZVector3 position;
            GetGeom()->GetRootPoint(position);
            const ZVector3 movement = position - m_vLastPosition;
            const double distanceSquared = static_cast<double>(movement.y) * movement.y
                + static_cast<double>(movement.z) * movement.z
                + static_cast<double>(movement.x) * movement.x;
            if (distanceSquared <= 0.0001f)
                return false;
            damage = static_cast<float>(std::sqrt(distanceSquared) * m_fMovementDamageMultiplier + damage);
        }
        if (damage <= 0.0f)
            return false;

        // PC 0x5BB050 initializes the hit record and these collision members.
        Hitman::ZHM3Damage hit;
        hit.HitInfo = {};
        hit.HitInfo.pColi = &hit.m_Coli;
        hit.m_Coli.lp = {};
        hit.m_Coli.ln = {};
        hit.m_Coli.cp = {};
        hit.m_Coli.t = 0.0f;
        hit.m_Coli.m_BoneId = 0;
        hit.m_Coli.m_HitCache.___u0.__s0.lIdLo = 0;
        hit.m_Coli.ColiRef = 0;
        hit.m_Coli.m_bBothSides = false;
        hit.m_eDamageType = Hitman::LARGEBLUNT;
        hit.m_bBigForce = false;
        hit.m_fBaseDamage = damage;
        hit.m_BodyPart = bodyPart;

        if (auto* actor = geom_cast<Hitman::ZHM3Actor>(target))
        {
            if (actor->GetHitpoints() <= damage)
                static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelControl->IncAccidentKills(actor, false);
        }

        const ZMSGID message = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "ProjectileHit", 0, __FILE__, __LINE__);
        GetGeom()->SendCommand(target, message, &hit);
        return true;
    }

    // PC 0x5BB2D0, including the candidate filter from 0x51FDE0.
    void ZCollisionDamage::FrameUpdate()
    {
        ZMat3x3 matrix;
        matrix.Reset();
        ZVector3 center;
        GetGeom()->GetCen(center);
        GetGeom()->GetRootMatPos(matrix, center);
        ZVector3 size;
        GetGeom()->GetSize(size);

        ZBaseGeom* candidates[64];
        const uint32_t count = ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
            candidates, candidates + 64, GT_StdObjs, matrix.data, center.Get(), size.Get(),
            2, false, true, true);
        ZLNKWHANDS* targets[64];
        uint32_t targetCount = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            auto* base = candidates[i];
            auto* geom = base->GetGeom();
            const bool matches = geom ? geom->IsDerivedFrom<ZLNKWHANDS>()
                                      : base->IsDerivedFromStdObj(ZLNKWHANDS::m_Id);
            if (matches)
                targets[targetCount++] = static_cast<ZLNKWHANDS*>(geom);
        }

        uint32_t hitsRemaining = 8;
        for (uint32_t i = 0; i < targetCount && hitsRemaining; ++i)
        {
            auto* target = targets[i];
            ZASSERT(target);
            if (auto* actor = geom_cast<ZActor>(target))
            {
                if (actor->GetActorState() == ZActor::ACTORSTATE_DEAD)
                    continue;
            }
            const uint32_t bodyPart = target->CheckBoxCollision(matrix.data, center.Get(), size.Get());
            if (bodyPart)
            {
                --hitsRemaining;
                ApplyDamage(target, bodyPart);
            }
        }

        m_vLastPosition = {};
        GetGeom()->GetRootPoint(m_vLastPosition);
    }
}
