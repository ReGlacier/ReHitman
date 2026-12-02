#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZTriggerLine.h>
#include <BloodMoney/Game/ZItemUpgradeSelector.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChargeHit.h>
#include <BloodMoney/Game/Actions/ZHitmanActionStrangulate.h>
#include <BloodMoney/Game/Actions/ZHitmanActionSyringe.h>
#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        STATIC_GLOBAL_VAR(int32_t, EnableBombTriggerLine, 0x9B0E98, {});
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name,0,__FILE__,__LINE__); }
    }
    void ZHitman3::StartActionMelee(EHM3ItemType type)
    {
        if (CurrentLnkActionId()) return;
        SlipLeftHandItem(false);
        if (m_CurrentStatus&0x800) ControlDrop(nullptr);
        uint32_t id=0;
        Glacier::Animation::Header* tighten[2];
        Glacier::Animation::Header* hit[2];
        Glacier::Animation::Header* hold[2];
        const auto pair=[](Glacier::Animation::Header* (&out)[2],Glacier::Animation::Header* const (&in)[2])
        { out[0]=in[0]; out[1]=in[1]; };
        switch (static_cast<int>(type))
        {
        case 40: case 41: case 42: case 60: case 188: case 200:
        {
            const uint32_t previous=m_iKnifeCount++;
            if (m_iKnifeCount>1) m_iKnifeCount=0;
            id=0x10000010; pair(tighten,m_pAnimKnifeTighten);
            if (!previous) pair(hit,m_pAnimKnifeHit02); else pair(hit,m_pAnimKnifeHit01);
            pair(hold,hit); break;
        }
        case 55: case 317:
            id=0x10000011; pair(tighten,m_pAnimHedgeCutterTighten); pair(hit,m_pAnimHedgeCutterHit);
            hold[0]=hold[1]=m_pAnimHedgeCutterMiss; break;
        case 46: case 318:
            id=0x10000015; pair(tighten,m_pAnimPickAxeTighten); pair(hit,m_pAnimPickAxeHit); pair(hold,hit); break;
        case 39: case 314:
            id=0x10000016; pair(tighten,m_pAnimFireExtinguisherTighten); pair(hit,m_pAnimFireExtinguisherHit); pair(hold,hit); break;
        case 37: case 313:
            id=0x10000017; pair(tighten,m_pAnimBaseballBatTighten); pair(hit,m_pAnimBaseballBatHit); pair(hold,hit); break;
        case 56:
            id=0x10000018; pair(tighten,m_pAnimPitchforkTighten); pair(hit,m_pAnimPitchforkHit); pair(hold,hit); break;
        case 47:
            id=0x1000002B; pair(tighten,m_pAnimStungunTighten); pair(hit,m_pAnimStungunHit); pair(hold,hit); break;
        case 48:
            id=0x10000045; tighten[0]=tighten[1]=m_pAnimCaneSwordTighten; hit[0]=hit[1]=m_pAnimCaneSwordHit; pair(hold,hit); break;
        case 201: case 316:
            id=0x10000029; pair(tighten,m_pAnimHammerTighten); pair(hit,m_pAnimHammerHit); pair(hold,hit); break;
        case 202: case 315:
            id=0x10000040; pair(tighten,m_pAnimShovelTighten); pair(hit,m_pAnimShovelHit); pair(hold,hit); break;
        case 235: case 319:
            id=0x1000002F; pair(tighten,m_pAnimScrewdriverTighten); pair(hit,m_pAnimScrewdriverHit); pair(hold,hit); break;
        default: return;
        }
        auto* action=static_cast<ZHitmanActionChargeHit*>(CreateLnkAction(id));
        ZASSERT(action);
        action->SetTighten(tighten[0],tighten[1]); action->SetHit(hit[0],hit[1]); action->SetHold(hold[0],hold[1]);
        RunLnkAction(action);
    }
    void ZHitman3::StartActionUseSpecialWeapon(ZHM3ItemWeapon* weapon,ZHM3Actor* target)
    {
        if (CurrentLnkActionId() || GetActiveMovementType()==20) return;
        if (GetLHandItem())
        {
            if (static_cast<int>(GetLHandItem()->GetItemTemplate()->GetItemSize())==1) SlipLeftHandItem(true);
            else EmptyLHand(false,true);
        }
        if (m_CurrentStatus&0x800) ControlDrop(nullptr);
        const int type=static_cast<int>(weapon->GetHM3ItemType());
        if (type==38)
        {
            auto* action=ZUniMemory::New<ZHitmanActionStrangulate>(this,
                static_cast<ZHM3ItemTemplateWeapon*>(weapon->GetItemTemplate()));
            action->m_pAnimation=m_pAnimGarrot_01;
            action->m_pTighten=m_pAnimUpperBodyTightenGarrot01;
            action->m_pCrouchTighten=m_pAnimUpperBodyTightenGarrotCrouch;
            action->m_pMiss=m_pAnimUpperBodyMissGarrot;
            RunLnkAction(action);
        }
        else if (type==51 || type==52 || type==53 || type==54 || type==115)
        {
            ZASSERT(target);
            RunLnkAction(ZUniMemory::New<ZHitmanActionSyringe>(this,weapon,target));
        }
    }
    void ZHitman3::StartActionInjectItem(ZHM3ItemWeapon* weapon,ZHM3Item* target,float height)
    {
        auto* level=static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        if (!level || level->CanHMSyringeItem(target,weapon))
            RunLnkAction(ZUniMemory::New<ZHitmanActionSyringe>(this,weapon,target,height));
    }
    void ZHitman3::StartActionPlaceBomb(ZHM3ItemWeapon* weapon)
    {
        if (CurrentLnkActionId()) return;
        auto position=m_pSegAimColi->m_vColiPos;
        auto direction=m_pSegAimColi->m_vColiNormal;
        Glacier::ZMat3x3 matrix;
        matrix.XAxis()=direction; Glacier::vnorm(matrix.XAxis()); Glacier::createmat(matrix,matrix.XAxis(),nullptr);
        if (EnableBombTriggerLine && std::fabs(matrix.XAxis().y)<0.1f)
        {
            Glacier::COLI coli;
            Glacier::vaddscalar(coli.lp,position,matrix.XAxis(),5.0f);
            Glacier::vscalar(coli.ln,matrix.XAxis(),500.0f);
            Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(&coli,Glacier::GT_StdObjs,2,0x200002,true,false);
            auto* trigger=static_cast<ZTriggerLine*>(weapon->AddEvent("ZGEOM_TriggerLine"));
            Glacier::vscalar(coli.ln,coli.t); trigger->SetLine(position,coli.ln);
            trigger->m_rTarget.m_Value=weapon->GetRef(); trigger->m_Message=Message("HM3ExplodeBombNoDelay");
        }
        auto* action=static_cast<ZHitmanActionPlaceItemToPos*>(CreateLnkAction(0x10000026));
        if (action)
        {
            static_cast<ZHM3ItemBomb*>(weapon)->SetPlaceBombActionGeom(m_pLastPlaceBombGeom);
            action->m_pItem=GetRHandItem(); action->m_mDestination=matrix; action->m_vDestination=position;
            action->m_bUseDestination=true; action->m_bEnablePickup=true;
            RunLnkAction(action);
        }
    }
    void ZHitman3::StartActionActivateRemoteBomb()
    {
        if (CurrentLnkActionId()) return;
        if (m_pTriggerBombAnim)
        { m_ttLastAttackTime=Glacier::g_pSysInterface->FrameTime; ActivateAnim(m_pTriggerBombAnim,1); }
        float range=2500.0f;
        sSuitcaseItem remote;
        auto& game=*static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game.m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3RemoteControl,remote) && (remote.m_lUpgradeMask&0x10)) range=5000.0f;
        for (uint32_t i=0;i<m_PlantedBombs.Count();++i)
        {
            auto* bomb=*m_PlantedBombs.Get(i);
            ZASSERT(bomb && bomb->IsDerivedFrom<ZHM3ItemBomb>());
            auto position=bomb->BaseGeom()->m_vCen;
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 origin;
            if (auto* actor=Glacier::geom_cast<ZHM3Actor>(bomb->GetItemOwner()))
            {
                if (actor->GetLHandItem()==bomb || actor->GetRHandItem()==bomb) bomb->GetItemRootTM(matrix,origin);
                else actor->GetRootTM(matrix,origin);
            }
            else bomb->GetItemRootTM(matrix,origin);
            Glacier::vmmul(position,position,matrix); Glacier::vadd(position,origin); GetLocalPoint(position);
            if (position.Length()<=range)
            {
                SendCommandRecursive(bomb->GetRef(),Message("HM3ExplodeBomb"),nullptr);
                m_PlantedBombs.Remove(i); return;
            }
            if (game.m_OSD) game.m_OSD->AddInfo("AllLevels/Info/BombDistance",true);
        }
    }
    void ZHM3WeaponsControl::AddRecoil(Glacier::ZVector2& result,const Glacier::ZVector2& scale)
    {
        const bool suppress=(m_pHitman->m_CurrentStatusExtended&0x400)!=0;
        const auto accumulate=[&](Glacier::ZItem* item)
        {
            if (auto* weapon=Glacier::geom_cast<ZHM3ItemWeapon>(item))
            {
                Glacier::ZVector2 recoil; weapon->GetRecoil(recoil);
                if (suppress) recoil=Glacier::ZVector2(0.0f,0.0f);
                result.x+=recoil.x*scale.x; result.y+=recoil.y*scale.y;
            }
        };
        accumulate(m_pHitman->GetRHandItem()); accumulate(m_pHitman->GetLHandItem());
    }
}
