#pragma once

#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementClimbWall : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        enum EClimbStatus : int32_t
        {
            eInactive = 0,
            eExitToRoof = 5,
            eUnmount = 6,
            eAttached = 9,
            eLean = 10,
            eFall = 11,
            eMountFromRoof = 12,
            eResumeFromRoof = 13,
        };
        enum EMovementStatus : int32_t
        {
            eNoMovement = 0,
            eUp = 1,
            eDown = 2,
            eLeft = 3,
            eLeftUp = 4,
            eLeftDown = 5,
            eRight = 6,
            eRightUp = 7,
            eRightDown = 8,
        };

        ZHM3MovementClimbWall(Glacier::ZPlayer* player, uint32_t type);
        ~ZHM3MovementClimbWall() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool TerminateControl(bool abort) override;
        bool WantControl(const float* mat, const float* pos, const float* speed) override;
        void GotControl() override;
        void RemoveControl() override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* speed, const float* wantedSpeed, int& mode) override;
        Glacier::Animation::Header* GetCurrentUBAnim(uint32_t* mode) override;
        void CalcNewSpeed(const float* mat, const float* speed, float* wantedSpeed, float* turnSpeed) override;

        // PC primary slot 41; slot 38 remains the inherited horizontal phase calculation.
        virtual float UpdateClimbAnimPrc(Glacier::Animation::Header* header, const float* movement,
            const float* mat, const float* pos, const float* newMat, const float* newPos, bool wrap);

        void AttachToWall(ZHM3HitmanMovementGuide* guide, bool calculateDestination);
        bool CanMountFromRoof(const ZHM3HitmanMovementGuide& guide) const;
        void CalculateRoofMountDestination();
        void CalculateMountDestination();
        bool CanExitToRoof() const;
        bool HasFallDistance() const;
        void CorrectRoofLanding(const float* mat, const float* pos,
            float* newMat, float* newPos, float* newSpeed);
        void MoveAttached(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed);
        void MoveLeanFall(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed);
        void MoveExitToRoof(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed);
        static void SwitchGuide(ZHM3HitmanMovementGuide* guide, float* mat, float* pos,
            const float* sourceMat, const float* sourcePos);
        bool CheckMovementStart(const float* speed);
        void AttachHugWallFromBelow(ZHM3HitmanMovementGuide* guide);

        STATIC_CLASS_VAR(ZHM3MovementClimbWall, Glacier::RTP::ZPropertyInfo, Info);

        Glacier::ZVector3 m_vGuidePosition;                  // 0x4E8
        EClimbStatus m_eClimbStatus;                         // 0x4F4
        Glacier::ZMat3x3 m_mDestination;                     // 0x4F8
        Glacier::ZVector3 m_vDestination;                    // 0x51C
        EMovementStatus m_eMovementStatus;                   // 0x528
        Glacier::ZAnimVariationDefs m_FenceUp;               // 0x52C
        Glacier::ZAnimVariationDefs m_FenceDown;             // 0x54C
        Glacier::ZAnimVariationDefs m_FenceLeft;             // 0x56C
        Glacier::ZAnimVariationDefs m_FenceLeftDown;         // 0x58C
        Glacier::ZAnimVariationDefs m_FenceLeftUp;           // 0x5AC
        Glacier::ZAnimVariationDefs m_FenceRight;            // 0x5CC
        Glacier::ZAnimVariationDefs m_FenceRightDown;        // 0x5EC
        Glacier::ZAnimVariationDefs m_FenceRightUp;          // 0x60C
        Glacier::ZAnimVariationDefs m_Mount;                 // 0x62C
        Glacier::ZAnimVariationDefs m_UBMount;               // 0x64C
        Glacier::ZAnimVariationDefs m_Unmount;               // 0x66C
        Glacier::ZAnimVariationDefs m_LedgeUp;               // 0x68C
        Glacier::ZAnimVariationDefs m_FenceLean;             // 0x6AC
        Glacier::ZAnimVariationDefs m_FenceToFall;           // 0x6CC
        Glacier::ZAnimVariationDefs m_RoofToFence;           // 0x6EC
        Glacier::Animation::Header* m_pUBFenceUp;            // 0x70C
        Glacier::Animation::Header* m_pUBFenceDown;          // 0x710
        Glacier::Animation::Header* m_pUBFenceLeft;          // 0x714
        Glacier::Animation::Header* m_pUBFenceLeftUp;        // 0x718
        Glacier::Animation::Header* m_pUBFenceLeftDown;      // 0x71C
        Glacier::Animation::Header* m_pUBFenceRight;         // 0x720
        Glacier::Animation::Header* m_pUBFenceRightUp;       // 0x724
        Glacier::Animation::Header* m_pUBFenceRightDown;     // 0x728
        Glacier::Animation::Header* m_pFenceToRoof;          // 0x72C
    };
    RE_VERIFY_SIZE(ZHM3MovementClimbWall, 0x730);
        RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pHitman, 0x4D8);
        RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_vHitmanLastSpeed, 0x4DC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_vGuidePosition, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_eClimbStatus, 0x4F4);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_mDestination, 0x4F8);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_vDestination, 0x51C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_eMovementStatus, 0x528);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceUp, 0x52C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceDown, 0x54C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceLeft, 0x56C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceLeftDown, 0x58C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceLeftUp, 0x5AC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceRight, 0x5CC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceRightDown, 0x5EC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceRightUp, 0x60C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_Mount, 0x62C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_UBMount, 0x64C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_Unmount, 0x66C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_LedgeUp, 0x68C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceLean, 0x6AC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_FenceToFall, 0x6CC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_RoofToFence, 0x6EC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceUp, 0x70C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceDown, 0x710);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceLeft, 0x714);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceLeftUp, 0x718);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceLeftDown, 0x71C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceRight, 0x720);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceRightUp, 0x724);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pUBFenceRightDown, 0x728);
    RE_VERIFY_OFFSET(ZHM3MovementClimbWall, m_pFenceToRoof, 0x72C);
}
