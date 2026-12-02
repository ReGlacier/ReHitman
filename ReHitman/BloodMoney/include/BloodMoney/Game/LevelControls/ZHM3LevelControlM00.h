#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZHash.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHitman3;

    struct M00Data
    {
        // PC 0x6B4690: only TIMETYPE is constructed before the live block is cleared.
        // The stored block must not be value-initialized.
        M00Data() {}

        Glacier::ZMSGID m_msgShowTutorial;
        Glacier::ZMSGID m_msgShowHint;
        Glacier::ZMSGID m_msgKnockKnock;
        Glacier::ZMSGID m_msgTesterOverRail;
        Glacier::ZMSGID m_msgGateCutFinished;
        Glacier::ZMSGID m_msgIntroCutFinished;
        int m_bFirstFrame;
        bool m_bTargetStillAliveHintShow;
        float m_fRespawnCountdown;
        Glacier::ZREF m_rCheckPoint;
        int32_t m_iTestersKilled;
        int32_t m_iTestersHidden;
        int32_t m_iGuadsForSnipingKilled;
        bool m_bBombPickedup;
        bool m_bBombRemotePickedup;
        bool m_bAtGate;
        Glacier::TIMETYPE m_tBriefingFirstTime;
        bool m_bPsychoBobHasGun;
        bool m_bPsychoBobDead;
        bool m_bShowHolsterGunHint;
        bool s_Music_M00_ChemistDead;
        bool m_bAddExtraAmmoToShotgun;
        bool m_bAddExtraAmmoToTmp;
        bool m_bAddExtraAmmoToSecretTmp;
    };
    RE_VERIFY_SIZE(M00Data, 0x38);

    class ZHM3LevelControlM00 : public ZHM3LevelControl
    {
    public:
        ZHM3LevelControlM00();
        ~ZHM3LevelControlM00() override;
        DECLARE_ROUT_CLASS(ZHM3LevelControlM00);
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void FrameUpdate() override;
        void MusicInit() override;
        void MissionCompleted() override;
        void OnHitmanChangeClothes(ZHM3HmAs* disguise, Glacier::ZGEOM* clothBundle) override;
        void OnHitmanBreakUtilBox(Glacier::ZGEOM* utilityBox) override;
        void OnUtilBoxRepaired(Glacier::ZGEOM* utilityBox) override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        void CharacterKilled(Glacier::ZREF actorRef) override;
        void HitmanPickupItem(Glacier::ZItem* item) override;
        void HitmanDropDeadBody(unsigned int actorRef, int reason) override;
        bool CanHitmanFiberWireTarget(ZHM3Actor* actor) override;
        void OnHitmanUnpackSniper() override;
        void OnHitmanCloseInventory() override;
        void OnHitmanTakeHumanShield(ZHM3Actor* actor) override;
        void OnHitmanPlacedBomb() override;
        void OnHitmanUseSyringeOnItem(ZHM3Item* item) override;
        void OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item) override;
        void OnHitmanRetrieveItemFromContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item) override;
        void OnHitmanPickupItem(Glacier::ZItem* item) override;
        void OnHitmanPutWeaponRightHandItem(Glacier::ZItem* item) override;

        void OnHitmanPickupWeapon(Glacier::ZItem* item) override;
        void OnHitmanDisarmNPC(ZHM3Actor* actor) override;
        void DisguiseUsed(Glacier::ZREF disguise) override;
        void OnHitmanHideInCloset(Glacier::ZGEOM* closet) override;

        void ResetBurning();
        void ShowTutorialHint(const char* id, bool tutorial, bool suppressNotification = false);
        void ShowTutorialSplash(const char* id, bool addToQueue, bool playSound, int osdElement);
        void UpdateHolsterHint();
        static ZHM3LevelControlM00* m_pInstance;

        static bool HasFirearm(ZHitman3* hitman);
        void HandleTutorialTrigger(Glacier::ZGEOM* trigger, Glacier::ZMSGID command);
        void UpdateFirstFrameTutorials();
        void UpdateHiddenTesters();
        void UpdateGasolineEmitter();
        void UpdateBurning();

        // Existing data layout and inherited virtual slot order are unchanged.
        // data
        Glacier::ZPStrHash<int> m_TutorialsHintsShown;
        bool m_bSwingKingDead;
        bool m_bScoopDead;
        RE_ADD_PADDING(2);
        Glacier::REFTAB m_lBurn;
        Glacier::REFTAB m_lBurnFireEmitters;
        Glacier::REFTAB m_lBurnSmokeEmitters;
        Glacier::ZREF m_rGasolineEmitter;
        Glacier::ZREF m_rGasolineCan;
        Glacier::ZGEOM* m_pGasolineEmitter;
        Glacier::ZItem* m_pGasolineCan;
        Glacier::ZItemContainer* m_pCrateBakingSoda;
        bool m_bBurnLawyer;
        bool m_bWaitForForcedBriefingClose;
        RE_ADD_PADDING(2);
        float m_fTimeEmitBurnLawyer;
        float m_fTimeBurnLawyer;
        float m_fNewEmitTime;
        float m_fTimeSmokeLawyer;
        Glacier::ZREF m_rLawyer;
        Glacier::ZREF m_rLawyerBurnedModel;
        Glacier::ZREF m_rActionEscape;
        bool m_bExitBoxShown;
        RE_ADD_PADDING(3);
        Glacier::ZREF m_rElephant;
        Glacier::ZREF m_rElephantBurned;
        M00Data* _p;
        M00Data* _StoredData;
        bool m_bMoveGasolineEmitter;
        bool m_bSwapLawyerModel;
        bool m_bChemistClothesOn;
        bool m_bChemistKeycardPickedUp;
        bool m_bShowDropCrateTip;
        bool m_bCokeGuard1Down;
        bool m_bCokeGuard2Down;
        RE_ADD_PADDING(1);
        Glacier::ZREF m_rChemist;
        Glacier::ZREF m_rFactoryRoom;
        Glacier::ZREF m_rCrateBakingSoda;
        Glacier::ZREF m_rTestingRoomDoor1;
        Glacier::ZREF m_rTestingRoomDoor2;
        Glacier::ZREF m_rHMPositionAfterGateCut;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM00, 0x6B8); // Verified
    RE_VERIFY_OFFSET(M00Data, m_bTargetStillAliveHintShow, 0x10);
    RE_VERIFY_OFFSET(M00Data, m_tBriefingFirstTime, 0x2C);
    RE_VERIFY_OFFSET(M00Data, m_bAddExtraAmmoToSecretTmp, 0x36);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_TutorialsHintsShown, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_bSwingKingDead, 0x5F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_lBurn, 0x5FC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_lBurnFireEmitters, 0x618);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_lBurnSmokeEmitters, 0x634);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_bBurnLawyer, 0x664);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_fNewEmitTime, 0x670);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, _p, 0x690);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, _StoredData, 0x694);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_rChemist, 0x6A0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM00, m_rHMPositionAfterGateCut, 0x6B4);
}