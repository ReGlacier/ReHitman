#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM11.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/Fysix/ZWaterBox.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>

namespace Hitman
{
    namespace
    {
        float ProjectorRotation; // PC static0x9B49E8.
        Glacier::ZMessageResolver BurnActivate("Activate");
    }
    void ZHM3LevelControlM11::SetEmitterPosDir(Glacier::ZREF actorRef, Glacier::ZREF emitterRef, unsigned bone)
    {
        // PC shared helper0x6BFE70, actual GetBoneMatPos virtual displacement0x248.
        if (!actorRef || !emitterRef) return;
        auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(actorRef));
        auto* emitter = Glacier::ZGEOM::RefToPtr(emitterRef);
        if (!actor || !emitter) return;
        Glacier::ZMat3x3 matrix, rotation;
        Glacier::mreset(matrix.data);
        Glacier::ZVector3 position{};
        actor->GetBoneMatPos(&matrix, &position, bone);
        Glacier::ZVector3 offset = bone == 7 ? Glacier::ZVector3{13.0f, 0.0f, 1.0f} : Glacier::ZVector3{};
        Glacier::vmmul(offset, matrix.data);
        position += offset;
        actor->GetRootMatPos(matrix, position);
        Glacier::mrotaxis(rotation.data, 90.0f, matrix.data[3], matrix.data[4], matrix.data[5]);
        Glacier::mmmul(matrix.data, rotation.data);
        emitter->SetRootTM(matrix, position);
    }
    unsigned ZHM3LevelControlM11::GetArrangerBurnBones(uint8_t index)
    {
        // PC0x6C6440.
        switch (index)
        { case 1: return 19; case 2: return 25; case 3: return 24; case 4: return 10; case 5: return 20; default: return 14; }
    }
    void ZHM3LevelControlM11::BurnArranger()
    {
        // PC0x6C76E0.
        if (!m_rPartyGirlArranger) return;
        auto* arranger = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rPartyGirlArranger));
        if (!arranger) return;
        Glacier::RefRun run;
        if (m_bBurnArranger)
        {
            uint8_t index = 0;
            m_lBurn.RunInitNxtRef(&run);
            for (auto emitter = m_lBurn.RunNxtRef(&run); run; emitter = m_lBurn.RunNxtRef(&run))
                if (emitter) SetEmitterPosDir(m_rPartyGirlArranger, emitter, GetArrangerBurnBones(index++));
        }
        const float now = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
        if (m_bBurnArranger && !arranger->IsDead() && now > m_fTimeBurnArranger)
        {
            m_lBurn.RunInitNxtRef(&run);
            for (auto emitter = m_lBurn.RunNxtRef(&run); run; emitter = m_lBurn.RunNxtRef(&run))
            {
                if (emitter)
                {
                    ZASSERT(m_pBaseGeom); ZASSERT(BurnActivate.m_MessageID);
                    m_pBaseGeom->SendCommandRecursive(emitter, BurnActivate.m_MessageID, nullptr);
                }
            }
            m_fTimeBurnArranger = now + 0.5f;
        }
    }
    void ZHM3LevelControlM11::ProjectorFrameupdate()
    {
        // PC0x6C64C0 and split tail0x6C6572, verified against instruction sequence.
        if (!m_bProjectorRunning) return;
        const double angle = Glacier::g_pSysInterface->DeltaFrameTime * 87.5 + ProjectorRotation;
        ProjectorRotation = static_cast<float>(angle);
        if (angle > 360.0) ProjectorRotation -= 360.0f;
        Glacier::ZMat3x3 identity, rotation;
        Glacier::mreset(identity.data);
        if (auto* top = Glacier::ZGEOM::RefToPtr(m_rProjectorFilmRollTop))
        {
            Glacier::ZVector3 position{};
            top->GetRootPoint(position);
            Glacier::mrotaxis(rotation.data, ProjectorRotation, 0.0f, 1.0f, 0.0f);
            Glacier::mmmul(rotation.data, identity.data);
            top->SetRootTM(rotation, position);
        }
        if (auto* bottom = Glacier::ZGEOM::RefToPtr(m_rProjectorFilmRollBotto))
        {
            Glacier::ZVector3 position{};
            bottom->GetRootPoint(position);
            Glacier::mreset(identity.data);
            Glacier::mrotaxis(rotation.data, 360.0f - ProjectorRotation, 0.0f, -1.0f, 0.0f);
            Glacier::mmmul(rotation.data, identity.data);
            bottom->SetRootTM(rotation, position);
        }
    }
    void ZHM3LevelControlM11::PollWaterBox()
    {
        // PC0x6C79B0.
        const double now = Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625;
        if (!(now >= m_fWaterBoxSendTime)) return;
        const auto waterRef = m_rWaterBox;
        m_fWaterBoxSendTime = static_cast<float>(now + 3.0);
        auto* water = static_cast<Glacier::ZWaterBox*>(Glacier::ZGEOM::RefToPtr(waterRef));
        auto* shark = Glacier::ZGEOM::RefToPtr(m_rEatingShark);
        if (!water || !shark) return;
        const auto& occupants = water->Geoms();
        Glacier::RefRun run;
        occupants.RunInitNxtRef(&run);
        for (auto reference = occupants.RunNxtRef(&run); run; reference = occupants.RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(reference);
            if (geom && (geom->GetObjectId() & ZHM3Actor::m_Mask) == ZHM3Actor::m_Id)
            { shark->SendCommand(2064, &reference, nullptr); return; }
        }
    }
    void ZHM3LevelControlM11::ColiCheckForItems()
    {
        // PC0x6C7ED0.
        if ((!m_bColiCheckAngel && !m_bColiCheckArranger)
            || !(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625 >= m_fTimeNoDamage)) return;
        for (unsigned i = 0; i < 3; ++i)
        {
            if (m_bColiCheckArranger && m_pColiCheckActor[i] == m_pArranger)
                DoColiCheck(m_pColiCheckItem[i], m_pColiCheckActor[i], m_fColiCheckLength[i]);
            if (m_bColiCheckAngel && m_pColiCheckActor[i] == m_pAngel)
                DoColiCheck(m_pColiCheckItem[i], m_pColiCheckActor[i], m_fColiCheckLength[i]);
        }
    }
    void ZHM3LevelControlM11::DoColiCheck(ZHM3Item* item, ZHM3Actor* actor, float length)
    {
        // PC0x6C7BE0.
        const auto collisionControl = actor->m_baseGeom->m_lControl & 2u;
        actor->m_baseGeom->SetControl(0, collisionControl);
        Glacier::COLI collision;
        collision.t = 1.0f;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        item->GetMainItemRootTM(matrix.data, position);
        const unsigned axis = actor == m_pAngel ? 0 : 3;
        const Glacier::ZVector3 direction{matrix.data[axis], matrix.data[axis + 1], matrix.data[axis + 2]};
        const Glacier::ZVector3 negative{-direction.x, -direction.y, -direction.z};
        collision.lp = position;
        if (actor != m_pAngel) Glacier::vaddscalar(collision.lp, collision.lp, direction, length);
        collision.ln.Reset();
        Glacier::vaddscalar(collision.ln, collision.ln, negative, length);
        auto* root = Glacier::g_pSysInterface->m_pEngineData->m_pRoot;
        if (root->ChkLineColi(&collision, Glacier::GT_StdObjs, 2, -1, false, true) && collision.ColiRef)
        {
            auto* hit = Glacier::ZGEOM::RefToPtr(collision.ColiRef);
            if (hit && hit == static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3)
                DamageHitman(item, actor, collision.lp + collision.ln);
        }
        actor->m_baseGeom->SetControl(collisionControl, 0);
    }
    void ZHM3LevelControlM11::DamageHitman(ZHM3Item* item, ZHM3Actor* actor, const Glacier::ZVector3& position)
    {
        // PC0x6C75A0, damage constructor0x606090.
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        ZHM3Damage damage;
        damage.HitInfo = {&damage.m_Coli, 0, 0, actor->GetRef(), 0, 0.0f};
        damage.m_Coli.lp.Reset(); damage.m_Coli.ln.Reset(); damage.m_Coli.cp.Reset();
        damage.m_Coli.m_BoneId = 0; damage.m_Coli.ColiRef = 0; damage.m_Coli.m_bBothSides = false;
        damage.m_eDamageType = CLOSECOMBAT;
        damage.m_bBigForce = false;
        damage.m_BodyPart = 0;
        const auto center = hitman->m_baseGeom->m_vCen;
        auto localHit = position;
        hitman->GetLocalPoint(localHit);
        Glacier::ZVector3 normal = center - localHit;
        hitman->GetRootVect(normal);
        Glacier::vnorm(normal);
        damage.m_Coli.cp = center;
        damage.m_Coli.ln = normal;
        damage.m_fBaseDamage = static_cast<float>(Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 20.0 + 55.0);
        damage.HitInfo.rWeapon = item->GetRef();
        hitman->OnProjectileHit(&damage);
        m_fTimeNoDamage = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625 + 1.0);
    }
}
