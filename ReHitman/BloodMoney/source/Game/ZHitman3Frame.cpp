#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZBloodTrails.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Game/ZHM3MovementStates.h>
#include <BloodMoney/Game/ZTie.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBaseGeomRoomList.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZActionDispatcher.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/ZWaterManager.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cfloat>

namespace Hitman
{
    namespace
    {
        Glacier::Action::ZHandle CycleInventory("CycleInventory"); // PC 0x9B1114
        int InventoryCycleIndex = 0; // PC 0x9B10EC; shared across inventory instances.
        Glacier::ZMessageResolver ActivateEmitter("Activate"); // PC 0x9B12E0
        Glacier::ZVector3 LastClearancePosition; // PC 0x9B0EF8
        float LastWaterRippleTime = -1.0f; // PC 0x8019C0
        Glacier::ZVector3 LastWaterRipplePosition(FLT_MAX, FLT_MAX, FLT_MAX);

        // PC 0x5F4EB0. Other items take the ordinary drop-action path.
        bool HasThrowAnimation(ZHitman3& hitman, Glacier::ZItem* item)
        {
            if (item->IsDerivedFrom<ZHM3ItemWeapon>() || hitman.IsItemSuitcase(item, false))
                return true;
            switch (static_cast<int>(hitman.GetItemType(item)))
            {
            case 300: case 173: case 67: case 89: case 93:
            case 51: case 52: case 53: case 54: case 312:
                return true;
            default:
                return false;
            }
        }

        // PC 0x5F6E70. The right-hand syringes bypass the disguise weapon list.
        bool AreHeldWeaponsAllowed(ZHitman3& hitman)
        {
            auto* right = hitman.GetRHandWeapon();
            auto* left = hitman.GetLHandWeapon();
            if (right)
            {
                const int type = static_cast<int>(hitman.GetItemType(right));
                if (type == 9 || type == 38)
                    return true;
            }
            else if (!left)
                return true;
            if (!hitman.m_pCurrentSuit)
                return false;
            auto& allowed = hitman.m_pCurrentSuit->m_rtWeaponsAllowed;
            const auto contains = [&allowed](Glacier::ZItemWeapon* weapon, bool checkTemplate)
            {
                Glacier::RefRun run;
                allowed.RunInitNxtRef(&run);
                for (auto ref = allowed.RunNxtRef(&run); run; ref = allowed.RunNxtRef(&run))
                {
                    auto* itemTemplate = Glacier::ZGEOM::RefToPtr(ref);
                    if (checkTemplate)
                        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<Glacier::ZItemTemplateWeapon>());
                    if (itemTemplate == weapon->GetWeaponTemplate())
                        return true;
                }
                return false;
            };
            if (right && !contains(right, false))
                return false;
            return !left || contains(left, true);
        }
    }

    // PC 0x618620. The native inventory-to-player adjustment is a base-class cast.
    void ZHM3Inventory::CycleInventoryToHands()
    {
        auto* hitman = static_cast<ZHitman3*>(this);
        if (hitman->m_pActionDispatcher->m_pCurrentAction || !CycleInventory.Digital() || !m_pInventory)
            return;
        if (InventoryCycleIndex == static_cast<int>(m_pInventory->Count()))
            hitman->EmptyRHand(false);
        else
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(m_pInventory->GetRefNr(InventoryCycleIndex));
            if (geom && geom->IsDerivedFrom<Glacier::ZItem>())
                hitman->UseItem(static_cast<Glacier::ZItem*>(geom));
        }
        ++InventoryCycleIndex;
        if (InventoryCycleIndex > static_cast<int>(m_pInventory->Count()))
            InventoryCycleIndex = 0;
    }

    // PC 0x5F2580. GETELEVBOUND supplies an optional geometry, not a REF.
    void ZHitman3::UpdateElevatorState()
    {
        m_bHMIsOnTopOfElevator = false;
        const auto closest = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->FindClosestElevator(GetRef(), 1000.0f);
        if (closest)
        {
            auto* elevator = Glacier::ZGEOM::RefToPtr(closest);
            Glacier::ZGEOM* bound = nullptr;
            auto* engine = Glacier::g_pSysInterface->m_pEngineData;
            SendCommand(elevator, engine->RegisterZMsg("GETELEVBOUND", 0, __FILE__, __LINE__), &bound);
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 center, size;
            if (bound)
            {
                bound->GetSize(size);
                bound->GetRootTM(matrix, center);
                bound->GetCen(center);
                bound->GetRootPoint(center);
                size.y += 50.0f;
            }
            else
            {
                elevator->GetSize(size);
                elevator->GetRootTM(matrix, center);
                center.y += size.y;
            }
            Glacier::ZGEOM* hatch = nullptr;
            elevator->SendCommand(engine->RegisterZMsg("GetHatchGeom", 0, __FILE__, __LINE__), &hatch, nullptr);
            if (hatch && !bound)
                size.y += 100.0f;
            Glacier::ZMat3x3 playerMatrix;
            Glacier::ZVector3 position;
            GetRootTM(playerMatrix, position);
            position -= center;
            Glacier::vmtmul(position, matrix.data);
            if (std::fabs(position.x) <= size.x && std::fabs(position.y) <= size.y
                && std::fabs(position.z) <= size.z)
                m_rContainingElevator = closest;
            else
                m_rContainingElevator = 0;
        }
        else
            m_rContainingElevator = 0;
        if (m_rContainingElevator)
        {
            Glacier::ZVector3 elevatorPosition, position;
            Glacier::ZGEOM::RefToPtr(m_rContainingElevator)->GetRootPoint(elevatorPosition);
            GetRootPoint(position);
            m_bHMIsOnTopOfElevator = std::fabs(position.y - elevatorPosition.y) > 150.0f;
        }
    }

    // PC 0x603B90. Runs before this frame's input sampling.
    void ZHitman3::ControlActions()
    {
        auto* gui = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui;
        if (!gui || gui->m_bDisabled)
            return;
        const bool canAct = (!IsDoingLinkActions() && !IsFiringWeapon()) || GetActiveMovementType() == 9;
        if (m_fMapClosedTime != 0.0f || !canAct)
            return;
        if (!ZHM3InputControl::m_bActive)
            return;
        if (m_bDropItem)
        {
            auto* right = GetRHandItem();
            auto* left = GetLHandItem();
            if (right && IsDropThrowItemAllowed(right))
                ControlDrop(right);
            else if (left && IsDropThrowItemAllowed(left))
                ControlDrop(left);
            else
            {
                const bool dragging = (m_CurrentStatus & 0x800u) != 0;
                // PC ControlActions mutates status with AND; this is not a pure drag-bit test.
                m_CurrentStatus &= 0x800u;
                if (dragging)
                    DragBody(0);
                else if (m_pHumanShieldTarget)
                {
                    auto* movement = static_cast<ZHM3MovementHumanShield*>(GetMovement(Glacier::HM3MC_HUMANSHIELD));
                    if (!movement->m_bReloadFocalStackPushed)
                    {
                        auto* target = m_pHumanShieldTarget;
                        movement->TerminateControl(false);
                        if (m_RailInfo.pRailGeom)
                        {
                            movement->m_bTerminateResumeFromZombieState = false;
                            StartActionDropDeadBody(4, target->GetRef(), nullptr);
                        }
                        else
                            StartActionPushActor(target, true, 0, true);
                    }
                }
            }
            return;
        }
        if (!ZHM3InputControl::m_bActive || !m_bThrowItem)
            return;
        if (m_CurrentStatus & 0x800u)
        {
            ControlDrop(nullptr);
            return;
        }
        if (CheckActionQueueForId(0x10000004u))
            return;
        if (m_pDualWeaponsPickupItem)
        {
            if (!CheckActionQueueForId(7) && !CheckActionQueueForId(8)
                && !CheckActionQueueForId(12) && !CheckActionQueueForId(13)
                && IsDropThrowItemAllowed(m_pDualWeaponsPickupItem))
            {
                if (IsCarryingSuitcase(false))
                    DualWeaponsThrowCarryingSuitcase();
                else
                {
                    auto* pickup = m_pDualWeaponsPickupItem;
                    DualWeaponsUnEquip(true);
                    AttachRHandItem(pickup->GetRef());
                    pickup->SetState(Glacier::eIS_NORMAL, nullptr);
                    StartActionThrowItem(pickup);
                }
            }
            return;
        }
        auto* item = GetRHandItem();
        auto* left = GetLHandItem();
        bool useLeft = !item;
        if (item && left && !IsDropThrowItemAllowed(item) && IsDropThrowItemAllowed(left))
        {
            if (!HasThrowAnimation(*this, left))
            {
                if (!CheckActionQueueForId(9))
                    AddAction(9, 0);
                return;
            }
            useLeft = HideRHandItem();
        }
        if (useLeft)
            item = GetLHandItem();
        if (!item || !IsDropThrowItemAllowed(item))
            return;
        if (HasThrowAnimation(*this, item))
            StartActionThrowItem(item);
        else if (!CheckActionQueueForId(useLeft ? 9u : 10u))
            AddAction(useLeft ? 9u : 10u, 0);
    }

    // PC 0x5FBE40; retain the five nearest entries in descending distance order.
    void ZHitman3::UpdateNearEnemiesList()
    {
        m_NearEnemiesList.Clear();
        auto* tracked = Glacier::ZLIST::m_TrackLinkObjectsInstance;
        if (!tracked)
            return;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetRootTM(matrix, position);
        if (auto* list = tracked->m_pZList)
        {
            Glacier::RefRun run;
            list->RunInitNxtRef(&run);
            for (auto ref = list->RunNxtRef(&run); run; ref = list->RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (!geom || !geom->IsDerivedFrom<ZHM3Actor>() || geom == this)
                    continue;
                auto* actor = static_cast<ZHM3Actor*>(geom);
                if (actor->m_ActorSpeciesValue || !actor->GetActorState())
                    continue;
                Glacier::ZMat3x3 actorMatrix;
                Glacier::ZVector3 actorPosition, direction;
                actor->GetRootTM(actorMatrix, actorPosition);
                Glacier::vsub(direction, actorPosition, position);
                Glacier::vnorm(direction);
                Glacier::vscalar(direction, -1.0f);
                SNearEnemy enemy{};
                enemy.m_pActor = actor;
                enemy.m_fDistance = Glacier::vdist(position, actorPosition);
                enemy.m_fAngle = std::acos(direction.z * matrix.data[2]
                    + direction.y * matrix.data[1] + direction.x * matrix.data[0]);
                if (m_NearEnemiesList.Count() >= 5)
                {
                    if (!(m_NearEnemiesList.GetSortValue(0) > enemy.m_fDistance))
                        continue;
                    m_NearEnemiesList.Remove(0);
                }
                m_NearEnemiesList.Add(&enemy, enemy.m_fDistance);
            }
        }
        Glacier::ZBaseGeom* visible[640];
        const auto count = Glacier::IDraw::Instance()->GetVisibleBoneObjects(visible, 640);
        for (uint32_t i = 0; i < count; ++i)
            if (visible[i])
                for (uint32_t j = 0; j < m_NearEnemiesList.Count(); ++j)
                    if (visible[i]->GetGeom() == m_NearEnemiesList.Get(j)->m_pActor)
                    {
                        m_NearEnemiesList.Get(j)->m_bVisibleOnScreen = true;
                        break;
                    }
    }

    // PC 0x5ED820; decay uses actual time, not scaled DeltaFrameTime.
    void ZHitman3::UpdateAdrenaline()
    {
        if (!(m_fAdrenalineHitpoints > 0.0f))
            return;
        if (m_fHitpoints <= 1.0f)
        {
            m_fAdrenalineHitpoints = 0.0f;
            m_fAdrenalineTimer = 0.0f;
        }
        else if (m_fAdrenalineTimer > 0.0f)
            m_fAdrenalineTimer -= Glacier::g_pSysInterface->m_fActualTimeDelta;
        else
        {
            m_fAdrenalineHitpoints -= Glacier::g_pSysInterface->m_fActualTimeDelta;
            const double hitpoints = static_cast<double>(m_fHitpoints) - Glacier::g_pSysInterface->m_fActualTimeDelta;
            m_fHitpoints = static_cast<float>(hitpoints);
            if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
                osd->SetHitpoints(static_cast<int>(hitpoints / m_fHitpointsMax * 100.0));
        }
    }

    // PC 0x5ED8D0. Both native placeholder sound indices are zero.
    void ZHitman3::UpdateHitmanSounds()
    {
        auto* sys = Glacier::g_pSysInterface;
        if (!sys->GetSoundDll() || m_fBreathTime == 0.0f)
            return;
        if (!m_ttStartBreathTime.secs)
            m_ttStartBreathTime = sys->FrameTime;
        else if (sys->FrameTime.secs > m_ttStartBreathTime.secs
            - static_cast<int64_t>(static_cast<double>(m_fBreathTime) * -1024.0))
        {
            sys->m_pEngineData->m_pRoot->AddSound2d(0);
            m_bBreathIn = !m_bBreathIn;
            m_ttStartBreathTime.secs = 0;
        }
    }

    // PC 0x5F7C50; smoothing continues even without an OSD.
    void ZHitman3::UpdateVisionRangeMultiplier()
    {
        m_fLightMultiplier = static_cast<float>((static_cast<double>(LightReceived()) - m_fLightMultiplier)
            * static_cast<double>(0.1f) + m_fLightMultiplier);
        double target = 1.0;
        if (m_fLightMultiplier < 0.40000001f)
        {
            const float light = static_cast<float>(m_fLightMultiplier * 2.5);
            if ((m_CurrentStatusExtended & 0x180800u) != 0 && (m_CurrentStatus & 0x1E01Fu) == 0)
                target = light * 0.25;
            else if (IsSneaking())
                target = light * 0.5;
            else if (IsWalking())
                target = light * 0.75;
            else if (!IsRunning())
                target = light;
            if (target >= 1.0)
                target = 1.0;
        }
        const double vision = (target - m_fVisionRangeMultiplier) * static_cast<double>(0.1f) + m_fVisionRangeMultiplier;
        m_fVisionRangeMultiplier = static_cast<float>(vision);
        if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
            if (vision * 100.0 > osd->m_fTargetVisibility)
                osd->m_fTargetVisibility = static_cast<float>(vision * 100.0);
    }

    // PC 0x5F7D70, including the shared foot-ripple throttle at 0x8019C0.
    void ZHitman3::UpdateObjectVisibleFlags()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        m_iObjectVisibleFlags[0] = 0x10000000u;
        m_iObjectVisibleFlags[1] = 0;
        if (IsSneaking()) m_iObjectVisibleFlags[0] |= 0x800000u;
        if ((m_CurrentStatusExtended & 0x180800u) && !(m_CurrentStatus & 0x1E01Fu))
            m_iObjectVisibleFlags[0] |= 0x10000u;
        if (m_Actions.m_bChangingClothes && !m_Actions.m_bChangingClothesAllowed)
            m_iObjectVisibleFlags[0] |= 0x400000u;
        if (m_CurrentStatus & 0x800u) m_iObjectVisibleFlags[0] |= 0x4000000u;
        if (m_Actions.m_bLockPicking) m_iObjectVisibleFlags[0] |= 0x100000u;
        if (!AreHeldWeaponsAllowed(*this)) m_iObjectVisibleFlags[0] |= 0x2000000u;
        if (IsRunning()) m_iObjectVisibleFlags[0] |= 0x20000u;
        if (!m_bZoneClear || (m_pRequiredHeadwear && m_pRequiredHeadwear != m_pHeadWear)
            || (m_pRequiredAttachedItem && m_pRequiredAttachedItem != m_pAttachedItem))
            m_iObjectVisibleFlags[0] |= 0x8000000u;
        const auto movement = GetActiveMovementType();
        if (movement == 18 || movement == 10 || movement == 15 || movement == 11 || movement == 17
            || m_Actions.m_bClimbingHatch)
            m_iObjectVisibleFlags[0] |= 0x40000u;
        if (m_pHumanShieldTarget) m_iObjectVisibleFlags[0] |= 0x80000u;
        if (m_CurrentStatusExtended & 0x40000u) m_iObjectVisibleFlags[0] |= 0x1000u;
        if (m_pCameraControl && m_pCameraControl->m_eActiveMode == eCameraMode_Keyhole)
            m_iObjectVisibleFlags[0] |= 0x2000u;
        bool ignoredWeapon = false;
        if (auto* weapon = GetRHandWeapon())
        {
            const bool ignoredByLevel = game->m_LevelControl && game->m_LevelControl->IsIgnoredWeapon(weapon);
            const int type = static_cast<int>(GetItemType(weapon));
            ignoredWeapon = type == 9 || type == 38 || ignoredByLevel;
        }
        if (IsFiringWeapon() && !ignoredWeapon) m_iObjectVisibleFlags[1] |= 0x10000000u;
        if (m_Actions.m_bInjecting || m_Actions.m_fInjectingTime > 0.0f)
            m_iObjectVisibleFlags[1] |= 0x2000000u;
        if (m_Actions.m_bStrangulating) m_iObjectVisibleFlags[1] |= 0x20000000u;
        if (m_Actions.m_bPunching) m_iObjectVisibleFlags[1] |= 0x80000000u;
        if (m_Actions.m_bPushing) m_iObjectVisibleFlags[1] |= 0x1000000u;
        if (CurrentLnkActionId() == 0x10000004u) m_iObjectVisibleFlags[1] |= 0x4000000u;
        if (m_iObjectVisibleFlags[1] & 0xB3000000u) m_iObjectVisibleFlags[0] |= 0x1000000u;
        auto* water = Glacier::g_pWaterManager;
        if (!water)
            return;
        if (m_CurrentStatus & 0x1E07Fu)
        {
            const bool running = IsRunning();
            const double interval = running ? static_cast<double>(0.2f) : static_cast<double>(0.8f);
            const double now = static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625;
            if (now - LastWaterRippleTime <= interval)
                return;
            LastWaterRippleTime = static_cast<float>(now);
            Glacier::ZVector3 position;
            GetIKBonePos(LToeBoneIndex(), position);
            GetRootPoint(position);
            if (auto* patch = water->CheckInside(position.x, position.z); patch && position.y < patch->fYPos)
            {
                if (std::fabs(position.x - LastWaterRipplePosition.x) > 10.0f
                    || std::fabs(position.z - LastWaterRipplePosition.z) > 10.0f)
                {
                    water->AddDefaultRipple(position.x, position.y, position.z, patch->lGroupID, running);
                    LastWaterRipplePosition = position;
                }
                m_bIsInWater = true;
                return;
            }
            m_bIsInWater = false;
        }
        else
            LastWaterRippleTime = -1.0f;
        LastWaterRipplePosition = Glacier::ZVector3(FLT_MAX, FLT_MAX, FLT_MAX);
    }

    // PC 0x5F4C10. Do not validate a zone when no non-backdrop room is found.
    void ZHitman3::UpdateClearance()
    {
        Glacier::ZVector3 position;
        GetRootPoint(position);
        const auto oldZone = m_eCustomZone != 0 ? m_eCustomZone : m_eRoomZone;
        if (Glacier::vdist(position, LastClearancePosition) > 50.0f)
        {
            LastClearancePosition = position;
            auto* rooms = BaseGeom()->m_pParent->GetRoomListPtr();
            Glacier::ZROOM* room = nullptr;
            if (rooms)
                for (uint32_t i = 0; i < rooms->Count(); ++i)
                {
                    room = rooms->GetRoomNr(i);
                    if (room != m_pBackdropRoom)
                        break;
                }
            if (!room)
                return;
            if (room != m_pCurrentRoom)
            {
                m_pCurrentRoom = room;
                OnRoomChange(room);
            }
        }
        const auto zone = m_eCustomZone != 0 ? m_eCustomZone : m_eRoomZone;
        if (zone != oldZone || m_bRequestZoneValidate)
        {
            m_bRequestZoneValidate = false;
            if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
                if (m_pCurrentSuit)
                {
                    m_bZoneClear = m_pCurrentSuit->IsZoneAllowed(zone);
                    if (m_bZoneClear)
                        m_bZoneClear = level->IsHitmanAllowed();
                }
        }
        if (!zone)
            m_bZoneClear = true;
    }

    // PC 0x603B20. Guide arrival re-enables controls before starting the action.
    void ZHitman3::UpdatePackUnpackSuitcase()
    {
        if (!m_bSuitcasePackUnpackActive)
            return;
        if (m_pMovementGuideToMatPos->m_bPosReached)
        {
            m_pMovementGuideToMatPos->m_bPosReached = false;
            m_bSuitcasePackUnpackInitialPosReached = true;
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->m_bCameraModeTransition = false;
            EnableControls();
        }
        if (m_bSuitcasePackUnpackInitialPosReached)
        {
            m_bSuitcasePackUnpackActive = false;
            m_bSuitcasePackUnpackInitialPosReached = false;
            StartActionPackUnpackSuitcase(m_pSuitcasePackUnpackItemSuitcase, m_pSuitcasePackUnpackItemSniper, false);
        }
    }

    // PC 0x5EC000: slot +0x204 is SetBoneFrameBlend, not ActivateAnimSegment.
    void ZHitman3::UpdateHumanShield()
    {
        if (!m_pHumanShieldTarget || !ZHM3WeaponsControl::m_Flags.m_bHumanShieldAimModeActive || !IsAiming())
            return;
        auto* actor = m_pHumanShieldTarget;
        const auto handle = actor->GetAnimVariationHandle("/Human_Shield/UB_Shield_Aim_Hold");
        auto* animation = actor->GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(actor->m_iAnimVariationFlags),
            Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        actor->SetBoneFrameBlend(animation, 0.0f, 0.0f, false, 0);
    }

    // PC 0x5F4B30: the selected bone belongs to the dragged object.
    void ZHitman3::UpdateDragBody()
    {
        if (!(m_CurrentStatus & 0x800u))
            return;
        auto* geom = Glacier::ZGEOM::RefToPtr(m_rDragTarget);
        ZASSERT(geom && geom->IsDerivedFrom<Glacier::ZIKLNKOBJ>());
        auto* dragged = static_cast<Glacier::ZIKLNKOBJ*>(geom);
        Glacier::ZVector3 dragPosition, position;
        dragged->GetIKBonePos(PelvisBoneIndex(), dragPosition);
        dragged->GetRootPoint(dragPosition);
        GetRootPoint(position);
        const float maximumDistance = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->IsMapOpen()
            ? 500.0f : 200.0f;
        if (Glacier::vdist(dragPosition, position) > maximumDistance)
            DragBody(0);
    }

    // PC 0x5F8250. Trail activation uses the collision contact point, not lp.
    void ZHitman3::UpdateBloodTrails()
    {
        if (!m_iNumTrailsInCurrentTrail || !(m_CurrentStatus & 0x800u))
            return;
        auto* geom = Glacier::ZGEOM::RefToPtr(m_rDragTarget);
        if (!geom || !geom->IsDerivedFrom<ZHM3Actor>())
            return;
        auto* actor = static_cast<ZHM3Actor*>(geom);
        if (!actor->ShouldActorBleed() || !actor->m_Flags.m_bLeaveBloodTrail)
            return;
        const float elapsed = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs)
            * 0.0009765625 - static_cast<double>(m_LastUpdateBloodTrails.secs) * 0.0009765625);
        if (!(m_NextWaitTimeBloodTrails < elapsed))
            return;
        if (m_BloodTrailStartFlag)
        {
            m_BloodTrailStartFlag = false;
            m_NextWaitTimeBloodTrails = elapsed + 1.0f;
            actor->GetWorldPosition(m_BloodTrailStartPos);
            return;
        }
        Glacier::ZVector3 position, direction;
        actor->GetWorldPosition(position);
        Glacier::vsub(direction, position, m_BloodTrailStartPos);
        direction.y = 0.0f;
        const float distance = direction.Length();
        if (!(distance > 40.0f))
            return;
        Glacier::vscalar(direction, 1.0f / distance);
        float angle = static_cast<float>(std::acos(static_cast<double>(direction.x)) * 57.2957763671875);
        if (direction.z > 0.0f)
            angle = -angle;
        position.y += 100.0f;
        Glacier::COLI collision;
        if (!m_pBloodTrails->MakeBloodTrailColiCheck(position, collision))
            return;
        const auto decal = m_pBloodTrails->CreateBloodTrail(&collision, m_fCurrentTrailSize, angle);
        auto* trails = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pTrailControl;
        trails->m_bDecalIndex[trails->m_currentTrail][trails->m_currentElement] = decal;
        const int trailIndex = trails->m_currentTrail;
        const int elementIndex = trails->m_currentElement;
        if (auto* trail = trails->m_pTrails[trailIndex][elementIndex])
        {
            Glacier::ZMat3x3 matrix;
            Glacier::mreset(matrix.data);
            trail->MakeActive();
            trail->SetRootTM(matrix, collision.cp);
            trails->m_bActiveElements[trailIndex][elementIndex] = true;
            Glacier::ZCheckVisible::m_pCheckVisible->AddSeeable(trail, collision.cp, 1);
        }
        trails->NextElement();
        m_BloodTrailStartFlag = true;
        m_LastUpdateBloodTrails = Glacier::g_pSysInterface->FrameTime;
        --m_iNumTrailsInCurrentTrail;
        m_fCurrentTrailSize -= 4.0f;
    }

    // PC 0x5F3A00.
    void ZHitman3::HandleTieState()
    {
        if (!m_pTie)
            return;
        const bool hideInMirror = m_pCurrentSuit != m_pHMAsHM || (m_CurrentStatusExtended & 0x40000u) != 0;
        m_pTie->HideTie(IsFirstPersonCamera() || hideInMirror);
        m_pTie->HideTieInMirror(hideInMirror);
    }

    // PC 0x604D00. Kept here so the movement file needs no additional includes.
    void UpdateHitmanFrame(ZHitman3& hitman)
    {
        using namespace Glacier;
        auto* sys = g_pSysInterface;
        auto* game = static_cast<ZHM3GameData*>(g_pGameData);
        if (hitman.m_fMapClosedTime != 0.0f)
        {
            if (sys->FrameTime.secs > static_cast<int32_t>((static_cast<double>(hitman.m_fMapClosedTime) + static_cast<double>(0.2f)) * 1024.0)
                && hitman.m_ForceFlags.m_bDragPosForced)
            {
                hitman.m_ForceFlags.m_bDragPosForced = false;
                hitman.m_vForceDragpos.Reset();
            }
            if (sys->FrameTime.secs > static_cast<int32_t>((static_cast<double>(hitman.m_fMapClosedTime) + 0.5) * 1024.0))
                hitman.m_fMapClosedTime = 0.0f;
        }
        hitman.UpdateDeathSequence();
        hitman.UpdateElevatorState();
        if (hitman.m_bHMIsOnTopOfElevator)
        {
            if (hitman.GetMovePoolWeight() != 0.0f)
                hitman.m_fOldMovePoolWeight = hitman.GetMovePoolWeight();
            hitman.SetMovePoolWeight(0.0f);
        }
        else if (hitman.m_fOldMovePoolWeight != 0.0f)
        {
            hitman.SetMovePoolWeight(hitman.m_fOldMovePoolWeight);
            hitman.m_fOldMovePoolWeight = 0.0f;
        }
        if (!game->m_OSD)
            hitman.CycleInventoryToHands();
        if (hitman.m_pAttachedRHandItem)
        {
            if (game->m_OSD)
                game->m_OSD->ActionGetItem(hitman.GetItemType(hitman.m_pAttachedRHandItem));
            hitman.m_pAttachedRHandItem = nullptr;
        }
        hitman.ControlActions();
        hitman.m_pTimeMultEffectControl->Update();
        if (hitman.m_bAutoAimEnabled)
            hitman.m_pAutoAim->Update();
        hitman.UpdateNearEnemiesList();
        if (!hitman.GetDialog())
        {
            auto& weight = hitman.m_Model->m_Targets[0].m_Weight2;
            const float step = sys->DeltaFrameTime * 5.0f;
            if (weight > 0.0f)
            {
                const double next = static_cast<double>(weight) - step;
                weight = next < 0.0 ? 0.0f : static_cast<float>(next);
            }
            else if (weight < 0.0f)
            {
                const double next = static_cast<double>(weight) + step;
                weight = next > 0.0 ? 0.0f : static_cast<float>(next);
            }
            hitman.m_Model->m_Banking[0] = 0.0f;
            hitman.m_Model->m_Banking[1] = 0.0f;
        }
        hitman.ZHM3InputControl::Update();
        if (hitman.ZHM3InputControl::m_bActive && hitman.m_Camera.m_bToggleCamera
            && hitman.m_bCameraToggleAllowed && !hitman.IsInCutsequence())
        {
            if (hitman.IsFiringWeapon() && hitman.GetRHandWeapon()
                && hitman.GetRHandWeapon()->GetWeaponTemplate()->CanFireProjectiles())
                hitman.ResetFireWeapon();
            auto* weapon = hitman.GetRHandWeapon();
            auto* itemTemplate = weapon ? ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon) : nullptr;
            const bool hasScope = itemTemplate && itemTemplate->HasSniperMode();
            if (sys->m_bUseGameController && hasScope && hitman.GetActiveMovementType() == 3
                && !hitman.CurrentLnkActionId())
                hitman.ToggleControllerScope(ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon));
            else if (hitman.m_pCameraControl->m_eActiveMode == eCameraMode_Console && hitman.CanEnterFirstPerson())
                hitman.m_pCameraControl->SetCameraMode(eCameraMode_1stPerson);
            else if (hitman.m_pCameraControl->m_eActiveMode == eCameraMode_1stPerson)
                hitman.m_pCameraControl->SetCameraMode(eCameraMode_Console);
        }
        hitman.m_pMovementGuideList->Update();
        hitman.UpdateAimingAtTarget();
        const ZVector3 enemyCenter(0.0f, 0.0f, -70.0f);
        const ZVector3 enemySize(30.0f, 60.0f, 80.0f);
        hitman.m_rNearestFrontEnemy = hitman.ZPlayer::GetNearestEnemy(enemyCenter, enemySize);
        hitman.UpdateActorAimOffset();
        hitman.ZPlayer::ClassFrameUpdate();
        hitman.UpdateAimColi();
        hitman.UpdateAdrenaline();
        hitman.UpdateTargets();
        if (hitman.m_bControlUseOneAloneDisabled && hitman.m_bEnableControlUseOneAloneNextFrame)
        {
            hitman.m_bEnableControlUseOneAloneNextFrame = false;
            hitman.m_bControlUseOneAloneDisabled = false;
        }
        if (!(hitman.m_CurrentStatus & 0x40000u) && !hitman.m_bCutSequence && !hitman.GetDialog())
        {
            hitman.UpdateActionControl();
            if (!game->m_OSD)
            {
                hitman.GetCurrentActionName();
                if (static_cast<int>(hitman.m_eCurrentAction) != 0 && hitman.ZHM3InputControl::m_bActive
                    && hitman.m_bUseAction && hitman.ControlsEnabled() && !hitman.ActOnCurrentAction()
                    && hitman.m_pCurrentZAction && hitman.m_pCurrentZAction->m_szActionName.m_StringObject)
                    hitman.OperateObject(hitman.m_pCurrentZAction);
            }
        }
        const auto control = hitman.BaseGeom()->m_lControl;
        const bool onScreen = !(control & 0x800u) && (control & 0x1000u);
        if (hitman.m_bIsInOutsideLocation && !hitman.IsFirstPersonCamera() && onScreen
            && sys->m_lFrameCount > 10 && hitman.m_pBreathEmitter)
        {
            if (hitman.m_pBreathEmitter->m_bActive)
            {
                ZMat3x3 matrix;
                mreset(matrix.data);
                ZVector3 position;
                hitman.GetBoneMatPos(&matrix, &position, 7);
                ZVector3 offset(13.0f, 0.0f, 1.0f);
                vmmul(offset, matrix.data);
                position += offset;
                hitman.BaseGeom()->GetRootMatPos(matrix, position);
                ZMat3x3 rotation;
                mrotaxis(rotation.data, 90.0f, matrix.YAxis().x, matrix.YAxis().y, matrix.YAxis().z);
                mmmul(matrix.data, rotation.data);
                hitman.m_pBreathEmitter->SetRootTM(matrix, position);
            }
            else
            {
                ZASSERT(ActivateEmitter);
                hitman.m_pBreathEmitter->SendCommand(static_cast<ZMSGID>(ActivateEmitter), nullptr, nullptr);
            }
        }
        else if (!hitman.m_pBreathEmitter && game->m_LevelControl && game->m_LevelControl->m_rBreathEmitter)
        {
            hitman.m_pBreathEmitter = game->m_LevelControl->AllocBreathEmitter(hitman.BaseGeom()->ParentGroup());
            ZASSERT(hitman.m_pBreathEmitter);
        }
        hitman.UpdateHitmanSounds();
        hitman.UpdateVisionRangeMultiplier();
        hitman.UpdateObjectVisibleFlags();
        if (hitman.m_iObjectVisibleFlags[0] != hitman.m_iLastObjectVisibleFlags[0]
            || hitman.m_iObjectVisibleFlags[1] != hitman.m_iLastObjectVisibleFlags[1])
            hitman.SendObjectVisibleUpdate();
        hitman.m_bLastCutsequence = hitman.m_bCutSequence;
        hitman.UpdateClearance();
        hitman.m_LastStatus = hitman.m_CurrentStatus;
        hitman.m_LastStatusExtended = hitman.m_CurrentStatusExtended;
        auto& last = hitman.m_MovementLast;
        last.m_bIsInMotion = (hitman.m_CurrentStatus & 0x1E07Fu) != 0;
        last.m_bIsWalking = hitman.IsWalking();
        last.m_bIsRunning = hitman.IsRunning();
        last.m_bIsCrouching = (hitman.m_CurrentStatusExtended & (0x20u | 0x80000u)) != 0;
        last.m_bIsSneaking = !(hitman.m_CurrentStatusExtended & 0x80000u)
            && ((hitman.m_CurrentStatus & 0x400u) || (hitman.m_CurrentStatusExtended & 0x100000u));
        last.m_bIsCrouchSneaking = (hitman.m_CurrentStatusExtended & 0x180800u) != 0;
        last.m_bIsOnLadder = hitman.GetActiveMovementType() == 17;
        last.m_bIsOnDrainPipe = hitman.GetActiveMovementType() == 18;
        last.m_bIsOnGuide = hitman.GetActiveMovementType() == 17 || hitman.GetActiveMovementType() == 18;
        if (hitman.m_pGrab)
        {
            if (hitman.m_GrabData.strained <= 0.2f)
            {
                ZMat3x3 matrix;
                ZVector3 position;
                hitman.GetIKBoneMatPos(hitman.m_BoneGrabIndex, matrix, position);
                hitman.GetRootPoint(position);
                hitman.m_GrabData.target = position;
                hitman.m_pGrab->SendCommand(hitman.m_msgGrab, &hitman.m_GrabData, nullptr);
            }
            else
            {
                hitman.m_pGrab->SendCommand(hitman.m_msgRelease, &hitman.m_GrabData, nullptr);
                if (!hitman.m_GrabData.grabbing)
                {
                    hitman.m_pGrab = nullptr;
                    hitman.m_GrabData.par = 0;
                    hitman.m_GrabData.strained = 0.0f;
                }
            }
        }
        if (hitman.m_iVisionID != 0xFF)
            ZCheckVisible::m_pCheckVisible->UpdateSeeableActor(&hitman);
        hitman.UpdatePackUnpackSuitcase();
        hitman.UpdateHumanShield();
        hitman.UpdateDragBody();
        hitman.UpdateBloodTrails();
        if (hitman.IsFirstPersonCamera() && hitman.m_bVisibleToCameraUpdate)
        {
            ZVector3 bonePosition;
            hitman.GetIKBonePos(hitman.GetBoneNrFromId(7), bonePosition);
            hitman.GetRootPoint(bonePosition);
            ZVector3 cameraPosition;
            ZASSERT(hitman.m_pCameraControl->m_pBaseGeom);
            hitman.m_pCameraControl->m_pBaseGeom->GetRootPoint(cameraPosition);
            if (!hitman.m_bFirstPersonModeBones)
            {
                hitman.m_bFirstPersonModeBones = true;
                IDraw::Instance()->RemoveBaseGeom(hitman.BaseGeom(), true);
            }
        }
        hitman.HandleTieState();
        if ((hitman.m_CurrentStatusExtended & 0x40000u) && !game->m_Gui->IsMapOpen())
        {
            const bool mapClose = game->m_Gui->m_bMapClose;
            game->m_Gui->m_bMapClose = false;
            if (mapClose)
                hitman.m_pCameraControl->PopCameraMode(eCameraMode_HideCloset);
        }
        if (hitman.m_Actions.m_fInjectingTime > 0.0f)
            hitman.m_Actions.m_fInjectingTime -= sys->m_fActualTimeDelta;
        hitman.m_bRightDualWeaponUnequipInProgress = false;
        hitman.m_bLeftDualWeaponUnequipInProgress = false;
    }
}
