#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Game/ZHitman3AutoAim.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(Glacier::ZVector3, g_PelvisUpDown, 0x008019A4,
        Glacier::ZVector3(-35.0f, -10.0f, 4.0f));
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(bool, g_AutoCrouchWhenTighteningFiberWire, 0x007F50AA, true);
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(Glacier::ZMSGID, g_msgHitmanAboutToDie, 0x009B0E78, 0);

    // PC 0x5F9CF0. Called once by the constructor; the three allocations are Hitman-owned.
    void ZHitman3::Initialize()
    {
        m_bFootStepSoundsEnabled = true;
        m_bFootStepEventsEnabled = true;
        m_lFootStepEvent = 8;
        m_fPelvisUpDown = g_PelvisUpDown;
        m_DontAnimateAttachers = 0;

        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        m_msgProjectileHit = engine->RegisterZMsg("ProjectileHit", 0, __FILE__, __LINE__);
        m_msgBite = engine->RegisterZMsg("BiteAttack", 0, __FILE__, __LINE__);
        m_msgDoorLocked = engine->RegisterZMsg("DoorLocked", 0, __FILE__, __LINE__);
        m_msgOperateObject = engine->RegisterZMsg("MSG_OPERATEOBJECT", 0, __FILE__, __LINE__);
        m_msgReloadWeapon = engine->RegisterZMsg("MSG_RELOADWEAPON", 0, __FILE__, __LINE__);
        m_msgCanOperateObject = engine->RegisterZMsg("CanOperateObject", 0, __FILE__, __LINE__);
        m_msgAction_GetActionList = engine->RegisterZMsg("Action_GetActionList", 0, __FILE__, __LINE__);
        m_msgRequestKeyholePos = engine->RegisterZMsg("MSG_REQUESTKEYHOLEPOS", 0, __FILE__, __LINE__);
        m_msgPickLockReqeust = engine->RegisterZMsg("MSG_PICKLOCKREQUEST", 0, __FILE__, __LINE__);
        m_msgGetCombineWithItemTemplate = engine->RegisterZMsg("GetCombineWithItem", 0, __FILE__, __LINE__);
        m_msgCombineItems = engine->RegisterZMsg("CombineItems", 0, __FILE__, __LINE__);
        m_msgRequestDeltaY = engine->RegisterZMsg("RequestDeltaY", 0, __FILE__, __LINE__);
        m_msgForceDie = engine->RegisterZMsg("ForceDie", 0, __FILE__, __LINE__);
        m_msgActivateObject = engine->RegisterZMsg("ActivateObject", 0, __FILE__, __LINE__);
        m_msgGrab = engine->RegisterZMsg("Grab", 0, __FILE__, __LINE__);
        m_msgRelease = engine->RegisterZMsg("Release", 0, __FILE__, __LINE__);
        g_msgHitmanAboutToDie = engine->RegisterZMsg("HitmanAboutToDie", 0, __FILE__, __LINE__);

        m_lCurrentDefIndex = 3;
        m_bPostInit = false;
        m_ttDeathCutsequenceTime.secs = 0;
        m_ttStartBreathTime.secs = 0;
        m_bLastCutsequence = m_bCutSequence;
        m_fBreathTime = 0.0f;
        m_bBreathIn = true;
        m_pBreathEmitter = nullptr;
        m_bIsInOutsideLocation = false;
        m_fTurnSpeed = 0.0f;
        m_bVisibleToCameraUpdate = true;
        ZHM3WeaponsControl::m_ttLastAttackTime.secs = 0;
        m_fHitpointsMax = 60.0f;
        m_fHitpoints = 60.0f;
        m_fAdrenalineHitpoints = 0.0f;
        m_fAdrenalineTimer = 0.0f;
        m_ttLastHitAnimTime.secs = 0;
        m_ttLastUpdateActionControl.secs = 0;
        m_bFirstPersonModeBones = false;
        m_bCameraToggleAllowed = true;
        m_bSuitcasePackUnpackActive = false;
        m_bSuitcasePackUnpackInitialPosReached = false;
        m_bPackSuitcase = false;
        m_CurrentStatusExtended = 0;
        m_iOnFirstPersonModeForceThirdPersonModeCount = 0;
        m_ttCrouchSneakStartTime.secs = 0;
        m_bUseItemUBAnim = true;
        m_Enabled.m_bNightVisionEnabled = false;
        m_Enabled.m_bBinocularsEnabled = false;
        m_Enabled.m_bFacingEnabled = true;
        m_pLastUseAnims[1] = nullptr;
        m_pLastUseAnims[0] = nullptr;
        m_bPlayedReverse = false;
        m_bAnimSoundStartet = false;
        m_Actions = {};
        m_MovementLast = {};
        for (auto& status : m_CurrentStatusBuffer)
            status = 0;
        for (auto& status : m_CurrentStatusExtendedBuffer)
            status = 0;
        for (auto& accessory : m_aAccessoryGeoms)
        {
            accessory.rGeom = 0;
            accessory.iBoneId = 0;
        }
        m_pCurrentSuit = nullptr;
        m_pDualWeaponsPickupItem = nullptr;
        m_pHumanShieldTarget = nullptr;
        m_pCurrentVictim = nullptr;
        m_pCloset = nullptr;
        m_pPickLockDoor = nullptr;
        m_iKnifeCount = 0;
        m_iStrangleCount = 0;
        m_PlantedBombs.m_lNrEntries = 0;
        m_bBloodyDress = false;
        m_pTie = nullptr;

        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        gameData->m_Hitman3 = this;
        gameData->m_rPlayer = GetRef();
        gameData->SetPlayer(this, 0);
        m_pTimeMultEffectControl = ZUniMemory::New<ZTimeMultEffectControl>();
        m_pMovementGuideList = ZUniMemory::New<ZHM3MovementGuideList>();
        m_pAutoAim = ZUniMemory::New<ZHitman3AutoAim>();
        m_bAutoAimEnabled = false;
        m_pGrab = nullptr;
        m_BoneGrabIndex = -1;
        m_pCurrentRoom = nullptr;
        m_eRoomZone = eZoneUNDEFINED;
        m_eCustomZone = eZoneUNDEFINED;
        m_bZoneClear = true;
        m_bRequestZoneValidate = true;
        m_pBackdropRoom = nullptr;
        m_pRequiredHeadwear = nullptr;
        m_pRequiredAttachedItem = nullptr;
        m_pLastCloseCombatStunTarget = nullptr;
        m_pHeadWear = nullptr;
        m_pAttachedItem = nullptr;
        m_rContainingElevator = 0;
        m_pElevatorStrangleTarget = nullptr;
        m_bHMIsOnTopOfElevator = false;
        m_fOldMovePoolWeight = 0.0f;
        m_fLastEnterClosetTime = 0.0f;
        m_fLastExitClosetTime = 0.0f;
        m_bMatPosForced = false;
        Glacier::mreset(m_mForceMat.data);
        m_vForcePos = Glacier::ZVector3(0.0f);
        m_pChuteColiGeom = nullptr;
        m_pBedGeom = nullptr;
        m_ActorAimPoint = Glacier::ZVector3(0.0f);
        GetRootPoint(m_ActorAimPoint);
        m_ActorAimOffset = Glacier::ZVector3(0.0f);
        m_ForceFlags.m_bForceCrouch = false;
        m_ForceFlags.m_bDragPosForced = false;
        m_fLightMultiplier = 0.5f;
        m_fVisionRangeMultiplier = 1.0f;
        m_bIsInValidComponent = true;
        m_vLastValidPFPos = Glacier::ZVector3(0.0f);
        GetRootPoint(m_vLastValidPFPos);
        m_pLastDoor = nullptr;
        m_bLandingOnLedge = false;
        m_bTighteningFiberWire = false;
        m_bMountingWallFromBelow = false;
        // PC snapshots the option before the virtual configuration accessor.
        const bool autoCrouch = g_AutoCrouchWhenTighteningFiberWire;
        Glacier::g_pSysInterface->GetConfiguration();
        m_bAutoCrouchWhenTighteningFiberWire = autoCrouch;
        m_bOneHandReloading = false;
        m_pLastPlaceBombGeom = nullptr;
        m_bFakeScopeMode = false;
        bSwapBack = false;
        m_fLastHeadShotTime = 0.0f;
        m_bRightDualWeaponUnequipInProgress = false;
        m_bLeftDualWeaponUnequipInProgress = false;
        m_eHideState = eHideNone;
        m_eHideAnimState = eHideNone;
        fLastTransTime = 0.0f;
        m_lostBodyState = 0;
        for (auto& geom : m_lostBodyGeoms)
            geom = nullptr;
    }
}
