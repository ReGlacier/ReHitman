#include <BloodMoney/Game/ZHM3MovementKillTargetAnimLineup.h>
#include <BloodMoney/Game/ZHM3MovementMath.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZVector3 BonePosition(Glacier::ZIKLNKOBJ* actor, int bone)
        { Glacier::ZVector3 position; actor->GetIKBonePos(bone, position); return position; }
        void StopScriptUpperBody(ZHM3Actor* actor)
        {
            // PC 0x5027E0.
            if (!actor->m_nCurrentScriptUBAnimID) return;
            const int id = actor->m_nCurrentScriptUBAnimID;
            actor->m_fScriptUBAnimToPlayPrct = 0.0f;
            actor->StopAnimSound(((~(actor->m_pScriptUBAnimToPlay->m_Mask >> 3)) & 1) != 0, 0, false);
            int messageId = id;
            actor->SendCommand(2117, &messageId, nullptr);
            actor->m_bScriptUBAnimLoop = false;
            actor->m_bScriptUBAnimMirrored = false;
            actor->m_pScriptUBAnimToPlay = nullptr;
            actor->m_nCurrentScriptUBAnimID = 0;
            actor->m_fScriptUBAnimPitch = 1.0f;
        }
        void CopyTransform(const float* mat, const float* pos, float* newMat, float* newPos)
        { std::memcpy(newMat, mat, sizeof(float) * 9); std::memcpy(newPos, pos, sizeof(float) * 3); }
    }
    void ZHM3MovementKillTargetAnimLineup::GotControl()
    {
        m_pHitman->SetMovePoolWeight(0.0f);
        m_fAnimPrc = 0.0f;
        m_fDistToAlignPos = 1.0e38f;
        InitAnimGroundMovement(nullptr, 0.0f);
        m_pHitman->m_CurrentStatus |= 0x20000u;
        m_pTarget->StopAllAnims(false);
        if (m_bKillTarget || m_bUnconsciousInsteadOfKill) m_pTarget->SendCommand(2346, nullptr, nullptr);
        m_pTarget->SendCommand(2344, nullptr, nullptr);
        m_ttTargetRagdollTime.secs = 0;
        bool fullChairAnimation = true;
        bool targetTiming = false;
        if (m_eKillType == eQuick) { m_bAlignTargetToHitman = true; m_fTargetAlignPrc = 0.5f; }
        if (m_eKillType == eNormal || m_eKillType == eQuick)
        {
            if (m_pAnimTarget)
            {
                m_ttTargetRagdollTime.secs = Glacier::g_pSysInterface->FrameTime.secs
                    + static_cast<int32_t>(static_cast<float>(m_pAnimTarget->m_Frames - 1) * 40.959999f);
                auto pelvis = BonePosition(m_pTarget, m_pTarget->PelvisBoneIndex());
                m_pTarget->GetRootPoint(pelvis);
                std::memcpy(m_vOldPelvisPos, pelvis.Get(), sizeof(m_vOldPelvisPos));
                targetTiming = true;
            }
        }
        else if (m_eKillType == eChair)
        {
            Glacier::ZVector3 size;
            if (m_pTarget->m_pChair && (m_pTarget->m_pChair->GetSize(size), size.y >= 30.0f))
                m_pTarget->m_ExtraFlags.m_bDieWithoutRagdollOneshot = true;
            else fullChairAnimation = false;
            StopScriptUpperBody(m_pTarget);
        }
        if (!targetTiming)
        {
            m_ttSafeStrangleStartTime.secs = Glacier::g_pSysInterface->FrameTime.secs + 204;
            m_ttSafeStrangleEndTime.secs = Glacier::g_pSysInterface->FrameTime.secs + 409;
        }
        if (m_pAnimTarget)
        {
            if (m_eKillType == eChair && !fullChairAnimation)
                m_pBoneAnim = m_pTarget->ActivateAnimSegment(m_pAnimTarget, 1, 0.0f,
                    static_cast<float>(m_pAnimTarget->m_Frames - 20), 1.0f);
            else m_pBoneAnim = m_pTarget->ActivateAnim(m_pAnimTarget, 1);
            m_iActiveAnimSequenceId = m_pBoneAnim->sequenceId;
        }
        else { m_pBoneAnim = nullptr; m_iActiveAnimSequenceId = -1; }
        m_bRagdollReleased = false;
        m_bForceTargetRagdoll = false;
        m_bMoveAlignTargetToHitman = m_eKillType == eQuick;
        if (m_bForce3rdPersonOnEnter) Hitman()->OnFirstPersonModeForceThirdPersonModeEnter();
        m_bNailVictimAss = false;
        m_fNailingTime = -1.0f;
        m_bCalc = false;
    }
    void ZHM3MovementKillTargetAnimLineup::RemoveControl()
    {
        if (m_bKillTarget) SendDamageCommand();
        if ((m_eKillType != eChair || !m_pTarget->m_ExtraFlags.m_bDieWithoutRagdollOneshot)
            && static_cast<int>(m_pTarget->GetActorState()) != 0 && static_cast<int>(m_pTarget->GetActorState()) != 2)
            m_pTarget->StopAllAnims(false);
        m_pHitman->m_CurrentStatus &= ~0x20000u;
        m_pHitman->StopAllAnims(false);
        m_pHitman->SetMovePoolWeight(1.0f);
        if (m_eKillType != eNormal && m_eKillType != eChair) ReleaseRagdoll();
        if (m_eKillType == eChair) m_pTarget->m_eBodyPosition = static_cast<EActorBodyPosition>(1);
        auto* item = Hitman()->GetRHandItem();
        if (Hitman()->GetItemType(item) == EHM3ItemType::eHM3CC_FiberWire_01)
        {
            const auto message = Glacier::g_pEngineData->RegisterZMsg("MSG_DEACTIVATEPIANOWIRE", 0, __FILE__, __LINE__);
            Hitman()->SendCommand(item->GetRef(), message, nullptr);
        }
        auto* hitman = Hitman();
        hitman->m_bCameraToggleAllowed = true;
        hitman->m_Actions.m_bStrangulating = false;
        hitman->m_Actions.m_bInjecting = false;
        hitman->m_Actions.m_bPunching = false;
        hitman->m_Actions.m_bPushing = false;
        hitman->m_pCurrentVictim = nullptr;
        m_bKillTarget = true;
        m_bActive = false;
        m_bUseHitmanTargetAlign = false;
        m_bAlignTargetToHitman = false;
        m_fAnimPrc = 0.0f;
        if (m_bForce3rdPersonOnEnter)
        { hitman->OnFirstPersonModeForceThirdPersonModeLeave(); m_bForce3rdPersonOnEnter = false; }
        m_bNailVictimAss = false;
        m_fNailingTime = -1.0f;
        m_bCalc = false;
    }
    void ZHM3MovementKillTargetAnimLineup::ReleaseRagdoll()
    {
        if (m_bRagdollReleased || !m_bKillTarget) return;
        auto* modifier = m_pTarget->GetBoneModifier();
        modifier->UnfixParticle(1); modifier->UnfixParticle(2); modifier->UnfixParticle(3);
        m_pTarget->ActivateRagdoll(true, true, true);
        m_bRagdollReleased = true;
    }
    void ZHM3MovementKillTargetAnimLineup::ForceTargetRagdoll()
    {
        if (m_bRagdollReleased || !m_bKillTarget) return;
        m_bRagdollReleased = true;
        m_pTarget->StopAllAnims(false);
        if (m_pTarget->IsDerivedFrom<ZHM3Actor>())
            m_pTarget->SendCommand(m_bUnconsciousInsteadOfKill ? 2349 : 2350, nullptr, nullptr);
    }
    void ZHM3MovementKillTargetAnimLineup::ActivateQuickKill()
    {
        if (!m_bKillTarget) return;
        m_bForceTargetRagdoll = true;
        m_eKillType = eQuick;
        m_pHitman->ActivateAnim(m_pAnim, 4129);
        m_bActive = true;
        m_ttSafeStrangleStartTime.secs = 0;
    }
    bool ZHM3MovementKillTargetAnimLineup::CheckVictimColi(bool previousPosition)
    {
        Glacier::COLI collision;
        collision.lp = BonePosition(m_pTarget, m_pTarget->HeadBoneIndex());
        m_pTarget->GetRootPoint(collision.lp);
        auto pelvis = BonePosition(m_pTarget, m_pTarget->PelvisBoneIndex());
        pelvis.z += 45.0f;
        m_pTarget->GetRootPoint(pelvis);
        collision.ln = pelvis - collision.lp;
        collision.t = 1.0f;
        if (Glacier::ZROOT->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, 0x200002, true, false)) return true;
        collision.lp = BonePosition(m_pTarget, m_pTarget->PelvisBoneIndex());
        m_pTarget->GetRootPoint(collision.lp);
        if (previousPosition)
        {
            collision.ln = Glacier::ZVector3(m_vOldPelvisPos) - collision.lp;
            if (Glacier::ZROOT->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, 0x200002, true, false)) return true;
        }
        std::memcpy(m_vOldPelvisPos, collision.lp.Get(), sizeof(m_vOldPelvisPos));
        Glacier::ZMat3x3 matrix;
        m_pTarget->GetIKBoneMatPos(m_pTarget->PelvisBoneIndex(), matrix, collision.lp);
        auto direction = matrix.Row(2);
        Glacier::vsetlen(direction, 50.0f);
        auto end = collision.lp + direction;
        m_pTarget->GetRootPoint(collision.lp);
        m_pTarget->GetRootPoint(end);
        collision.ln = end - collision.lp;
        collision.t = 1.0f;
        return Glacier::ZROOT->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, 0x200002, true, false);
    }
    void ZHM3MovementKillTargetAnimLineup::QuickKillPositionRagdoll()
    {
        if (!m_bKillTarget) return;
        const Glacier::ZVector3 offset(0.0f, m_eKillType == eQuickHigh ? 20.0f : 0.0f, 0.0f);
        auto head = BonePosition(m_pHitman, m_pHitman->HeadBoneIndex());
        head.z -= 20.0f;
        auto left = BonePosition(m_pHitman, m_pHitman->GetBoneNrFromId(23));
        left.z -= 20.0f;
        auto right = BonePosition(m_pHitman, m_pHitman->GetBoneNrFromId(18));
        right.z -= 20.0f;
        head += offset; left += offset; right += offset;
        m_pHitman->GetRootPoint(head); m_pHitman->GetRootPoint(left); m_pHitman->GetRootPoint(right);
        auto* modifier = m_pTarget->GetBoneModifier();
        if (m_pTarget->ActivateRagdoll(true, true, false)
            && modifier->FixParticle(1, head) && modifier->FixParticle(2, left)) modifier->FixParticle(3, right);
    }
    void ZHM3MovementKillTargetAnimLineup::NailDownVictim()
    {
        if (!m_bKillTarget || !m_bNailVictimAss || !m_pTarget->ActivateRagdoll(true, true, false)) return;
        auto* modifier = m_pTarget->GetBoneModifier();
        if (!m_bCalc)
        {
            float* points[]{mp0, mp1, mp2, mp3};
            const int particles[]{5, 6, 8, 8}; // PC deliberately captures particle 8 twice.
            for (int i = 0; i < 4; ++i)
            {
                Glacier::ZVector3 position;
                modifier->GetParticlePos(position, particles[i]);
                std::memcpy(points[i], position.Get(), sizeof(float) * 3);
            }
            m_bCalc = true;
        }
        if (modifier->FixParticle(5, Glacier::ZVector3(mp0))
            && modifier->FixParticle(6, Glacier::ZVector3(mp1))
            && modifier->FixParticle(8, Glacier::ZVector3(mp2))) modifier->FixParticle(8, Glacier::ZVector3(mp3));
    }
    void ZHM3MovementKillTargetAnimLineup::ReleaseNailedVictim()
    {
        if (!m_bKillTarget || !m_bNailVictimAss || m_bRagdollReleased) return;
        auto* modifier = m_pTarget->GetBoneModifier();
        modifier->UnfixParticle(5); modifier->UnfixParticle(6); modifier->UnfixParticle(8); modifier->UnfixParticle(9);
        m_pTarget->ActivateRagdoll(true, true, true);
        m_bRagdollReleased = true;
    }
    void ZHM3MovementKillTargetAnimLineup::AlignTargetToHitmanOrientation(const float* mat)
    {
        Glacier::ZMat3x3 from, to, result;
        Glacier::ZVector3 position;
        m_pTarget->GetRootTM(from, position);
        if (Glacier::vdot(from.Row(0), mat) <= 0.99984771f)
        {
            std::memcpy(to.data, mat, sizeof(to.data));
            const float factor = FrameDelta() * 6.2831855f >= 1.0f ? 1.0f : FrameDelta() * 6.2831855f;
            MovementMath::InterpolateMatrix(result, from, to, factor);
            m_pTarget->BaseGeom()->ParentGroup()->SetRootTM(result, position);
        }
    }
    void ZHM3MovementKillTargetAnimLineup::MoveAlignTargetToHitman(const float* mat, const float* pos)
    {
        Glacier::ZVector3 offset(m_vAlign), target, oldPosition, newPosition;
        AddCenterOffset(offset);
        Glacier::ZMat3x3 targetMatrix, oldMatrix, result;
        Glacier::mmmul(targetMatrix.data, m_mAlign, mat);
        Glacier::vmmul(target, offset, mat);
        target += Glacier::ZVector3(pos);
        m_pTarget->GetRootTM(oldMatrix, oldPosition);
        const float factor = 1.0f - (m_fAlignEndKey - static_cast<float>(m_pAnim->m_Frames - 1) * m_fAnimPrc) / m_fAlignEndKey;
        ZASSERT(factor >= 0.0f && factor <= 1.0f);
        MovementMath::InterpolateMatrix(result, oldMatrix, targetMatrix, factor);
        Glacier::vpul(newPosition, oldPosition, target, factor);
        m_pTarget->MoveToMatPos(result.data, newPosition.Get());
    }
    void ZHM3MovementKillTargetAnimLineup::PlayTargetKillSound()
    {
        if (!m_pTarget->IsDerivedFrom<Glacier::ZActor>()) return;
        m_pTarget->StopSpeech(false);
        if (m_pHitman->m_Actions.m_bInjecting || m_pHitman->m_Actions.m_fInjectingTime > 0.0f
            || m_pHitman->m_Actions.m_bStrangulating)
        {
            const auto ref = m_pTarget->PlaySpeech(2, 0, true);
            if (auto* sound = Glacier::g_pEngineData->SRefToPtr(ref)) sound->SetDelay(0.4f);
        }
        else m_pTarget->PlaySpeech(2, 6, true);
    }
    void ZHM3MovementKillTargetAnimLineup::SendDamageCommand()
    {
        auto* weaponTemplate = Glacier::ZGEOM::RefToPtr(m_rWeaponTemplate);
        ZASSERT(weaponTemplate->IsDerivedFrom<Glacier::ZItemTemplate>());
        const auto type = m_pHitman->GetItemType(weaponTemplate);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* level = game->m_LevelControl;
        const int itemType = static_cast<int>(type);
        const bool syringe = itemType == 51 || itemType == 52 || itemType == 53 || itemType == 54 || itemType == 199;
        if (level && syringe) level->OnHitmanUseSyringe(type);
        if (m_bUnconsciousInsteadOfKill)
        {
            const int character = static_cast<int>(m_pTarget->m_eCharacterType);
            if (character == 1 || character == 3 || character == 6) ++ZHM3LevelControl::m_stats.m_lEnemiesSedated;
            m_pTarget->SendCommand(2349, nullptr, nullptr);
            return;
        }
        ZHM3Damage damage{};
        damage.HitInfo.pColi = &damage.m_Coli;
        damage.HitInfo.rWeaponOwner = m_pHitman->GetRef();
        damage.m_Coli.t = 0.0f;
        damage.m_Coli.m_bBothSides = false;
        damage.m_eDamageType = STRANGULATE;
        damage.m_fBaseDamage = 1.0f;
        const auto message = Glacier::g_pEngineData->RegisterZMsg("MSG_DAMAGE", 0, __FILE__, __LINE__);
        m_pHitman->SendCommand(m_pTarget, message, &damage);
        m_pTarget->m_pLastDamageFromWeapon = static_cast<ZHM3ItemWeapon*>(m_pHitman->GetRHandItem());
        m_pTarget->SendCommand(2350, nullptr, nullptr);
        if (level)
        {
            ++ZHM3LevelControl::m_stats.m_lCloseCombatKills;
            level->IncCleanKills(m_pTarget->GetRef());
            level->WeaponUsed(m_rWeaponTemplate, m_pTarget->GetRef());
            if (type == EHM3ItemType::eHM3CC_FiberWire_01) ++ZHM3LevelControl::m_stats.m_lFiberwireKills;
            else if (type == EHM3ItemType::eHM3CC_Syringe_Poison_01)
                ++ZHM3LevelControl::m_stats.m_lFriskFailed; // Existing +0xC4 alias: PC 0x9B3BFC increments here.
        }
    }
    void ZHM3MovementKillTargetAnimLineup::Move(const float* mat, const float* pos,
        float* newMat, float* newPos, float* speed)
    {
        const float frame = static_cast<float>(m_pAnim->m_Frames - 1) * m_fAnimPrc;
        const float frameScale = FrameDelta() * 60.0f;
        if (!m_bKillSoundPlayed && frame >= m_fSoundStartFrame)
        {
            m_bKillSoundPlayed = true;
            if (m_bKillTarget || m_bUnconsciousInsteadOfKill) PlayTargetKillSound();
        }
        if (m_eBloodSpurtBone && frame >= m_fBloodStartFrame)
        {
            const bool edged = static_cast<int>(ZHM3ItemTool::GetItemCategory(
                ZHM3ItemTool::GetHM3Type(Hitman()->GetRHandItem()))) == 3;
            Glacier::ZVector3 direction(m_vBloodSpurtDir);
            if (edged)
            {
                Glacier::ZMat3x3 bone;
                Glacier::ZVector3 unused;
                m_pTarget->GetBoneMatPos(&bone, &unused, m_eBloodSpurtBone);
                Glacier::vmmul(direction, direction, bone);
                m_pTarget->GetRootVect(direction);
            }
            else static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->ChangeCurrentWeaponToBloody();
            m_pTarget->ActivateBloodSpurt(m_eBloodSpurtBone, direction, static_cast<EBloodSpurtType>(m_eBloodSpurtType));
            if (m_eBloodSpurtBone == 3 && edged && m_fBloodStartFrame < 50.0f) m_fBloodStartFrame = 50.0f;
            else if (m_eBloodSpurtBone != 3 && edged) m_fBloodStartFrame += 25.0f;
            else m_eBloodSpurtBone = 0;
        }
        if (m_pTarget->IsDead() || m_pTarget->IsUnconscious())
        { m_bActive = false; CopyTransform(mat, pos, newMat, newPos); return; }
        if (m_fNailingTime != -1.0f) { CopyTransform(mat, pos, newMat, newPos); return; }
        GetAnimGroundMovementAtPrc(m_pAnim, mat, pos, newMat, newPos, speed, true);
        Glacier::ZVector3 gravity{};
        AddGravityToSpeed(gravity.Get(), frameScale);
        Glacier::vadd(newPos, newPos, gravity);
        if (m_bUseHitmanTargetAlign && ((m_fAnimPrc > m_fTargetAlignPrc && m_eKillType == eNormal) || m_eKillType == eChair)
            && m_fAnimPrc <= m_fHitmanAlignPrc)
        {
            Glacier::ZMat3x3 targetMatrix, fromMatrix, blended;
            std::memcpy(targetMatrix.data, m_mAlign, sizeof(targetMatrix.data));
            auto target = Glacier::ZVector3(m_vAlign) * -1.0f;
            m_pTarget->GetRootMatPos(targetMatrix, target);
            AddCenterOffset(target);
            const float distance = Glacier::vdist(newPos, target);
            if (distance > 1.0f)
            {
                const float blend = FrameDelta() * 100.0f >= 1.0f ? 1.0f : FrameDelta() * 100.0f;
                Glacier::vpul(newPos, pos, target, blend);
                Glacier::vsub(speed, newPos, pos);
            }
            const float blend = 1.0f - (m_fAlignEndKey - frameScale) / m_fAlignEndKey;
            std::memcpy(fromMatrix.data, mat, sizeof(fromMatrix.data));
            MovementMath::InterpolateMatrix(blended, fromMatrix, targetMatrix, blend);
            std::memcpy(newMat, blended.data, sizeof(blended.data));
            if (m_bCheckForDistToAlignPos && distance > 30.0f && m_fDistToAlignPos <= distance)
            {
                m_bKillTarget = false;
                m_bActive = false;
                if (m_eKillType == eChair && m_pTarget->m_ExtraFlags.m_bDieWithoutRagdollOneshot)
                    m_pTarget->m_ExtraFlags.m_bDieWithoutRagdollOneshot = false;
                m_pTarget->SendCommand(2353, nullptr, nullptr);
            }
            if (m_fDistToAlignPos >= distance) m_fDistToAlignPos = distance;
        }
        if (m_bAlignTargetToHitman && m_bUseHitmanTargetAlign && m_eKillType != eChair && m_fAnimPrc <= m_fTargetAlignPrc)
            AlignTargetToHitmanOrientation(newMat);
        if (m_bMoveAlignTargetToHitman && m_fAnimPrc <= m_fHitmanAlignPrc) MoveAlignTargetToHitman(newMat, newPos);
        CheckCollision(mat, pos, newMat, newPos, speed);
        if (m_eKillType == eNormal && !m_bRagdollReleased && CheckVictimColi(true))
        {
            if (frame >= 0.1f) m_bNailVictimAss = true;
            else ActivateQuickKill();
        }
        else if (m_eKillType == eQuickHigh || m_eKillType == eQuickRagdoll)
        {
            const auto now = Glacier::g_pSysInterface->FrameTime.secs;
            if (now > m_ttSafeStrangleStartTime.secs && m_ttSafeStrangleEndTime.secs > now) QuickKillPositionRagdoll();
            else if (m_ttSafeStrangleEndTime.secs < now && !m_bRagdollReleased) ReleaseRagdoll();
        }
        else if (m_eKillType != eChair && !m_bRagdollReleased
            && m_ttTargetRagdollTime.secs < Glacier::g_pSysInterface->FrameTime.secs) m_bForceTargetRagdoll = true;
        if (m_pBoneAnim && !m_pTarget->IsAnimationRunning(m_pBoneAnim->sequenceId)) m_bForceTargetRagdoll = true;
    }
}
