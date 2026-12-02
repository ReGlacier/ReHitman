#include <BloodMoney/Background/ZM02_JacuzziShooter.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM02.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Physics/Fysix/ZWaterBoxManager.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver ProjectileHitMessage("ProjectileHit");
        Glacier::ZMessageResolver ExplosionSplashMessage("ExplosionSplash");

        Glacier::ZREF JacuzziWaterBox()
        {
            auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
            return level ? static_cast<ZHM3LevelControlM02*>(level)->m_rJacuzziWaterBox : 0;
        }
    }

    STATIC_CLASS_VAR_IMPL(ZM02_JacuzziShooter, bool, m_bRigidBodyPending, 0x009B01A8, false);

    ZM02_JacuzziShooter::ZM02_JacuzziShooter()
        : m_rtActorsToRagdoll(1, 0), m_rtWaterGeoms(2, 0)
    {
        // VERIFIED WITH PC AT 0x5D71E0
        m_fTimeRemaining = 0.0f;
        m_bWaterBoxRemoved = false;
        m_bRigidBodyPending = false;
    }

    ZM02_JacuzziShooter::~ZM02_JacuzziShooter() = default;

    const Glacier::RTP::ZPropertyInfo& ZM02_JacuzziShooter::Properties()
    {
        return Info;
    }

    const Glacier::RTP::ZPropertyInfo& ZM02_JacuzziShooter::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x5D7250
        return Info;
    }

    Glacier::ZEventBase::EEventPriority ZM02_JacuzziShooter::GetEventPriority()
    {
        // VERIFIED WITH PC AT 0x5D7260
        return PRIORITY_High;
    }

    bool ZM02_JacuzziShooter::PostLoad(Glacier::ISerializerStream& stream)
    {
        // VERIFIED WITH PC AT 0x5D7270
        Glacier::ZEventBase::PostLoad(stream);
        if (!stream.IsSaving() && m_bWaterBoxRemoved)
        {
            if (const auto waterBox = JacuzziWaterBox())
            {
                ZASSERT(Glacier::ZWaterBoxManager::m_pInstance);
                Glacier::ZWaterBoxManager::m_pInstance->Remove(waterBox);
            }
        }
        return true;
    }

    void ZM02_JacuzziShooter::CopyData(const Glacier::ZEventBase* source)
    {
        // VERIFIED WITH PC AT 0x5C91C0
        // This shared native body copies only the vptr, not event or Jacuzzi state.
        std::memcpy(static_cast<void*>(this), static_cast<const void*>(source), sizeof(void*));
    }

    int ZM02_JacuzziShooter::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        // VERIFIED WITH PC AT 0x5D72D0
        ZASSERT(ProjectileHitMessage.m_MessageID != 0);
        bool hit = command == ProjectileHitMessage.m_MessageID;
        if (!hit)
        {
            ZASSERT(ExplosionSplashMessage.m_MessageID != 0);
            hit = command == ExplosionSplashMessage.m_MessageID;
        }
        if (hit)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SetMoving(true);
            m_fTimeRemaining = 0.5f;
        }
        return 0;
    }

    void ZM02_JacuzziShooter::CheckKillActor(ZHM3Actor* actor, const Glacier::ZVector3& position)
    {
        // PC 0x5D7430.
        ZASSERT(actor);
        auto* box = Glacier::ZGEOM::RefCast<Glacier::ZBoxPrimitive>(m_rBox);
        ZASSERT(box);
        Glacier::ZVector3 localPoint{};
        actor->GetRootPoint(localPoint);
        box->GetLocalPoint(localPoint);
        if (!box->CheckPointInside(localPoint, 0.0f))
            return;

        Glacier::ZMat3x3 pelvisMatrix;
        Glacier::ZVector3 actorPosition;
        if (!actor->GetIKBoneMatPos(actor->PelvisBoneIndex(), pelvisMatrix, actorPosition))
            actor->GetFocusMatPos(pelvisMatrix, actorPosition);
        actor->GetRootPoint(actorPosition);
        actor->m_Flags.m_bLeaveBloodTrail = false;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->IncAccidentKills(actor, false);
        actor->Die();
        const auto direction = position - actorPosition;
        if (actor->ActivateRagdoll(true, true, false))
        {
            actor->HitRagdoll(actorPosition, direction, 1.0f);
            return;
        }

        Glacier::ZMat3x3 facing;
        const Glacier::ZVector3 up{0.0f, 1.0f, 0.0f};
        Glacier::createmat(facing.data, direction, up);
        Glacier::ZVector3 middle;
        Glacier::vaddscalar(middle, actorPosition, direction, 0.5f);
        actor->SetPathFinderEnabled(false);
        actor->RemovePath(2, Glacier::ZActor::eREQUEST, false);
        actor->StopAllAnims(false);
        auto* animation = actor->GetAnimHeaderFromVariation(ZHM3Actor::m_pDieOnSpot,
            static_cast<uint8_t>(actor->m_iAnimVariationFlags),
            Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        actor->SetBoneFrameBlend(animation, static_cast<float>(animation->m_Frames - 2), 0.0f, true, 2);
        m_fTimeRemaining = 0.1f;
        m_bRigidBodyPending = true;
        m_rtActorsToRagdoll.Add(actor->GetRef());
    }

    void ZM02_JacuzziShooter::PerformJacuzziShot()
    {
        // PC 0x5D7650: process the governor's son before every other actor.
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "M02_JacuzziCrash", 0, __FILE__, __LINE__);
        game->m_LevelControl->Command(message, nullptr);
        ZASSERT(m_pBaseGeom);
        Glacier::ZVector3 position;
        m_pBaseGeom->GetCen(position);
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->GetRootPoint(position);
        if (const auto waterBox = JacuzziWaterBox())
        {
            ZASSERT(Glacier::ZWaterBoxManager::m_pInstance);
            Glacier::ZWaterBoxManager::m_pInstance->Remove(waterBox);
            m_bWaterBoxRemoved = true;
        }
        auto* list = game->m_pTrackLinkObjectList;
        if (!list || !list->m_pZList)
            return;
        auto* refs = list->m_pZList;
        Glacier::RefRun run;
        refs->RunInitNxtRef(&run);
        auto ref = refs->RunNxtRef(&run);
        while (run)
        {
            if (auto* actor = Glacier::ZGEOM::RefCast<ZHM3Actor>(ref))
            {
                const char* name = actor->m_baseGeom->ParentGroup()->m_baseGeom->m_Name;
                if (Glacier::cstrcmp(name ? name : "<NONAME>", "GovenorSon_01"))
                {
                    CheckKillActor(actor, position);
                    break;
                }
            }
            ref = refs->RunNxtRef(&run);
        }
        refs = list->m_pZList;
        if (!refs)
            return;
        refs->RunInitNxtRef(&run);
        ref = refs->RunNxtRef(&run);
        while (run)
        {
            if (auto* actor = Glacier::ZGEOM::RefCast<ZHM3Actor>(ref))
            {
                const char* name = actor->m_baseGeom->ParentGroup()->m_baseGeom->m_Name;
                if (!Glacier::cstrcmp(name ? name : "<NONAME>", "GovenorSon_01"))
                    CheckKillActor(actor, position);
            }
            ref = refs->RunNxtRef(&run);
        }
    }

    void ZM02_JacuzziShooter::FrameUpdate()
    {
        // PC 0x5D7850: the two phases use different clocks.
        if (m_bRigidBodyPending)
        {
            if (m_rtActorsToRagdoll.Count() == 0)
            {
                Remove();
                return;
            }
            const double remaining = static_cast<double>(m_fTimeRemaining)
                - Glacier::g_pSysInterface->m_fActualTimeDelta;
            m_fTimeRemaining = static_cast<float>(remaining);
            if (remaining <= 0.0)
            {
                Glacier::RefRun run;
                m_rtActorsToRagdoll.RunInitNxtRef(&run);
                const auto ref = m_rtActorsToRagdoll.RunNxtRef(&run);
                if (run)
                {
                    auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(ref));
                    ZASSERT(actor);
                    Glacier::SRigidBodyVelocity velocity;
                    actor->m_baseGeom->ParentGroup()->GetRootTM(velocity.m_mOldMat, velocity.m_vOldPos);
                    velocity.m_mMat = velocity.m_mOldMat;
                    velocity.m_vPos = velocity.m_vOldPos;
                    velocity.m_vPos.y += -50.0f;
                    // PC does not assign velocity.m_fTime at this call site.
                    actor->ActivateRigidBody(&velocity);
                    m_rtActorsToRagdoll.RunDelRef(&run);
                }
            }
            return;
        }
        if (m_fTimeRemaining != 0.0f)
        {
            const double remaining = static_cast<double>(m_fTimeRemaining)
                - Glacier::g_pSysInterface->DeltaFrameTime;
            m_fTimeRemaining = static_cast<float>(remaining);
            if (remaining <= 0.0)
            {
                m_fTimeRemaining = 0.0f;
                PerformJacuzziShot();
            }
        }
    }

    namespace
    {
        using namespace Glacier::RTP;
        ZDataProperty<bool> WaterBoxRemoved{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZM02_JacuzziShooter, m_bWaterBoxRemoved)};
        ZDataProperty<Glacier::ZGEOMREF> Box{
            .m_Node = {.m_Next = WaterBoxRemoved, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZM02_JacuzziShooter, m_rBox))};
        ZDataProperty<Glacier::ZGEOMREF> EffectGroup{
            .m_Node = {.m_Next = Box, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZM02_JacuzziShooter, m_rEffectGroup))};
        ZDataProperty<Glacier::REFTAB> WaterGeoms{
            .m_Node = {.m_Next = EffectGroup, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZM02_JacuzziShooter, m_rtWaterGeoms)};
        ZDataProperty<Glacier::REFTAB> ActorsToRagdoll{
            .m_Node = {.m_Next = WaterGeoms, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZM02_JacuzziShooter, m_rtActorsToRagdoll)};
        ZDataProperty<float> TimeRemaining{
            .m_Node = {.m_Next = ActorsToRagdoll, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZM02_JacuzziShooter, m_fTimeRemaining)};
    }

    DEFINE_ROUT_CLASS(ZM02_JacuzziShooter, ZGEOM, M02_JacuzziShooter,
        0x30, 0, 0x0080A180, TimeRemaining, Glacier::ZEventBase);
}
