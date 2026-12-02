#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementFall.h>
#include <Glacier/GameBase/Action/ZActionReloadItem.h>
#include <Glacier/IK/ZActionDispatcher.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_ttLastAttackTime, 0x7D4);
    RE_VERIFY_OFFSET(ZHitman3, m_NearEnemiesList, 0x10D4);
    RE_VERIFY_OFFSET(ZHitman3, m_eHideState, 0x1440);
    RE_VERIFY_OFFSET(ZHitman3, m_eHideAnimState, 0x1444);
    RE_VERIFY_OFFSET(ZHitman3, fLastTransTime, 0x1448);
    RE_VERIFY_OFFSET(ZHM3GameData, m_fTension, 0x6A04);

    namespace
    {
        // PC 0x5ED590 / 0x5ED670.
        bool KnifeInRightHand(ZHitman3& hitman)
        {
            switch (static_cast<int>(hitman.GetItemType(hitman.GetRHandWeapon())))
            {
            case 40: case 41: case 42: case 60: case 188: case 200: return true;
            default: return false;
            }
        }

        bool StunGunInRightHand(ZHitman3& hitman)
        {
            return hitman.GetRHandWeapon() && static_cast<int>(hitman.GetItemType(hitman.GetRHandWeapon())) == 47;
        }

        // PC 0x5ECF50 reads the movement's stored type, not the public movement-type adapter.
        bool MovementBlocksItemHold(ZHitman3& hitman)
        {
            switch (hitman.GetActiveMovement()->GetType())
            {
            case 10: case 11: case 12: case 13: case 14: case 15: case 17: case 18: case 23: return true;
            default: return false;
            }
        }

        // PC 0x5ECF20.
        bool OnGuide(ZHitman3& hitman)
        {
            return hitman.GetActiveMovementType() == 17 || hitman.GetActiveMovementType() == 18;
        }
    }

    // PC 0x5F7570. Mode/blend outputs are intentionally untouched by this helper.
    bool ZHitman3::GetUBAnimHideWeaponFromActors(Glacier::ZItem* item,
        Glacier::Animation::Header** headers, uint32_t*, float*)
    {
        const auto reset = [this]()
        {
            m_eHideState = eHideNone;
            m_eHideAnimState = eHideNone;
            return false;
        };
        if (GetActiveMovementType() == 24 || CurrentLnkActionId() || m_pHumanShieldTarget) return reset();
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if ((Glacier::g_pSysInterface->FrameTime.secs < m_ttLastAttackTime.secs + 20480 && m_ttLastAttackTime.secs) ||
            game->m_fTension >= 90.0f)
            return reset();
        float distance = 9.9999997e37f;
        float angle = 0.0f;
        if (m_NearEnemiesList.Count())
        {
            const auto* enemy = m_NearEnemiesList.Get(m_NearEnemiesList.Count() - 1);
            distance = enemy->m_fDistance;
            angle = enemy->m_fAngle;
        }
        if (!IsHideableWeapon(item) || !game->m_LevelControl || distance >= 600.0f ||
            !game->m_LevelControl->HitmanHideWeapon())
            return reset();
        const auto transitionTime = static_cast<int32_t>(static_cast<int64_t>(
            (static_cast<double>(fLastTransTime) + static_cast<double>(0.34999999f)) * 1024.0));
        if (Glacier::g_pSysInterface->FrameTime.secs > transitionTime)
        {
            bool updateTime = false;
            if (angle < 0.78539819f)
            {
                if (m_eHideState == eHideNone || m_eHideState == eHideSide)
                {
                    m_eHideState = eHideBehind;
                    m_eHideAnimState = eHideBehind;
                    updateTime = true;
                }
                else if (m_eHideState == eHideFront)
                {
                    if (m_eHideAnimState == eHideFront) m_eHideAnimState = eHideSide;
                    else if (m_eHideAnimState == eHideSide)
                    {
                        m_eHideAnimState = eHideBehind;
                        m_eHideState = eHideBehind;
                    }
                    updateTime = true;
                }
            }
            else if (angle < 2.3561945f)
            {
                if (static_cast<uint32_t>(m_eHideState) <= 1)
                {
                    m_eHideState = eHideSide;
                    m_eHideAnimState = eHideSide;
                    updateTime = true;
                }
            }
            else
            {
                if (m_eHideState == eHideNone || m_eHideState == eHideSide)
                {
                    m_eHideState = eHideFront;
                    m_eHideAnimState = eHideFront;
                    updateTime = true;
                }
                else if (m_eHideState == eHideBehind)
                {
                    if (m_eHideAnimState == eHideBehind) m_eHideAnimState = eHideSide;
                    else if (m_eHideAnimState == eHideSide)
                    {
                        m_eHideAnimState = eHideFront;
                        m_eHideState = eHideFront;
                    }
                    updateTime = true;
                }
            }
            if (updateTime)
                fLastTransTime = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625);
        }
        switch (m_eHideAnimState)
        {
        case eHideFront:
        {
            const bool knife = KnifeInRightHand(*this);
            headers[0] = (m_CurrentStatusExtended & 0x180800u)
                ? (knife ? m_pAnimHoldKnifeSide : m_pAnimHoldGunSide)
                : (knife ? m_pAnimHoldKnifeFront : m_pAnimHoldGunFront);
            break;
        }
        case eHideBehind:
            headers[0] = KnifeInRightHand(*this) ? m_pAnimHoldKnifeBehind : m_pAnimHoldGunBehind;
            break;
        case eHideSide:
            headers[0] = KnifeInRightHand(*this) ? m_pAnimHoldKnifeSide : m_pAnimHoldGunSide;
            break;
        default: break;
        }
        return true;
    }

    // PC 0x5FC630, existing virtual slot at 0x791474. The byte return in IDA is
    // leftover EAX/AL from selection calls; the project interface uses the three output arguments.
    void ZHitman3::GetCurrentUBAnim(Glacier::Animation::Header** headers, uint32_t* mode, float* blend)
    {
        headers[1] = nullptr;
        if (GetLHandItem() && static_cast<int>(ZHM3ItemTool::GetHM3Type(GetLHandItem())) == 266)
        {
            headers[0] = m_pHoldBinoculars;
            return;
        }
        if (auto* movement = GetActiveMovement())
            if (auto* animation = movement->GetCurrentUBAnim(mode))
            {
                headers[0] = animation;
                return;
            }
        if (GetActiveMovement())
        {
            if (GetActiveMovementType() == 9)
            {
                headers[0] = nullptr;
                return;
            }
            if (GetActiveMovementType() == 7)
                if (auto* movement = GetActiveMovement())
                {
                    const auto* fall = static_cast<const ZHM3MovementFall*>(movement);
                    const auto deadline = static_cast<int32_t>(static_cast<int64_t>(
                        (static_cast<double>(fall->m_fFallingTime.secs) * 0.0009765625 + 0.1) * 1024.0));
                    if (Glacier::g_pSysInterface->FrameTime.secs > deadline)
                    {
                        headers[0] = nullptr;
                        return;
                    }
                }
        }
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_LevelControl)
            if (auto* animation = game->m_LevelControl->HitmanGetCurrentUBAnim(mode))
            {
                headers[0] = animation;
                return;
            }
        auto* right = GetRHandItem();
        auto* left = GetLHandItem();
        const int rightType = static_cast<int>(GetItemType(right));
        const int leftType = static_cast<int>(GetItemType(left));
        if (m_CurrentStatus & 0x800u)
        {
            if (right && right->IsDerivedFrom<Glacier::ZItemWeapon>())
            {
                *mode = 0x100;
                headers[0] = m_pAnimDragBodyLeftHand;
            }
            return;
        }
        if (IsFirstPersonCamera() && left && !IsCarryingSuitcase(false) && GetRHandWeapon() &&
            GetRHandWeapon()->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED)
        {
            *mode = 0x100;
            headers[0] = m_pAnimHoldSuitcase;
            return;
        }
        if (IsAiming() && !IsFirstPersonCamera() && GetRHandWeapon() &&
            GetRHandWeapon()->GetItemTemplate()->GetItemHands() == Glacier::IH_ONEHANDED && !GetLHandItem())
        {
            *mode = 0x100;
            if (!(m_CurrentStatusExtended & 0x180800u)) headers[0] = m_pAnimUBStrechArmWhileAiming;
            else
            {
                SetBoneFrameBlend(m_pAnimUBStrechArmWhileAiming, 0.5f, 0.12f, false, 0x4100);
                headers[0] = nullptr;
            }
            return;
        }
        bool hiding = false;
        if (right && right->IsDerivedFrom<Glacier::ZItemWeapon>() && !IsDualWeaponInBothHands() &&
            !OnGuide(*this) && !IsDoingLinkActions() && !IsAiming() && !IsFirstPersonCamera() &&
            right->GetItemTemplate()->GetItemSize() == Glacier::eITEMSIZE_SMALL)
        {
            hiding = GetUBAnimHideWeaponFromActors(right, headers, mode, blend);
            headers[1] = hiding ? headers[0] : nullptr;
            headers[0] = nullptr;
        }
        if (left && left->IsDerivedFrom<ZHM3ItemContainer>() && IsCarryingSuitcase(false))
        {
            if (CurrentLnkActionId() == 13 || CurrentLnkActionId() == 12)
            {
                headers[0] = nullptr;
                return;
            }
            if (IsFirstPersonCamera() && GetRHandWeapon())
            {
                *mode = 0x100;
                headers[0] = m_pAnimHoldSuitcase;
                if (right && rightType >= 51 && rightType <= 54 && !CurrentLnkActionId() && !MovementBlocksItemHold(*this))
                    headers[1] = m_pAnimSyringeHold[IsFirstPersonCamera()];
                return;
            }
            if (IsAiming() && !IsFirstPersonCamera() && GetRHandWeapon() &&
                GetRHandWeapon()->GetItemTemplate()->GetItemHands() == Glacier::IH_ONEHANDED)
            {
                *mode = 0x100;
                if (m_CurrentStatusExtended & 0x180800u)
                {
                    SetBoneFrameBlend(m_pAnimHoldSuitcase, 0.5f, 0.12f, false, 0x4100);
                    headers[0] = nullptr;
                }
                else headers[0] = m_pAnimHoldSuitcase;
                return;
            }
            switch (GetActiveMovementType())
            {
            case 10: case 11: case 17: case 18: case 23: return;
            default: break;
            }
            if (CurrentLnkActionId() != 0x10000004u)
            {
                if (!CheckActionQueueForId(0x10000005u) && !(m_CurrentStatusExtended & 0x180800u))
                {
                    *mode = 0x100;
                    if (GetActiveMovementType() == 18) headers[0] = m_pAnimHoldSuitcaseDrainPipe;
                    else if (IsRunning()) headers[0] = m_pAnimHoldSuitcaseRun;
                    else headers[0] = m_pAnimHoldSuitcase;
                }
                if (m_CurrentStatusExtended & (0x20u | 0x80000u))
                {
                    *mode = 0x100;
                    headers[0] = m_pAnimHoldSuitcaseCrouch;
                }
                else if ((m_CurrentStatus & 0x400u) || (m_CurrentStatusExtended & 0x100000u))
                {
                    *mode = 0x100;
                    headers[0] = m_pAnimHoldSuitcaseSneak;
                }
            }
            return;
        }
        if (left)
        {
            if (left->IsDerivedFrom<Glacier::ZItemWeapon>() && left->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED)
            {
                if (m_CurrentStatusExtended & 0x180800u)
                {
                    headers[0] = nullptr;
                    return;
                }
                if (!CheckActionQueueForId(11) && !CheckActionQueueForId(0x10000004u))
                {
                    if (!MovementBlocksItemHold(*this))
                    {
                        *mode = 0x100;
                        headers[0] = m_pAnimUpperBodyHoldRifleLefthand;
                    }
                    return;
                }
            }
            if (left->IsDerivedFrom<Glacier::ZItemWeapon>() && CheckActionQueueForId(0x10000005u))
            {
                *mode = 0x100;
                headers[0] = m_pAnimUpperBodyHoldRifleLefthand;
                return;
            }
        }
        if (right)
        {
            if (right->IsDerivedFrom<Glacier::ZItemWeapon>() &&
                right->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED && (m_CurrentStatusExtended & 0x180800u))
            {
                headers[0] = nullptr;
                return;
            }
            if (!CurrentLnkActionId() && !MovementBlocksItemHold(*this))
            {
                const int camera = IsFirstPersonCamera();
                switch (rightType)
                {
                case 235: case 319: headers[0] = m_pAnimScrewdriverHold[camera]; return;
                case 56: headers[0] = m_pAnimPitchforkHold[camera]; return;
                case 55: case 317: headers[0] = m_pAnimHedgeCutterHold[camera]; return;
                case 201: case 316: case 9: headers[0] = m_pAnimHammerHold[camera]; return;
                case 51: case 52: case 53: case 54:
                    if (!hiding) { headers[0] = m_pAnimSyringeHold[camera]; return; }
                    break;
                case 37: case 313: headers[0] = m_pAnimUBBaseballBatHold[camera]; return;
                case 46: case 318: headers[0] = m_pAnimPickAxeHold[camera]; return;
                case 202: case 315: headers[0] = m_pAnimShovelHold[camera]; return;
                case 285: case 48: case 49: headers[0] = m_pAnimCaneSwordHold; return;
                default: break;
                }
            }
            if (CurrentLnkActionId() == 12 || CurrentLnkActionId() == 13)
            {
                const float start = static_cast<Glacier::ZActionReloadItem*>(m_pActionDispatcher->m_pCurrentAction)->GetStartTime();
                const auto ticks = static_cast<int32_t>(static_cast<int64_t>(start * 1024.0));
                if (ticks <= Glacier::g_pSysInterface->FrameTime.secs) return;
            }
            auto* weapon = GetRHandWeapon();
            if (weapon && !OnGuide(*this) && !IsDoingLinkActions() && !IsAiming() && !GetLHandItem())
            {
                if (KnifeInRightHand(*this) && !hiding && CurrentLnkActionId() != 0x10000010u &&
                    GetActiveMovementType() != 20 && !MovementBlocksItemHold(*this))
                {
                    headers[0] = m_pAnimKnifeHold[IsFirstPersonCamera()];
                    return;
                }
                if (StunGunInRightHand(*this) && !CurrentLnkActionId() && !MovementBlocksItemHold(*this) && !hiding)
                {
                    headers[0] = m_pAnimHoldStunGun[IsFirstPersonCamera()];
                    return;
                }
                if (weapon->IsDerivedFrom<ZHM3ItemWeaponCustom>())
                {
                    const auto type = static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon));
                    auto* custom = static_cast<ZHM3ItemWeaponCustom*>(weapon);
                    if ((type == 5 && custom->HasUpgrade(39)) || (type == 6 && custom->HasUpgrade(40)))
                    {
                        headers[0] = m_pAnimUpperBodyHoldSMGHorizontalHandle;
                        return;
                    }
                }
                if (IsFirstPersonCamera())
                {
                    headers[0] = nullptr;
                    return;
                }
                switch (static_cast<Glacier::ZItemTemplateWeapon*>(weapon->GetItemTemplate())->GetWeaponType())
                {
                case 0: case 1:
                    if (GetLHandWeapon()) headers[0] = m_pAnimUpperBodyHold2Guns;
                    else if (!hiding) headers[0] = m_pAnimUpperBodyHoldGun;
                    return;
                case 2: headers[0] = m_pAnimUpperBodyHoldMP5; return;
                case 3: case 4: case 5: case 6:
                    headers[0] = static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon)) == 24
                        ? m_pAnimUpperBodyHoldFN2000 : m_pAnimUpperBodyHoldRifle;
                    return;
                default: break;
                }
            }
        }
        if (!CurrentLnkActionId() && GetActiveMovementType() != 20 && !MovementBlocksItemHold(*this))
        {
            if (right && (rightType == 39 || rightType == 314))
            {
                headers[0] = m_pAnimFireExtinguisherHold[IsFirstPersonCamera()];
                return;
            }
            if (left)
            {
                switch (leftType)
                {
                case 66: case 95: case 116: case 117: case 118: case 119: case 120: case 121:
                case 122: case 123: case 128: case 129: case 130: case 203: case 268:
                    if ((m_CurrentStatusExtended & 0x180800u) && !(m_CurrentStatus & 0x1E01Fu)) return;
                    break;
                default: break;
                }
            }
        }
        if (m_bUseItemUBAnim)
        {
            bool assigned = false;
            if (!CurrentLnkActionId() && GetActiveMovementType() != 20 && !MovementBlocksItemHold(*this))
            {
                if (left)
                {
                    GetItemAssignedUBAnim(left, headers, mode, blend);
                    assigned = headers[0] || headers[1];
                }
                if (!assigned && right)
                {
                    GetItemAssignedUBAnim(right, headers, mode, blend);
                    assigned = headers[0] || headers[1];
                }
            }
            if (!assigned && (CurrentLnkActionId() == 0x1000000Fu || CurrentLnkActionId() == 6 || CurrentLnkActionId() == 8) && left)
                GetItemAssignedUBAnim(left, headers, mode, blend);
        }
    }
}
