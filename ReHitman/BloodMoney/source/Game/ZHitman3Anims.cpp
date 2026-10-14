#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateContainer.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    void ZHitman3::GetAnims()
    {
        // PC 0x5EFC00. Keep the original lookup spelling, duplicates and FP fallbacks.
#define H(Field, Name) Field = GetAnimHeaderFromHandleName(Name)
        auto fallback = [](Glacier::Animation::Header* (&headers)[2]) { if (!headers[1]) headers[1] = headers[0]; };
        H(m_pAnimKnifeMiss, "/CloseCombat/Stab_01");
        H(m_pAnimKnifeKill01, "/Die/Knife_01"); H(m_pAnimKnifeKill02, "/Die/Knife_02");
        H(m_pAnimKnifeKill03, "/Die/Knife_03"); H(m_pAnimKnifeKillCostume, "/Die/Knife_Costume");
        H(m_pAnimKnifeKillSitting, "/Die/Knife_Sit"); H(m_pAnimKnifeThrowTighten, "/Weapon/UB_Throw_Knife_Tighten");
        H(m_pAnimKnifeHit01[0], "/CloseCombat/Stab_01"); H(m_pAnimKnifeHit02[0], "/CloseCombat/Stab_02");
        H(m_pAnimKnifeHold[0], "/CloseCombat/UB_Hold_Knife"); H(m_pAnimKnifeTighten[0], "/CloseCombat/UB_TightenKnife");
        H(m_pAnimKnifeHold[1], "/FirstPerson/UB_1P_Hold_Knife"); H(m_pAnimKnifeTighten[1], "/FirstPerson/UB_1P_Tighten_Knife");
        H(m_pAnimKnifeHit01[1], "/FirstPerson/UB_1P_Slash_Knife_01"); H(m_pAnimKnifeHit02[1], "/FirstPerson/UB_1P_Slash_Knife_02");
        fallback(m_pAnimKnifeHold); fallback(m_pAnimKnifeTighten); fallback(m_pAnimKnifeHit01); fallback(m_pAnimKnifeHit02);
        H(m_pAnimHedgeCutterTighten[0], "/CloseCombat/UB_Tighten_HedgeCutter"); H(m_pAnimHedgeCutterHit[0], "/CloseCombat/Stab_HedgeCutter");
        H(m_pAnimHedgeCutterHold[0], "/CloseCombat/UB_HoldHedgeCutter"); H(m_pAnimHedgeCutterMiss, "/CloseCombat/UB_Miss_HedgeCutter");
        H(m_pAnimHedgeCutterTightenBehind, "/CloseCombat/UB_Tighten_HedgeCutter_Behind"); H(m_pAnimHedgeCutterKill, "/CloseCombat/Stab_HedgeCutter_Behind");
        H(m_pAnimHedgeCutterTighten[1], "/FirstPerson/UB_1P_Tighten_Hedge"); H(m_pAnimHedgeCutterHit[1], "/FirstPerson/UB_1P_Stab_Hedge");
        H(m_pAnimHedgeCutterHold[1], "/FirstPerson/UB_1P_Hold_Hedge");
        fallback(m_pAnimHedgeCutterTighten); fallback(m_pAnimHedgeCutterHit); fallback(m_pAnimHedgeCutterHold);
        H(m_pAnimPickAxeHit[0], "/CloseCombat/Swing_Pickaxe"); H(m_pAnimPickAxeTighten[0], "/CloseCombat/UB_Tighten_baseballbat");
        H(m_pAnimPickAxeHold[0], "/CloseCombat/UB_Hold_Baseballbat"); H(m_pAnimPickAxeKill, "/CloseCombat/Swing_Pickaxe_Behind");
        H(m_pAnimPickAxeTighten[1], "/FirstPerson/UB_1P_Tighten_BBat"); H(m_pAnimPickAxeHit[1], "/FirstPerson/UB_1P_Swing_Pickaxe");
        H(m_pAnimPickAxeHold[1], "/FirstPerson/UB_1P_Hold_BBat");
        fallback(m_pAnimPickAxeHold); fallback(m_pAnimPickAxeTighten); fallback(m_pAnimPickAxeHit);
        H(m_pAnimFireExtinguisherTighten[0], "/CloseCombat/UB_Tighten_FireExtinguisher");
        H(m_pAnimFireExtinguisherHit[0], "/CloseCombat/Swing_FireExtinguisher"); H(m_pAnimFireExtinguisherHold[0], "/CloseCombat/UB_Hold_Fireextinguisher");
        H(m_pAnimFireExtinguisherKill, "/CloseCombat/Swing_FireExtinguisher_Behind"); H(m_pAnimFireExtinguisherTighten[1], "/FirstPerson/UB_1P_Tighten_FireExtinguisher");
        H(m_pAnimFireExtinguisherHit[1], "/FirstPerson/UB_1P_Swing_FireExtinguisher"); H(m_pAnimFireExtinguisherHold[1], "/FirstPerson/UB_1P_Hold_FireExtinguisher");
        fallback(m_pAnimFireExtinguisherTighten); fallback(m_pAnimFireExtinguisherHit); fallback(m_pAnimFireExtinguisherHold);
        H(m_pAnimBaseballBatTighten[0], "/CloseCombat/UB_Tighten_baseballbat"); H(m_pAnimBaseballBatHit[0], "/CloseCombat/Swing_baseballbat");
        H(m_pAnimUBBaseballBatHold[0], "/CloseCombat/UB_Hold_Baseballbat"); H(m_pAnimBaseballBatKill, "/CloseCombat/Swing_Bat_Behind");
        H(m_pAnimBaseballBatTighten[1], "/FirstPerson/UB_1P_Tighten_BBat"); H(m_pAnimBaseballBatHit[1], "/FirstPerson/UB_1P_Swing_BBat");
        H(m_pAnimUBBaseballBatHold[1], "/FirstPerson/UB_1P_Hold_BBat");
        fallback(m_pAnimBaseballBatTighten); fallback(m_pAnimBaseballBatHit); fallback(m_pAnimUBBaseballBatHold);
        H(m_pAnimPitchforkKill, "/CloseCombat/Stab_Pitchfork_Behind"); H(m_pAnimPitchforkTighten[0], "/CloseCombat/UB_Tighten_Pitchfork");
        H(m_pAnimPitchforkHit[0], "/CloseCombat/Stab_Pitchfork"); H(m_pAnimPitchforkHold[0], "/CloseCombat/UB_Hold_Pitchfork");
        H(m_pAnimPitchforkTighten[1], "/FirstPerson/UB_1P_Tighten_PitchF"); H(m_pAnimPitchforkHit[1], "/FirstPerson/UB_1P_Stab_PitchF");
        H(m_pAnimPitchforkHold[1], "/FirstPerson/UB_1P_Hold_PitchF");
        fallback(m_pAnimPitchforkTighten); fallback(m_pAnimPitchforkHit); fallback(m_pAnimPitchforkHold);
        H(m_pAnimStunGunTightenBehind, "/CloseCombat/UB_Tighten_Stungun_Behind"); H(m_pAnimStungunKill, "/CloseCombat/Stab_Stungun_Behind");
        H(m_pAnimStungunTighten[0], "/CloseCombat/UB_Tighten_Stungun"); H(m_pAnimStungunHit[0], "/CloseCombat/Stab_Stungun");
        H(m_pAnimHoldStunGun[0], "/CloseCombat/UB_Hold_Stungun"); H(m_pAnimStungunTighten[1], "/FirstPerson/UB_1P_Tighten_Stun");
        H(m_pAnimStungunHit[1], "/FirstPerson/UB_1P_Stab_Stun"); H(m_pAnimHoldStunGun[1], "/FirstPerson/UB_1P_Hold_Stun");
        fallback(m_pAnimStungunTighten); fallback(m_pAnimStungunHit); fallback(m_pAnimHoldStunGun);
        H(m_pAnimHammerTighten[0], "/CloseCombat/UB_Tighten_Hammer"); H(m_pAnimHammerHit[0], "/CloseCombat/Swing_Hammer");
        H(m_pAnimHammerHold[0], "/CloseCombat/UB_Hold_Hammer"); H(m_pAnimHammerKill, "/CloseCombat/Swing_Hammer_Behind");
        H(m_pAnimHammerTighten[1], "/FirstPerson/UB_1P_Tighten_Hammer"); H(m_pAnimHammerHit[1], "/FirstPerson/UB_1P_Swing_Hammer");
        H(m_pAnimHammerHold[1], "/FirstPerson/UB_1P_Hold_Hammer");
        fallback(m_pAnimHammerTighten); fallback(m_pAnimHammerHit); fallback(m_pAnimHammerHold);
        H(m_pAnimSyringeHold[0], "/CloseCombat/UB_HoldSyringe"); H(m_pAnimSyringeHold[1], "/FirstPerson/UB_1P_Hold_Syringe"); fallback(m_pAnimSyringeHold);
        H(m_pAnimScrewdriverTightenBehind, "/CloseCombat/UB_Tighten_Screwdriver_Behind"); H(m_pAnimScrewdriverKill, "/CloseCombat/Stab_Screwdriver_Behind");
        H(m_pAnimScrewdriverTighten[0], "/CloseCombat/UB_Tighten_Scredriver"); H(m_pAnimScrewdriverHit[0], "/CloseCombat/Stab_Screwdriver");
        H(m_pAnimScrewdriverHold[0], "/CloseCombat/UB_Hold_Screwdriver"); H(m_pAnimScrewdriverTighten[1], "/FirstPerson/UB_1P_Tighten_ScrewDriver");
        H(m_pAnimScrewdriverHit[1], "/FirstPerson/UB_1P_Stab_ScrewDriver"); H(m_pAnimScrewdriverHold[1], "/FirstPerson/UB_1P_Hold_ScrewDriver");
        fallback(m_pAnimScrewdriverHold); fallback(m_pAnimScrewdriverHit); fallback(m_pAnimScrewdriverTighten);
        H(m_pAnimShovelKill, "/CloseCombat/Swing_Shovel_behind"); H(m_pAnimShovelTighten[0], "/CloseCombat/UB_Thighten_Shovel");
        H(m_pAnimShovelHit[0], "/CloseCombat/Swing_Shovel"); H(m_pAnimShovelHold[0], "/CloseCombat/UB_Hold_Shovel");
        H(m_pAnimShovelTighten[1], "/FirstPerson/UB_1P_Tighten_Shovel"); H(m_pAnimShovelHit[1], "/FirstPerson/UB_1P_Swing_Shovel");
        H(m_pAnimShovelHold[1], "/FirstPerson/UB_1P_Hold_Shovel");
        fallback(m_pAnimShovelTighten); fallback(m_pAnimShovelHit); fallback(m_pAnimShovelHold);
        H(m_pAnimCaneSwordTighten, "/CloseCombat/UB_Tighten_Sword"); H(m_pAnimCaneSwordHit, "/CloseCombat/Swing_Sword");
        H(m_pAnimCaneSwordHold, "/CloseCombat/UB_Hold_Sword"); H(m_pAnimCaneSwordKill, "/CloseCombat/Stab_Sword_Behind");
        H(m_pAnimStunFront, "/CloseCombat/Pacify_Front_01"); H(m_pAnimDisarmTakeGun, "/CloseCombat/Pacify_Front_Take_Gun01");
        H(m_pAnimDisarmTakeGunFast, "/CloseCombat/UB_Pacify_Front_Take_Gun");
        m_pAnimStabAxe = GetAnim("Stab_Axe"); m_pAnimUpperBodyMissAxe = GetAnim("UB_Miss_Axe");
        m_pAnimUpperBodyUseClub = GetAnim("Ub_Tighten_Club"); m_pAnimUpperBodyHitClub = GetAnim("Ub_Swing_Club");
        H(m_pAnimDieSequence, "/Die/Die"); H(m_pAnimGarrot_01, "/Die/Garotte_01"); H(m_pAnimGarrot_02, "/Die/Garotte_02");
        H(m_pAnimGarrot_03, "/Die/Garotte_03"); H(m_pAnimGarrot_Costume, "/Die/Garotte_Costume"); H(m_pAnimGarrot_Chair, "/Die/Garotte_Sit");
        H(m_pAnimUpperBodyUseGarrot, "/CloseCombat/UB_TightenGarrot"); H(m_pAnimStrangleQuick, "/Die/Garotte_Quick");
        H(m_pAnimStrangleQuickHigh, "/Die/Garotte_Quick_High");
        m_pAnimUpperBodyMissGarrot = m_pAnimUpperBodyUseGarrot; m_pAnimUpperBodyTightenGarrot01 = m_pAnimUpperBodyUseGarrot;
        H(m_pAnimUpperBodyTightenGarrotCrouch, "/CloseCombat/UB_Tighten_Garrot_Crouch");
        H(m_pAnimPoisonActor, "/Die/Syringe"); H(m_pAnimPoisonActorCostume, "/Die/Syringe_Costume"); H(m_pAnimPoisonActorQuick, "/Die/Syringe_Quick");
        H(m_pAnimPoisonActorChair, "/Die/Syringe_Sit"); H(m_pAnimPoisonActorBed, "/Hero_Generic/Poison_Bed");
        H(m_pAnimPoisonItemGround, "/Hero_Generic/Poison_Ground"); H(m_pAnimPoisonItemTable, "/Hero_Generic/Poison");
        H(m_pAnimPoisonItem100cm, "/Hero_Generic/Poison_100"); H(m_pAnimPoisonItem120cm, "/Hero_Generic/Poison_120");
        H(m_pAnimDisarm_Gun, "/_Special/Disarm_Hm_2Gun"); H(m_pAnimDisarm_DualGun, "/_Special/Disarm_Hm_2Gun"); H(m_pAnimDisarm_Riffle, "/_Special/Disarm_Hm_2Gun");
        m_pAnimFirstPersonAimRifle = GetAnim("UB_Aim_Rifle_1P"); m_pAnimFirstPersonAimGun = GetAnim("UB_Aim_Gun_1P"); m_pAnimFirstPersonAim2Guns = GetAnim("UB_Aim*Guns_1P");
        H(m_pAnimHoldSuitcase, "/UB/UB_Hold_Suitcase"); H(m_pAnimHoldSuitcaseReload, "/UB/UB_Hold_Suitcase"); H(m_pAnimHoldSuitcaseRun, "/UB/UB_Hold_Suitcase");
        H(m_pAnimHoldSuitcaseDrainPipe, "/Climb/Pipe_Up_UB_Suitcase"); H(m_pAnimSuitcaseRetrieve, "/Weapon/Retrieve_SniperRifle");
        H(m_pAnimSuitcasePack, "/Weapon/Pack_Sniper"); H(m_pAnimHoldSuitcaseCrouch, "/Crouch/UB_Crouch_HoldSuitcase");
        H(m_pAnimHoldSuitcaseSneak, "/Sneak/UB_Sneak_Forward_Suitcase"); m_pAnimDragBodyLeftHand = GetAnim("UB_drag_body_left_hand");
        H(m_pAnimStartDragBody, "/Drag/PickUpBody"); H(m_pAnimPush, "/CloseCombat/Push");
        H(m_pAnimHumanShieldGrab, "/Human_Shield/Grab"); H(m_pAnimHumanShieldRelease, "/Human_Shield/KnockOut");
        m_pAnimHumanShieldLeftArmPose = GetAnim("UB_Human_Shield"); H(m_pAnimAimAnimHumanShield, "/Human_Shield/UB_Shield_Aim_Hold");
        m_pAnimAimAnimHumanShieldRecoil = GetAnimHeaderFromVariation(GetAnimVariationHandle("/Human_Shield/UB_Shield_Recoil"),
            static_cast<uint8_t>(m_iAnimVariationFlags), Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        H(m_pAnimThrow, "/Weapon/UB_Throw_Item_Release_Straight"); H(m_pAnimThrowLow, "/Weapon/UB_Throw_Item_Release_Down");
        H(m_pAnimThrowTighten, "/Weapon/UB_Throw_Item_Tighten"); H(m_pAnimThrowTightenBigRightHand, "/Weapon/UB_Tighten_R_Hand");
        H(m_pAnimThrowSuitcaseTighten, "/Weapon/UB_Tighten_Suitcase"); H(m_pAnimThrowSuitcase, "/Weapon/Throw_Suitcase_Straight");
        H(m_pAnimTurnRight, "/Turn/Right_90"); H(m_pAnimTurnLeft, "/Turn/Left_90");
        H(m_pAnimHoldGunBehind, "/UB/UB_Hold_Gun_Behind"); H(m_pAnimHoldGunFront, "/UB/UB_Hold_Gun_Front"); H(m_pAnimHoldGunSide, "/UB/UB_Hold_Gun_Side");
        H(m_pAnimHoldKnifeBehind, "/UB/UB_Hide_Knife_Behind"); H(m_pAnimHoldKnifeFront, "/UB/UB_Hide_Knife_Front"); H(m_pAnimHoldKnifeSide, "/UB/UB_Hide_Knife_Side");
        H(m_pAnimTransKnifeBehindToSide, "/UB/UB_Hide_Side_Behind"); H(m_pAnimTransKnifeFrontToSide, "/UB/UB_Hide_Front_Side");
        H(m_pAnimHolsterGunSuitcase, "/Weapon/PutGun_Right_Suitcase"); H(m_pAnimPullItemRightSuitcase, "/Weapon/PullGun_Right_Suitcase");
        m_pPullItemRight = GetAnimHeaderFromVariation(GetAnimVariationHandle("/Weapon/PullGun_Right"),
            static_cast<uint8_t>(m_iAnimVariationFlags), Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        m_pReloadPumpgun.iIndex = -1;
        H(m_pAnimChangeClothes, "/Movement/Ambient/ChangeClothes"); H(m_pAnimPickLockStart, "/Hero_Generic/PickLockStart");
        H(m_pAnimPickLockStartSuitcase, "/Hero_Generic/PickLockStart_Suitcase"); H(m_pAnimPickLockLoop, "/Hero_Generic/PickLockLoop");
        H(m_pAnimPickLockEnd, "/Hero_Generic/PickLockStop"); H(m_pAnimPickLockEndSuitcase, "/Hero_Generic/PickLockStop_Suitcase");
        H(m_pAnimUseKeycard, "/Hero_Generic/Swipe_KeyCard"); H(m_pAnimClimbHatch, "/Climb/Wall230_Up");
        H(m_pAnimStartStrangleInElev, "/Die/Die_Elevator"); H(m_pAnimUseSwitch, "/Hero_Generic/PushButtonLeft"); H(m_pAnimUseFirealarm, "/Hero_Generic/Pull_Lever");
        H(m_pAnimJumpBalcony, "/Hero_Generic/JumpBalcony"); H(m_pSedateCIAAgent, "/_Special/HmKillAgent");
        H(m_pPutDownSuitcase, "/Hero_Generic/PutDown_Suitcase"); H(m_pPickupSuitcaseLeft, "/PickPut/PickUp_Suitcase_Ground");
        H(m_pPickupSuitcaseRight, "/PickPut/PickUp_Suitcase_From_Right"); H(m_pReviveCIAAgent, "/_Special/CIA_WakeUp");
        H(m_pDropWeigth, "/_Special/Drop_Weight"); H(m_pBreakUtilBox, "/Hero_Generic/BreakSatBox"); H(m_pAnimHMUnlockDoor, "/Hero_Generic/Unlock_Door");
        H(m_pPickUpBox, "/PickPut/PickUp_Box"); H(m_pPickUpBox75, "/PickPut/PickUp_Box_75"); H(m_pPutDownBox, "/PickPut/PutDown_Box");
        H(m_pPickUpBurgers, "/_Special/Burger_Plate_Up"); H(m_pPutDownBurgers, "/_Special/Burger_Plade_Down");
        H(m_pBoxFromElevator, "/_Special/Crate_From_Elevator"); H(m_pBoxToElevator, "/_Special/Crate_To_Elevator");
        m_pReloadRevolverRight = GetAnimVariationHandle("/Reload/Hardballer"); m_pReloadPistolRight = GetAnimVariationHandle("/Reload/Hardballer");
        m_pReloadSubMachineGunRight = GetAnimVariationHandle("/Reload/Mp5");
        H(m_pAnimUpperBodyHoldRifle, "/Weapon/UB_HoldRifle"); H(m_pAnimUpperBodyHoldGun, "/Weapon/UB_HoldGun");
        m_pAnimUpperBodyHold2Guns = nullptr; // PC explicitly clears the unused two-gun hold header.
        H(m_pAnimUpperBodyHoldRifleLefthand, "/Weapon/UB_Hold_Rifle_Left"); H(m_pAnimUpperBodyHoldMP5, "/Weapon/UB_HoldSMG");
        H(m_pAnimUpperBodyHoldSMGHorizontalHandle, "/Weapon/UB_Hold_SMG_HorizontalHandle"); m_pAnimUpperBodyHoldCase = GetAnim("UB_Hold_Case");
        H(m_pAnimUpperBodyHoldFN2000, "/Weapon/UB_Hold_FN2000"); H(m_pAnim1StHoldCustomSMGNoUpgrade, "/FirstPerson/UB_1P_Hold_MP5");
        H(m_pAnim1StRecoilCustomSMGNoUpgrade, "/FirstPerson/UB_1P_Recoil_Mp5"); H(m_pAnim1StHoldCustomAssaultUpgrade, "/FirstPerson/UB_1P_Hold_Custom_SMg");
        H(m_pAnim1StRecoilCustomAssaultUpgrade, "/FirstPerson/UB_1P_Recoil_CusSMG");
        H(m_pHoldCrate, "/UB/UB_Hold_Crate"); H(m_pHoldCake, "/UB/UB_Hold_Tray"); H(m_pHoldToolBox, "/UB/UB_Hold_Toolbox"); H(m_pHoldTray, "/UB/UB_Hold_Tray");
        H(m_pHoldBottle, "/UB/UB_Hold_Glass"); H(m_pHoldGlass, "/UB/UB_Hold_Bottle"); H(m_pHoldBible, "/_Special/UB_Carry_Bible");
        H(m_pHoldMobile, "/UB/UB_Hold_Mobile"); H(m_pHoldBinoculars, "/FirstPerson/UB_1P_Hold_Binoculars"); H(m_pHoldSausage, "/UB/UB_Hold_Sausage");
        m_pAnimUpperBodyCarryBody = GetAnim("UB_Hold_Pizza"); H(m_pAnimDisposeBody1, "/Carry/Dispose"); H(m_pAnimDisposeBody2, "/Carry/Dispose_02");
        m_pAnimHideBodyInBed = nullptr;
        auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking.GetCurrentLevelNum() == 12 || !linking.IsGameInProgress()) H(m_pAnimDisposeBodyTable, "/Throw_Body/Throw_75cm");
        H(m_pAnimPickupDeadBody, "/Carry/Lift"); H(m_pAnimDisposeBody, "/Throw_Body/Throw_Dumpster"); H(m_pStandDoNothing, "/Movement/Ambient/Do_Nothing");
        H(m_pTriggerBombAnim, "/Weapon/UB_Trigger_Bomb"); H(m_pDualWeaponAimAnim, "/FirstPerson/UB_1P_Hold_Dual_HardB");
        H(m_pDualWeaponRecoilAnim, "/FirstPerson/UB_1P_Recoil_Dual_HardB"); H(m_pPackRifle, "/Weapon/Pack_Flightcase"); H(m_pUnPackRifle, "/Weapon/Unpack_Flightcase");
        m_pPickupItemLeft = GetAnimVariationHandle("/PickPut/Left"); m_pPickupItemRight = GetAnimVariationHandle("/PickPut/Right");
        H(m_pOpenGasAnim, "/_Special/Open_Gas"); H(m_pLaptopAnim, "/_Special/Use_Laptop"); H(m_pHMPhoning, "/_Special/Hitman_Phone_Diana");
        H(m_pPourFluidOnDevice, "/_Special/Barbecue"); H(m_pPoisonBottle, "/_Special/Poison_Martini");
        m_pSwapItems = GetAnimVariationHandle("/Transitions/UB_Shift_L_to_R_Hand");
        H(m_pAnimUBStrechArmWhileAiming, "/UB/UB_ShootPose_LeftArm"); H(m_pAnim1StCHBSingleRecoilAuto, "/FirstPerson/UB_1P_Recoil_CusHardB_Auto");
        H(m_pAnim1StCHBDualRecoilAuto, "/FirstPerson/UB_1P_Recoil_DualHardB_Auto");
#undef H
        StoreUBHoldAnims();
    }

    void ZHitman3::StoreUBHoldAnims()
    {
        // PC 0x5FDB50: append all eighteen entries, including the duplicate rifle hold.
        Glacier::Animation::Header* headers[]{m_pAnimUpperBodyHoldRifle, m_pAnimHoldSuitcase,
            m_pAnimHoldSuitcaseRun, m_pAnimUpperBodyHoldRifleLefthand, m_pAnimUpperBodyHoldRifle,
            m_pAnimUpperBodyHoldGun, m_pAnimUpperBodyHold2Guns, m_pAnimUpperBodyHoldCase,
            m_pHoldToolBox, m_pHoldCrate, m_pHoldCake, m_pHoldTray, m_pHoldBottle, m_pHoldGlass,
            m_pHoldBible, m_pHoldMobile, m_pHoldBinoculars, m_pHoldSausage};
        for (auto* header : headers) m_UBAnimArray.Add(header);
        MapUBHoldAnimsToIdx();
    }
    void ZHitman3::MapUBHoldAnimsToIdx()
    {
        auto& templates = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_ItemTemplates;
        for (uint32_t i = 0; i < templates.Count(); ++i)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(templates.GetRefNr(i));
            if (!geom) continue;
            const char* normal;
            const char* run;
            int* normalIndex;
            int* runIndex;
            if (geom->IsDerivedFrom<ZHM3ItemTemplate>())
            {
                auto* item = static_cast<ZHM3ItemTemplate*>(geom);
                normal = item->m_szHM3NormalHoldAnim.c_str(); run = item->m_szHM3RunHoldAnim.c_str();
                normalIndex = &item->m_nHM3NormalHoldAnimIdx; runIndex = &item->m_nHM3RunHoldAnimIdx;
            }
            else if (geom->IsDerivedFrom<ZHM3ItemTemplateContainer>())
            {
                auto* item = static_cast<ZHM3ItemTemplateContainer*>(geom);
                normal = item->m_szHM3NormalHoldAnim.c_str(); run = item->m_szHM3RunHoldAnim.c_str();
                normalIndex = &item->m_nHM3NormalHoldAnimIdx; runIndex = &item->m_nHM3RunHoldAnimIdx;
            }
            else continue;
            if ((normal && !*normal) || (run && !*run) || (!normal && !run)) continue;
            auto* normalHeader = GetAnimHeaderFromHandleName(normal);
            auto* runHeader = GetAnimHeaderFromHandleName(run);
            for (uint32_t j = 0; j < m_UBAnimArray.Count(); ++j)
            {
                auto* header = m_UBAnimArray[j];
                if (!header) continue;
                if (normalHeader && _stricmp(header->m_Name, normalHeader->m_Name) == 0) *normalIndex = j;
                if (runHeader && _stricmp(header->m_Name, runHeader->m_Name) == 0) *runIndex = j;
            }
        }
    }
    void ZHitman3::GetItemAssignedUBAnim(Glacier::ZItem* item, Glacier::Animation::Header** headers, unsigned int*, float*)
    {
        // PC 0x5F78B0 never writes the index/blend outputs and returns void.
        if (item->IsDerivedFrom<ZHM3Item>())
        {
            auto* itemTemplate = static_cast<ZHM3ItemTemplate*>(item->GetItemTemplate());
            if (itemTemplate->m_nHM3NormalHoldAnimIdx >= 0) headers[0] = m_UBAnimArray[itemTemplate->m_nHM3NormalHoldAnimIdx];
            if (itemTemplate->m_nHM3RunHoldAnimIdx >= 0) headers[1] = m_UBAnimArray[itemTemplate->m_nHM3RunHoldAnimIdx];
        }
        else if (item->IsDerivedFrom<ZHM3ItemContainer>())
        {
            auto* itemTemplate = static_cast<ZHM3ItemTemplateContainer*>(item->GetItemTemplate());
            if (itemTemplate->m_nHM3NormalHoldAnimIdx >= 0) headers[0] = m_UBAnimArray[itemTemplate->m_nHM3NormalHoldAnimIdx];
            if (itemTemplate->m_nHM3RunHoldAnimIdx >= 0) headers[1] = m_UBAnimArray[itemTemplate->m_nHM3RunHoldAnimIdx];
        }
    }
}
