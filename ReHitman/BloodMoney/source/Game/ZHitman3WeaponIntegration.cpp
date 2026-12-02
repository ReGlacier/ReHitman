#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZLaserAim.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3CameraClass.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZBaseGeomRoomList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        STATIC_GLOBAL_VAR(int32_t, ForceAutoAim, 0x9B0E8C, {});
        STATIC_GLOBAL_VAR(int32_t, EnableFirstPerson, 0x8019B4, 1);
        Glacier::Action::ZHandle UseGameControl("UseGameController");
        STATIC_GLOBAL_VAR(bool, WasStationary, 0x801A33, true);
    }
    STATIC_CLASS_VAR_ARRAY_IMPL(ZHitman3, Glacier::ZAnimVariationHandle, m_HitAnimHandles, 11, 0x8019D0);

    bool ZHM3MovementControl::UseGameController() { return UseGameControl.Digital(); }
    void ZHM3MovementControl::Init()
    {
        m_pCurrentControl = UseGameController() ? m_pControlConsole : m_pControlMouse;
        m_pCurrentControl->Activate();
    }

    void ZHitman3::ClassInit()
    {
        Glacier::ZPlayer::ClassInit();
        ZHM3ActionControl::Init();
        ZHM3WeaponsControl::Init();
        ZHM3MovementControl::Init();
        m_pAutoAim->Init();
        auto* parent = BaseGeom()->ParentGroup()->BaseGeom()->ParentGroup();
        m_pCurrentSuit = static_cast<ZHM3HmAs*>(parent->FindGeom("HitmanTemplate", nullptr));
        m_pHMAsHM = m_pCurrentSuit;
        if (Glacier::g_pSysInterface->WindowFirst && Glacier::g_pSysInterface->m_pSoundDll)
        {
            auto* camera = Glacier::ZGEOM::RefToPtr(Glacier::g_pSysInterface->WindowFirst->GetCamera(0));
            static_cast<Glacier::ZSoundDllBase*>(Glacier::g_pSysInterface->m_pSoundDll)->SetCameraListener(*camera);
        }
        const char* names[] = {
            "/Hit/HeadFrontBig", "/Hit/TorsoFront", "/Hit/TorsoBack",
            "/Hit/LeftShoulderFrontBig", "/Hit/LeftShoulderBackBig",
            "/Hit/RightShoulderFrontBig", "/Hit/RightShoulderBackBig",
            "/Hit/LeftLegFrontBig", "/Hit/LeftLegBackBig", "/Hit/RightLegFrontBig", "/Hit/RightLegBackBig"};
        for (uint32_t i = 0; i < 11; ++i)
            m_HitAnimHandles[i] = GetAnimVariationHandle(names[i]);
        auto* rooms = BaseGeom()->Parent()->GetRoomListPtr();
        m_pBackdropRoom = nullptr;
        for (uint32_t i = 0; i < rooms->Count(); ++i)
        {
            auto* room = rooms->GetRoomNr(i);
            const char* name = room->BaseGeom()->m_Name;
            if (!name) name = "<NONAME>";
            if (Glacier::cstrcmp(name, "backdrop"))
                m_pBackdropRoom = room;
        }
    }

    bool ZHitman3::IsAutoAimEnabled() const { return m_bAutoAimEnabled || ForceAutoAim; }
    void ZHitman3::UpdateActorAimOffset()
    {
        Glacier::ZVector3 position(0.0f);
        GetRootPoint(position);
        m_ActorAimPoint.x = static_cast<float>((position.x - m_ActorAimPoint.x) * 0.2 + m_ActorAimPoint.x);
        m_ActorAimPoint.y = static_cast<float>((position.y - m_ActorAimPoint.y) * 0.2 + m_ActorAimPoint.y);
        m_ActorAimPoint.z = static_cast<float>((position.z - m_ActorAimPoint.z) * 0.2 + m_ActorAimPoint.z);
        Glacier::vsub(m_ActorAimOffset, m_ActorAimPoint, position);
    }
    bool ZHitman3::CanEnterFirstPerson() const
    {
        if (!EnableFirstPerson) return false;
        switch (CurrentLnkActionId())
        {
        case 0x10000001: case 0x10000002: case 0x10000004: case 0x10000005:
        case 0x1000000A: case 0x10000012: case 0x10000013: case 0x10000014:
        case 0x1000001A: case 0x1000001B: case 0x10000044:
            return false;
        default:
            return !m_pHumanShieldTarget && !const_cast<ZHitman3*>(this)->IsInventoryItemUseBlocked();
        }
    }

    void ZHM3WeaponsControl::ToggleControllerScope(ZHM3ItemTemplateWeapon* itemTemplate)
    {
        ZASSERT(itemTemplate);
        switch (m_pHitman->m_pCameraControl->m_eActiveMode)
        {
        case eCameraMode_Console:
            if (m_pHitman->CanEnterFirstPerson())
                m_pHitman->m_pCameraControl->SetCameraMode(eCameraMode_1stPerson);
            else
                EnterScope(itemTemplate);
            break;
        case eCameraMode_1stPerson:
            EnterScope(itemTemplate);
            break;
        case eCameraMode_Scope:
            if (m_pHitman->GetRHandWeapon() && m_Flags.m_bFireWeapon)
                ResetFireWeapon();
            m_pHitman->m_pCameraControl->SetCameraMode(eCameraMode_Console);
            break;
        default:
            break;
        }
    }

    void ZHitman3::SetGroupPos(const float* matrix, const float* position)
    {
        Glacier::ZMat3x3 mat(matrix);
        mat.YAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
        Glacier::ZPlayer::SetGroupPos(mat, position);
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        if (engine->m_pEntityTracker)
        {
            const auto& actual = m_Entity.m_Location.m_vPos;
            Glacier::ZVector3 proposed(position[0], 0.0f, position[2]);
            const Glacier::ZVector3 current(actual.x, 0.0f, actual.z);
            const float distance = Glacier::vdist(proposed, current);
            if ((distance > 0.000099999997f && WasStationary) || (distance < 0.000099999997f && !WasStationary))
            {
                int components[4];
                m_bIsInValidComponent = engine->m_pPathfinder4Data->FindComponents(m_Entity.m_Location, components, 4, 5000.0f) > 3
                    || IsInElevator();
                WasStationary = distance < 0.000099999997f;
            }
            if (m_bIsInValidComponent) m_vLastValidPFPos = actual;
        }
        auto* camera = Glacier::geom_cast<ZHM3CameraClass>(Glacier::ZGEOM::RefToPtr(
            Glacier::g_pSysInterface->WindowFirst->GetCamera(0)));
        if (camera && camera->m_pCameraControl && camera->m_pCameraControl->m_bIsActive)
        {
            auto* control = camera->m_pCameraControl;
            Glacier::ZMat3x3 cameraMat;
            Glacier::ZVector3 cameraPos(0.0f);
            cameraMat.Reset();
            if (control->m_pActiveSubCamera)
            {
                if (control->m_bOverlayDisabled)
                {
                    ZASSERT(control->m_pBaseGeom);
                    control->m_pBaseGeom->GetRootTM(cameraMat, cameraPos);
                }
                else
                {
                    control->m_pActiveSubCamera->UpdateCameraPosition(cameraMat, cameraPos);
                    control->HandleRemoveActorsFromCameraView(cameraPos);
                }
            }
            ZASSERT(control->m_pBaseGeom);
            control->m_pBaseGeom->SetMatPos(cameraMat, cameraPos);
        }
        if (m_bPostInit)
        {
            UpdateAimColi();
            ControlHands();
        }
    }

    void ZHitman3::EnableControls()
    {
        Glacier::ZPlayer::EnableControls();
        if (!m_lControlsLockCount)
        {
            m_bActive = true;
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->Enable();
        }
    }

    void ZHitman3::ControlHands()
    {
        if (IsInCutsequence() || (m_CurrentStatusExtended & 0x400))
            return;
        GetRHandItem();
        GetLHandItem();
        ControlWeaponUse();
        ControlWeapon();
        ControlRecoil();
        if (ZHM3WeaponsControl::m_Flags.m_bFireLock && !ZHM3WeaponsControl::m_Flags.m_bFireWeapon)
        {
            if (!GetRHandItem() || (GetRHandItem() && CurrentLnkActionId() && !m_AimTarget.IsEnabled()))
                ZHM3WeaponsControl::m_Flags.m_bFireLock = false;
        }
    }

    void ZHitman3::CallBackAimInPosition()
    {
        m_bFireTargetCallBackWait = false;
        m_ttLastAttackTime = Glacier::g_pSysInterface->FrameTime;
        if (!HasClearMuzzle() || (m_pHumanShieldTarget && !ZHM3WeaponsControl::m_Flags.m_bHumanShieldAimModeActive))
            return;
        auto* right = GetRHandWeapon();
        auto* left = static_cast<ZHM3ItemWeapon*>(GetLHandWeapon());
        if (!right) return;
        right->SetState(Glacier::IS_ACTIVATE, nullptr);
        right->ClassFrameUpdate();
        if (left && left->m_bDualWeapon)
        {
            auto* itemTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(left);
            Glacier::ZVector3 target;
            bool useRightTarget = !itemTemplate->GetLaserIndicator() || IsInScopeMode() || !m_bAimInPosition;
            if (!useRightTarget)
            {
                int ref = 0;
                Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rLaserAim", &ref);
                if (ref)
                    useRightTarget = !static_cast<ZLaserAim*>(Glacier::ZGEOM::RefToPtr(ref))->GetHitPosition(target, 1);
            }
            if (useRightTarget) right->GetTarget(&target);
            left->SetTarget(&target);
            left->SetState(Glacier::IS_ACTIVATE, nullptr);
            left->ClassFrameUpdate();
        }
    }

    void ZHitman3::RemoveAimTarget(float time, Glacier::ZIKCALLBACK callback)
    {
        m_bFireTargetCallBackWait = false;
        m_ttLastAttackTime.secs = 0;
        Glacier::ZLNKWHANDS::RemoveAimTarget(time, callback);
    }

    bool ZHitman3::CanInjectActor(ZHM3Actor* actor, ZHM3ItemWeapon* weapon)
    {
        ZASSERT(actor);
        auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        if (level && !level->CanHitmanUseSyringe(weapon->GetHM3ItemType())) return false;
        if (actor->m_Flags.m_bNearDeath || actor->IsDead() || actor->m_ActorSpeciesValue
            || (weapon->GetHM3ItemType() == EHM3ItemType::eHM3CC_Syringe_Anastetic_01 && actor->IsUnconscious()))
            return false;
        const int body = static_cast<int>(actor->m_eBodyPosition);
        if (body == 4 || body == 2) return false;
        const bool actorFacing = std::fabs(actor->GetAngleToObject(GetRef())) < 90.0f;
        const bool heroFacing = std::fabs(GetAngleToObject(actor->GetRef())) < 90.0f;
        if ((actorFacing || !heroFacing) && body != 3 && !actor->IsUnconscious()) return false;
        if (level && !level->CanHMSyringeTarget(actor, weapon)) return false;
        if (body == 3)
        {
            Glacier::ZMat3x3 hero, target;
            hero.Reset(); target.Reset();
            BaseGeom()->GetRootMat(hero);
            actor->BaseGeom()->GetRootMat(target);
            const auto& a = hero.XAxis();
            const auto& b = target.XAxis();
            if (a.x * b.x + a.y * b.y + a.z * b.z >= 0.0f) return false;
        }
        return true;
    }

    bool ZHitman3::CanInjectItem(ZHM3Item* item, float& height)
    {
        ZASSERT(item);
        auto* itemTemplate = static_cast<ZHM3ItemTemplate*>(item->GetItemTemplate());
        const bool edible = itemTemplate->m_bEdible || itemTemplate->m_bDrinkable;
        auto* owner = item->GetItemOwner();
        if (!edible || (owner && !owner->IsDerivedFrom<ZHM3ItemContainer>())) return false;
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 hero, target, size, delta;
        GetRootTM(mat, hero);
        item->GetCen(target);
        item->GetRootPoint(target);
        item->GetSize(size);
        target.y += size.y * 0.5f;
        Glacier::vsub(delta, target, hero);
        if (delta.y <= -10.0f || delta.y >= 165.0f) return false;
        hero.y = target.y = 0.0f;
        Glacier::vsub(target, target, hero);
        if (!(target.Length() <= 150.0f)) return false;
        height = delta.y;
        return true;
    }
    bool ZHitman3::IsThereAnyPlantedBomb() const { return !m_PlantedBombs.IsEmpty(); }
    void ZHitman3::PrepareTwoHandedMelee()
    {
        if (CurrentLnkActionId()) return;
        EmptyLHand(false, false);
        if (m_CurrentStatus & 0x800) ControlDrop(nullptr);
    }
}
