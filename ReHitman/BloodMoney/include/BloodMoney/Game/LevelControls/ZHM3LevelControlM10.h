#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHM3LevelControlM10 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM10);
        ZHM3LevelControlM10();
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void MusicInit() override;
        void FrameUpdate() override;
        void CharacterKilled(Glacier::ZREF actor) override;
        void HitmanPickupItem(Glacier::ZItem* item) override;
        void HitmanDropItem(Glacier::ZItem* item) override;
        void BombExploded(ZHM3ItemBomb* bomb) override;
        void OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item) override;
        bool CanHMOperateElevatorButton(Glacier::ZAction* action, bool& handled) override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        static int MusicCallBackLocation(ZMusicController* music, Glacier::ZREF location);
        static int MusicCallBackStopped(ZMusicController* music, int track);
        void ExchangeMusicState(Glacier::ISerializerStream& stream);

        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_FirstTimeOn7thFloor);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, int, s_Music_Zone5_Counter);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, int, s_Music_Zone6_Counter);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, int, s_Music_BehindToilet);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_HasBeenInLobby);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_HasGotKeycard);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_InElevator);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_OnTopOfElevator);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_LobbyMusicStartetOnce);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_FadeBackVegas);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_FadeBackAmbZone);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_SaveZone);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_AfrikaanerKilled);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_ScientistKilled);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_SheikKilled);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_FakeCall);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_InAfrikaanersRoom);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_InSheiksRoom);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_FirstTimeInElevator);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_FirstItemPlaced);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_MeetingWithSheik);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_AfrikaanerInRoom);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, bool, s_Music_ScientistInRoom);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, int, s_Music_SuitcaseDNA);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, int, s_Music_SuitcaseDiamonds);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, Glacier::TIMETYPE, s_Music_HasGotKeycardTimeOut);
        STATIC_CLASS_VAR(ZHM3LevelControlM10, Glacier::TIMETYPE, s_Music_AmbZoneStartet);

        // data
        Glacier::ZREF m_r7thFloorBox;
        Glacier::ZREF m_r8thFloorBox;
        Glacier::ZREF m_r7thFloorEmergencySwitch;
        Glacier::ZREF m_r8thFloorEmergencySwitch;
        Glacier::ZREF m_r7thFloorFireAlarm;
        Glacier::ZREF m_r8thFloorFireAlarm;
        Glacier::ZREF m_rSuitcase_Diamonds;
        Glacier::ZMSGID m_M10_MissionComplete;
        Glacier::ZMSGID m_M10_HMPutDownSuitcase;
        Glacier::ZGEOM* m_pCamera;
        Glacier::ZGEOM* m_pCameraFlash;
        Glacier::ZAction* m_pExitAction;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM10, 0x604);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_r7thFloorBox, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_r8thFloorBox, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_r7thFloorEmergencySwitch, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_r8thFloorEmergencySwitch, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_r7thFloorFireAlarm, 0x5E8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_r8thFloorFireAlarm, 0x5EC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_rSuitcase_Diamonds, 0x5F0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_M10_MissionComplete, 0x5F4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_M10_HMPutDownSuitcase, 0x5F6);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_pCamera, 0x5F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_pCameraFlash, 0x5FC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM10, m_pExitAction, 0x600);
}