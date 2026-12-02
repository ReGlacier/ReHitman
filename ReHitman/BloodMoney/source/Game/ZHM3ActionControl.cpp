#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Actions/ZHM3ActionControlActions.h>
#include <BloodMoney/Game/Actions/ZHitmanActionDestroyDualWeapons.h>
#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmo.h>
#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/ZHM3MessagePayloads.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/PF4/ZInterface.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/OnLevel/CKeycardReader.h>
#include <BloodMoney/Game/OnLevel/CBodyContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cmath>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        // PC resolver 0x9B0F4C, initialized by 0x745920.
        Glacier::ZMessageResolver s_msgGetActionList{"Action_GetActionList"};
        Glacier::ZMessageResolver s_msgRequestDoorInfo{"RequestDoorInfo"}; // PC 0x7458C0
        Glacier::ZMessageResolver s_msgCanUnlockDoor{"CanHMUnlockDoor"}; // PC 0x745A40
        Glacier::ZMessageResolver s_msgDetermineLocation{"MSG_DETERMINELNKOBJLOC"}; // PC 0x7459A0
        Glacier::ZMessageResolver s_msgContainerState{"ContainerState"};

        // PC 0x6167E0 / 0x6171B0 use the same action-name selection table.
        bool UsesZActionName(EHM3Action action)
        {
            switch (action)
            {
            case eHackSlash:
            case ePushPerson:
            case eReload:
            case eCombine:
            case eHolster:
            case eChangeClothes:
            case ePutInSuitcase:
            case eConcealWeapon:
            case eHideWeapon:
            case eGrab:
            case eRelease:
            case ePlaceItem:
            case ePlaceBomb:
            case eRetrieveItem:
            case eJumpBalcony:
            case eActionKill:
            case eElevatorButton:
            case eUseSwitch:
            case eGeneric:
            case ePlaceItemToPos:
            case eBreakUtilBox:
            case eUseLightSwitch:
            case eUseFireAlarm:
            case eSurrendWeapon:
            case eStealTape:
                return true;
            default:
                return false;
            }
        }
    }

    // PC 0x617820 deliberately leaves the other scalar members untouched.
    ZHM3ActionControl::ZHM3ActionControl()
        : m_eCurrentAction(eNone)
        , m_pCurrentActionObject(nullptr)
        , m_pCombineItem1(nullptr)
        , m_pCombineItem2(nullptr)
        , m_pCombineMaster(nullptr)
        , m_pItemContainer(nullptr)
        , m_pPlaceRetrieveItem(nullptr)
    {
    }

    void ZHM3ActionControl::Init()
    {
        // PC 0x802698; entries handled by ZAction never query their resource key.
        static const char* const keys[eLast] = {
            nullptr, "Cancel", "OpenDoor", "CloseDoor", "LockDoor", "UnLockDoor", "PickLock", "Strangle",
            nullptr, nullptr, nullptr, nullptr, "Drop", "Throw", nullptr, "LookKeyhole", "Pickup", nullptr,
            "Talk", "HumanShield", "HumanShieldRelease", "DragBody", nullptr, nullptr, nullptr,
            "HideInCloset", "DropBody", "Open lid", "Close lid", "UseKeyCard", nullptr, nullptr,
            "ClimbHatch", "Strangle", "PutItemElev", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
            "Place", "Retrieve", nullptr, nullptr, "HideBodyTable", nullptr, "UseHMWeaponStorage", nullptr,
            nullptr, nullptr, "ExitKeyhole", "ExitCloset", nullptr, nullptr, "DisposeBody", "DisposeBody",
            "DisposeBody", "ThrowOverRail", "ThrowIntoChute"};

        m_pHitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        m_rHitman = m_pHitman->GetRef();
        for (uint32_t i = 0; i < eLast; ++i)
        {
            const auto action = static_cast<EHM3Action>(i);
            const char* text = action == eNone || UsesZActionName(action)
                ? "LocalizedInZAction"
                : Glacier::g_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Actions", keys[i]);
            Glacier::zstring name(text);
            m_LocalizedActionNames.Add(&name);
        }
    }

    const char* ZHM3ActionControl::GetCurrentActionName()
    {
        return GetActionName(m_eCurrentAction, m_pCurrentZAction);
    }

    const char* ZHM3ActionControl::GetActionName(EHM3Action action, Glacier::ZAction* actionObject)
    {
        if (UsesZActionName(action))
        {
            auto* current = actionObject ? actionObject : m_pCurrentZAction;
            return current ? current->m_szActionName.c_str() : "Bug This To LP!! (Thanks)";
        }
        return m_LocalizedActionNames.Get(static_cast<uint32_t>(action))->m_pData;
    }

    bool ZHM3ActionControl::CheckCombineItems(Glacier::ZItem* item)
    {
        const auto itemType = m_pHitman->GetItemType(item);
        for (uint32_t i = 0; i < m_pHitman->m_CombineItems.Count(); ++i)
        {
            const auto* combination = m_pHitman->m_CombineItems.Get(i);
            EHM3ItemType otherType;
            if (itemType == combination->m_eItemType1)
                otherType = combination->m_eItemType2;
            else if (itemType == combination->m_eItemType2)
                otherType = combination->m_eItemType1;
            else
                continue;

            // PC stops at the first matching recipe even when the other item is absent.
            if (otherType == EHM3ItemType::eHM3NoType)
                return false;
            m_pCombineItem1 = item;
            m_pCombineMaster = combination->m_pCombineGroup;
            m_pCombineItem2 = m_pHitman->GetRHandItem();
            if (m_pHitman->GetItemType(m_pCombineItem2) == otherType)
                return true;
            m_pCombineItem2 = m_pHitman->GetLHandItem();
            return m_pHitman->GetItemType(m_pCombineItem2) == otherType;
        }
        return false;
    }

    void ZHM3ActionControl::AutoPickupAmmo(Glacier::ZAction* action)
    {
        if (!action || action->m_eType != Glacier::AT_PICKUP)
            return;
        auto* geom = action->m_pBaseGeom;
        ZASSERT(geom);
        if (geom->IsDerivedFrom<Glacier::ZItemAmmo>())
        {
            auto* ammo = static_cast<Glacier::ZItemAmmo*>(geom);
            ammo->FreeEvent("QRigidBody");
            ammo->SetState(Glacier::IS_HIDE, nullptr);
            ammo->SetItemOwner(m_rHitman, nullptr, true, true);
        }
    }

    bool ZHM3ActionControl::HasPickupOrClothesAction()
    {
        auto* items = m_pHitman->GetNearItems();
        if (!items || !items->Count())
            return false;

        Glacier::RefRun run;
        items->RunInitNxtRef(&run);
        auto ref = items->RunNxtRef(&run);
        while (run)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (geom && geom != m_pHitman->GetRHandItem() && geom != m_pHitman->GetLHandItem()
                && !(geom->BaseGeom()->m_lControl & 0x800)
                && (!geom->IsDerivedFrom<Glacier::ZItem>()
                    || static_cast<Glacier::ZItem*>(geom)->GetItemOwner() != m_pHitman))
            {
                Glacier::ActionArray* actions = nullptr;
                ZASSERT(s_msgGetActionList);
                geom->SendCommand(static_cast<Glacier::ZMSGID>(s_msgGetActionList), &actions, m_pHitman);
                if (actions)
                {
                    for (uint32_t i = 0; i < actions->Count(); ++i)
                    {
                        const auto* action = *actions->Get(i);
                        if (action && (action->m_eType == Glacier::AT_PICKUP || action->m_eType == Glacier::AT_CLOTHES))
                            return true;
                    }
                }
            }
            ref = items->RunNxtRef(&run);
        }
        return false;
    }

    bool ZHM3ActionControl::CanLookKeyhole(Glacier::ZGEOM* geom, SDoorInfoRequest* request)
    {
        if (m_pHitman->IsInScopeMode())
            return false;
        Glacier::ZMat3x3 doorMat, hitmanMat;
        Glacier::ZVector3 center, size, hitmanPos;
        geom->GetRootTM(doorMat, center);
        geom->GetSize(size);
        size.y = 50.0f;
        size.z = 35.0f;
        auto normal = request->vReferenceNormal;
        m_pHitman->GetRootTM(hitmanMat, hitmanPos);
        geom->GetCen(center);
        geom->GetRootPoint(center);
        geom->GetRootVect(normal);
        center.y = hitmanPos.y;
        auto direction = center - hitmanPos;
        Glacier::vnorm(direction);
        if (Glacier::vdot(direction, normal) > 0.0f)
            Glacier::vneg(normal);
        Glacier::ZVector3 facing(hitmanMat.data);
        Glacier::vneg(facing);
        if (Glacier::vdot(facing, normal) > 0.0f)
            return false;
        Glacier::vscalar(normal, 35.0f);
        auto relative = hitmanPos - (center + normal);
        Glacier::vmtmul(relative, doorMat);
        return std::fabs(relative.x) <= size.x && std::fabs(relative.y) <= size.y && std::fabs(relative.z) <= size.z;
    }

    EHM3Action ZHM3ActionControl::GetCurrentActionDoorContextEnum(Glacier::ZAction* action, bool setCurrentObject)
    {
        auto* door = action->m_pBaseGeom;
        ZASSERT(door);
        ZASSERT(s_msgRequestDoorInfo);
        SDoorInfoRequest info;
        m_pHitman->SendCommand(door, static_cast<Glacier::ZMSGID>(s_msgRequestDoorInfo), &info);
        const bool hasReader = info.rKeyCardReader || info.rKeyCardReader2;
        if (setCurrentObject)
            m_pCurrentActionObject = door;
        if (m_pHitman->IsInScopeMode() && !m_pHitman->HasBlockedMovementAction())
            return eNone;
        if (m_pHitman->IsKeyholeCamera())
        {
            if (info.eDoorState != EDoorState::Closed)
                m_pHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
            return eNone;
        }
        if (info.bKeyHole && m_pHitman->IsCrouching(true) && info.eDoorState == EDoorState::Closed
            && CanLookKeyhole(door, &info))
            return eLookKeyhole;

        const auto readerAction = [&]() -> EHM3Action
        {
            if (info.rKeyCardReader && info.rKeyCardReader2)
                return eNone;
            sQueryLnkObjLocation location;
            location.m_geomToDetermineREF = m_rHitman;
            ZASSERT(s_msgDetermineLocation);
            m_pHitman->SendCommand(info.rKeyCardReader,
                static_cast<Glacier::ZMSGID>(s_msgDetermineLocation), &location);
            return location.m_bLocatedNearToKeycardReader ? eNone : eOpenDoor;
        };
        if (!m_pHitman->m_pHumanShieldTarget && CanLookKeyhole(door, &info)
            && info.bLocked && info.eDoorState == EDoorState::Closed)
        {
            if (hasReader)
                return readerAction();
            bool canUnlock = false;
            ZASSERT(s_msgCanUnlockDoor);
            door->SendCommand(static_cast<Glacier::ZMSGID>(s_msgCanUnlockDoor), &canUnlock, nullptr);
            return canUnlock || !info.bLockPickable ? eUnLockDoor : ePickLock;
        }
        if (hasReader)
        {
            if (info.eDoorState == EDoorState::Opening || info.eDoorState == EDoorState::Open
                || info.eDoorState == EDoorState::CloseWait)
                return eCloseDoor;
            return info.eDoorState == EDoorState::Closing ? eOpenDoor : readerAction();
        }
        if (info.bLocked)
        {
            return info.eDoorState == EDoorState::Closing || info.eDoorState == EDoorState::CloseWait
                || info.eDoorState == EDoorState::Opening || info.eDoorState == EDoorState::Open ? eCloseDoor : eNone;
        }
        if (info.eDoorState == EDoorState::Closing || info.eDoorState == EDoorState::Closed)
            return eOpenDoor;
        return info.eDoorState == EDoorState::Opening || info.eDoorState == EDoorState::Open
            || info.eDoorState == EDoorState::CloseWait ? eCloseDoor : eNone;
    }

    EHM3Action ZHM3ActionControl::GetActionEnumType(Glacier::EActionType type, Glacier::ZAction* action, bool setCurrentObject)
    {
        using namespace Glacier;
        switch (type)
        {
        case AT_PICKUP:
            if (static_cast<ZHM3GameData*>(g_pGameData)->m_OSD)
            {
                auto* geom = action->m_pBaseGeom;
                return geom && geom->IsDerivedFrom<ZItem>() && CheckCombineItems(static_cast<ZItem*>(geom)) ? eCombine : ePickup;
            }
            if (setCurrentObject)
            {
                ZASSERT(action->m_pBaseGeom);
                m_pCurrentActionObject = action->m_pBaseGeom;
            }
            return ePickup;
        case AT_CLOTHES:
            if (!static_cast<ZHM3GameData*>(g_pGameData)->m_OSD && setCurrentObject)
            {
                ZASSERT(action->m_pBaseGeom);
                m_pCurrentActionObject = action->m_pBaseGeom;
            }
            return eChangeClothes;
        case AT_OPENDOOR: return eOpenDoor;
        case AT_CLOSEDOOR: return eCloseDoor;
        case AT_DIALOG: return eTalk;
        case AT_GENERIC: return eGeneric;
        case AT_PLACEITEM: return ePlaceItem;
        case AT_DRAG: return eDragBody;
        case AT_PICKDOOR: return ePickLock;
        case AT_PEEKHOLE: return eLookKeyhole;
        case AT_DROPBODY: return eDropBody;
        case AT_HIDECLOSET: return eHideInCloset;
        case AT_GRAB: return eGrab;
        case AT_RELEASE: return eRelease;
        case AT_PUTITEMELEVATOR: return ePutItemElevator;
        case AT_JUMPBALCONY: return eJumpBalcony;
        case AT_PLACEBOMB: return ePlaceBomb;
        case AT_ACTIONKILL: return eActionKill;
        case AT_USESWITCH: return eUseSwitch;
        case AT_HIDEBODYTABLE: return eHideBodyOnTable;
        case AT_RETRIEVEITEM: return eRetrieveItem;
        case AT_OPERATEDOOR: return GetCurrentActionDoorContextEnum(action, setCurrentObject);
        case AT_BODYCONTAINER:
        {
            sBodyContainerState state;
            ZASSERT(s_msgContainerState);
            action->m_pBaseGeom->SendCommand(static_cast<ZMSGID>(s_msgContainerState), &state, nullptr);
            return state.m_eState == STATE_CLOSE ? eOpenLid : state.m_eState == STATE_OPEN ? eCloseLid : eNone;
        }
        case AT_USEKEYCARD: return eUseKeyCard;
        case AT_CLIMBHATCH: return eClimbHatch;
        case AT_STRANGELINELEVATOR: return eStrangleInElevator;
        case AT_ELEVATORBUTTON: return eElevatorButton;
        case AT_PLACEITEMTOPOS: return ePlaceItemToPos;
        case AT_HMUSEWEAPONSTORAGE: return eHitmanUseWeaponStorage;
        case AT_BREAKUTILBOX: return eBreakUtilBox;
        case AT_USELIGHTSWITCH: return eUseLightSwitch;
        case AT_USEFIREALARM: return eUseFireAlarm;
        case AT_SURRENDWEAPON: return eSurrendWeapon;
        case AT_STEALTAPE: return eStealTape;
        case AT_LAST: return eCombine;
        default: return eNone;
        }
    }

    namespace
    {
        // PC 0x6169D0.
        bool CanPutInSuitcase(Glacier::ZGEOM* geom)
        {
            EHM3ItemType type;
            if (geom->IsDerivedFrom<ZHM3Item>())
                type = static_cast<ZHM3Item*>(geom)->GetHM3ItemType();
            else if (geom->IsDerivedFrom<ZHM3ItemWeapon>())
                type = static_cast<ZHM3ItemWeapon*>(geom)->GetHM3ItemType();
            else
                return false;
            const auto value = static_cast<int>(type);
            return value == 2 || (value > 3 && value <= 7);
        }

        // PC 0x616A40.
        bool CanHideWeapon(Glacier::ZItem* item)
        {
            if (!item->IsDerivedFrom<ZHM3ItemWeapon>())
                return false;
            auto* itemTemplate = item->GetItemTemplate();
            ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
            auto* weapon = static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate);
            if (static_cast<int>(weapon->GetItemSize()) == 1)
                return false;
            switch (weapon->GetWeaponType())
            {
            case 0: case 1: case 8: case 9: case 10: case 13: return true;
            default: return false;
            }
        }

        // PC 0x616AF0.
        bool CanHideWeaponIn(Glacier::ZGEOM* geom)
        {
            if (!geom->IsDerivedFrom<ZHM3ItemContainer>())
                return false;
            const auto type = static_cast<int>(static_cast<ZHM3ItemContainer*>(geom)->GetHM3ItemType());
            return type == 61 || (type > 62 && type <= 64);
        }
    }

    void ZHM3ActionControl::UpdateContextActions(Glacier::ZAction* action)
    {
        auto* enemy = m_pNearestFrontEnemy;
        if (!m_pHitman->m_pHumanShieldTarget && enemy && m_pRightHandItem
            && !(m_pHitman->m_CurrentStatus & 0x800u) && enemy->m_eActorSpecies == eHuman
            && static_cast<int>(enemy->GetActorState()) == 1 && enemy->m_Flags.m_bIsInInterruptableState)
        {
            const auto elevatorState = static_cast<int>(enemy->m_sActorElevatorInfo.eAEState);
            const auto position = static_cast<int>(enemy->m_eBodyPosition);
            if (elevatorState != 2 && elevatorState != 4 && !enemy->m_Flags.m_bNearDeath
                && position != 1 && position != 2 && !enemy->GetBoneModifier()->IsRagdollActive()
                && m_fNearestEnemyFaceHitmanAngle > 140.0f && m_pRightHandItem->IsDerivedFrom<Glacier::ZItemWeapon>())
            {
                const auto type = static_cast<Glacier::ZItemWeapon*>(m_pRightHandItem)->GetWeaponTemplate()->GetWeaponType();
                if (type >= 0 && type <= 1)
                    m_eCurrentAction = eHumanShield;
            }
        }
        if (m_pHitman->m_pHumanShieldTarget)
        {
            auto* movement = static_cast<ZHM3MovementHumanShield*>(m_pHitman->GetMovement(Glacier::HM3MC_HUMANSHIELD));
            m_eCurrentAction = movement->m_bReloadFocalStackPushed ? eNone : eHumanShieldRelease;
        }
        if (!m_pRightHandItem && m_pLeftHandItem && action && action->m_eType == Glacier::AT_PICKUP)
        {
            const bool suitcase = (m_pLeftHandItem->IsDerivedFrom<ZHM3Item>()
                && static_cast<ZHM3Item*>(m_pLeftHandItem)->GetHM3ItemType() == EHM3ItemType::eHM3Suitcase)
                || (m_pLeftHandItem->IsDerivedFrom<ZHM3ItemContainer>() && m_pHitman->IsItemSuitcase(m_pLeftHandItem, true));
            if (suitcase)
            {
                ZASSERT(action->m_pBaseGeom);
                if (action->m_pBaseGeom->IsDerivedFrom<Glacier::ZItem>() && CanPutInSuitcase(action->m_pBaseGeom))
                {
                    m_eCurrentAction = ePutInSuitcase;
                    m_pCurrentActionObject = action->m_pBaseGeom;
                }
            }
        }
        if (m_pRightHandItem && !m_pLeftHandItem && action && action->m_eType == Glacier::AT_PICKUP
            && CanHideWeapon(m_pRightHandItem))
        {
            ZASSERT(action->m_pBaseGeom);
            if (CanHideWeaponIn(action->m_pBaseGeom))
            {
                m_eCurrentAction = eHideWeapon;
                m_pCurrentActionObject = action->m_pBaseGeom;
            }
        }
        if ((m_pHitman->m_CurrentStatus & 0x800u) || m_pHitman->m_pHumanShieldTarget)
        {
            if (!m_pHitman->m_pHumanShieldTarget && action && action->m_eType == Glacier::AT_BODYCONTAINER)
            {
                auto* container = static_cast<CBodyContainer*>(action->m_pBaseGeom->FindEvent("BodyContainer"));
                ZASSERT(container);
                if (container->m_rContainedBody || container->m_eState == STATE_CLOSE || container->m_eState == STATE_CLOSING)
                    return;
                switch (container->m_eType)
                {
                case BC_CRATE: m_eCurrentAction = eADisposeBodyToCrate; break;
                case BC_DUMPSTER: m_eCurrentAction = eADisposeBodyToDumpster; break;
                case BC_GARBAGETRUCK: m_eCurrentAction = eADisposeBodyGarbageTruck; break;
                default: ZASSERT(false); break;
                }
            }
            else
            {
                m_pHitman->FindBodyDisposalGeometry();
                if (m_pHitman->m_RailInfo.pRailGeom && !m_pHitman->m_pHumanShieldTarget)
                    m_eCurrentAction = eAThrowRail;
                else if (m_pHitman->m_pChuteColiGeom)
                    m_eCurrentAction = eAThrowChute;
            }
        }
        auto* camera = m_pHitman->m_pCameraControl;
        if (camera && camera->m_eActiveMode == eCameraMode_Keyhole)
            m_eCurrentAction = eExitKeyhole;
        if (camera && camera->m_eActiveMode == eCameraMode_HideCloset)
            m_eCurrentAction = eExitCloset;
    }

    void ZHM3ActionControl::UpdateAction(Glacier::ZAction* action)
    {
        if (m_eCurrentAction == eNone && action)
        {
            const auto type = GetActionEnumType(action->m_eType, action, true);
            if (!static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD || type != eChangeClothes)
            {
                m_eCurrentAction = type;
                m_pCurrentActionObject = action->m_pBaseGeom;
            }
        }
        if (m_eCurrentAction == eExitKeyhole && action && action->m_eType == Glacier::AT_OPERATEDOOR
            && m_pHitman->IsKeyholeCamera())
        {
            ZASSERT(s_msgRequestDoorInfo);
            ZASSERT(action->m_pBaseGeom);
            SDoorInfoRequest info;
            m_pHitman->SendCommand(action->m_pBaseGeom, static_cast<Glacier::ZMSGID>(s_msgRequestDoorInfo), &info);
            if (info.eDoorState != EDoorState::Closed)
            {
                m_pHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
                m_eCurrentAction = eNone;
            }
        }
    }

    void ZHM3ActionControl::Update(Glacier::ZAction* action)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(m_pHitman->ZHM3ActionControl::m_rNearestFrontEnemy);
        ZASSERT(!geom || geom->IsDerivedFrom<ZHM3Actor>());
        m_pNearestFrontEnemy = static_cast<ZHM3Actor*>(geom);
        m_fNearestEnemyAngle = geom ? std::fabs(m_pHitman->GetAngleToObject(geom->GetRef())) : 0.0f;
        m_fNearestEnemyFaceHitmanAngle = geom ? std::fabs(geom->GetAngleToObject(m_pHitman->GetRef())) : 0.0f;
        m_pRightHandItem = m_pHitman->GetRHandItem();
        m_pLeftHandItem = m_pHitman->GetLHandItem();
        m_eCurrentAction = eNone;
        m_pCurrentZAction = action;
        AutoPickupAmmo(action);
        UpdateContextActions(m_pCurrentZAction);
        UpdateAction(m_pCurrentZAction);
    }

    bool ZHitman3::IsKeyholeCamera() const
    {
        return m_pCameraControl && m_pCameraControl->m_eActiveMode == eCameraMode_Keyhole;
    }

    void ZHitman3::FindBodyDisposalGeometry()
    {
        m_pChuteColiGeom = nullptr;
        m_pBedGeom = nullptr;
        m_RailInfo.pRailGeom = nullptr;
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetRootTM(mat, pos);
        Glacier::ZVector3 direction(mat.data);
        Glacier::vnorm(direction);
        Glacier::vscalar(direction, -100.0f);
        pos.y += 25.0f;
        Glacier::COLI collision;
        collision.lp = pos;
        collision.ln = direction;
        collision.m_bBothSides = true;
        if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, -1, true, false))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(collision.ColiRef);
            const char* name = geom->Name();
            if (!Glacier::striwcmp(name, "*Rail*"))
            {
                m_RailInfo.pRailGeom = geom;
                m_RailInfo.vColiPt = collision.cp;
                m_RailInfo.vP1 = collision.vP1;
                m_RailInfo.vP2 = collision.vP2;
                m_RailInfo.vP3 = collision.vP3;
                geom->GetRootPoint(m_RailInfo.vP1);
                geom->GetRootPoint(m_RailInfo.vP2);
                geom->GetRootPoint(m_RailInfo.vP3);
            }
            else if (!Glacier::striwcmp(name, "*chutecontrol*"))
                m_pChuteColiGeom = geom;
            else if (!Glacier::striwcmp(name, "*Bed*"))
                m_pBedGeom = geom;
        }
    }

    namespace
    {
        template<class T>
        T* FactoryAction(ZHitman3& hitman, uint32_t id)
        {
            auto* action = hitman.CreateLnkAction(id);
            ZASSERT(action);
            return static_cast<T*>(action);
        }
        void PrepareActionStatus(ZHitman3& hitman)
        {
            // PC retains only the drag bit here; this is AND 0x800, not AND ~0x800.
            hitman.m_CurrentStatus &= 0x800u;
            if (hitman.m_CurrentStatus)
                hitman.ControlDrop(nullptr);
        }
        bool SmallItem(Glacier::ZItem* item) { return static_cast<int>(item->GetItemTemplate()->GetItemSize()) == 0; }
        bool DualPickup(ZHitman3& hitman, Glacier::ZItem* item)
        { return item && hitman.GetItemType(item) == EHM3ItemType::eHM3CustomHardballerPickup; } // PC 0x5EC4A0
        Glacier::ZMSGID ActionMessage(const char* name)
        { return Glacier::g_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
    }

    bool ZHM3ActionControl::ActOnCurrentAction()
    {
        switch (m_eCurrentAction)
        {
        case eOpenDoor: case eCloseDoor:
        {
            auto ref = m_rHitman; // The PC helpers pass a stack copy, not the control's member address.
            m_pCurrentActionObject->SendCommand(m_eCurrentAction == eOpenDoor ? 0x82F : 0x82A, &ref, nullptr);
            break;
        }
        case eLockDoor:
            m_pHitman->SendCommand(m_pCurrentActionObject, ActionMessage("MSG_LOCKDOOR"),
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_rHitman))); break;
        case eUnLockDoor: m_pHitman->StartActionUnlockDoor(m_pCurrentActionObject); break;
        case ePickLock: m_pHitman->StartActionPickLock(m_pCurrentActionObject); break;
        case ePushPerson:
            ZASSERT(m_pNearestFrontEnemy);
            m_pHitman->StartActionPushActor(m_pNearestFrontEnemy, true, 0, false); break;
        case eCombine: m_pHitman->CombineItems(m_pCombineMaster, m_pCombineItem1, m_pCombineItem2); break;
        case eLookKeyhole: m_pHitman->OnKeyholeEnter(m_pCurrentActionObject); break;
        case eTalk: case eElevatorButton: case eSurrendWeapon: case eStealTape:
            m_pCurrentActionObject->SendCommand(m_pCurrentZAction->m_msgMessage, nullptr, nullptr); break;
        case eHumanShield:
            ZASSERT(m_pNearestFrontEnemy);
            m_pHitman->StartActionHumanShield(m_pNearestFrontEnemy); break;
        case eHumanShieldRelease: m_pHitman->StartActionHumanShieldRelease(); break;
        case eDragBody: m_pHitman->StartActionDragBody(m_pCurrentActionObject); break;
        case ePutInSuitcase:
            m_pHitman->StartActionPutInSuitcase(static_cast<Glacier::ZItem*>(m_pCurrentActionObject)); break;
        case eHideWeapon: m_pHitman->StartActionHideWeapon(m_pCurrentActionObject); break;
        case eHideInCloset: m_pHitman->OnHideClosetEnter(m_pCurrentActionObject); break;
        case eOpenLid: case eCloseLid:
            m_pHitman->SendCommand(m_pCurrentActionObject, ActionMessage(m_eCurrentAction == eOpenLid ? "ContainerOpen" : "ContainerClose"),
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_rHitman))); break;
        case eUseKeyCard:
            m_pCurrentActionObject->SendCommand(ActionMessage("MSG_USEKEYCARD"),
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_rHitman)), nullptr); break;
        case eClimbHatch: m_pHitman->StartActionClimbHatch(m_pCurrentActionObject); break;
        case eStrangleInElevator:
            m_pHitman->StartActionStrangleInElevator(m_pCurrentActionObject, m_pHitman->m_pElevatorStrangleTarget); break;
        case ePutItemElevator:
            ZASSERT(m_pCurrentActionObject->IsDerivedFrom<Glacier::ZGROUP>());
            m_pHitman->StartActionPutItemElevator(static_cast<Glacier::ZGROUP*>(m_pCurrentActionObject)); break;
        case ePlaceItem: case ePlace:
            m_pHitman->StartActionPlaceItem(m_pItemContainer, m_pPlaceRetrieveItem);
            m_pItemContainer = nullptr; m_pPlaceRetrieveItem = nullptr; break;
        case ePlaceBomb: m_pCurrentActionObject->SendCommand(ActionMessage("PlaceBomb"), nullptr, nullptr); break;
        case eRetrieveItem: case eRetrieve:
            ZASSERT(m_pItemContainer && m_pItemContainer->IsDerivedFrom<Glacier::ZItemContainer>());
            m_pHitman->StartActionRetrieveItem(m_pItemContainer, m_pPlaceRetrieveItem);
            m_pItemContainer = nullptr; m_pPlaceRetrieveItem = nullptr; break;
        case eActionKill: m_pHitman->StartActionKill(m_pCurrentZAction); break;
        case eUseSwitch: case eUseLightSwitch: case eUseFireAlarm:
            m_pHitman->StartActionUseSwitch(m_pCurrentActionObject, m_eCurrentAction, true); break;
        case eHideBodyOnTable: m_pHitman->StartActionHideBodyOnTable(m_pCurrentZAction); break;
        case ePlaceItemToPos: m_pCurrentActionObject->SendCommand(ActionMessage("PlaceItemToPos"), nullptr, nullptr); break;
        case eHitmanUseWeaponStorage: m_pHitman->StartActionUseWeaponStorage(m_pCurrentZAction); break;
        case eBreakUtilBox: m_pHitman->StartActionBreakUtilityBox(m_pCurrentActionObject); break;
        case eExitKeyhole:
            if (m_pHitman->m_pCameraControl->m_eActiveMode == eCameraMode_Keyhole)
                m_pHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
            break;
        case eExitCloset:
            if (m_pHitman->m_pCameraControl->m_eActiveMode == eCameraMode_HideCloset
                && Glacier::g_pSysInterface->FrameTime.secs >= static_cast<int32_t>((m_pHitman->m_fLastEnterClosetTime + 0.5f) * 1024.0f))
                m_pHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
            break;
        case eADisposeBodyToDumpster: case eADisposeBodyToCrate: case eADisposeBodyGarbageTruck:
            m_pHitman->StartActionDropDeadBody(m_eCurrentAction == eADisposeBodyToDumpster ? 2 : m_eCurrentAction == eADisposeBodyToCrate ? 3 : 6,
                m_pHitman->GetDraggedActorRef(), static_cast<Glacier::ZGROUP*>(m_pCurrentZAction->m_pBaseGeom)); break;
        case eAThrowRail: case eAThrowChute:
            m_pHitman->StartActionDropDeadBody(m_eCurrentAction == eAThrowRail ? 4 : 5, m_pHitman->GetDraggedActorRef(), nullptr); break;
        default: return false;
        }
        // Recognized camera-exit actions return true even if no pop was necessary.
        return true;
    }

    bool ZHitman3::StartActionPlaceBomb(Glacier::ZGEOM* hitmanPosition, Glacier::ZGEOM* itemPosition, Glacier::ZItem* item,
                                      Glacier::Animation::Header* animation, int callbackFrame, bool enablePickup, bool mirror)
    {
        // VERIFIED WITH PC AT 0x602330
        bool otherWeapon = false;
        bSwapBack = false;
        auto* left = GetLHandItem();
        auto* right = GetRHandItem();
        if (GetRHandWeapon())
            otherWeapon = GetRHandWeapon() != item;
        if (left == item)
        {
            AddAction(11, 0);
        }
        else if (right != item)
        {
            if (right)
            {
                if (!EmptyRHand(true)) return false;
                if (otherWeapon && CheckActionQueueForId(11))
                    bSwapBack = true;
            }
            AddAction(8, item->GetRef());
        }
        auto* action = FactoryAction<ZHitmanActionPlaceBomb>(*this, 0x1000001Cu);
        action->m_pItem = item;
        action->m_pHitmanPosition = hitmanPosition;
        action->m_pAnimation = animation;
        action->m_iCallbackFrame = callbackFrame;
        action->m_pItemPosition = itemPosition;
        action->m_bMirror = mirror;
        action->m_bEnablePickup = enablePickup;
        return RunLnkAction(action);
    }

    bool ZHitman3::EmptyRHand(bool allowSwap)
    {
        if (m_bRightDualWeaponUnequipInProgress) return true;
        if (CheckActionQueueForId(10) || CheckActionQueueForId(0x10000004u)) return false;
        if (m_pDualWeaponsPickupItem) return DualWeaponsUnEquip(false);
        m_bRequestZoneValidate = true;
        auto* item = GetRHandItem();
        if (!item) return true;
        if (item->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED && (m_CurrentStatus & 0x800u))
            ControlDrop(nullptr);
        const uint32_t id = SmallItem(item) ? 6u
            : allowSwap && !GetLHandItem() && item->IsDerivedFrom<Glacier::ZItemWeapon>() ? 11u : 10u;
        if (CheckActionQueueForId(id)) return false;
        AddAction(id, 0);
        return true;
    }
    bool ZHitman3::EmptyLHand(bool allowSwap, bool dropSuitcase)
    {
        if (m_bLeftDualWeaponUnequipInProgress) return true;
        if (CheckActionQueueForId(9)) return false;
        if (m_pDualWeaponsPickupItem && GetItemType(GetLHandWeapon()) == EHM3ItemType::eHM3CustomHardballer)
            return DualWeaponsUnEquip(false);
        m_bRequestZoneValidate = true;
        auto* item = GetLHandItem();
        if (!item) return true;
        if (allowSwap && !item->IsDerivedFrom<Glacier::ZItemWeapon>())
        {
            Glacier::Animation::Header* headers[2] = {nullptr, nullptr};
            uint32_t mode;
            float blend;
            GetItemAssignedUBAnim(item, headers, &mode, &blend);
            if (headers[0]) allowSwap = false;
        }
        if (m_CurrentStatus & 0x800u) ControlDrop(nullptr);
        if (IsItemSuitcase(item, false))
        {
            if (IsItemSuitcase(item, false) && !CheckActionQueueForId(0x10000022u) && !dropSuitcase)
            { StartActionPutDownSuitcase(); return true; }
            if (CheckActionQueueForId(9)) return false;
            AddAction(9, 0); return true;
        }
        const uint32_t id = SmallItem(item) ? 5u : allowSwap && !GetRHandItem() ? 11u : 9u;
        if (CheckActionQueueForId(id)) return false;
        AddAction(id, 0); return true;
    }
    bool ZHitman3::HideRHandItem()
    {
        if (m_bRightDualWeaponUnequipInProgress) return true;
        auto* item = GetRHandItem();
        if (!item || !SmallItem(item)) return false;
        AttachRHandItem(0);
        item->SetState(Glacier::IS_HIDE, nullptr);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_OSD)
        {
            game->m_OSD->ActionPutItem(item);
            if (item->IsDerivedFrom<Glacier::ZItemWeapon>()) game->m_OSD->SetCrosshairVisible(false);
        }
        auto* menu = game->m_Gui->m_pInventoryMenu;
        const auto type = ZHM3ItemTool::GetHM3Type(item);
        if (type != menu->GetLastItemType()) menu->SetLastItemType(type);
        return true;
    }
    bool ZHitman3::HideLHandItem()
    {
        if (m_bLeftDualWeaponUnequipInProgress) return true;
        auto* item = GetLHandItem();
        if (!item || !SmallItem(item)) return false;
        AttachLHandItem(0);
        item->SetState(Glacier::IS_HIDE, nullptr);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_OSD) game->m_OSD->ActionPutItem(item);
        auto* menu = game->m_Gui->m_pInventoryMenu;
        const auto type = ZHM3ItemTool::GetHM3Type(item);
        if (type != menu->GetLastItemType()) menu->SetLastItemType(type);
        return true;
    }
    bool ZHitman3::IsCarryingCrate() const
    {
        auto* item = GetLHandItem();
        if (!item) return false;
        const auto type = ZHM3ItemTool::GetHM3Type(item);
        return static_cast<int>(type) == 89 || static_cast<int>(type) == 93;
    }
    void ZHitman3::StartActionPutDownSuitcase()
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        auto* action = FactoryAction<ZHitmanPutDownSuitcase>(*this, 0x10000022u);
        action->m_pAnimation = m_pPutDownSuitcase;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionUnlockDoor(Glacier::ZGEOM* door)
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        bool weapon = false;
        if (GetRHandItem()) { weapon = GetRHandWeapon() != nullptr; EmptyRHand(true); }
        auto* action = FactoryAction<ZHitmanUnlockDoor>(*this, 0x1000002Au);
        action->m_pAnimation = m_pAnimHMUnlockDoor;
        action->m_pDoor = door;
        RunLnkAction(action);
        if (weapon && CheckActionQueueForId(11)) AddAction(11, 0);
    }
    void ZHitman3::AddPickLockAction(Glacier::ZGEOM* door)
    {
        if (CheckActionQueueForId(0x10000005u)) return;
        DragBody(nullptr);
        auto* action = FactoryAction<ZHitmanActionPickLock>(*this, 0x10000005u);
        action->m_pLoop = m_pAnimPickLockLoop;
        auto* left = GetLHandItem();
        action->m_pEnd = (left && IsItemSuitcase(left, false)) || IsCarryingCrate()
            ? m_pAnimPickLockEndSuitcase : m_pAnimPickLockEnd;
        action->m_pDoor = door;
        m_pPickLockDoor = door;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionPickLock(Glacier::ZGEOM* door)
    {
        bSwapBack = false;
        if (GetLHandItem() && !GetLHandWeapon())
        {
            auto* item = GetLHandItem();
            if ((!item || !IsItemSuitcase(item, false)) && !IsCarryingCrate()
                && static_cast<int>(GetLHandItem()->GetItemTemplate()->GetItemSize()) == 1)
                SlipLeftHandItem(false);
        }
        EmptyRHand(true);
        if (CheckActionQueueForId(11)) bSwapBack = true;
        AddPickLockAction(door);
    }
    void ZHitman3::StartActionDragBody(Glacier::ZGEOM* actor)
    {
        if (GetLHandItem()) EmptyLHand(true, false);
        ZASSERT(actor);
        auto* action = FactoryAction<ZHitmanActionStartDragBody>(*this, 0x10000033u);
        action->m_pTarget = actor;
        action->m_pAnimation = m_pAnimStartDragBody;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionDropDeadBody(int mode, Glacier::ZREF actor, Glacier::ZGROUP* group)
    {
        if (!actor || CurrentLnkActionId()) return;
        if (auto* weapon = GetRHandWeapon())
        {
            if (static_cast<int>(weapon->GetItemTemplate()->GetItemSize()) == 1) SlipRightHandItem(false);
        }
        else if (GetRHandItem() && CanDropItem(GetRHandItem())) SlipRightHandItem(false);
        auto* action = FactoryAction<ZHitmanActionDropDeadBody>(*this, 0x10000009u);
        action->m_pActor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(actor));
        ZASSERT(!group || group->IsDerivedFrom<Glacier::ZGROUP>());
        action->m_pGroup = group;
        action->m_nMode = mode;
        switch (mode)
        {
        case 2: case 3: case 4: case 6: action->m_pAnimation = m_pAnimDisposeBody; break;
        case 5: action->m_pAnimation = m_pAnimDisposeBody1; break;
        case 7: action->m_pAnimation = m_pAnimDisposeBodyTable; break;
        default: ZASSERT(false); break;
        }
        RunLnkAction(action);
    }
    void ZHitman3::StartActionPutInSuitcase(Glacier::ZItem* item)
    {
        if (CurrentLnkActionId()) return;
        AddAction(4, item->GetRef());
        auto* action = ZUniMemory::New<ZHitmanActionSuitcase>(this, item, m_pAnimSuitcaseRetrieve, true);
        ZASSERT(action);
        RunLnkAction(action);
    }
    void ZHitman3::StartActionHideWeapon(Glacier::ZGEOM* container)
    {
        if (CurrentLnkActionId()) return;
        auto* heldContainer = GetRHandItem();
        ZASSERT(heldContainer && heldContainer->IsDerivedFrom<Glacier::ZItemContainer>());
        auto* action = FactoryAction<ZHitmanActionHideWeapon>(*this, 0x1000000Du);
        action->m_pContainer = static_cast<Glacier::ZItemContainer*>(heldContainer);
        action->m_pItem = static_cast<Glacier::ZItem*>(container);
        action->m_pAnimation = GetAnimHeaderFromVariation(Glacier::ZLNKWHANDS::m_pPickupItemRight,
            static_cast<uint8_t>(m_iAnimVariationFlags), Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        RunLnkAction(action);
    }
    void ZHitman3::StartActionClimbHatch(Glacier::ZGEOM* hatch)
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        Glacier::ZItem* restoreLeft = nullptr;
        if (m_pDualWeaponsPickupItem)
        {
            if (IsDualWeaponInBothHands()) m_DontAnimateAttachers = 1;
        }
        else
        {
            auto* right = GetRHandItem();
            if (right && !right->IsDerivedFrom<Glacier::ZItemWeapon>()
                && right->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED) SlipRightHandItem(false);
            auto* left = GetLHandItem();
            if (left)
            {
                if (!left->IsDerivedFrom<Glacier::ZItemWeapon>() && left->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED)
                    SlipLeftHandItem(false);
                else if (SmallItem(left)) { restoreLeft = left; AddAction(5, 0); }
            }
        }
        auto* action = ZUniMemory::New<ZHitmanActionClimbHatch>(0x10000014u, this, hatch);
        ZASSERT(action);
        action->m_pAnimation = m_pAnimClimbHatch;
        RunLnkAction(action);
        if (restoreLeft) AddAction(7, restoreLeft->GetRef());
    }
    void ZHitman3::StartActionStrangleInElevator(Glacier::ZGEOM* elevator, ZHM3Actor* actor)
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        auto* action = FactoryAction<ZHitmanStartStrangleInElev>(*this, 0x10000032u);
        action->m_pAnimation = m_pAnimStartStrangleInElev;
        action->m_pActor = actor;
        action->m_pElevator = elevator;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionPutItemElevator(Glacier::ZGROUP* elevator)
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        auto* action = FactoryAction<ZHitmanBoxToElevator>(*this, 0x1000003Du);
        action->m_pAnimation = m_pBoxToElevator;
        action->m_pElevator = elevator;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionUseSwitch(Glacier::ZGEOM* geom, EHM3Action type, bool flag)
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        auto* action = FactoryAction<ZHitmanActionUseSwitch>(*this, 0x10000024u);
        EmptyLHand(GetRHandItem() == nullptr, false);
        switch (type)
        {
        case eUseSwitch: action->m_pAnimation = m_pAnimUseSwitch; action->m_fDistance = 45.0f; break;
        case eUseLightSwitch: action->m_pAnimation = m_pAnimUseSwitch; action->m_fDistance = 55.0f; action->m_fSideOffset = 13.0f; break;
        case eUseFireAlarm: action->m_pAnimation = m_pAnimUseFirealarm; action->m_fDistance = 75.0f; break;
        default: ZASSERT(false); break;
        }
        action->m_bSendCommand = flag;
        action->m_pTarget = geom;
        RunLnkAction(action);
    }
    void ZHitman3::AddPlaceAction(uint32_t id, Glacier::ZItem* item, Glacier::ZItemContainer* container)
    {
        auto* action = ZUniMemory::New<ZHM3PlaceAction>(id);
        ZASSERT(action);
        action->m_pItem = item;
        action->m_pContainer = container;
        action->m_pAlreadyHeldAnimation = nullptr;
        action->m_pAnimation = GetAnimHeaderFromVariation(id == 0x1000001Eu ? Glacier::ZLNKWHANDS::m_pPickupItemRight : Glacier::ZLNKWHANDS::m_pPickupItemLeft,
            static_cast<uint8_t>(m_iAnimVariationFlags), Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        RunLnkAction(action);
    }
    void ZHitman3::AddRetrieveAction(uint32_t id, Glacier::ZItem* item, Glacier::ZItemContainer* container)
    {
        auto* action = ZUniMemory::New<ZHM3RetrieveAction>(id);
        ZASSERT(action);
        action->m_pItem = item;
        action->m_pContainer = container;
        action->m_pAlreadyHeldAnimation = nullptr;
        action->m_pAnimation = GetAnimHeaderFromVariation(id == 0x10000020u ? Glacier::ZLNKWHANDS::m_pPickupItemRight : Glacier::ZLNKWHANDS::m_pPickupItemLeft,
            static_cast<uint8_t>(m_iAnimVariationFlags), Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        RunLnkAction(action);
    }
    void ZHitman3::StartActionPlaceItem(Glacier::ZItemContainer* container, Glacier::ZItem* item)
    {
        if (CurrentLnkActionId()) return;
        auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        if (level && level->PlaceItemToContainer(container, item))
        { level->OnHitmanPlaceItemToContainer(container, item); return; }
        auto* left = GetLHandItem();
        auto* right = GetRHandItem();
        uint32_t id = 0x1000001Eu;
        if (left && left == container)
        {
            if (right != item)
            {
                if (right && m_pDualWeaponsPickupItem && DualPickup(*this, item))
                {
                    DualWeaponsUnEquipRight(right, true);
                    AttachRHandItem(item->GetRef());
                    item->SetState(Glacier::eIS_NORMAL, nullptr);
                }
                else
                {
                    if (right) EmptyRHand(false);
                    AddAction(8, item->GetRef());
                }
            }
        }
        else if (right && right == container)
        {
            if (left && left != item) EmptyLHand(false, false);
            if (left != item) AddAction(7, item->GetRef());
            id = 0x1000001Fu;
        }
        else if (!right || right != item)
        {
            if (left && left == item) id = 0x1000001Fu;
            else if (m_pDualWeaponsPickupItem && DualPickup(*this, item))
            {
                DualWeaponsUnEquip(true);
                AttachRHandItem(item->GetRef());
                item->SetState(Glacier::eIS_NORMAL, nullptr);
            }
            else
            {
                if (right) EmptyRHand(false);
                AddAction(8, item->GetRef());
            }
        }
        AddPlaceAction(id, item, container);
        if (item && item->IsDerivedFrom<ZHM3ItemBomb>()) ArmBomb(item);
    }
    void ZHitman3::StartActionRetrieveItem(Glacier::ZItemContainer* container, Glacier::ZItem* item)
    {
        if (CurrentLnkActionId()) return;
        item->GetItemTemplate(); // PC preserves this virtual query before type classification.
        if (GetItemType(item) == EHM3ItemType::eHM3RemoteBomb)
        {
            for (uint32_t i = 0; i < m_PlantedBombs.Count(); ++i)
                if (m_PlantedBombs.m_Array[i] == item) { m_PlantedBombs.Remove(i); break; }
        }
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* level = game->m_LevelControl;
        if (level && level->RetrieveItemFromContainer(container, item))
        { level->OnHitmanRetrieveItemFromContainer(container, item); return; }
        auto* left = GetLHandItem();
        auto* right = GetRHandItem();
        const bool weapon = item->IsDerivedFrom<ZHM3ItemWeapon>();
        const auto notify = [&]() { game->m_OSD->ActionGetItem(item); };
        if (left && left == container)
        {
            if (right) EmptyRHand(false);
            AddRetrieveAction(0x10000020u, item, container);
            if (weapon && GetItemType(item) != EHM3ItemType::eHM3CustomHardballerPickup) notify();
            else AddAction(6, item->GetRef());
        }
        else if (right && right == container)
        {
            if (left) EmptyLHand(false, false);
            AddRetrieveAction(0x10000021u, item, container);
            if (weapon && GetItemType(item) != EHM3ItemType::eHM3CustomHardballerPickup) notify();
            else AddAction(5, item->GetRef());
        }
        else if (weapon)
        {
            EmptyRHand(false);
            AddRetrieveAction(0x10000020u, item, container);
            notify();
            if (GetItemType(item) == EHM3ItemType::eHM3CustomHardballerPickup) AddAction(6, item->GetRef());
        }
        else
        {
            if (left) EmptyLHand(false, false);
            AddRetrieveAction(0x10000021u, item, container);
            AddAction(5, item->GetRef());
        }
    }
    void ZHitman3::StartActionKill(Glacier::ZAction* action)
    {
        if (auto* receiver = Glacier::ZGEOM::RefToPtr(action->m_rReceiver))
            SendCommand(receiver, ActionMessage("CutSequence_StartScene"), nullptr);
    }
    void ZHitman3::StartActionHideBodyOnTable(Glacier::ZAction* action)
    {
        if (CurrentLnkActionId()) return;
        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus)
        {
            StartActionDropDeadBody(7, GetDraggedActorRef(), static_cast<Glacier::ZGROUP*>(action->m_pBaseGeom));
            action->Hide();
        }
    }
    void ZHitman3::StartActionUseWeaponStorage(Glacier::ZAction* event)
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        if (auto* storage = static_cast<ZHitmanWeaponStorage*>(event->m_pBaseGeom->FindEvent("ZHitmanWeaponStorage")))
            storage->UpdateStorage();
        auto* action = FactoryAction<ZHitmanActionPlaceItemToPos>(*this, 0x10000026u);
        action->m_pItem = GetRHandWeapon();
        action->m_pTarget = event->m_pBaseGeom;
        action->m_bEnablePickup = true;
        action->m_nCommand = 36;
        action->m_pReceiver = event->m_pBaseGeom;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionBreakUtilityBox(Glacier::ZGEOM* geom)
    {
        if (CurrentLnkActionId()) return;
        PrepareActionStatus(*this);
        if (!EmptyRHand(false) || !EmptyLHand(false, false)) return;
        auto* action = FactoryAction<ZHitmanBreakUtilBox>(*this, 0x10000027u);
        action->m_pAnimation = m_pBreakUtilBox;
        action->m_pTarget = static_cast<Glacier::ZGROUP*>(geom);
        RunLnkAction(action);
    }
    void ZHitman3::CombineItems(Glacier::ZGEOM* master, Glacier::ZItem* first, Glacier::ZItem* second)
    {
        Glacier::ZItem* pair[2] = {first, second}; // PC SCombineItemInfo is precisely these two pointers.
        master->SendCommand(m_msgCombineItems, pair, nullptr);
    }
    bool ZHitman3::IsInElevator() const { return m_rContainingElevator != 0; }
    float ZHitman3::GetElevatorDeltaY() const
    {
        float delta = 0.0f;
        if (m_rContainingElevator)
            if (auto* elevator = Glacier::ZGEOM::RefToPtr(m_rContainingElevator))
                elevator->SendCommand(m_msgRequestDeltaY, &delta, nullptr);
        return delta;
    }
    void ZHitman3::OnKeyholeEnter(Glacier::ZGEOM* door)
    {
        SPeekKeyHoleRequest request;
        request.rPeeker = m_rThis;
        request.rDoor = door->GetRef();
        SendCommand(door, ActionMessage("MSG_PEEKHOLEREQUEST"), &request);
        const Glacier::ZVector3 rotation(0.0f, 3.1415927f, 0.0f);
        // PC mrot (0x4371C0) applies vrot to each of the three stored matrix rows.
        Glacier::vrot(request.mCamMat.XAxis(), rotation);
        Glacier::vrot(request.mCamMat.YAxis(), rotation);
        Glacier::vrot(request.mCamMat.ZAxis(), rotation);
        m_pCameraControl->SetObservationMatPos(request.mCamMat, request.vCamPos);
        m_pCameraControl->PushCameraMode(eCameraMode_Keyhole);
        DisableControls(true);
        m_bUseAction = true;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = true;
        if (m_CurrentStatusExtended & 0x800u) m_ForceFlags.m_bForceCrouch = true;
    }
    void ZHitman3::SendObjectVisibleUpdate()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        SObjectVisiblePayload payload{game->m_Hitman3->GetRef(), m_iObjectVisibleFlags[0], m_iObjectVisibleFlags[1]};
        Glacier::ZGEOM* spectators[64];
        const auto count = Glacier::ZCheckVisible::m_pCheckVisible->GetCurrentSpectators(this, spectators, 64);
        for (uint32_t i = 0; i < count; ++i) spectators[i]->SendCommand(2338, &payload, this);
        m_iLastObjectVisibleFlags[0] = m_iObjectVisibleFlags[0];
        m_iLastObjectVisibleFlags[1] = m_iObjectVisibleFlags[1];
    }
    void ZHitman3::OnHideClosetEnter(Glacier::ZGEOM* closet)
    {
        m_fLastEnterClosetTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
        DragBody(nullptr);
        Glacier::ZMat3x3 mat;
        Glacier::mreset(mat);
        Glacier::ZVector3 pos;
        closet->GetCen(pos);
        closet->GetRootMatPos(mat, pos);
        m_pCameraControl->SetObservationMatPos(mat, pos);
        m_pCameraControl->PushCameraMode(eCameraMode_HideCloset);
        DisableControls(true);
        m_bUseAction = true;
        m_bVisibleToCameraUpdate = false;
        m_pCloset = closet;
        closet->Hide(true);
        m_CurrentStatusExtended |= 0x40000u;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->m_bForceHideCrosshair = true;
        closet->SendCommand(ActionMessage("actionhide"), nullptr, nullptr);
        if (GetRHandItem()) GetRHandItem()->Hide(true);
        if (GetLHandItem()) GetLHandItem()->Hide(true);
        m_iObjectVisibleFlags[0] |= 0x1000u;
        SendObjectVisibleUpdate();
        Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableActor(this);
        if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl) level->OnHitmanHideInCloset(closet);
        PlayFootStep(Glacier::ZLNKWHANDS::CENTER);
    }

    ZHM3ItemAmmo* ZHitman3::GetInventoryAmmo(Glacier::ZItemTemplateAmmo* itemTemplate)
    {
        if (!m_pInventoryEvent) return nullptr;
        const auto ref = m_pInventoryEvent->GetItemFromItemTemplate(itemTemplate, false);
        if (!ref) return nullptr;
        auto* geom = Glacier::ZGEOM::RefToPtr(ref);
        return geom && geom->IsDerivedFrom<ZHM3ItemAmmo>() ? static_cast<ZHM3ItemAmmo*>(geom) : nullptr;
    }
    ZHM3ItemAmmo* ZHitman3::GetInventoryAmmoFor(ZHM3ItemWeapon* weapon)
    {
        if (!m_pInventoryEvent) return nullptr;
        ZASSERT(weapon && weapon->IsDerivedFrom<ZHM3ItemWeapon>());
        auto* itemTemplate = weapon->GetItemTemplate();
        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate);
        if (!weaponTemplate->CanHaveMagazines()) return nullptr;
        return GetInventoryAmmo(weaponTemplate->GetAmmoTemplate(0));
    }
    ZHM3ItemAmmo* ZHitman3::CreateInventoryAmmoFor(Glacier::ZItemWeapon* weapon)
    {
        auto* itemTemplate = weapon->GetAmmoTemplate();
        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateAmmo>());
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* item = itemTemplate->CreateItem(hitman->Parent(), Glacier::ZItemTemplate::kItemGroupId, false, false);
        ZASSERT(item && item->IsDerivedFrom<ZHM3ItemAmmo>());
        auto* ammo = static_cast<ZHM3ItemAmmo*>(item);
        ammo->SetNrProjectiles(0);
        ammo->SetItemOwner(hitman->GetRef(), hitman->Parent(), true, true);
        ammo->SetState(Glacier::IS_HIDE, nullptr);
        return ammo;
    }
    void ZHitman3::MergeWeaponAmmo(ZHM3ItemWeapon* source, ZHM3ItemWeapon* destination)
    {
        ZASSERT(source && source->IsDerivedFrom<ZHM3ItemWeapon>());
        ZASSERT(destination && destination->IsDerivedFrom<ZHM3ItemWeapon>());
        auto* ammo = GetInventoryAmmoFor(destination);
        if (!ammo) ammo = CreateInventoryAmmoFor(destination);
        ZASSERT(ammo && ammo->IsDerivedFrom<ZHM3ItemAmmo>());
        ammo->SetNrProjectiles(source->GetProjectilesInMagazine() + ammo->GetNrProjectiles());
        ZHM3WeaponsControl::UpdateWeaponBulletInfo(destination);
    }
    bool ZHitman3::DualWeaponsUnEquipLeft(Glacier::ZItem* item, bool immediate)
    {
        ZASSERT(item && item->IsDerivedFrom<ZHM3ItemWeapon>());
        ZASSERT(GetItemType(GetRHandItem()) == EHM3ItemType::eHM3CustomHardballer);
        auto* weapon = static_cast<ZHM3ItemWeapon*>(item);
        auto* itemTemplate = weapon->GetItemTemplate();
        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        DualWeaponsStoreAmmoForWeapon(static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate), weapon);
        auto* ammo = GetInventoryAmmoFor(m_pDualWeaponsPickupItem);
        ammo->SetNrProjectiles(weapon->GetProjectilesInMagazine() + ammo->GetNrProjectiles());
        auto* pickupTemplate = m_pDualWeaponsPickupItem->GetItemTemplate();
        ZASSERT(pickupTemplate && pickupTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        auto* master = static_cast<ZHM3ItemTemplateWeapon*>(pickupTemplate)->GetHM3ItemType() == EHM3ItemType::eHM3CustomHardballerPickup
            ? GetWeaponTemplateInWeaponsGroup(EHM3ItemType::eHM3CustomHardballer) : nullptr;
        if (immediate)
        {
            ForceLHandItem(nullptr, true);
            DualWeaponsDestroyWeapons(master, true);
        }
        else
        {
            AddAction(5, 0);
            auto* action = static_cast<ZHitmanActionDestroyDualWeapons*>(CreateLnkAction(0x10000037u));
            action->SetWeaponTemplate(master);
            action->m_bKeepRight = true;
            RunLnkAction(action);
        }
        m_bLeftDualWeaponUnequipInProgress = true;
        return true;
    }
    void ZHitman3::StartActionHumanShield(ZHM3Actor* actor)
    {
        if (CurrentLnkActionId()) return;
        ZASSERT(actor);
        auto* leftWeapon = GetLHandWeapon();
        if (leftWeapon && GetItemType(leftWeapon) == EHM3ItemType::eHM3CustomHardballer) DualWeaponsUnEquipLeft(leftWeapon, true);
        else if (m_CurrentStatus & 0x800u) ControlDrop(nullptr);
        else if (GetLHandItem())
        {
            if (!SmallItem(GetLHandItem())) SlipLeftHandItem(false);
            else HideLHandItem();
        }
        auto* action = FactoryAction<ZHitmanActionHumanShield>(*this, 0x1000000Au);
        action->m_pAnimation = m_pAnimHumanShieldGrab;
        action->m_pActor = actor;
        RunLnkAction(action);
    }
    void ZHitman3::StartActionHumanShieldRelease()
    {
        if (CurrentLnkActionId()) return;
        ZHM3WeaponsControl::m_Flags.m_bHumanShieldAimModeActive = false;
        auto* action = FactoryAction<ZHitmanActionHumanShieldRelease>(*this, 0x10000012u);
        action->m_pAnimation = m_pAnimHumanShieldRelease;
        RunLnkAction(action);
    }
    bool ZHitman3::CanReachPushTarget(ZHM3Actor* actor, bool collisionFallback)
    {
        if (actor->m_Flags.m_bNearDeath) return false;
        Glacier::ZVector3 from{}, to{};
        GetRootPoint(from); actor->GetRootPoint(to);
        const auto& location = m_pkBoid->m_pMetaNode->m_Location;
        if (location.m_Inside)
        {
            const float endpointXZ[2] = {to.x, to.z};
            float wall[2][3];
            float selectedPoint[3];
            bool hitWall;
            Glacier::g_pEngineData->m_pPathfinder4Data->FindWallIntersection(location, endpointXZ,
                static_cast<float>(Glacier::vdist(from, to) * 2.0), wall, selectedPoint, hitWall, nullptr, false, false);
            if (!hitWall) return true;
        }
        if (!collisionFallback) return false;
        Glacier::COLI collision;
        collision.lp = from; collision.lp.y += 50.0f;
        collision.ln = to - from;
        return !Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 33, -1, true, false);
    }
    void ZHitman3::StartActionPushActor(ZHM3Actor* actor, bool usePushAnimation, int level, bool flag)
    {
        ZASSERT(actor->IsDerivedFrom<ZHM3Actor>());
        if (CurrentLnkActionId() || !CanReachPushTarget(actor, true) || !actor->m_Flags.m_bIsInInterruptableState) return;
        if (m_CurrentStatus & 0x800u) ControlDrop(nullptr);
        auto* left = GetLHandItem();
        if (left && IsItemSuitcase(left, false)) SlipLeftHandItem(false);
        else if (left && !IsDualWeapon(left))
        {
            if (!SmallItem(left)) SlipLeftHandItem(false);
            else HideLHandItem();
        }
        bool special = false, large = false;
        if (auto* right = GetRHandItem())
        {
            const auto type = ZHM3ItemTool::GetHM3Type(right);
            special = type == EHM3ItemType::eHM3CC_FiberWire_01 || type == EHM3ItemType::eHM3RemoteBomb || type == EHM3ItemType::eHM3RemoteControl;
            large = static_cast<int>(right->GetItemTemplate()->GetItemSize()) == 1;
        }
        if (level == 2)
        {
            auto* control = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
            const bool mayDisarm = !control || control->OnHitmanMayDisarmTarget(actor);
            if (actor->GetRHandWeapon() && mayDisarm)
            {
                auto* action = FactoryAction<ZHitmanActionCloseCombatDisarmTarget>(*this, 0x10000031u);
                action->m_pActor = actor; action->m_pAnimation = m_pAnimDisarmTakeGun; action->m_pFastAnimation = m_pAnimDisarmTakeGunFast;
                action->m_pActorAnimation = actor->GetAnimHeaderFromHandleName("/CloseCombat/Pacify_Front_Take_Gun01");
                action->m_psSound = "/CloseCombat/Pacify_Ambient_01";
                RunLnkAction(action);
                m_pLastCloseCombatStunTarget = actor;
                if (special) HideRHandItem();
                return;
            }
            if (!IsFirstPersonCamera() && !IsInElevator() && m_pLastCloseCombatStunTarget != actor)
            {
                m_pLastCloseCombatStunTarget = actor;
                auto* action = FactoryAction<ZHitmanActionCloseCombatStunTarget>(*this, 0x10000030u);
                action->m_pActor = actor; action->m_pAnimation = m_pAnimStunFront;
                action->m_pActorAnimation = actor->GetAnimHeaderFromHandleName("/CloseCombat/Pacify_Front_01");
                action->m_psSound = "/CloseCombat/Pacify_Ambient_01";
                RunLnkAction(action);
                if (large) SlipRightHandItem(false);
                return;
            }
        }
        auto* action = FactoryAction<ZHitmanActionPushActor>(*this, 0x10000003u);
        if (usePushAnimation || level != 2) action->m_pAnimation = m_pAnimPush;
        else
        {
            action->m_pAnimation = GetAnimHeaderFromHandleName(IsFirstPersonCamera() ? "/FirstPerson/UB_1P_Front_Hit_Combo" : "/CloseCombat/Front_Hit_Combo");
            if (IsFirstPersonCamera()) action->m_fBlend = 2.0f;
            actor->m_pSpecialPushAnim = actor->GetAnimHeaderFromHandleName("/Push/Trip_Front");
        }
        action->m_pActor = actor;
        action->m_bFlag = flag;
        RunLnkAction(action);
        if (large) SlipRightHandItem(false);
    }
}
