#pragma once
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3AnimationSoundEventTrigger.h>

namespace Hitman
{
    struct ZHM3MovementKillTargetAnimLineup : ZHM3MovementBaseMove
    {
        enum EKillType : int32_t { eNormal, eQuick, eQuickHigh, eQuickRagdoll, eChair };
        ZHM3MovementKillTargetAnimLineup(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        bool PostProcess(uint32_t filter, uint32_t pass) override;
        bool WantControl(const float*, const float*, const float*) override;
        void GotControl() override;
        bool TerminateControl(bool) override;
        void RemoveControl() override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        bool ActivateMovement(Glacier::Animation::Header* animation, ZHM3Actor* target, uint32_t weaponTemplate,
            Glacier::Animation::Header* targetAnimation, EKillType type);
        bool ActivateMovement(Glacier::Animation::Header* animation, ZHM3Actor* target, uint32_t weaponTemplate,
            const char* targetAnimationName, EKillType type);
        void AlignTargetToHitmanOrientation(const float* mat);
        void MoveAlignTargetToHitman(const float* mat, const float* pos);
        bool CheckVictimColi(bool previousPosition);
        void ActivateQuickKill();
        void QuickKillPositionRagdoll();
        void ReleaseRagdoll();
        void ForceTargetRagdoll();
        void SendDamageCommand();
        void PlayTargetKillSound();
        void NailDownVictim();
        void ReleaseNailedVictim();
        void SetupBloodSpurt(int bone, int type, const float* direction);
        ZHM3AnimationSoundEventTrigger* GetAnimationSoundEvents() { return &m_AnimationSoundEvents; }
        bool IsActive() const { return m_bActive; }
        float GetAnimPrc() const { return m_fAnimPrc; }
        STATIC_CLASS_VAR(ZHM3MovementKillTargetAnimLineup, Glacier::RTP::ZPropertyInfo, Info);
        bool m_bActive;
        bool m_bRagdollReleased;
        bool m_bForceTargetRagdoll;
        RE_ADD_PADDING(1);
        EKillType m_eKillType;
        ZHitman3* m_pHitman;
        ZHM3Actor* m_pTarget;
        Glacier::Animation::Header* m_pAnim;
        Glacier::Animation::Header* m_pAnimTarget;
        Glacier::TIMETYPE m_ttSafeStrangleStartTime;
        Glacier::TIMETYPE m_ttSafeStrangleEndTime;
        Glacier::TIMETYPE m_ttTargetRagdollTime;
        Glacier::Animation::ActiveAnimation* m_pBoneAnim;
        int32_t m_iActiveAnimSequenceId;
        bool m_bUseHitmanTargetAlign;
        bool m_bAlignTargetToHitman;
        bool m_bMoveAlignTargetToHitman;
        bool m_bKillTarget;
        bool m_bUnconsciousInsteadOfKill;
        bool m_bCheckForDistToAlignPos;
        bool m_bForce3rdPersonOnEnter;
        RE_ADD_PADDING(1);
        float m_fHitmanAlignPrc;
        float m_fTargetAlignPrc;
        float m_fAlignEndKey;
        float m_fDistToAlignPos;
        bool m_bNailVictimAss;
        RE_ADD_PADDING(3);
        float m_fNailingTime;
        bool m_bCalc;
        RE_ADD_PADDING(3);
        float mp0[3];
        float mp1[3];
        float mp2[3];
        float mp3[3];
        float m_mAlign[9];
        float m_vAlign[3];
        float m_vOldPelvisPos[3];
        ZHM3AnimationSoundEventTrigger m_AnimationSoundEvents;
        bool m_bKillSoundPlayed;
        RE_ADD_PADDING(3);
        float m_fSoundStartFrame;
        uint32_t m_rWeaponTemplate;
        int32_t m_eBloodSpurtBone;
        int32_t m_eBloodSpurtType;
        float m_fBloodStartFrame;
        float m_vBloodSpurtDir[3];
    };
    RE_VERIFY_SIZE(ZHM3MovementKillTargetAnimLineup, 0x608);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_bActive, 0x4D4);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_eKillType, 0x4D8);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_pHitman, 0x4DC);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_pTarget, 0x4E0);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_pAnim, 0x4E4);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_ttSafeStrangleStartTime, 0x4EC);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_pBoneAnim, 0x4F8);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_iActiveAnimSequenceId, 0x4FC);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_fHitmanAlignPrc, 0x508);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, mp0, 0x524);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_mAlign, 0x554);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_vAlign, 0x578);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_vOldPelvisPos, 0x584);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_AnimationSoundEvents, 0x590);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_bKillSoundPlayed, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_rWeaponTemplate, 0x5EC);
    RE_VERIFY_OFFSET(ZHM3MovementKillTargetAnimLineup, m_vBloodSpurtDir, 0x5FC);
}
