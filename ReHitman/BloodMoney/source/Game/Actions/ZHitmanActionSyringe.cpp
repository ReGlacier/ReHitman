#include <BloodMoney/Game/Actions/ZHitmanActionSyringe.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // Shared by the PC syringe, fiber-wire and charge-hit paths (0x5EE260/0x5EE420).
    bool CheckWeaponActionSpace(ZHitman3& owner, bool reverse, bool side, bool diagonal)
    {
        float startX = side ? 25.0f : 0.0f;
        float startZ = side ? 0.0f : -25.0f;
        float directionX = side ? 100.0f : 0.0f;
        float directionZ = side ? 0.0f : -100.0f;
        if (side && diagonal)
        {
            startX = 17.675001f; startZ = 17.675001f;
            directionX = 141.0f * 0.70700002f; directionZ = directionX;
        }
        if (reverse)
        {
            startX = -startX;
            directionX = -directionX;
        }
        if (reverse || (side && diagonal))
        {
            startZ = -startZ;
            directionZ = -directionZ;
        }
        for (float height : {20.0f, 50.0f, 80.0f})
        {
            Glacier::COLI coli;
            coli.lp = Glacier::ZVector3(startX, height, startZ);
            coli.ln = Glacier::ZVector3(directionX, 0.0f, directionZ);
            owner.GetRootPoint(coli.lp);
            owner.GetRootVect(coli.ln);
            if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                    &coli, Glacier::GT_StdObjs, 33, -1, true, false))
                return true;
        }
        return false;
    }

    namespace
    {
        auto* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        auto* Movement(ZHitman3* owner)
        { return static_cast<ZHM3MovementKillTargetAnimLineup*>(owner->GetMovement(Glacier::HM3MC_KILLTARGETLINEUP)); }
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
        Glacier::Animation::Header* ItemAnimation(ZHitman3& owner, float height)
        {
            if (height < 50.0f) return owner.m_pAnimPoisonItemGround;
            if (height < 110.0f) return owner.m_pAnimPoisonItemTable;
            if (height >= 130.0f) return owner.m_pAnimPoisonItem120cm;
            return owner.m_pAnimPoisonItem100cm;
        }
        void ConfigureAlignment(ZHM3MovementKillTargetAnimLineup& movement, const Glacier::ZVector3& position)
        {
            Glacier::mreset(movement.m_mAlign);
            Glacier::vcpy(movement.m_vAlign, position);
            movement.m_bUseHitmanTargetAlign = true;
        }
        void StartAnimation(ZHitman3& owner, Glacier::Animation::Header* header)
        {
            ZASSERT(header);
            const float last = static_cast<float>(header->m_Frames - 1);
            auto* animation = owner.ActivateAnimSegment(header, 1, 0.0f, last, 1.0f);
            animation->AddCallBack(last - 5.0f,
                static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(&Glacier::ZIKLNKOBJ::CallBackLnkActionBone),
                0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        }
    }

    ZHitmanActionSyringe::ZHitmanActionSyringe(ZHitman3* owner, ZHM3ItemWeapon* weapon, ZHM3Actor* actor)
        : ZLnkAction(0x10000007), m_iMode(0), m_pOwner(owner), m_pWeapon(weapon), m_pActor(actor), m_StartTime(0), m_pItem(nullptr)
    {
        owner->m_Actions.m_bInjecting = true;
        owner->m_Actions.m_fInjectingTime = 0.0f;
        owner->m_pCurrentVictim = actor;
        Game()->m_OSD->ShowCrosshair(false);
    }
    ZHitmanActionSyringe::ZHitmanActionSyringe(ZHitman3* owner, ZHM3ItemWeapon* weapon, ZHM3Item* item, float height)
        : ZLnkAction(0x10000007), m_iMode(1), m_pOwner(owner), m_pWeapon(weapon), m_pActor(nullptr), m_StartTime(0), m_pItem(item), m_fHeight(height)
    {
        item->GetRootTM(m_mItem, m_vItem);
        owner->m_Actions.m_bInjecting = true;
        owner->m_Actions.m_fInjectingTime = 0.0f;
        // PC 0x6089F0 reads an unwritten actor slot here; an item has no actor victim.
        owner->m_pCurrentVictim = m_pActor;
        Game()->m_OSD->ShowCrosshair(false);
    }
    const char* ZHitmanActionSyringe::Name() const { return "ZHitmanActionSyringe"; }

    bool ZHitmanActionSyringe::Execute()
    {
        if (m_iMode == 1)
        {
            ZASSERT(m_pItem);
            if (!m_pItem->GetItemOwner() || !m_pItem->GetItemOwner()->IsDerivedFrom<ZHM3ItemContainer>())
            {
                m_pItem->SetItemOwner(m_pOwner->GetRef(), nullptr, true, true);
                m_pItem->BaseGeom()->SetControl(278528, 0);
            }
            m_pOwner->DisableControls(false);
            m_pAnimation = ItemAnimation(*m_pOwner, m_fHeight);
            StartAnimation(*m_pOwner, m_pAnimation);
            Glacier::ZVector3 position(0.0f);
            m_pItem->GetRootPoint(position);
            AlignToItem(position);
            m_pOwner->OnFirstPersonModeForceThirdPersonModeEnter();
        }
        else
        {
            ZASSERT(m_pActor && m_pActor->IsDerivedFrom<ZHM3Actor>());
            const int body = static_cast<int>(m_pActor->m_eBodyPosition);
            if (body == 4) return false;
            m_pActor->StopAllAnims(false);
            m_pActor->LookAt(0);
            m_pActor->SetSeeing(false);
            const auto type = static_cast<ZHM3ItemTemplateWeapon*>(m_pWeapon->GetWeaponTemplate())->GetHM3ItemType();
            if (type == EHM3ItemType::eHM3CC_Syringe_Poison_01 || type == EHM3ItemType::eHM3CC_Syringe_HeartAttack_01)
                m_pActor->m_Flags.m_bLeaveBloodTrail = false;
            const bool blocked = CheckWeaponActionSpace(*m_pOwner, false, false, false)
                || CheckWeaponActionSpace(*m_pOwner, true, false, false);
            if (m_pActor->IsUnconscious())
            {
                m_iMode = 2;
                m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2346), nullptr, nullptr);
                m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2344), nullptr, nullptr);
                m_pOwner->DisableControls(false);
                Glacier::ZVector3 neck, origin(0.0f);
                m_pActor->GetIKBonePos(m_pActor->NeckBoneIndex(), neck);
                m_pActor->GetRootPoint(neck);
                m_pOwner->GetRootPoint(origin);
                m_fHeight = neck.y - origin.y;
                m_pAnimation = ItemAnimation(*m_pOwner, m_fHeight);
                StartAnimation(*m_pOwner, m_pAnimation);
                AlignToItem(origin);
                m_pOwner->OnFirstPersonModeForceThirdPersonModeEnter();
            }
            else
            {
                auto* movement = Movement(m_pOwner);
                movement->m_bForce3rdPersonOnEnter = true;
                const auto weaponTemplate = m_pWeapon->GetItemTemplate()->GetRef();
                if (!body)
                {
                    const bool quick = (m_pOwner->m_CurrentStatus & 0x70000000) || m_pActor->IsOnStairs() || blocked;
                    m_pAnimation = quick ? m_pOwner->m_pAnimPoisonActorQuick :
                        (m_pActor->HasSittingSyringeAnim() ? m_pOwner->m_pAnimPoisonActorCostume : m_pOwner->m_pAnimPoisonActor);
                    ConfigureAlignment(*movement, Glacier::ZVector3(0.0f, 0.0f, quick ? -40.0f : -68.0f));
                    movement->ActivateMovement(m_pAnimation, m_pActor, weaponTemplate, m_pActor->GetSyringeAnim(),
                        quick ? ZHM3MovementKillTargetAnimLineup::eQuick : ZHM3MovementKillTargetAnimLineup::eNormal);
                }
                else
                {
                    if (body == 1) m_pAnimation = m_pOwner->m_pAnimPoisonActorChair;
                    else if (body == 3) m_pAnimation = m_pOwner->m_pAnimPoisonActorBed;
                    else { ZASSERT(false); m_pAnimation = nullptr; }
                    if (body != 3)
                    {
                        ConfigureAlignment(*movement, Glacier::ZVector3(0.0f, 0.0f, -85.0f));
                        movement->ActivateMovement(m_pAnimation, m_pActor, weaponTemplate, m_pActor->GetSyringeAnim(),
                            body == 1 ? ZHM3MovementKillTargetAnimLineup::eQuickHigh : ZHM3MovementKillTargetAnimLineup::eChair);
                    }
                    else
                    {
                        Glacier::ZMat3x3 matrix;
                        Glacier::createmat(matrix, Glacier::ZVector3(0.0f, 0.0f, -1.0f), nullptr);
                        Glacier::mcpy(movement->m_mAlign, matrix);
                        Glacier::vset(movement->m_vAlign, 0.0f, 0.0f, 40.0f);
                        movement->m_bUseHitmanTargetAlign = true;
                        movement->ActivateMovement(m_pAnimation, m_pActor, weaponTemplate,
                            static_cast<Glacier::Animation::Header*>(nullptr), ZHM3MovementKillTargetAnimLineup::eChair);
                    }
                }
                movement->m_bUnconsciousInsteadOfKill = type == EHM3ItemType::eHM3CC_Syringe_Anastetic_01;
                movement->m_bKillTarget = true;
            }
        }
        m_StartTime = Glacier::g_pSysInterface->FrameTime;
        m_pOwner->ZHM3WeaponsControl::m_Flags.m_bFireLock = true;
        return true;
    }

    bool ZHitmanActionSyringe::Update()
    {
        const double duration = static_cast<double>(static_cast<uint32_t>(m_pAnimation->m_Frames - 1)) * 0.039999999;
        return (Glacier::g_pSysInterface->FrameTime.secs - m_StartTime.secs) * 0.0009765625 / duration < 1.0
            && (m_iMode == 1 || m_iMode == 2 || Movement(m_pOwner)->IsActive());
    }
    void ZHitmanActionSyringe::Terminate()
    {
        m_pOwner->m_Actions.m_bInjecting = false;
        m_pOwner->m_Actions.m_fInjectingTime = 0.0f;
        m_pOwner->m_pCurrentVictim = nullptr;
        if (m_iMode == 1 || m_iMode == 2)
        {
            m_pOwner->OnFirstPersonModeForceThirdPersonModeLeave();
            m_pOwner->EnableControls();
        }
        else
            m_pOwner->m_bDisableMovement = false;
        m_pOwner->ZHM3WeaponsControl::m_Flags.m_bFireLock = false;
        if (!m_iMode || m_iMode == 2) m_pOwner->m_ttLastAttackTime = Glacier::g_pSysInterface->FrameTime;
    }
    bool ZHitmanActionSyringe::CallBack()
    {
        auto* level = Game()->m_LevelControl;
        const auto type = static_cast<ZHM3ItemTemplateWeapon*>(m_pWeapon->GetWeaponTemplate())->GetHM3ItemType();
        if (m_iMode == 2)
        {
            ZASSERT(type == EHM3ItemType::eHM3CC_Syringe_Poison_01);
            if (level) level->OnHitmanUseSyringe(type);
            ZHM3Damage damage{};
            damage.HitInfo.pColi = &damage.m_Coli;
            damage.HitInfo.rWeaponOwner = m_pOwner->GetRef();
            damage.m_Coli.m_bBothSides = false;
            damage.m_eDamageType = STRANGULATE;
            damage.m_fBaseDamage = 1.0f;
            m_pOwner->SendCommand(m_pActor, Message("MSG_DAMAGE"), &damage);
            m_pActor->m_pLastDamageFromWeapon = m_pWeapon;
            m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2350), nullptr, nullptr);
            if (level)
            {
                ++ZHM3LevelControl::m_stats.m_lCloseCombatKills;
                level->IncCleanKills(m_pActor->GetRef());
                level->WeaponUsed(m_pWeapon->GetWeaponTemplate()->GetRef(), m_pActor->GetRef());
                ++ZHM3LevelControl::m_stats.m_lFriskFailed;
            }
        }
        else if (m_iMode == 1)
        {
            if (m_pItem->GetItemOwner() == m_pOwner)
            {
                m_pItem->BaseGeom()->SetControl(0, 278528);
                m_pItem->SetItemOwner(0, nullptr, true, true);
            }
            m_pItem->m_ItemProperties &= ~0xFu;
            if (type == EHM3ItemType::eHM3CC_Syringe_Anastetic_01) m_pItem->m_ItemProperties |= 2;
            else if (type == EHM3ItemType::eHM3CC_Syringe_Laxative_01) m_pItem->m_ItemProperties |= 4;
            else if (type == EHM3ItemType::eHM3CC_Syringe_Poison_01) m_pItem->m_ItemProperties |= 1;
            if (level)
            {
                level->OnHitmanUseSyringeOnItem(m_pItem);
                level->OnHitmanUseSyringe(type);
            }
        }
        return false;
    }
    void ZHitmanActionSyringe::AlignToItem(Glacier::ZVector3& itemPosition)
    {
        Glacier::ZVector3 hero(0.0f), delta, direction;
        m_pOwner->GetRootPoint(hero);
        itemPosition.y = hero.y;
        Glacier::vsub(delta, hero, itemPosition);
        direction = delta;
        direction.y = 0.0f;
        Glacier::vnorm(direction);
        Glacier::ZMat3x3 mat;
        Glacier::createmat(mat, direction, nullptr);
        Glacier::vscalar(direction, 40.0f);
        Glacier::vsub(delta, direction, delta);
        Glacier::vadd(hero, delta);
        m_pOwner->SetActiveAnimDestination(mat, hero, 20.0f);
    }
}
