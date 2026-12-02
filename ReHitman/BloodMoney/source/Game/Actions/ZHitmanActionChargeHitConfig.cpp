#include <BloodMoney/Game/Actions/ZHitmanActionChargeHit.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>
#include <bit>


namespace Hitman
{
    bool CheckWeaponActionSpace(ZHitman3&, bool, bool, bool);
    namespace
    {
        float F(int32_t bits) { return std::bit_cast<float>(static_cast<uint32_t>(bits)); }
        void Points(Glacier::ZVector3& from, Glacier::ZVector3& to, float& radius,
            int32_t x0, int32_t y0, int32_t z0, int32_t x1, int32_t y1, int32_t z1, int32_t r)
        { from = Glacier::ZVector3(F(x0), F(y0), F(z0)); to = Glacier::ZVector3(F(x1), F(y1), F(z1)); radius = F(r); }
        uint32_t KnifeKillVariation = 0; // PC 0x9B0F04
    }
    ZHitmanActionChargeHit::ZHitmanActionChargeHit(uint32_t id)
        : ZHitmanAction(id), m_pOwner(m_pHitman), m_pTarget(nullptr), m_fKillChargeFraction(0.0f)
        , m_StartTime(0), m_Tighten{}, m_Hit{}, m_Hold{}, m_pHitAnim(nullptr)
        , m_bHasAnimation(false), m_bTerminating(false), m_bKillReady(false), m_iState(0)
        , m_lBodyPart(0), m_vPreviousPosition(0.0f), m_rCrowd(0)
    { ZASSERT(m_pOwner); }
    void ZHitmanActionChargeHit::SetTighten(Glacier::Animation::Header* a, Glacier::Animation::Header* b) { m_Tighten[0] = a; m_Tighten[1] = b; }
    void ZHitmanActionChargeHit::SetTighten(Glacier::Animation::Header* a) { SetTighten(a, a); }
    void ZHitmanActionChargeHit::SetHit(Glacier::Animation::Header* a, Glacier::Animation::Header* b) { m_Hit[0] = a; m_Hit[1] = b; }
    void ZHitmanActionChargeHit::SetHit(Glacier::Animation::Header* a) { SetHit(a, a); }
    void ZHitmanActionChargeHit::SetHold(Glacier::Animation::Header* a, Glacier::Animation::Header* b) { m_Hold[0] = a; m_Hold[1] = b; }
    void ZHitmanActionChargeHit::SetHold(Glacier::Animation::Header* a) { SetHold(a, a); }
    int ZHitmanActionChargeHit::GetDamageType() const { return 8; }
    float ZHitmanActionChargeHit::GetStrength() const { return 10.0f; }
    bool ZHitmanActionChargeHit::CanPlayHit() const { return true; }
    bool ZHitmanActionChargeHit::CanPlayMiss() const { return m_lActionId != 0x10000011; }
    bool ZHitmanActionChargeHit::AllowSittingKill() const { return m_lActionId == 0x10000010; }
    // PC slot 35 -> 0x4715C0 is a genuine no-op; slot 45 -> 0x6B3640 returns zero.
    void ZHitmanActionChargeHit::BeforeAttack() {}
    uint32_t ZHitmanActionChargeHit::GetReserved() const { return 0; }
    float ZHitmanActionChargeHit::GetFacingThreshold() const { return 0.70710677f; }
    Glacier::Animation::Header* ZHitmanActionChargeHit::GetChargeAnimation() const { return m_Tighten[m_pOwner->IsFirstPersonCamera() ? 1 : 0]; }
    Glacier::Animation::Header* ZHitmanActionChargeHit::GetHitAnimation() const { return m_Hit[m_pOwner->IsFirstPersonCamera() ? 1 : 0]; }
    Glacier::Animation::Header* ZHitmanActionChargeHit::GetMissAnimation() const { return m_Hold[m_pOwner->IsFirstPersonCamera() ? 1 : 0]; }
    Glacier::Animation::Header* ZHitmanActionChargeHit::GetKillChargeAnimation() const
    {
        switch (m_lActionId)
        {
        case 0x10000010: return m_pOwner->m_pAnimKnifeTighten[m_pOwner->IsFirstPersonCamera() ? 1 : 0];
        case 0x10000011: return m_pOwner->m_pAnimHedgeCutterTightenBehind;
        case 0x10000018: return m_pOwner->m_pAnimPitchforkTighten[m_pOwner->IsFirstPersonCamera() ? 1 : 0];
        case 0x1000002F: return m_pOwner->m_pAnimScrewdriverTightenBehind;
        default: return nullptr;
        }
    }
    float ZHitmanActionChargeHit::GetHitCallbackFrame() const
    {
        if (m_lActionId == 0x10000010) return m_fHitFraction * (m_pOwner->m_iKnifeCount ? 9.0f : 10.0f) + 3.0f;
        if (m_lActionId == 0x10000016) return m_fHitFraction * 5.0f + 11.0f;
        if (m_lActionId == 0x10000017) return m_fHitFraction * 4.0f + 6.0f;
        if (m_lActionId == 0x10000040 || m_lActionId == 0x10000045) return m_fHitFraction * 4.0f + 8.0f;
        return m_fHitFraction * 10.0f + 3.0f;
    }
    void ZHitmanActionChargeHit::GetCheckPoints(Glacier::ZVector3& from, Glacier::ZVector3& to, float& radius) const
    {
        // Exact PC float encodings from slots 26 of 0x791964..0x7920E4.
        switch (m_lActionId)
        {
        case 0x10000010:
            if (m_pOwner->IsFirstPersonCamera() && m_pOwner->IsCrouching(true))
                Points(from, to, radius, 0,1121058816,-1054867456,0,1120403456,-1029701632,1112014848);
            else if (m_pOwner->m_iKnifeCount)
                Points(from, to, radius,-1031798784,1117913088,0,1108082688,1126432768,-1031798784,1109393408);
            else Points(from,to,radius,1110179840,1121976320,-1035993088,-1033895936,1125974016,-1033109504,1109393408);
            break;
        case 0x10000011: Points(from,to,radius,0,1124532224,-1054867456,0,1124532224,-1027080192,1092616192); break;
        case 0x10000015: Points(from,to,radius,-1031667712,1124532224,0,1109393408,1120403456,-1027080192,1109393408); break;
        case 0x10000016: Points(from,to,radius,1114636288,1121714176,-1046478848,-1041235968,1124859904,-1022951424,1109393408); break;
        case 0x10000017: Points(from,to,radius,-1027080192,1124532224,1101004800,1109393408,1121714176,-1021968384,1109393408); break;
        case 0x10000018:
            if (m_pOwner->IsFirstPersonCamera()) Points(from,to,radius,-1054867456,1121714176,-1035468800,1092616192,1123024896,-1023279104,1092616192);
            else Points(from,to,radius,-1036779520,1119092736,-1030356992,0,1123024896,-1019019264,1097859072);
            break;
        case 0x1000002B: Points(from,to,radius,-1039400960,1116471296,0,1084227584,1121714176,-1023279104,1097859072); break;
        case 0x10000029: Points(from,to,radius,-1036779520,1124532224,1109393408,1096810496,1124204544,-1027080192,1109393408); break;
        case 0x1000002F: Points(from,to,radius,-1036779520,1124532224,1101004800,-1063256064,1121714176,-1023279104,1109393408); break;
        case 0x10000040: case 0x10000045: Points(from,to,radius,-1028390912,1123680256,-1046478848,1106247680,1124204544,-1022623744,1109393408); break;
        default: ZASSERT(false); break;
        }
    }
    void ZHitmanActionChargeHit::AdjustPointsForOwner(ZHitman3* owner, Glacier::ZVector3& from, Glacier::ZVector3& to, float&) const
    {
        if (owner->IsCrouching(true)) { from.y -= 65.0f; to.y -= 65.0f; }
        else if (owner->m_CurrentStatus & 2) { from.z -= 40.0f; to.z -= 40.0f; }
    }
    void ZHitmanActionChargeHit::AdjustPoints(Glacier::ZVector3& from, Glacier::ZVector3& to, float& radius) const
    { AdjustPointsForOwner(m_pOwner, from, to, radius); }
    bool ZHitmanActionChargeHit::IsBehind(ZHM3Actor* actor) const
    {
        Glacier::ZVector3 ownerDirection(0.0f,0.0f,1.0f), targetDirection(0.0f,0.0f,1.0f);
        m_pOwner->GetRootVect(ownerDirection); actor->GetRootVect(targetDirection);
        return GetFacingThreshold() < ownerDirection.x*targetDirection.x + ownerDirection.y*targetDirection.y + ownerDirection.z*targetDirection.z;
    }
    bool ZHitmanActionChargeHit::CanUseKill(ZHM3Actor* actor)
    {
        if (!actor || !actor->IsDerivedFrom<ZHM3Actor>()) return false;
        const int body = static_cast<int>(actor->m_eBodyPosition);
        return ((body != 1 && body != 2) || AllowSittingKill()) && IsBehind(actor)
            && (Glacier::g_pSysInterface->FrameTime.secs - m_pOwner->m_ttLastAttackTime.secs) * 0.0009765625 > 1.0;
    }
    void ZHitmanActionChargeHit::MoveVictimGroup(const Glacier::ZVector3& localPosition)
    {
        auto position = localPosition;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 origin;
        m_pOwner->GetRootTM(matrix, origin); m_pOwner->GetRootPoint(position);
        m_pTarget->BaseGeom()->ParentGroup()->SetRootTM(matrix, position);
    }
    void ZHitmanActionChargeHit::PlayHitSound(uint32_t, float frame)
    {
        auto* sound = static_cast<Glacier::ZSoundDllBase*>(Glacier::g_pSysInterface->m_pSoundDll);
        if (!sound || !m_pWeapon || !m_pTarget) return;
        const uint32_t soundIndex = m_pTarget->m_MaterialDef.GetSoundFromEnumIndex(13);
        const uint32_t mapping = sound->GetMapping(m_pWeapon->GetItemTemplate()->GetMaterial(), soundIndex);
        if (!mapping) return;
        Glacier::ZVector3 zero(0.0f);
        const auto ref = m_pTarget->BaseGeom()->ParentGroup()->AddSound3d(m_pTarget->BaseGeom()->m_mMat,
            zero, mapping, 0, 0, 0);
        if (auto* object = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(ref)) object->SetDelay(frame * 0.039999999f);
    }

    bool ZHitmanActionChargeHit::ActivateKill(ZHM3Actor* target)
    {
        m_pTarget = target;
        auto* movement = static_cast<ZHM3MovementKillTargetAnimLineup*>(m_pOwner->GetMovement(Glacier::HM3MC_KILLTARGETLINEUP));
        const uint32_t weaponTemplate = m_pWeapon->GetItemTemplate()->GetRef();
        Glacier::Animation::Header* hero = nullptr;
        Glacier::Animation::Header* victim = nullptr;
        const char* targetName = nullptr;
        float alignZ = 0.0f;
        int bone = 7, bloodType = 3;
        Glacier::ZVector3 bloodDirection(0.0f, 1.0f, 0.0f);
        auto kind = ZHM3MovementKillTargetAnimLineup::eNormal;
        switch (m_lActionId)
        {
        case 0x10000010:
        {
            alignZ = F(-1032847360);
            const int body = static_cast<int>(target->m_eBodyPosition);
            const char* costume = target->BaseGeom()->ParentGroup()->Name();
            if (!Glacier::striwcmp(costume ? costume : "<NONAME>", "AssassinCostumeMale*"))
            { hero = m_pOwner->m_pAnimKnifeKillCostume; targetName = "/Die/Knife_Costume"; bone = bloodType = 0; }
            else if (body == 1 || body == 2)
            { hero = m_pOwner->m_pAnimKnifeKillSitting; targetName = "/Die/Knife_Sit"; kind = ZHM3MovementKillTargetAnimLineup::eChair; bone = bloodType = 0; }
            else if (static_cast<int>(ZHM3ItemTool::GetHM3Type(m_pOwner->GetRHandWeapon())) == 200)
            { hero = m_pOwner->m_pAnimHammerKill; targetName = "/Die/Hammer_Behind"; alignZ = F(-1031012352); }
            else if (CheckWeaponActionSpace(*m_pOwner,true,true,false) || CheckWeaponActionSpace(*m_pOwner,false,true,false))
            { hero = m_pOwner->m_pAnimKnifeKill03; targetName = "/Die/Knife_03"; bloodType = 2; }
            else
            {
                switch (KnifeKillVariation)
                {
                case 0: hero = m_pOwner->m_pAnimKnifeKill01; targetName = "/Die/Knife_01"; bloodType = 2; break;
                case 1: hero = m_pOwner->m_pAnimKnifeKill02; targetName = "/Die/Knife_02"; bone = 3; break;
                case 2: hero = m_pOwner->m_pAnimKnifeKill03; targetName = "/Die/Knife_03"; bloodType = 2; break;
                default: break;
                }
                if (++KnifeKillVariation > 2) KnifeKillVariation = 0;
            }
            bloodDirection = bloodType == 3 ? Glacier::ZVector3(-1.0f,2.0f,0.0f) : Glacier::ZVector3(1.0f,2.0f,0.5f);
            break;
        }
        case 0x10000011: hero=m_pOwner->m_pAnimHedgeCutterKill; targetName="/Die/HedgeCutter"; alignZ=F(-1031012352); break;
        case 0x10000015: hero=m_pOwner->m_pAnimPickAxeKill; targetName="/Die/Pickaxe"; alignZ=F(-1030356992); bone=6; break;
        case 0x10000016: hero=m_pOwner->m_pAnimFireExtinguisherKill; targetName="/Die/FireExtinguisher"; alignZ=F(-1027080192); break;
        case 0x10000017: hero=m_pOwner->m_pAnimBaseballBatKill; targetName="/Die/BaseballBat"; alignZ=F(-1027735552); break;
        case 0x10000018:
            hero=m_pOwner->m_pAnimPitchforkKill; targetName="/Die/Pitchfork"; alignZ=F(-1023279104); bone=3; bloodType=0;
            bloodDirection=Glacier::ZVector3(-2.0f,0.0f,1.0f); target->GetRootVect(bloodDirection); break;
        case 0x1000002B: hero=m_pOwner->m_pAnimStungunKill; targetName="/Die/StunGun"; alignZ=F(-1028784128); bone=bloodType=0; break;
        case 0x10000029: hero=m_pOwner->m_pAnimHammerKill; targetName="/Die/Hammer_Behind"; alignZ=F(-1031012352); break;
        case 0x1000002F: hero=m_pOwner->m_pAnimScrewdriverKill; targetName="/Die/Screwdriver"; alignZ=F(-1030619136); break;
        case 0x10000040: hero=m_pOwner->m_pAnimShovelKill; targetName="/Die/BaseballBat"; alignZ=F(-1022623744); break;
        case 0x10000045:
            hero=m_pOwner->m_pAnimCaneSwordKill; targetName="/Die/Sword"; alignZ=F(-1022623744); bone=5;
            bloodDirection=Glacier::ZVector3(0.0f,0.0f,-140.0f); m_pOwner->GetRootVect(bloodDirection); Glacier::vscalar(bloodDirection,-1.0f); break;
        default: ZASSERT(false); return false;
        }
        victim = target->GetAnimHeaderFromHandleName(targetName);
        Glacier::mreset(movement->m_mAlign); Glacier::vset(movement->m_vAlign,0.0f,0.0f,alignZ);
        movement->m_bUseHitmanTargetAlign = true;
        movement->m_bForce3rdPersonOnEnter = true;
        if (m_lActionId != 0x1000002B)
        {
            movement->m_eBloodSpurtBone = bone; movement->m_eBloodSpurtType = bloodType;
            Glacier::vcpy(movement->m_vBloodSpurtDir,bloodDirection);
            movement->m_bKillTarget = true;
        }
        const bool active = movement->ActivateMovement(hero,target,weaponTemplate,victim,kind);
        if (m_lActionId == 0x1000002B)
        { movement->m_bUnconsciousInsteadOfKill = true; movement->m_bKillTarget = true; }
        if (m_lActionId == 0x10000010 && active)
        {
            // PC 0x607760 leaves this local unwritten without a victim animation.
            // Use its missing-metadata fallback rather than reproduce an indeterminate read.
            float phase = 1.0f;
            if (victim)
            {
                phase = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(hero->m_MetaDataOffset,9,nullptr));
                if (phase == -1.0f) phase = 1.0f;
            }
            movement->GetAnimationSoundEvents()->AddSoundEvent(phase,target,2,7);
        }
        return active;
    }
}
