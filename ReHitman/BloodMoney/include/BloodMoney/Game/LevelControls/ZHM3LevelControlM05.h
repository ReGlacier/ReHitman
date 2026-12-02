#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/Animation/ZRunMatPosAnim.h>
#include <Glacier/PF4/Fwd.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    enum eGarageState
    {
        eGClosed = 0,
        eGOpened = 1,
        eGOpening = 2,
        eGClosing = 3,
    };

    class ZHM3LevelControlM05 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM05);
        static const Glacier::RTP::ZPropertyInfo& Properties();
        ZHM3LevelControlM05();
        ~ZHM3LevelControlM05() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void MusicInit() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void HitmanDropDeadBody(Glacier::ZREF body, int reason) override;
        void HitmanPickupItem(Glacier::ZItem* item) override;
        void HitmanDied() override;
        void DisguiseUsed(Glacier::ZREF clothes) override;
        void CharacterKilled(Glacier::ZREF actor) override;
        bool CanHitmanOperateGenericAction(Glacier::ZAction* action, bool& handled) override;
        void OnHitmanBreakUtilBox(Glacier::ZGEOM* object) override;
        void OnUtilBoxRepaired(Glacier::ZGEOM* object) override;
        void OnHitmanReloadWeapon(Glacier::ZItem* item) override;

        float Animate(float time, Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);
        bool OpenGarage();
        bool CloseGarage();
        void GetMoreGuards();
        void BurnWife();
        static uint32_t GetWifeBurnBones(uint8_t index);
        void SetEmitterPosDir(Glacier::ZREF actor, Glacier::ZREF emitter, uint32_t bone);
        void ResetGasolineAndBurnEmitters();
        static int MusicLocation(ZMusicController* music, Glacier::ZREF location);
        static int MusicStopped(ZMusicController* music, int track);
        static int MusicIdle(ZMusicController* music);

        // PC instance data; no appended virtual slots.
        int32_t m_iTargetsToKill;

        Glacier::REFTAB m_lBurn;
        Glacier::REFTAB m_lBurnFireEmitters;
        Glacier::REFTAB m_lBurnSmokeEmitters;

        Glacier::ZREF m_rCameraGuard01;
        Glacier::ZREF m_rCameraGuard02;
        Glacier::ZREF m_rCaterer;
        Glacier::ZREF m_rWitness;
        Glacier::ZREF m_rWitnessWife;
        Glacier::ZREF m_rWifeBurnedModel;
        Glacier::ZREF m_rBBQ;
        Glacier::ZREF m_rGarageDoor;
        Glacier::ZREF m_rGarageDoorActionArea;
        Glacier::ZREF m_rExitBox;
        Glacier::ZREF m_rDonutCrate;
        Glacier::ZREF m_rDonutHack;
        Glacier::ZREF m_rAirgun;
        Glacier::ZREF m_rDarts;
        Glacier::ZREF m_rGarageDoorSound;
        Glacier::ZREF m_rGaragePathfinderExitBox;

        Glacier::ZItem* m_pDonutCrate;
        Glacier::ZItem* m_pDonutHack;
        Glacier::ZGEOM* m_pGarageGeom;
        Glacier::ZGEOM* m_pGarageDoorActionArea;

        Glacier::ZRunMatPosAnim m_GarageAnim;
        eGarageState m_eState;
        float m_fGarageAnimTime;
        Glacier::ZREF m_rGarageDoorAction;

        Glacier::ZVector3 m_vGaragePathfinderLinksBoxMin;
        Glacier::ZVector3 m_vGaragePathfinderLinksBoxMax;
        Glacier::ZVector3 m_vGarageDoorOffset;
        Glacier::ZMat3x3 m_mGarageDoorOffset;

        bool m_bBurnWife;
        RE_ADD_PADDING(3);
        float m_fTimeSmokeWife;
        float m_fTimeBurnWife;
        float m_fTimeEmitBurnWife;
        float m_fNewEmitTime;
        bool m_bNecklacePickedUp;
        bool m_bSwapWifeModel;
        bool m_bWifeBurned;
        bool m_bGetMoreGuards;

        Glacier::ZMSGID m_msgAddSuspiciousGuard;
        Glacier::ZMSGID m_msgSubSuspiciousGuard;
        Glacier::ZMSGID m_msgAddThreateningGuard;
        Glacier::ZMSGID m_msgSubThreateningGuard;
        Glacier::ZMSGID m_msgAddDeadBodyFound;
        Glacier::ZMSGID m_msgCallForBackup;
        Glacier::ZMSGID m_msgImmediateBackup;
        Glacier::ZMSGID m_LevelEnd;

        int32_t m_KilledFBIGuards;

        int32_t m_iSuspiciousGuards;
        int32_t m_iThreateningGuards;
        int32_t m_iBodiesFound;
        int32_t m_iAllowedSuspiciousGuards;
        int32_t m_iAllowedThreateningGuards;
        int32_t m_iAllowedBodiesFound;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM05, 0x734); // PC registrar 0x74AF20.
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_iTargetsToKill, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rCameraGuard02, 0x634);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rCaterer, 0x638);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rWitness, 0x63C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rWitnessWife, 0x640);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rWifeBurnedModel, 0x644);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rBBQ, 0x648);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rGarageDoor, 0x64C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rGarageDoorActionArea, 0x650);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rExitBox, 0x654);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rDonutCrate, 0x658);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rDonutHack, 0x65C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rAirgun, 0x660);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rDarts, 0x664);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rGarageDoorSound, 0x668);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rGaragePathfinderExitBox, 0x66C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_pDonutCrate, 0x670);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_pDonutHack, 0x674);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_pGarageGeom, 0x678);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_pGarageDoorActionArea, 0x67C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_eState, 0x69C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_fGarageAnimTime, 0x6A0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rGarageDoorAction, 0x6A4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_vGaragePathfinderLinksBoxMin, 0x6A8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_vGaragePathfinderLinksBoxMax, 0x6B4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_bBurnWife, 0x6F0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_fTimeSmokeWife, 0x6F4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_fTimeBurnWife, 0x6F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_fTimeEmitBurnWife, 0x6FC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_fNewEmitTime, 0x700);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_bNecklacePickedUp, 0x704);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_bSwapWifeModel, 0x705);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_bWifeBurned, 0x706);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_msgAddSuspiciousGuard, 0x708);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_msgSubSuspiciousGuard, 0x70A);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_msgAddThreateningGuard, 0x70C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_msgSubThreateningGuard, 0x70E);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_msgAddDeadBodyFound, 0x710);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_msgCallForBackup, 0x712);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_msgImmediateBackup, 0x714);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_LevelEnd, 0x716);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_iSuspiciousGuards, 0x71C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_iThreateningGuards, 0x720);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_iBodiesFound, 0x724);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_iAllowedSuspiciousGuards, 0x728);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_iAllowedThreateningGuards, 0x72C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_iAllowedBodiesFound, 0x730);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_rCameraGuard01, 0x630);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_GarageAnim, 0x680);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_lBurn, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_lBurnFireEmitters, 0x5F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_lBurnSmokeEmitters, 0x614);
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_vGarageDoorOffset, 0x6C0); // Verified by ZHM3LevelControlM05::Animate
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_mGarageDoorOffset, 0x6CC); // Verified by ZHM3LevelControlM05::Animate
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_bGetMoreGuards, 0x707); // Verified by m_bGetMoreGuards
    RE_VERIFY_OFFSET(ZHM3LevelControlM05, m_KilledFBIGuards, 0x718); // Verified by ZHM3LevelControlM05::CharacterKilled
}
