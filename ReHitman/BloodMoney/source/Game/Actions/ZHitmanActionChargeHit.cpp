#include <BloodMoney/Game/Actions/ZHitmanActionChargeHit.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Background/ZHFlow.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    bool CheckWeaponActionSpace(ZHitman3&, bool, bool, bool);
    namespace
    {
        const auto Callback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(&Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
        auto* Movement(ZHitman3* owner)
        { return static_cast<ZHM3MovementKillTargetAnimLineup*>(owner->GetMovement(Glacier::HM3MC_KILLTARGETLINEUP)); }
        void Damage(ZHM3Damage& damage, int type, Glacier::ZREF owner)
        {
            damage = {};
            damage.HitInfo.pColi = &damage.m_Coli;
            damage.HitInfo.rWeaponOwner = owner;
            damage.m_Coli.m_bBothSides = false;
            damage.m_eDamageType = static_cast<EDamageType>(type);
            damage.m_fBaseDamage = 1.0f;
        }
        void LastCallback(Glacier::Animation::ActiveAnimation* animation, Glacier::Animation::Header* header)
        { animation->AddCallBack(static_cast<float>(header->m_Frames-1),Callback,0,Glacier::Animation::ActiveAnimation::CALL_ALWAYS,0); }
    }
    bool ZHitmanActionChargeHit::Execute()
    {
        ZASSERT(m_Tighten[0] && m_Hit[0] && m_Hold[0]);
        m_StartTime = Glacier::g_pSysInterface->FrameTime;
        m_iLastFrame = GetChargeAnimation()->m_Frames - 1;
        m_pWeapon = static_cast<ZHM3ItemWeapon*>(m_pOwner->GetRHandWeapon());
        if (auto* animation = GetKillChargeAnimation())
        {
            ZASSERT(m_pHitman);
            const int end = Glacier::Animation::instance->GetFrameFromMetaValue(animation->m_MetaDataOffset,2,nullptr);
            ZASSERT(m_pHitman);
            const int begin = Glacier::Animation::instance->GetFrameFromMetaValue(animation->m_MetaDataOffset,1,nullptr);
            m_fKillChargeEnd = end-begin > 0 ? static_cast<float>(end-begin) / static_cast<float>(animation->m_Frames-1) : 1.0f;
        }
        int ref = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rCrowd",&ref);
        m_rCrowd = ref;
        return true;
    }
    void ZHitmanActionChargeHit::Terminate()
    {
        if (m_bTerminating)
        {
            m_pOwner->m_CurrentStatus &= ~0x20000u;
            m_pOwner->ZHM3WeaponsControl::m_Flags.m_bFireLock = false;
            KillDamage();
        }
    }
    void ZHitmanActionChargeHit::KillDamage()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pOwner->GetRootTM(matrix,position);
        ZHM3Damage damage;
        Damage(damage,CUTTHROAT,m_pOwner->GetRef());
        damage.m_Coli.cp = position;
        damage.m_Coli.ln = matrix.XAxis();
        ZASSERT(m_pTarget && m_pTarget->IsDerivedFrom<ZHM3Actor>());
        m_pTarget->HandleDamageMessage(&damage);
    }
    bool ZHitmanActionChargeHit::CallBack()
    {
        if (m_bTerminating || m_iState != 3) return false;
        ZHM3Damage damage;
        Damage(damage,GetDamageType(),m_pOwner->GetRef());
        auto targetCenter = m_pTarget->BaseGeom()->m_vCen;
        auto ownerCenter = m_pOwner->BaseGeom()->m_vCen;
        m_pOwner->GetRootPoint(ownerCenter);
        m_pTarget->GetLocalPoint(ownerCenter);
        Glacier::ZVector3 direction;
        Glacier::vsub(direction,targetCenter,ownerCenter);
        m_pTarget->GetRootVect(direction); Glacier::vnorm(direction);
        damage.m_Coli.cp = m_vContact;
        damage.m_Coli.ln = m_vDirection;
        damage.m_fBaseDamage = GetStrength();
        damage.HitInfo.rWeapon = m_pWeapon->GetRef();
        ZASSERT(m_pTarget && m_pTarget->IsDerivedFrom<ZHM3Actor>());
        m_pTarget->HandleDamageMessage(&damage);
        if (m_pHitAnim->frame >= m_pHitAnim->endFrame) return false;
        m_iState = 6;
        return true;
    }
    bool ZHitmanActionChargeHit::IsOccluded(const Glacier::ZVector3& from, const Glacier::ZVector3& to, ZHM3Actor* target) const
    {
        Glacier::COLI coli;
        coli.lp=from; Glacier::vsub(coli.ln,to,from);
        const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &coli,Glacier::GT_StdObjs,36,0x200002,true,true);
        return hit && Glacier::ZGEOM::RefToPtr(coli.ColiRef) != target;
    }
    bool ZHitmanActionChargeHit::CheckVictimCollision(Glacier::COLI& coli)
    {
        Glacier::ZVector3 pelvis;
        m_pTarget->GetIKBonePos(m_pTarget->HeadBoneIndex(),coli.lp);
        m_pTarget->GetRootPoint(coli.lp);
        m_pTarget->GetIKBonePos(m_pTarget->PelvisBoneIndex(),pelvis);
        pelvis.z+=50.0f; m_pTarget->GetRootPoint(pelvis);
        Glacier::vsub(coli.ln,pelvis,coli.lp); coli.t=1.0f;
        auto* root=Glacier::g_pSysInterface->m_pEngineData->m_pRoot;
        if (root->ChkLineColi(&coli,Glacier::GT_StdObjs,1,0x200002,true,false)) return true;
        if (m_vPreviousPosition.x || m_vPreviousPosition.y || m_vPreviousPosition.z)
        {
            m_pTarget->GetIKBonePos(m_pTarget->PelvisBoneIndex(),coli.lp); m_pTarget->GetRootPoint(coli.lp);
            Glacier::vsub(coli.ln,m_vPreviousPosition,coli.lp);
            if (root->ChkLineColi(&coli,Glacier::GT_StdObjs,32,0x200002,true,false)) return true;
        }
        Glacier::ZMat3x3 matrix;
        m_pTarget->GetIKBoneMatPos(m_pTarget->PelvisBoneIndex(),matrix,coli.lp);
        auto end=matrix.ZAxis(); Glacier::vsetlen(end,-30.0f); Glacier::vadd(end,coli.lp);
        m_pTarget->GetRootPoint(coli.lp); m_pTarget->GetRootPoint(end);
        Glacier::vsub(coli.ln,end,coli.lp); coli.t=1.0f;
        if (root->ChkLineColi(&coli,Glacier::GT_StdObjs,32,0x200002,true,false)) return true;
        m_vPreviousPosition=coli.lp;
        return false;
    }
    void ZHitmanActionChargeHit::PushCrowd(float range)
    {
        if (auto* crowd=Glacier::ZGEOM::RefToPtr(m_rCrowd))
        {
            Glacier::ZVector3 position(0.0f); m_pOwner->GetRootPoint(position);
            static_cast<ZHFlow*>(crowd)->AddPanicSource(position,range);
        }
    }
    void ZHitmanActionChargeHit::PlayMiss()
    {
        auto* animation=GetMissAnimation();
        m_pHitAnim=m_pOwner->ActivateAnim(animation,1);
        LastCallback(m_pHitAnim,animation);
    }
    void ZHitmanActionChargeHit::UpdateKillCharge()
    {
        auto* animation=GetKillChargeAnimation();
        m_pOwner->SetBoneFrameBlend(animation,m_fKillChargeFraction,animation->m_BlendFrames*0.039999999f,false,256);
        m_fKillChargeFraction=static_cast<float>(Glacier::g_pSysInterface->DeltaFrameTime*25.0/(animation->m_Frames-1.0)+m_fKillChargeFraction);
        if (m_pOwner->ZHM3WeaponsControl::m_Flags.m_bFireWeapon && m_bKillReady)
        { if (m_fKillChargeFraction>m_fKillChargeEnd) m_fKillChargeFraction=m_fKillChargeEnd; }
        else if (m_fKillChargeFraction>1.0f)
        { m_fKillChargeFraction=0.0f; m_iState=0; }
    }
    bool ZHitmanActionChargeHit::Update()
    {
        if (m_iState==5)
        {
            if (!Movement(m_pOwner)->IsActive()) return false;
            Glacier::COLI coli; return !CheckVictimCollision(coli);
        }
        if (m_iState==3 || m_iState==6 || m_pHitAnim) return true;
        auto* nearest=static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_pOwner->m_rNearestFrontEnemy));
        m_bKillReady=false;
        if (nearest && !(m_pOwner->m_CurrentStatus&0x70000000) && CanUseKill(nearest))
        {
            Glacier::ZVector3 targetNeck,ownerNeck;
            nearest->GetIKBonePos(nearest->NeckBoneIndex(),targetNeck); nearest->GetRootPoint(targetNeck);
            m_pOwner->GetIKBonePos(m_pOwner->NeckBoneIndex(),ownerNeck); m_pOwner->GetRootPoint(ownerNeck);
            m_bKillReady=!IsOccluded(ownerNeck,targetNeck,nearest);
        }
        if (m_pOwner->ZHM3WeaponsControl::m_Flags.m_bFireWeapon && m_iState<=1)
        {
            if (m_pOwner->IsInventoryItemUseBlocked()) return false;
            if (!m_iState && m_bKillReady) m_iState=1;
            if (GetKillChargeAnimation() && m_iState==1) { UpdateKillCharge(); return true; }
            double fraction=(Glacier::g_pSysInterface->FrameTime.secs-m_StartTime.secs)*0.0009765625
                /(static_cast<double>(m_iLastFrame)*0.039999999);
            if (fraction>=1.0) fraction=1.0;
            auto* animation=GetChargeAnimation();
            m_pOwner->SetBoneFrameBlend(animation,static_cast<float>(fraction),animation->m_BlendFrames*0.039999999f,false,256);
            return true;
        }
        BeforeAttack();
        Glacier::ZVector3 from,to;
        float radius=40.0f;
        GetCheckPoints(from,to,radius); AdjustPoints(from,to,radius);
        m_pOwner->GetRootPoint(from); m_pOwner->GetRootPoint(to);
        m_fHitFraction=1.0f;
        auto* target=Sweep(from,to,radius);
        if (!target && m_bKillReady)
        {
            target=static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_pOwner->m_rNearestFrontEnemy));
            if (!target || target->GetActorState()!=1 || target->m_ActorSpeciesValue) { m_bKillReady=false; target=nullptr; }
            else m_pTarget=target;
        }
        // PC 0x615890 applies alive/species checks to kill activation, not ordinary hits.
        if (target)
        {
            Glacier::ZVector3 targetNeck,ownerNeck;
            target->GetIKBonePos(target->NeckBoneIndex(),targetNeck); target->GetRootPoint(targetNeck);
            m_pOwner->GetIKBonePos(m_pOwner->NeckBoneIndex(),ownerNeck); m_pOwner->GetRootPoint(ownerNeck);
            if (!IsOccluded(ownerNeck,targetNeck,target))
            {
                ZASSERT(target->IsDerivedFrom<Glacier::ZActor>());
                auto* level=static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
                if (level && !level->OnHitmanMayAttackCloseCombat(m_pWeapon,target)) { m_iState=4; return false; }
                const bool posture=(m_pOwner->m_CurrentStatus&0x70000000) || target->IsOnStairs();
                bool space=CheckWeaponActionSpace(*m_pOwner,false,false,false);
                const int body=static_cast<int>(target->m_eBodyPosition);
                if (body==1 || body==2) space=false;
                const bool alive=target->GetActorState()==1 && !target->m_ActorSpeciesValue;
                if (m_bKillReady && alive && !posture && !space && target==nearest && ActivateKill(target)) m_iState=5;
                else
                {
                    if (CanPlayHit())
                    {
                        auto* animation=GetHitAnimation(); m_pHitAnim=m_pOwner->ActivateAnim(animation,1);
                        const float frame=GetHitCallbackFrame(); PlayHitSound(m_lBodyPart,frame);
                        m_pHitAnim->AddCallBack(frame,Callback,0,Glacier::Animation::ActiveAnimation::CALL_ALWAYS,0);
                        LastCallback(m_pHitAnim,animation);
                        m_pOwner->m_CurrentStatus|=0x20000;
                        m_bHasAnimation=true; m_vFrom=from; m_vTo=to;
                    }
                    else PlayMiss();
                    m_iState=3;
                }
                PushCrowd(200.0f);
                return true;
            }
        }
        if (!CanPlayMiss()) { m_iState=4; return false; }
        if (auto* crowd=Glacier::ZGEOM::RefToPtr(m_rCrowd))
        {
            bool hit=false;
            for (int i=0;i<6 && !hit;++i)
            {
                for (int j=0;j<(i?2:1) && !hit;++j)
                {
                    float x=static_cast<float>(i)*10.0f; if (j) x=-x;
                    Glacier::ZVector3 end(x,m_pOwner->GetCenterHeight(),-130.0f);
                    Glacier::COLI coli; coli.lp=Glacier::ZVector3(x,m_pOwner->GetCenterHeight(),0.0f);
                    m_pOwner->GetRootPoint(end); m_pOwner->GetRootPoint(coli.lp); Glacier::vsub(coli.ln,end,coli.lp);
                    if (crowd->ChkLineColi(&coli,true)) { PushCrowd(200.0f); hit=true; }
                }
            }
        }
        PlayMiss(); m_iState=4; return true;
    }
}
