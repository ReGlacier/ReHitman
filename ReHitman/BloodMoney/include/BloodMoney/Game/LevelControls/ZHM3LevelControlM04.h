#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/SSplineMover.h>
#include <Glacier/PF4/Fwd.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{

    enum eAgentSmithState 
    {
        eANormal = 0,
        eAFakeDeath = 1,
        eAInTheMorgue = 2,
        eARevived = 3,
        eADead = 4,
    };

    enum eGlobeLidState 
    {
        eClosed = 0,
        eOpened = 1,
        eOpening = 2,
        eClosing = 3,
    };

    struct SM04Vars 
    {
        uint8_t m_bMainTargetDead    : 1;
        uint8_t m_bHMInDropWeightBox : 1;
        uint8_t m_bExitBoxShown      : 1;
        uint8_t m_bHMInLocker        : 1;
        uint8_t m_bOptTarget1Dead    : 1;
        uint8_t m_bOptTarget2Dead    : 1;
        uint8_t m_HMTalkedToAgent    : 1;
        uint8_t m_bMoveBed           : 1;
    };

    struct SM04HMasClothes 
    {
        uint8_t m_bHMasHitman    : 1;
        uint8_t m_bHMasBodyguard : 1;
        uint8_t m_bHMasPatient   : 1;
        uint8_t m_bHMasGuard     : 1;
        uint8_t m_bHMasWarden    : 1;
        uint8_t m_bHMasTherapist : 1;
        uint8_t m_pad            : 2;
    };

    class ZHM3LevelControlM04 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM04);
        static const Glacier::RTP::ZPropertyInfo& Properties();

        ZHM3LevelControlM04();
        ~ZHM3LevelControlM04() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void MusicInit() override;

        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        void HitmanPickupItem(Glacier::ZItem* item) override;
        void HitmanDropItem(Glacier::ZItem* item) override;
        void CharacterKilled(Glacier::ZREF actor) override;
        void CalculateExtraStats() override;
        bool CanHMSyringeItem(ZHM3Item* item, ZHM3ItemWeapon* syringe) override;
        bool CanHMSyringeTarget(ZHM3Actor* actor, ZHM3ItemWeapon* syringe) override;
        void OnObjectExplode(Glacier::ZGEOM* object) override;
        void DisguiseUsed(Glacier::ZREF clothes) override;
        bool CanHMPlaceItemToContainer(Glacier::ZItemContainer* container, bool& handled) override;
        void OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item) override;
        bool CanHitmanOperateGenericAction(Glacier::ZAction* action, bool& handled) override;
        void OnHitmanBreakUtilBox(Glacier::ZGEOM* object) override;
        void OnPickLockOpenDoor(Glacier::ZGEOM* door) override;
        void OnOpenedDoorWithKeycard(Glacier::ZGEOM* door) override;

        void InitCamPosBoxes();
        void OpenGlobe();
        void CloseGlobe();
        bool IsGlobeOpen() const;
        void MoveBed();
        void UpdateDynObstacle();
        void UpdateTargetBriefing();
        void UpdateOptionalTargetBriefing();
        static void UpdateTargetMapicon(Glacier::ZREF actor);
        static void UpdateOptionalTargetMapicon(Glacier::ZREF actor);
        void HMSayNoToSyringe();
        int GetTargetIndex();
        void TargetKilledMusic();
        static int MusicLocation(ZMusicController* music, Glacier::ZREF location);
        static int MusicStopped(ZMusicController* music, int track);
        static int MusicAmbient(ZMusicController* music);
        static bool IsInRangeOfAction(Glacier::ZAction* action, float distance);
        static bool IsInFrontOfAction(Glacier::ZAction* action, float degrees);
        static bool CheckFacingOfAction(Glacier::ZAction* action, float degrees);

        static bool s_Music_M04_PickedGateLock;
        static bool s_Music_M04_BrokeInGuardRoom;
        static bool s_Music_M04_DruggedAgent;
        static uint8_t s_Music_M04_TargetsKilled;

        // data
        Glacier::REFTAB m_rTargets;
        Glacier::ZREF m_rReceptionNurse;
        Glacier::ZREF m_rMetalDoorGuard;
        Glacier::ZREF m_rAgentSmith;
        Glacier::REFTAB m_rTargetPhotos;
        Glacier::ZREF m_rSpecWarden;
        Glacier::ZREF m_rHospitalBed;
        Glacier::ZREF m_rCellDoor;
        Glacier::ZREF m_rElevDoor;
        Glacier::ZREF m_rPathToMorgueSpline;
        Glacier::ZREF m_rGlobe;
        Glacier::ZAUDIOREF m_rGlobeOpenSound;
        Glacier::ZAUDIOREF m_rGlobeCloseSound;
        Glacier::ZREF m_rDumbBell;
        Glacier::ZREF m_rActionEscape;
        Glacier::ZREF m_rLockerBox;
        Glacier::ZREF m_rGasTank;
        Glacier::ZREF m_rBalconyGuy;
        Glacier::ZREF m_rMobilePhone;
        Glacier::ZREF m_rsGasTankSound;
        Glacier::ZMSGID m_M04_MissionComplete;
        Glacier::ZMSGID m_msgEnterBoxEnter;
        Glacier::ZMSGID m_msgExitBoxEnter;
        Glacier::ZMSGID m_msgStartSplineMoving;
        Glacier::REFTAB m_bHMasBodyguardClothe;
        Glacier::REFTAB m_bHMasPatientClothes;
        Glacier::REFTAB m_bHMasGuardClothes;
        Glacier::REFTAB m_bHMasWardenClothes;
        Glacier::REFTAB m_bHMasTherapistClothe;
        Glacier::ZREF m_rFinalTargetRef;
        Glacier::ZREF m_rFinalTargetPhoto;
        Glacier::ZREF m_rOptTarget1;
        Glacier::ZREF m_rOptTarget2;
        eAgentSmithState m_eAgentState;
        Glacier::ZGEOM* m_pEvCamPos1;
        Glacier::ZGEOM* m_pEvCamPos2;
        Glacier::ZREF m_rAgentAction;
        Glacier::ZGEOM* m_pGlobeLid;
        eGlobeLidState m_eGlobeLidState;
        float m_fAnimLength;
        Glacier::ZREF m_rGlobeAction;
        Glacier::ZREF m_rGasAction;
        Glacier::ZREF m_rDumbBellAction;
        int m_iHitmanInMedWing;
        SM04Vars m_Vars;
        Glacier::PF4::ZDynamicObstacle* m_pObstacle;
        Glacier::SSplineMover m_sSplineMover;
        SM04HMasClothes m_HMas;
    };
    RE_VERIFY_SIZE(SM04Vars, 1);
    RE_VERIFY_SIZE(SM04HMasClothes, 1);
    RE_VERIFY_SIZE(ZHM3LevelControlM04, 0x77C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rTargets, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rReceptionNurse, 0x5F4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rMetalDoorGuard, 0x5F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rAgentSmith, 0x5FC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rTargetPhotos, 0x600);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rSpecWarden, 0x61C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rHospitalBed, 0x620);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rCellDoor, 0x624);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rElevDoor, 0x628);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rPathToMorgueSpline, 0x62C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rGlobe, 0x630);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rGlobeOpenSound, 0x634);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rGlobeCloseSound, 0x638);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rDumbBell, 0x63C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rActionEscape, 0x640);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rLockerBox, 0x644);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rGasTank, 0x648);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rBalconyGuy, 0x64C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rMobilePhone, 0x650);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rsGasTankSound, 0x654);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_M04_MissionComplete, 0x658);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_msgEnterBoxEnter, 0x65A);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_msgExitBoxEnter, 0x65C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_msgStartSplineMoving, 0x65E);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_bHMasBodyguardClothe, 0x660);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_bHMasPatientClothes, 0x67C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_bHMasGuardClothes, 0x698);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_bHMasWardenClothes, 0x6B4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_bHMasTherapistClothe, 0x6D0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rFinalTargetRef, 0x6EC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rFinalTargetPhoto, 0x6F0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rOptTarget1, 0x6F4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rOptTarget2, 0x6F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_eAgentState, 0x6FC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_pEvCamPos1, 0x700);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_pEvCamPos2, 0x704);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rAgentAction, 0x708);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_pGlobeLid, 0x70C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_eGlobeLidState, 0x710);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_fAnimLength, 0x714);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rGlobeAction, 0x718);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rGasAction, 0x71C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_rDumbBellAction, 0x720);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_iHitmanInMedWing, 0x724);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_Vars, 0x728);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_pObstacle, 0x72C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_sSplineMover, 0x730);
    RE_VERIFY_OFFSET(ZHM3LevelControlM04, m_HMas, 0x778);
}