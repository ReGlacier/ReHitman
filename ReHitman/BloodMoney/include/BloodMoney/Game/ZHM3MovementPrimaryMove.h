#pragma once

#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementPrimaryMove : ZHM3MovementBaseMove
    {
        enum EPosture { eStanding = 0, eCrouching = 1, eSneaking = 2 };
        enum EMovementMode
        {
            eNormal = 0,
            eStandToCrouchTransition = 1,
            eCrouchToStandTransition = 2,
            eRunStopForward = 3,
            eRunStartForward = 4,
            eRunStartBackward = 5,
            eRunStartLeft = 6,
            eRunStartRight = 7,
            eSneakStartForward = 8,
            eSneakStartBackward = 9,
            eAlignForward = 10,
            eAlignLeft = 11,
            eAlignRight = 12,
            eAlignBack = 13,
            eDragStartForward = 14
        };

        struct SAnimPair { Glacier::ZAnimVariationDefs* m_Anims[2]; };
        struct SPostureAnims { SAnimPair* m_Anims[3]; };

        ZHM3MovementPrimaryMove(Glacier::ZPlayer* player, uint32_t type);
        ~ZHM3MovementPrimaryMove() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool TerminateControl(bool abort) override;
        void GotControl() override;
        bool WantControl(const float* mat, const float* pos, const float* speed) override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        void CalcNewSpeed(const float* mat, const float* pos, float* speed, float* turn) override;
        bool ChangeDimensions(float* position, float* size, const float* oldPosition, const float* oldSize) const override;
        SDirectionalAnims* SelectDirectionalAnims() override;
        // PC slots 40..44; slot 40 reuses the inherited HM3 ground-motion slot.
        void GetAnimGroundMovementAtPrc(Glacier::Animation::Header* header, const float* mat, const float* pos,
            float* newMat, float* newPos, float* movement, bool forward) override;
        virtual void ApplyTransitionTurn(const float* mat, const float* pos, float* newMat, float* newPos, float* speed);
        virtual void MoveTransition(const float* mat, const float* pos, float* newMat, float* newPos, float* speed, bool mirrored);
        virtual Glacier::Animation::Header* GetBlockedAnim(float* phase);
        virtual Glacier::Animation::Header* GetTransitionAnim();

        void Initialize();
        void InitAnimTables();
        SAnimPair* SelectPostureAnims(const SPostureAnims& anims) const;
        float GetIdleAnim(Glacier::Animation::Header** header, int& mode);
        bool CanUseShootPose();
        void AlignTransitionToMovement(float* matrix, const float* oldPos, const float* newPos);
        bool IsMovementBlocked(const float* wantedPos, const float* actualPos, const float* oldPos) const;
        void AvoidActors(const float* oldPos, float* newPos);
        void UpdateBanking(const float* pos, const float* speed, const float* turn);

        STATIC_CLASS_VAR(ZHM3MovementPrimaryMove, Glacier::RTP::ZPropertyInfo, Info);
        STATIC_CLASS_VAR(ZHM3MovementPrimaryMove, bool, m_bDisableStartTransitions);
        STATIC_CLASS_VAR(ZHM3MovementPrimaryMove, float, m_fBankingMultiplier);
        STATIC_CLASS_VAR(ZHM3MovementPrimaryMove, float, m_fBankingBlendSpeed);

        mutable EPosture m_ePosture;                         // 0x4D4
        mutable bool m_bPostureBlocked;             // 0x4D8
        RE_ADD_PADDING(3);
        Glacier::ZAnimVariationDefs m_SneakTurnLeft;
        Glacier::ZAnimVariationDefs m_SneakTurnRight;
        Glacier::ZAnimVariationDefs m_SneakForwardLeft;
        Glacier::ZAnimVariationDefs m_SneakForwardRight;
        Glacier::ZAnimVariationDefs m_SneakBackwardRight;
        Glacier::ZAnimVariationDefs m_SneakBackwardLeft;
        SDirectionalAnims m_CrouchDirectionalAnims; // 0x59C
        Glacier::ZAnimVariationDefs m_CrouchForward;
        Glacier::ZAnimVariationDefs m_CrouchTurnLeft;
        Glacier::ZAnimVariationDefs m_CrouchTurnRight;
        Glacier::ZAnimVariationDefs m_CrouchLeft;
        Glacier::ZAnimVariationDefs m_CrouchRight;
        Glacier::ZAnimVariationDefs m_CrouchBackward;
        Glacier::ZAnimVariationDefs m_CrouchForwardLeft;
        Glacier::ZAnimVariationDefs m_CrouchForwardRight;
        Glacier::ZAnimVariationDefs m_CrouchBackwardRight;
        Glacier::ZAnimVariationDefs m_CrouchBackwardLeft;
        Glacier::ZAnimVariationDefs m_RunLeft;
        Glacier::ZAnimVariationDefs m_RunRight;
        Glacier::ZAnimVariationDefs m_RunStop;
        Glacier::ZAnimVariationDefs m_RunBackwardLeft;
        Glacier::ZAnimVariationDefs m_RunBackwardRight;
        Glacier::ZAnimVariationDefs m_RunTurnLeft;
        Glacier::ZAnimVariationDefs m_RunTurnRight;
        Glacier::ZAnimVariationDefs m_RunStairsUp;
        Glacier::ZAnimVariationDefs m_RunStairsDown;
        Glacier::ZAnimVariationDefs m_WalkForwardLeft;
        Glacier::ZAnimVariationDefs m_WalkForwardRight;
        Glacier::ZAnimVariationDefs m_WalkBackwardRight;
        Glacier::ZAnimVariationDefs m_WalkBackwardLeft;
        Glacier::ZAnimVariationDefs m_WalkTurnLeft;
        Glacier::ZAnimVariationDefs m_WalkTurnRight;
        Glacier::ZAnimVariationDefs m_WalkStairsUp;
        Glacier::ZAnimVariationDefs m_WalkStairsDown;
        Glacier::ZAnimVariationDefs m_DragForwardLeft;
        Glacier::ZAnimVariationDefs m_DragForwardRight;
        Glacier::ZAnimVariationDefs m_DragBackwardRight;
        Glacier::ZAnimVariationDefs m_DragBackwardLeft;
        Glacier::ZAnimVariationDefs m_DragTurnLeft;
        Glacier::ZAnimVariationDefs m_DragTurnRight;
        Glacier::ZAnimVariationDefs m_DragStartForward;
        Glacier::ZAnimVariationDefs m_StandardPose;
        Glacier::ZAnimVariationDefs m_StandAmbient;
        Glacier::ZAnimVariationDefs m_DragAmbient;
        Glacier::ZAnimVariationDefs m_CrouchAmbient;
        Glacier::ZAnimVariationDefs m_SneakAmbient;
        Glacier::ZAnimVariationDefs m_StandToCrouch;
        Glacier::ZAnimVariationDefs m_CrouchToStand;
        Glacier::ZAnimVariationDefs m_RunStopForward;
        Glacier::ZAnimVariationDefs m_RunStartForward;
        Glacier::ZAnimVariationDefs m_RunStartBackward;
        Glacier::ZAnimVariationDefs m_RunStartLeft;
        Glacier::ZAnimVariationDefs m_RunStartRight;
        Glacier::ZAnimVariationDefs m_SneakStartForward;
        Glacier::ZAnimVariationDefs m_SneakStartBackward;
        Glacier::ZAnimVariationDefs m_AlignForward;
        Glacier::ZAnimVariationDefs m_AlignLeft;
        Glacier::ZAnimVariationDefs m_AlignRight;
        Glacier::ZAnimVariationDefs m_AlignBack;
        Glacier::ZAnimVariationDefs m_ShootPose;      // 0xC44
        uint32_t m_lStateC64;                       // 0xC64, native serialized UInt32
        SPostureAnims m_PostureAnims[13];           // 0xC68
        SAnimPair m_StandingAnims[13];              // 0xD04
        SAnimPair m_CrouchingAnims[11];             // 0xD6C
        SAnimPair m_DraggingAnims[11];               // 0xDC4
        SAnimPair* m_pActiveAnims;                  // 0xE1C
        int32_t m_lActiveAnim;                     // 0xE20
        float m_fStateE24;                          // 0xE24, native serialized Float32
        float m_fTurnFrames;                       // 0xE28
        float m_fBanking;                          // 0xE2C
        EMovementMode m_eMode;                     // 0xE30
        uint32_t m_lMovementStatus;                // 0xE34
        uint32_t m_lMovementStatusExtended;        // 0xE38
        Glacier::ZVector3 m_vMovement;             // 0xE3C
        float m_fMovementSpeedPrc;                 // 0xE48
        Glacier::ZVector3 m_vTransitionTurn;       // 0xE4C
        bool m_bShootPose;                         // 0xE58
        bool m_bMovementBlocked;                   // 0xE59
        bool m_bTransitionMirrored;                // 0xE5A
        bool m_bResetAnimPrc;                      // 0xE5B
        Glacier::TIMETYPE m_ttLastStanding;        // 0xE5C
        Glacier::TIMETYPE m_ttStateE60;            // 0xE60
        Glacier::TIMETYPE m_ttLastStationary;      // 0xE64
        Glacier::TIMETYPE m_ttShootPoseEnd;        // 0xE68
        Glacier::TIMETYPE m_ttStateE6C;            // 0xE6C
        Glacier::TIMETYPE m_ttLastMovementStart;   // 0xE70
    };
    RE_VERIFY_SIZE(ZHM3MovementPrimaryMove::SAnimPair, 0x8);
    RE_VERIFY_SIZE(ZHM3MovementPrimaryMove::SPostureAnims, 0xC);
    RE_VERIFY_SIZE(ZHM3MovementPrimaryMove, 0xE74);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ePosture, 0x4D4);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_bPostureBlocked, 0x4D8);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_CrouchDirectionalAnims, 0x59C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_CrouchForward, 0x5C4);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_RunLeft, 0x704);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_WalkForwardLeft, 0x824);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_DragForwardLeft, 0x924);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_StandardPose, 0xA04);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_StandToCrouch, 0xAA4);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ShootPose, 0xC44);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_lStateC64, 0xC64);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_PostureAnims, 0xC68);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_StandingAnims, 0xD04);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_CrouchingAnims, 0xD6C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_DraggingAnims, 0xDC4);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_pActiveAnims, 0xE1C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_lActiveAnim, 0xE20);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_fStateE24, 0xE24);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_fTurnFrames, 0xE28);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_fBanking, 0xE2C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_eMode, 0xE30);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_lMovementStatus, 0xE34);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_lMovementStatusExtended, 0xE38);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_vMovement, 0xE3C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_fMovementSpeedPrc, 0xE48);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_vTransitionTurn, 0xE4C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_bShootPose, 0xE58);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_bMovementBlocked, 0xE59);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_bTransitionMirrored, 0xE5A);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_bResetAnimPrc, 0xE5B);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ttLastStanding, 0xE5C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ttStateE60, 0xE60);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ttLastStationary, 0xE64);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ttShootPoseEnd, 0xE68);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ttStateE6C, 0xE6C);
    RE_VERIFY_OFFSET(ZHM3MovementPrimaryMove, m_ttLastMovementStart, 0xE70);
}
