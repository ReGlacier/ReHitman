#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x9B0E94 is a dword enable flag initialized to -1; the PC database has no writes to it.
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(int32_t, g_iActionTimeEffectsEnabled, 0x009B0E94, -1);
    namespace
    {
        ZHM3GameData* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        ZHM3MovementKillTargetAnimLineup* Lineup(ZHitman3* hitman)
        { return static_cast<ZHM3MovementKillTargetAnimLineup*>(hitman->GetMovement(Glacier::HM3MC_KILLTARGETLINEUP)); }
        void ConfigureLineup(ZHM3MovementKillTargetAnimLineup& movement, float distance)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::createmat(matrix, Glacier::ZVector3(0.0f, 0.0f, -1.0f), nullptr);
            for (int i = 0; i < 9; ++i) movement.m_mAlign[i] = matrix.data[i];
            movement.m_vAlign[0] = 0.0f; movement.m_vAlign[1] = 0.0f; movement.m_vAlign[2] = distance;
            movement.m_bUseHitmanTargetAlign = true;
            movement.m_bAlignTargetToHitman = false;
            movement.m_bKillTarget = false;
            movement.m_eBloodSpurtBone = 7; movement.m_eBloodSpurtType = 2;
            movement.m_vBloodSpurtDir[0] = 0.0f; movement.m_vBloodSpurtDir[1] = -2.0f; movement.m_vBloodSpurtDir[2] = -1.0f;
        }
        // PC 0x5FDFC0: rate-limit the actual existing time-effect control, not a substitute effect.
        void ActivateDisarmTimeEffect(ZHitman3* hitman)
        {
            auto* effect = hitman->m_pTimeMultEffectControl;
            if (g_iActionTimeEffectsEnabled
                && Glacier::g_pSysInterface->m_fRealTime.secs - effect->m_ttEaseOutEndTime.secs >= 10240)
                effect->Activate(0.01f, 0.05f, 0.5f);
        }
    }

    // PC 0x60C290, vtable 0x792D3C.
    ZHitmanActionCloseCombatStunTarget::ZHitmanActionCloseCombatStunTarget(ZHitman3* hitman)
        : ZHitmanAction(0x10000030u), m_pActionHitman(hitman), m_State20(0) { ZASSERT(hitman); }
    const char* ZHitmanActionCloseCombatStunTarget::Name() const { return "ZHitmanActionCloseCombatStunTarget"; }
    bool ZHitmanActionCloseCombatStunTarget::Execute()
    {
        ZASSERT(m_pActor); ZASSERT(m_pAnimation); ZASSERT(m_pActorAnimation);
        auto* movement = Lineup(m_pActionHitman); ConfigureLineup(*movement, 65.0f);
        if (!movement->ActivateMovement(m_pAnimation, m_pActor, 0, m_pActorAnimation,
            ZHM3MovementKillTargetAnimLineup::eNormal)) return false;
        m_bFirstUpdate = true;
        auto& levelLinking = Game()->m_LevelLinking;
        if (levelLinking.GetCurrentLevelNum() != 8
            || !Glacier::cstrcmp(m_pActor->BaseGeom()->ParentGroup()->Name(), "barfighter"))
        {
            m_pActionHitman->m_Actions.m_bPunching = true;
            m_pActionHitman->m_pCurrentVictim = m_pActor;
        }
        return true;
    }
    bool ZHitmanActionCloseCombatStunTarget::Update()
    {
        if (!m_bFirstUpdate && m_pActionHitman->GetActiveMovementType() != 20) return false;
        m_bFirstUpdate = false; return true;
    }
    void ZHitmanActionCloseCombatStunTarget::Terminate()
    { const char* sound = m_psSound; m_pActor->SendCommand(2351, &sound, nullptr); }

    // PC 0x60C480, vtable 0x792DBC.
    ZHitmanActionCloseCombatDisarmTarget::ZHitmanActionCloseCombatDisarmTarget(ZHitman3* hitman)
        : ZHitmanAction(0x10000031u), m_pActionHitman(hitman), m_bFast(false), m_fPhase(0.0f), m_bRestoreUBHold(true)
    { ZASSERT(hitman); }
    const char* ZHitmanActionCloseCombatDisarmTarget::Name() const { return "ZHitmanActionCloseCombatDisarmTarget"; }
    bool ZHitmanActionCloseCombatDisarmTarget::Execute()
    {
        ZASSERT(m_pActor); ZASSERT(m_pAnimation); ZASSERT(m_pFastAnimation); ZASSERT(m_pActorAnimation);
        auto* movement = Lineup(m_pActionHitman); ConfigureLineup(*movement, 90.0f);
        movement->m_bForce3rdPersonOnEnter = true;
        if (m_pActionHitman->IsFirstPersonCamera() || m_pActionHitman->IsInElevator()
            || !movement->ActivateMovement(m_pAnimation, m_pActor, 0, m_pActorAnimation,
                ZHM3MovementKillTargetAnimLineup::eNormal))
        {
            m_bFast = true; m_fTakePhase = 0.53f; m_fPhase = 0.0f;
            m_pBoneAnim = m_pActionHitman->ActivateAnim(m_pFastAnimation, 1);
            if (!m_pBoneAnim) { TakeWeapon(); return false; }
            m_pActor->SendCommand(2344, nullptr, nullptr);
            if (m_pActor->GetRHandWeapon())
                if (auto* animation = m_pActor->GetAnimHeaderFromHandleName("/CloseCombat/Pacify_TakeGun_Special"))
                { m_pActor->StopAllAnims(false); m_pActor->ActivateAnim(animation, 1); }
        }
        else
        {
            m_bFast = false; movement->m_bCheckForDistToAlignPos = false;
            m_pActionHitman->m_Actions.m_bPunching = true;
            m_pActionHitman->m_pCurrentVictim = m_pActor;
            m_fTakePhase = 0.75f;
        }
        m_bFirstUpdate = true; m_bTaken = false;
        RE_VERIFY_OFFSET(ZHM3Actor, m_bUBHoldAnimsEnabled, 0xB11);
        if (!m_pActor->m_bUBHoldAnimsEnabled) m_bRestoreUBHold = false;
        m_pActor->m_bUBHoldAnimsEnabled = false;
        return true;
    }
    bool ZHitmanActionCloseCombatDisarmTarget::Update()
    {
        if (m_bFast)
        {
            const double phase = Glacier::g_pSysInterface->DeltaFrameTime
                / (static_cast<double>(m_pFastAnimation->m_Frames) * 0.039999999) + m_fPhase;
            m_fPhase = static_cast<float>(phase);
            if (phase > m_fTakePhase && !m_bTaken) return TakeWeapon();
            if (phase >= 1.0) return false;
        }
        else
        {
            if (!m_bFirstUpdate && m_pActionHitman->GetActiveMovementType() != 20) return false;
            m_bFirstUpdate = false;
            if (!m_bTaken && Lineup(m_pActionHitman)->m_fAnimPrc >= m_fTakePhase) return TakeWeapon();
        }
        return true;
    }
    void ZHitmanActionCloseCombatDisarmTarget::Terminate()
    {
        if (m_bRestoreUBHold) m_pActor->m_bUBHoldAnimsEnabled = true;
        if (m_bFast) m_pActor->SendCommand(2353, nullptr, nullptr);
        else { const char* sound = m_psSound; m_pActor->SendCommand(2351, &sound, nullptr); }
    }
    // PC 0x613760. EBP/EDI are preserved registers, not additional API arguments.
    bool ZHitmanActionCloseCombatDisarmTarget::TakeWeapon()
    {
        m_bTaken = true;
        RE_VERIFY_OFFSET(ZHitman3, m_ttLastAttackTime, 0x7D4);
        m_pActionHitman->m_ttLastAttackTime = Glacier::g_pSysInterface->FrameTime;
        ActivateDisarmTimeEffect(m_pActionHitman);
        auto* weapon = static_cast<ZHM3ItemWeapon*>(m_pActor->GetRHandWeapon());
        if (!weapon) return false;
        if (Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) > 0.64999998
            && weapon->GetWeaponTemplate()->CanFireProjectiles()) weapon->PlayWeaponSound(1, 1);
        m_pActor->ForceRHandItem(nullptr, true);
        auto* itemTemplate = weapon->GetItemTemplate();
        ZASSERT(itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate);
        auto* existing = m_pActionHitman->GetItemInInventory(weaponTemplate->GetHM3ItemType());
        if (weaponTemplate->CanHaveMagazines() && existing)
        {
            m_pActionHitman->MergeWeaponAmmo(weapon, static_cast<ZHM3ItemWeapon*>(existing));
            weapon->EnablePickup(false); weapon->SetItemOwner(0, nullptr, true, false);
            weapon->MakeInactive(); weapon->Hide(true);
            existing->SetItemOwner(Game()->m_rPlayer, nullptr, true, true);
            m_pActionHitman->ForceRHandItem(existing, true);
            existing->Hide(false); existing->SetState(Glacier::eIS_NORMAL, nullptr);
        }
        else
        {
            weapon->SetItemOwner(Game()->m_rPlayer, nullptr, true, true);
            m_pActionHitman->ForceRHandItem(weapon, true);
        }
        if (Game()->m_LevelControl) Game()->m_LevelControl->OnHitmanDisarmNPC(m_pActor);
        m_pActor->SendCommand(2354, nullptr, nullptr);
        if (Game()->m_OSD) Game()->m_OSD->ActionGetItem(ZHM3ItemTool::GetHM3Type(weapon));
        return true;
    }
}
