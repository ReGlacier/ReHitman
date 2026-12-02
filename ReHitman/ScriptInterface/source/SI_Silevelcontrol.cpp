#include <SI/SI_Silevelcontrol.h>
#include <Glacier/Physics/Fysix/ZWaterBoxManager.h>
#include <Glacier/Physics/Fysix/ZWaterBox.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Actions/ZLnkActionType.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>


namespace Glacier
{
    namespace
    {
        Hitman::ZHM3GameData& LevelGameData()
        {
            return *static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        }

        ZREF GeomRef(const ZGEOM* geom)
        {
            return geom ? geom->GetRef() : 0;
        }
    }

    void Silevelcontrol__Missioncompleted()
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->MissionCompleted();
    }

    void Silevelcontrol__Missionfailed(const char* reason)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->MissionFailed(reason);
    }

    void Silevelcontrol__Characterkilled(ZREF rActor)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->CharacterKilled(rActor);
    }

    void Silevelcontrol__Characterharmed(ZREF rActor)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->CharacterHarmed(rActor);
    }

    void Silevelcontrol__Completeobjective(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        if (auto* level = LevelGameData().m_LevelControl)
            level->CompleteObjective(objectiveId, true);
    }

    void Silevelcontrol__Completeobjectivenotickoffmark(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        if (auto* level = LevelGameData().m_LevelControl)
            level->CompleteObjective(objectiveId, false);
    }

    void Silevelcontrol__Uncompleteobjective(int objectiveId)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->UnCompleteObjective(objectiveId);
    }

    void Silevelcontrol__Hideobjective(int objectiveId)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->HideObjective(objectiveId);
    }

    void Silevelcontrol__Unhideobjective(int objectiveId)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->UnHideObjective(objectiveId);
    }

    bool Silevelcontrol__Isobjectivecompleted(int objectiveId)
    {
        auto* level = LevelGameData().m_LevelControl;
        return level && level->IsObjectiveCompleted(objectiveId);
    }

    void Silevelcontrol__Changeobjectivetext(int objectiveId, const char* text)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->ChangeObjectiveText(objectiveId, text);
    }

    void Silevelcontrol__Clearchangedobjectivetext(int objectiveId)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->ClearChangedObjectiveText(objectiveId);
    }

    void Silevelcontrol__Changeobjectivepath(int objectiveId, const char* path)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->ChangeObjectivePath(objectiveId, path);
    }

    void Silevelcontrol__Clearchangedobjectivepath(int objectiveId)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->ClearChangedObjectivePath(objectiveId);
    }

    ZREF Silevelcontrol__Getlevelcontrol()
    {
        auto* level = LevelGameData().m_LevelControl;
        return level ? level->GetGeom()->GetRef() : 0;
    }

    ZREF Silevelcontrol__Gethitman()
    {
        return GeomRef(LevelGameData().m_Hitman3);
    }

    bool Silevelcontrol__Ishitmanrecognizable()
    {
        auto* suit = LevelGameData().m_Hitman3->m_pCurrentSuit;
        return !suit || suit->m_eDressQuality != Hitman::eQualityPerfect;
    }

    void Silevelcontrol__Killhitman()
    {
        // PC ScriptInterfaces[304] points to the shared empty body at 0x4715C0.
    }

    int Silevelcontrol__Getnotoriety()
    {
        return LevelGameData().m_LevelLinking.GetNotoriety();
    }

    ZREF Silevelcontrol__Getcoverlist()
    {
        return LevelGameData().m_rCoverList;
    }

    bool Silevelcontrol__Start_Actorinvestigatehitman(ZREF rInspector)
    {
        return LevelGameData().m_Hitman3->OnStartInspection(rInspector);
    }

    void Silevelcontrol__End_Actorinvestigatehitman(ZREF rInspector)
    {
        auto& game = LevelGameData();
        if (!game.m_pClothTracker)
        {
            if (!game.m_LevelControl || !game.m_LevelControl->m_pBaseGeom)
                return;
            auto* tracker = static_cast<Hitman::ZClothTracker*>(
                game.m_LevelControl->m_pBaseGeom->FindEvent("ZGEOM_ClothTracker"));
            if (!tracker)
                return;
            game.m_pClothTracker = tracker;
        }
        auto& inspectors = game.m_pClothTracker->m_Inspectors;
        for (uint32_t index = 0; index < inspectors.Count(); ++index)
        {
            auto& inspector = inspectors[index];
            if (inspector.rSeerActor == rInspector)
                inspector.bInvestigating = false;
        }
    }

    Hitman::SDifficultySettings Silevelcontrol__Getdifficultysettings()
    {
        auto& game = LevelGameData();
        return game.m_pDifficultySettings->aSettings[game.m_LevelLinking.m_sProfile.m_iDifficulty];
    }

    int Silevelcontrol__Getdifficulty()
    {
        return LevelGameData().GetDifficulty();
    }

    bool Silevelcontrol__Ishitmantrespassing()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        return !hitman->m_bZoneClear ||
            (hitman->m_pRequiredHeadwear && hitman->m_pRequiredHeadwear != hitman->m_pHeadWear) ||
            (hitman->m_pRequiredAttachedItem && hitman->m_pRequiredAttachedItem != hitman->m_pAttachedItem);
    }

    bool Silevelcontrol__Ishitmaninoutsidelocation()
    {
        return LevelGameData().m_Hitman3->m_bIsInOutsideLocation;
    }

    bool Silevelcontrol__Iscontainerallowedhere(ZREF rContainer)
    {
        auto* level = LevelGameData().m_LevelControl;
        return !level || level->IsContainerAllowedHere(rContainer);
    }

    ZREF Silevelcontrol__Gethumanshieldtarget()
    {
        return GeomRef(LevelGameData().m_Hitman3->m_pHumanShieldTarget);
    }

    ZREF Silevelcontrol__Gethitmanhidecloset()
    {
        return GeomRef(LevelGameData().m_Hitman3->m_pCloset);
    }

    ZREF Silevelcontrol__Getcurrentvictim()
    {
        return GeomRef(LevelGameData().m_Hitman3->m_pCurrentVictim);
    }

    bool Silevelcontrol__Ishitmanincloset(ZREF rCloset)
    {
        auto* hitman = LevelGameData().m_Hitman3;
        // Both PC tests read +0xB64; the second deliberately does not check rCloset.
        return ((hitman->m_CurrentStatusExtended & 0x40000u) &&
            rCloset == GeomRef(hitman->m_pCloset)) || (hitman->m_CurrentStatusExtended & 0x40000u);
    }

    bool Silevelcontrol__Killhitmanincloset()
    {
        return LevelGameData().m_Hitman3->TakeDamageBaseReturnAL(20.0f) != 0;
    }

    ZREF Silevelcontrol__Getdoorpickedbyhm()
    {
        return GeomRef(LevelGameData().m_Hitman3->m_pPickLockDoor);
    }

    bool Silevelcontrol__Ishitmanlockpicking()
    {
        return LevelGameData().m_Hitman3->CheckActionQueueForId(
            static_cast<uint32_t>(Hitman::ZLnkActionType::HitmanActionPickLock));
    }

    bool Silevelcontrol__Ishitmanloookingthroughkeyhole()
    {
        return LevelGameData().m_Hitman3->IsKeyholeCamera();
    }

    bool Silevelcontrol__Ishitmanthrowingstuff()
    {
        return LevelGameData().m_Hitman3->CurrentLnkActionId() ==
            static_cast<uint32_t>(Hitman::ZLnkActionType::HitmanActionThrowItem);
    }

    bool Silevelcontrol__Subscribehitmanchangeclothes(ZREF rSubscriber)
    {
        return LevelGameData().m_LevelControl->SubscribeHitmanChangeClothesReturnAL(rSubscriber) != 0;
    }

    ZREF Silevelcontrol__Getcurrenthitmansuit()
    {
        return GeomRef(LevelGameData().m_Hitman3->m_pCurrentSuit);
    }

    bool Silevelcontrol__Ishitmanwearinghitmansuit()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        return hitman->m_pCurrentSuit == hitman->m_pHMAsHM;
    }

    ZREF Silevelcontrol__Getcurrenthitmanlefthanditem()
    {
        return GeomRef(LevelGameData().m_Hitman3->GetLHandItem());
    }

    ZREF Silevelcontrol__Getcurrenthitmanweapontemplate()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        auto* weapon = hitman->GetRHandWeapon();
        if (!weapon)
            weapon = hitman->GetLHandWeapon();
        return weapon ? GeomRef(weapon->GetWeaponTemplate()) : 0;
    }

    ZREF Silevelcontrol__Getactorfriskinghm()
    {
        return LevelGameData().m_rActorFriskingHM;
    }

    ZREF Silevelcontrol__Setactorfriskinghm(ZREF rActor)
    {
        LevelGameData().m_rActorFriskingHM = rActor;
        return rActor;
    }

    Hitman::EFriskOp Silevelcontrol__Getfriskoperation()
    {
        return LevelGameData().m_eFriskOperation;
    }

    Hitman::EFriskOp Silevelcontrol__Setfriskoperation(Hitman::EFriskOp operation)
    {
        LevelGameData().m_eFriskOperation = operation;
        return operation;
    }

    int Silevelcontrol__Getcurrentzone()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        return hitman ? hitman->GetCurrentZone() : 0;
    }

    int Silevelcontrol__Starteventcamera(ZREF rAttachGeom, eEventCameraType cameraType, ZREF rLookAtGeom, eEventCameraPosition position)
    {
        return LevelGameData().m_pEventCamera->PushEvent(ZGEOM::RefToPtr(rAttachGeom),
            static_cast<Hitman::EEventCameraType>(cameraType), nullptr, ZGEOM::RefToPtr(rLookAtGeom),
            nullptr, static_cast<Hitman::EViewPosition>(position));
    }

    int Silevelcontrol__Starteventcameralookatgeom(ZREF rLookAtGeom, ZREF rCameraGeom, eEventCameraPosition position)
    {
        return LevelGameData().m_pEventCamera->PushEvent(ZGEOM::RefToPtr(rCameraGeom),
            Hitman::eEventCamera_LookBetween, nullptr, ZGEOM::RefToPtr(rLookAtGeom),
            nullptr, static_cast<Hitman::EViewPosition>(position));
    }

    int Silevelcontrol__Starteventcamerawithcameraboneanim(ZREF rCameraGeom, int animationIndex, int position)
    {
        auto* geom = static_cast<ZLNKOBJ*>(ZGEOM::RefToPtr(rCameraGeom));
        if (!geom)
            return 0;
        return LevelGameData().m_pEventCamera->PushEvent(geom, Hitman::eEventCamera_Overlay,
            geom->IsAnimationRunning(animationIndex), nullptr, nullptr,
            static_cast<Hitman::EViewPosition>(position));
    }

    int Silevelcontrol__Endeventcamera(int eventCameraId)
    {
        return LevelGameData().m_pEventCamera->PopEventById(eventCameraId);
    }

    ZREF Silevelcontrol__Getguardsfriskbox(ZREF rActor)
    {
        return LevelGameData().GetGuardsFriskBox(rActor);
    }

    bool Silevelcontrol__Hashmweaponinhand()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        if (!hitman)
            return false;
        if (geom_cast<Hitman::ZHM3ItemWeapon>(hitman->GetRHandItem()))
            return true;
        return geom_cast<Hitman::ZHM3ItemWeapon>(hitman->GetLHandItem()) != nullptr;
    }

    void Silevelcontrol__Incfriskfails()
    {
        // PC 0x6A9040 increments stats +0xC8 (the existing GhostFailed alias).
        ++Hitman::ZHM3LevelControl::m_stats.m_lGhostFailed;
    }

    void Silevelcontrol__Incheadshots()
    {
        ++Hitman::ZHM3LevelControl::g_iHeadShotsNr;
    }

    void Silevelcontrol__Inctargetspoisoned()
    {
        // PC 0x6A9060 increments stats +0xC4 (the existing FriskFailed alias).
        ++Hitman::ZHM3LevelControl::m_stats.m_lFriskFailed;
    }

    void Silevelcontrol__Incsedates()
    {
        ++Hitman::ZHM3LevelControl::m_stats.m_lEnemiesSedated;
    }

    void Silevelcontrol__Incimpersonations()
    {
        ++Hitman::ZHM3LevelControl::m_stats.m_lImpersonations;
    }

    void Silevelcontrol__Incpusheddeath()
    {
        ++Hitman::ZHM3LevelControl::m_stats.m_lEnemiesPushedToDeath;
    }

    void Silevelcontrol__Inctargetssniped()
    {
        ++Hitman::ZHM3LevelControl::m_stats.m_lTargetsSniped;
    }

    void Silevelcontrol__Incbodiesfound(ZREF rActor)
    {
        if (auto* level = LevelGameData().m_LevelControl)
        {
            auto* actor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
            if (actor)
                level->IncBodiesFound(actor);
        }
    }

    void Silevelcontrol__Incsedatedbodiesfound()
    {
        if (LevelGameData().m_LevelControl)
            ++Hitman::ZHM3LevelControl::m_stats.m_lSedatedBodiesFound;
    }

    void Silevelcontrol__Incbloodtrailsfound()
    {
        if (LevelGameData().m_LevelControl)
            ++Hitman::ZHM3LevelControl::m_stats.m_lBloodTrailsFound;
    }

    void Silevelcontrol__Incclosecombatkill()
    {
        if (LevelGameData().m_LevelControl)
            ++Hitman::ZHM3LevelControl::m_stats.m_lCloseCombatKills;
    }

    void Silevelcontrol__Incaccidentkill(ZREF rActor)
    {
        if (auto* level = LevelGameData().m_LevelControl)
        {
            auto* actor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
            if (actor)
                level->IncAccidentKills(actor, false);
        }
    }

    void Silevelcontrol__Incaccidentkillignoredamage(ZREF rActor)
    {
        if (auto* level = LevelGameData().m_LevelControl)
        {
            auto* actor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
            if (actor)
                level->IncAccidentKills(actor, true);
        }
    }

    bool Silevelcontrol__Setchangeclothesallowed(bool allowed)
    {
        LevelGameData().m_Hitman3->m_Actions.m_bChangingClothesAllowed = allowed;
        return allowed;
    }

    void Silevelcontrol__Caughtontape()
    {
        auto* level = LevelGameData().m_LevelControl;
        if (level)
        {
            auto* hitman = LevelGameData().m_Hitman3;
            auto& caught = Hitman::ZHM3LevelControl::m_stats.m_lCaughtOnTape;
            if (hitman->m_pHMAsHM == hitman->m_pCurrentSuit)
            {
                if (!level->m_bTapeStolen)
                    caught = 2;
            }
            else if (!level->m_bTapeStolen)
                caught = (caught == 2) + 1;
        }
    }

    void Silevelcontrol__Tapestolen()
    {
        if (auto* level = LevelGameData().m_LevelControl)
        {
            level->m_bTapeStolen = true;
            Hitman::ZHM3LevelControl::m_stats.m_lCaughtOnTape = 0;
        }
    }

    void Silevelcontrol__Weaponused(ZREF rActor, ZREF rWeapon)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->WeaponUsed(rActor, rWeapon);
    }

    void Silevelcontrol__Settargetnum(ZREF rActor, int targetNum)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->SetTargetNum(rActor, targetNum);
    }

    ZREF Silevelcontrol__Gethminventoryitem(const char* itemType)
    {
        auto* hitman = LevelGameData().m_Hitman3;
        if (!hitman || !hitman->m_pInventoryEvent)
            return 0;
        return hitman->m_pInventoryEvent->IsItemTypeInInventory(itemType);
    }

    bool Silevelcontrol__Isitemtemplateinhminventory(ZREF rTemplate)
    {
        auto* hitman = LevelGameData().m_Hitman3;
        if (!hitman || !hitman->m_pInventory)
            return false;
        RefRun run;
        hitman->m_pInventory->RunInitNxtRef(&run);
        for (auto ref = hitman->m_pInventory->RunNxtRef(&run); run;
            ref = hitman->m_pInventory->RunNxtRef(&run))
        {
            auto* item = static_cast<ZItem*>(ZGEOM::RefToPtr(ref));
            if (item && GeomRef(item->GetItemTemplate()) == rTemplate)
                return true;
        }
        return false;
    }

    bool Silevelcontrol__Isiteminhminventory(ZREF rItem)
    {
        auto* hitman = LevelGameData().m_Hitman3;
        if (!hitman || !hitman->m_pInventoryEvent)
            return false;
        bool found;
        hitman->m_pInventoryEvent->IsItemInInventory(rItem, &found);
        return found;
    }

    void Silevelcontrol__Copyhmtoref(ZREF rRef)
    {
        if (auto* geom = ZGEOM::RefToPtr(rRef))
        {
            ZMat3x3 matrix;
            ZVector3 position;
            geom->GetRootTM(matrix, position);
            LevelGameData().m_Hitman3->SetRootTM(matrix, position);
        }
    }

    void Silevelcontrol__Audioaddpauseobject(ZREF rObject)
    {
        if (auto* level = LevelGameData().m_LevelControl)
            level->AudioAddPauseObject(rObject);
    }

    int Silevelcontrol__Starteventmusic(int musicId)
    {
        return LevelGameData().m_LevelControl->StartEventMusic(musicId);
    }

    ZREF Silevelcontrol__Createsecuritydevicefromtemplate()
    {
        auto* level = LevelGameData().m_LevelControl;
        if (!level || !level->m_rSecurityDevice)
            return 0;
        auto* device = ZGEOM::RefToPtr(level->m_rSecurityDevice)->DuplicateToResource(
            g_pSysInterface->m_pEngineData->m_pRoot, 1230259533u, nullptr, false);
        ZASSERT(device);
        return GeomRef(device);
    }

    ZREF Silevelcontrol__Getsuitcaseinhitmanshand()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        return hitman->IsCarryingSuitcase(false) ? GeomRef(hitman->GetLHandItem()) : 0;
    }

    bool Silevelcontrol__Isdooropen(ZREF rDoor)
    {
        if (!rDoor)
            return false;
        auto* door = ZGEOM::RefToPtr(rDoor);
        if (!door->FindEvent("SingleDoor") && !door->FindEvent("MultiDoor"))
            return false;
        Hitman::SDoorInfoRequest info;
        const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "RequestDoorInfo", 0, __FILE__, __LINE__);
        door->SendCommand(message, &info, nullptr);
        return info.eDoorState != Hitman::EDoorState::Closed;
    }

    bool Silevelcontrol__Isdoorlocked(ZREF rDoor)
    {
        if (!rDoor)
            return false;
        auto* door = ZGEOM::RefToPtr(rDoor);
        Hitman::SDoorInfoRequest info;
        info.bLocked = false;
        const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "RequestDoorInfo", 0, __FILE__, __LINE__);
        door->SendCommand(message, &info, nullptr);
        return info.bLocked;
    }

    void Silevelcontrol__Getclosestposter(ZREF rReference, ZREF& rPoster, v3& position)
    {
        LevelGameData().GetClosestPoster(rReference, rPoster, position);
    }

    void Silevelcontrol__Getreachablehitmanpfpos(v3& position)
    {
        position = LevelGameData().m_Hitman3->m_vLastValidPFPos;
    }

    bool Silevelcontrol__Getclosestexitposforclimbinghitman(v3 position, v3& exitPosition)
    {
        if (!LevelGameData().m_Hitman3->GetMovement(HM3MC_CLIMBWALL) ||
            !Hitman::ZHM3MovementGuideTools::m_pActiveGuide)
            return false;
        Hitman::ZHM3MovementGuideTools::m_pActiveGuide->GetNearestMountPos(position, false);
        exitPosition = position;
        return true;
    }

    bool Silevelcontrol__Ishitmaninreachableposition()
    {
        return LevelGameData().m_Hitman3->m_bIsInValidComponent;
    }

    bool Silevelcontrol__Ishitmaninsidepathfinder()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        const auto position = hitman->m_Entity.GetPosition();
        ZVector3 root{};
        hitman->GetRootPoint(root);
        return vdist(root.Get(), position.Get()) < 0.01f;
    }

    void Silevelcontrol__Forcecloselasthitmandoor()
    {
        auto* hitman = LevelGameData().m_Hitman3;
        if (hitman->m_pLastDoor)
        {
            const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg(
                "DoorForceClose", 0, __FILE__, __LINE__);
            hitman->SendCommand(hitman->m_pLastDoor, message, nullptr);
        }
    }

    bool Silevelcontrol__Ishitmaninelevator()
    {
        return LevelGameData().m_Hitman3->IsInElevator();
    }

    bool Silevelcontrol__Ishitmantopofelevator()
    {
        return LevelGameData().m_Hitman3->m_bHMIsOnTopOfElevator;
    }

    void Silevelcontrol__Showonmap(ZREF rActor, bool show)
    {
        if (auto* icon = LevelGameData().m_IngameMap->GetIcon(rActor))
            static_cast<Hitman::SIconBase*>(icon)->bVisible = show;
    }

    bool Silevelcontrol__Isactorinwaterbox(ZREF rActor)
    {
        auto* pGeom = ref_cast<ZGEOM>(rActor);
        if (!pGeom)
            return false;

        return ZWaterBoxManager::Instance()[pGeom] != nullptr;
    }

    void Silevelcontrol__Remove_Existing_Eventcam()
    {
        LevelGameData().m_pEventCamera->ClearEvents();
    }
}
