#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3AutoAim.h>
#include <BloodMoney/Game/ZLaserAim.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#ifdef PlaySound
#   undef PlaySound
#endif

namespace Hitman
{
    namespace
    {
        ZHM3GameData& Game() { return *static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        ZLaserAim* Laser()
        {
            int32_t ref = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rLaserAim", &ref);
            return static_cast<ZLaserAim*>(Glacier::ZGEOM::RefToPtr(ref));
        }
        void RemoveAim(ZHitman3& hitman)
        {
            if (hitman.m_AimTarget.IsEnabled())
                hitman.RemoveAimTarget(0.0f, Glacier::ZIKCALLBACK{});
        }
        void ResetActivation(Glacier::ZItemWeapon* weapon)
        {
            if (weapon && weapon->GetState() == Glacier::IS_ACTIVATE)
                weapon->SetState(Glacier::eIS_NORMAL, nullptr);
        }
    }

    void __fastcall ZHM3WeaponsControl::AimReady(Glacier::ZGEOM* geom, void*)
    {
        static_cast<ZHitman3*>(geom)->CallBackAimInPosition(); // PC thunk 0x5F3CE0
    }
    Glacier::ZIKCALLBACK ZHM3WeaponsControl::GetAimCallback()
    {
        Glacier::ZIKCALLBACK callback{};
        callback.m_pCallback = reinterpret_cast<Glacier::IKCallBack_t>(&AimReady);
        return callback;
    }

    bool ZHM3WeaponsControl::CanUseWeaponMovement() const
    {
        if (m_pHitman->m_bMountingWallFromBelow)
            return false;
        switch (m_pHitman->GetActiveMovementType())
        {
        case 10: case 11: case 12: case 13: case 14: case 15:
        case 17: case 18: case 19: case 20: case 21: case 22: case 23:
            return false;
        default:
            return true;
        }
    }

    bool ZHM3WeaponsControl::CanUseWeaponStatus() const
    {
        return !(m_pHitman->m_CurrentStatusExtended & 0x40000)
            && !m_pHitman->IsKeyholeCamera() && !m_pHitman->IsWeaponSelectionBlocked();
    }

    bool ZHM3WeaponsControl::CanReloadWeapon() const
    {
        return !m_pHitman->CheckActionQueueForId(11) && !m_pHitman->CheckActionQueueForId(10)
            && !m_pHitman->CheckActionQueueForId(6) && !m_pHitman->CurrentLnkActionId()
            && CanUseWeaponMovement() && CanUseWeaponStatus();
    }

    // PC 0x630E90. Disabled input intentionally preserves the last secondary-fire bits.
    void ZHM3WeaponsControl::ControlWeaponUse()
    {
        if (!m_Flags.m_bEnableWeaponUse)
        {
            m_Flags.m_bReloadWeapon = false;
            m_Flags.m_bFireWeapon = false;
            m_Flags.m_bFireWeapon2 = false;
            m_Flags.m_bLastFireWeapon = false;
            m_Flags.m_bFireWeaponRelease = false;
            m_Flags.m_bFireWeaponTap = false;
            return;
        }
        m_Flags.m_bLastFireWeapon = m_Flags.m_bFireWeapon;
        m_Flags.m_bLastFireWeapon2 = m_Flags.m_bFireWeapon2;
        m_Flags.m_bFireWeapon = m_pHitman->m_bActive && m_pHitman->m_Weapons.m_bFire;
        m_Flags.m_bFireWeapon2 = m_pHitman->m_bActive && m_pHitman->m_Weapons.m_bFire2;
        m_Flags.m_bFireWeaponTap = !m_Flags.m_bLastFireWeapon && m_Flags.m_bFireWeapon;
        m_Flags.m_bFireWeapon2Tap = !m_Flags.m_bLastFireWeapon2 && m_Flags.m_bFireWeapon2;
        m_Flags.m_bFireWeaponRelease = m_Flags.m_bLastFireWeapon && !m_Flags.m_bFireWeapon;
        m_Flags.m_bFireWeapon2Release = m_Flags.m_bLastFireWeapon2 && !m_Flags.m_bFireWeapon2;
        if (CanReloadWeapon() && m_pHitman->m_bActive && m_pHitman->m_Weapons.m_bReload)
        {
            auto* weapon = m_pHitman->GetRHandWeapon();
            if (weapon && weapon->GetProjectilesInMagazine() < weapon->GetProjectilesPerMagazine())
            {
                m_pHitman->GetLHandWeapon();
                if (weapon->GetWeaponTemplate()->CanHaveMagazines())
                    ReloadWeapon(weapon, true);
            }
        }
    }

    // PC 0x62EAF0; the call sequence pushes actor, fall, direction, false.
    bool ZHM3WeaponsControl::ControlUnarmedCombat(EHM3ItemType type)
    {
        const int mode = m_pHitman->m_pCameraControl->m_eActiveMode;
        if ((mode != eCameraMode_Console && mode != eCameraMode_1stPerson)
            || m_pHitman->m_pHumanShieldTarget || !m_Flags.m_bFireWeapon || m_Flags.m_bFireLock
            || m_pHitman->CurrentLnkActionId())
            return false;
        auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_pHitman->m_rNearestFrontEnemy));
        if (!actor || actor->m_ActorSpeciesValue || actor->GetActorState() != 1
            || actor->IsBeingPushed() || static_cast<int>(actor->m_eBodyPosition))
            return false;
        int32_t direction;
        const bool fall = FallCheck(actor, direction);
        if (type == EHM3ItemType::eHM3CC_FiberWire_01 || type == EHM3ItemType::eHM3CC_Syringe_Poison_01
            || type == EHM3ItemType::eHM3CC_Syringe_Anastetic_01)
        {
            const bool unusedSyringe = (type == EHM3ItemType::eHM3CC_Syringe_Poison_01
                || type == EHM3ItemType::eHM3CC_Syringe_Anastetic_01)
                && Game().m_LevelControl && !Game().m_LevelControl->GetSyringeUsed(type);
            if (direction != 2 && !unusedSyringe)
                return false;
        }
        m_pHitman->StartActionPushActor(actor, fall, direction, false);
        return true;
    }

    bool ZHM3WeaponsControl::CanInfectItem(ZHM3Item* item, EHM3ItemType type)
    {
        ZASSERT(item && item->IsDerivedFrom<ZHM3Item>());
        bool aphrodisiac = false, anastetic = false, poison = false;
        item->GetPropertyAphrodiciacInfected(aphrodisiac);
        item->GetPropertyAnasteticInfected(anastetic);
        item->GetPropertyPoisonInfected(poison);
        switch (static_cast<int>(type))
        {
        case 51: return !anastetic && !poison;
        case 52: return true;
        case 54: return !poison;
        case 115: return !aphrodisiac && !anastetic && !poison;
        default: return false;
        }
    }

    bool ZHM3WeaponsControl::HasClearMuzzle()
    {
        if (m_pHitman->IsInScopeMode())
            return true;
        Glacier::COLI coli;
        m_pHitman->GetIKBonePos(m_pHitman->HeadBoneIndex(), coli.lp);
        m_pHitman->GetRootPoint(coli.lp);
        auto* weapon = m_pHitman->GetRHandWeapon();
        if (!weapon)
            return false;
        Glacier::ZMat3x3 fireMat, rootMat;
        Glacier::ZVector3 firePos, rootPos;
        weapon->GetFirePosition(&fireMat, &firePos);
        weapon->GetItemRootTM(rootMat, rootPos);
        Glacier::vmmul(firePos, firePos, rootMat);
        fireMat *= rootMat;
        Glacier::vadd(firePos, rootPos);
        Glacier::vsub(coli.ln, firePos, coli.lp);
        auto* base = m_pHitman->BaseGeom();
        const uint32_t control = base->m_lControl & 2;
        base->SetControl(0, control);
        const bool hit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &coli, Glacier::GT_StdObjs, 2, 0x200002, true, false);
        base->SetControl(control, 0);
        return !hit;
    }

    void ZHM3WeaponsControl::GetAutoAimPosition(Glacier::ZBaseGeom* target, Glacier::ZVector3& position)
    {
        auto* hit = m_pSegAimColi->m_pColiGeom;
        if (target == (hit ? hit->BaseGeom() : nullptr))
            position = m_pSegAimColi->m_vColiPos;
        else if (target->IsDerivedFrom<Glacier::ZIKLNKOBJ>())
        {
            auto* linked = static_cast<Glacier::ZIKLNKOBJ*>(target->GetGeom());
            linked->GetIKBonePos(linked->GetBoneNrFromId(4), position);
            linked->GetRootPoint(position);
        }
        else
        {
            position = target->m_vCen;
            target->GetRootPoint(position);
        }
    }

    void ZHM3WeaponsControl::GetAimPosition(Glacier::ZVector3& position, ZHM3ItemWeapon* weapon)
    {
        bool laserHit = false;
        Glacier::ZVector3 laserPosition;
        if (weapon)
        {
            auto* itemTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(weapon);
            ZASSERT(itemTemplate);
            if (itemTemplate->GetLaserIndicator() && !m_pHitman->IsInScopeMode() && m_pHitman->m_bAimInPosition)
                if (auto* laser = Laser())
                    laserHit = laser->GetHitPosition(laserPosition, 0);
        }
        if (m_pHitman->IsAutoAimEnabled())
        {
            if (auto* target = m_pHitman->m_pAutoAim->GetTarget())
            {
                GetAutoAimPosition(target, position);
                return;
            }
        }
        position = laserHit ? laserPosition : m_pSegAimColi->m_vColiPos;
    }

    void ZHM3WeaponsControl::AimWeapon(ZHM3ItemWeapon* weapon, Glacier::ZVector3& position)
    {
        ZASSERT(weapon && weapon->IsDerivedFrom<ZHM3ItemWeapon>());
        if (m_pHitman->m_bFireTargetCallBackWait)
            return;
        m_Flags.m_bFireTargetCallBackWait = true;
        m_pHitman->GetLocalPoint(position);
        float time = 0.1f;
        if (weapon->GetHM3ItemType() == EHM3ItemType::eHM3Sniper)
            time = 1.5f;
        else if (m_pHitman->m_pHumanShieldTarget)
            time = 0.5f;
        m_pHitman->SetAimTarget(position, time, GetAimCallback());
    }

    void ZHM3WeaponsControl::FireWeapon(ZHM3ItemWeapon* weapon)
    {
        ZASSERT(weapon && weapon->IsDerivedFrom<ZHM3ItemWeapon>());
        auto* left = m_pHitman->GetLHandItem();
        auto* leftWeapon = Glacier::geom_cast<ZHM3ItemWeapon>(left);
        const bool leftDual = leftWeapon && leftWeapon->m_bDualWeapon;
        m_pHitman->GetRHandItem();
        auto* itemTemplate = weapon->GetItemTemplate();
        if (m_pHitman->GetActiveMovementType() == 17 && itemTemplate
            && static_cast<int>(itemTemplate->GetItemHands()) == 2)
            return;
        if (m_pHitman->m_CurrentStatus & 0x800)
            m_pHitman->ControlDrop(nullptr);
        if (left && itemTemplate && static_cast<int>(itemTemplate->GetItemHands()) == 2 && !leftDual)
        {
            m_pHitman->ForceLHandItem(nullptr, true);
            left->SetItemOwner(0, nullptr, true, true);
            m_pHitman->PerformDrop(left, true, false);
        }
        auto* weaponTemplate = static_cast<Glacier::ZItemTemplateWeapon*>(itemTemplate);
        if (weaponTemplate->GetWeaponType() != Glacier::WT_KNIFE && weaponTemplate->GetWeaponType() != Glacier::WT_OTHER
            && (!m_pHitman->m_pHumanShieldTarget || m_Flags.m_bHumanShieldAimModeActive))
        {
            Glacier::ZVector3 position;
            GetAimPosition(position, weapon);
            AimWeapon(weapon, position);
        }
    }

    void ZHM3WeaponsControl::HoldAim()
    {
        Glacier::ZVector3 position;
        GetAimPosition(position, nullptr);
        m_pHitman->GetLocalPoint(position);
        m_pHitman->SetAimTarget(position, 0.3f, Glacier::ZIKCALLBACK{});
    }

    void ZHM3WeaponsControl::EnterScope(ZHM3ItemTemplateWeapon* itemTemplate)
    {
        (itemTemplate->m_SoundDef.PlaySound)(14);
        if (m_pHitman->m_CurrentStatus & 0x800)
            m_pHitman->DragBody(nullptr);
        if (m_pHitman->GetRHandWeapon() && m_Flags.m_bFireWeapon)
            ResetFireWeapon();
        m_pHitman->m_pCameraControl->PushCameraMode(eCameraMode_Scope);
        if (!m_pHitman->m_pDualWeaponsPickupItem
            && ZHM3ItemTool::GetHM3Type(m_pHitman->GetRHandWeapon()) != EHM3ItemType::eHM3CustomHardballer)
        {
            m_pHitman->EmptyLHand(false, true);
            return;
        }
        if (m_pHitman->IsDualWeaponInBothHands())
            m_pHitman->DualWeaponsUnEquipLeft(m_pHitman->GetLHandWeapon(), true);
    }

    void ZHM3WeaponsControl::ToggleScope(ZHM3ItemTemplateWeapon* itemTemplate)
    {
        ZASSERT(itemTemplate);
        if (m_pHitman->m_pCameraControl->m_eActiveMode == eCameraMode_Scope)
        {
            if (m_pHitman->GetRHandWeapon() && m_Flags.m_bFireWeapon)
                ResetFireWeapon();
            m_pHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        }
        else if (m_pHitman->GetActiveMovementType() == 3)
            EnterScope(itemTemplate);
    }

    void ZHM3WeaponsControl::ControlWeapon()
    {
        auto* item = m_pHitman->GetRHandItem();
        if (!CanUseWeaponMovement() || !CanUseWeaponStatus())
        {
            RemoveAim(*m_pHitman);
            ResetActivation(Glacier::geom_cast<Glacier::ZItemWeapon>(item));
            if (Game().m_OSD) Game().m_OSD->SetCrosshair(0, 0xFFFFFF);
            return;
        }
        auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(item);
        if (!item || !item->IsDerivedFrom<Glacier::ZItemWeapon>())
        {
            ControlUnarmedCombat(EHM3ItemType::eHM3NoType);
            return;
        }
        const auto type = ZHM3ItemTool::GetHM3Type(item);
        auto* baseWeapon = static_cast<Glacier::ZItemWeapon*>(item);
        const bool projectiles = baseWeapon->GetWeaponTemplate()->CanFireProjectiles();
        const bool empty = projectiles && !GetNumberOfAmmoClips(baseWeapon) && !baseWeapon->GetProjectilesInMagazine();
        const bool unarmedFirst = type == EHM3ItemType::eHM3RemoteBomb || type == EHM3ItemType::eHM3CC_FiberWire_01
            || type == EHM3ItemType::eHM3CC_Syringe_Poison_01 || type == EHM3ItemType::eHM3CC_Syringe_Anastetic_01
            || (type == EHM3ItemType::eHM3RemoteControl && !m_pHitman->IsThereAnyPlantedBomb());
        if (((projectiles && empty) || unarmedFirst) && ControlUnarmedCombat(type))
        {
            if (!unarmedFirst)
            {
                RemoveAim(*m_pHitman);
                m_ttLastAttackTime.secs = 0;
            }
            return;
        }
        ZASSERT(weapon);
        m_pHitman->GetRHandItem();
        auto* itemTemplate = static_cast<ZHM3ItemTemplateWeapon*>(baseWeapon->GetItemTemplate());
        itemTemplate->GetObjectId();
        if (ControlSpecialWeapons(weapon, itemTemplate))
            return;
        auto* left = m_pHitman->GetLHandWeapon();
        ZASSERT(!left || left->IsDerivedFrom<Glacier::ZItemWeapon>());
        if (CanReloadWeapon() && itemTemplate->CanHaveMagazines() && itemTemplate->CanFireProjectiles())
        {
            ReloadWeapon(baseWeapon, false);
            m_Flags.m_bReloadWeapon = false;
        }
        if (m_pHitman->CurrentLnkActionId())
        {
            RemoveAim(*m_pHitman);
            UpdateWeaponBulletInfo(baseWeapon);
            return;
        }
        bool hideCrosshair = false;
        bool blocked = false;
        const auto crosshairType = ZHM3ItemTool::GetHM3Type(item);
        if (m_pHitman->IsAiming() && !HasClearMuzzle())
            hideCrosshair = blocked = true;
        if (item->IsDerivedFrom<ZHM3ItemWeaponCustom>())
        {
            auto* customTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(item);
            if (!hideCrosshair && customTemplate->GetLaserIndicator() && !m_pHitman->IsInScopeMode())
                hideCrosshair = m_pHitman->IsFirstPersonCamera() || m_pHitman->m_pHumanShieldTarget || m_pHitman->IsAiming();
            if (customTemplate->GetLaserIndicator() && !m_pHitman->IsInScopeMode())
                if (auto* laser = Laser()) laser->m_bBlocked = blocked;
        }
        if (Game().m_OSD && !m_pHitman->IsDoingLinkActions())
        {
            const bool shotgun = crosshairType == EHM3ItemType::eHM3CustomSG
                || crosshairType == EHM3ItemType::eHM3Rifle_Remington_01;
            const bool autoTarget = m_pHitman->IsAutoAimEnabled() && m_pHitman->m_pAutoAim->GetTarget();
            Game().m_OSD->SetCrosshair(hideCrosshair ? 0 : (shotgun ? (autoTarget ? 4 : 2) : (autoTarget ? 3 : 1)), 0xFFFFFF);
        }
        if (m_Flags.m_bFireWeapon)
            FireWeapon(weapon);
        else if (itemTemplate->CanFireProjectiles())
        {
            if (m_ttLastAttackTime.secs > 0)
            {
                ResetActivation(baseWeapon);
                ResetActivation(left);
                if (!m_pHitman->m_pHumanShieldTarget || m_Flags.m_bHumanShieldAimModeActive)
                {
                    if (m_ttLastAttackTime.secs + 1024 > Glacier::g_pSysInterface->FrameTime.secs)
                        HoldAim();
                    else
                    {
                        RemoveAim(*m_pHitman);
                        m_ttLastAttackTime.secs = 0;
                    }
                }
                else
                    RemoveAim(*m_pHitman);
            }
            else if (m_pHitman->IsFirstPersonCamera() || m_Flags.m_bHumanShieldAimModeActive)
            {
                if (!m_pHitman->CurrentLnkActionId())
                {
                    ResetActivation(baseWeapon);
                    ResetActivation(left);
                    HoldAim();
                }
            }
            else if (m_pHitman->m_pHumanShieldTarget)
                RemoveAim(*m_pHitman);
        }
        else
            RemoveAim(*m_pHitman);
        if (m_ttLastAttackTime.secs + 3072 < Glacier::g_pSysInterface->FrameTime.secs && m_Flags.m_bFireTargetCallBackWait)
            m_Flags.m_bFireTargetCallBackWait = false;
        if (m_Flags.m_bFireWeapon2Tap && !Glacier::g_pSysInterface->m_bUseGameController && itemTemplate->HasSniperMode())
            ToggleScope(itemTemplate);
        UpdateWeaponBulletInfo(baseWeapon);
    }
}
