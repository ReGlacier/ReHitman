#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZPodiumController.h>

namespace Hitman
{
    // Class definition ZHM3LevelControlM13
    class ZHM3LevelControlM13 : public ZHM3LevelControl
    {
    public:
        ZHM3LevelControlM13();
        ~ZHM3LevelControlM13() override;
        DECLARE_ROUT_CLASS(ZHM3LevelControlM13);
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void PostSave(Glacier::ISerializerStream& stream) override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void MusicInit() override;
        void CharacterKilled(Glacier::ZREF actorRef) override;
        void MissionCompleted2() override;


        void SetBlackPostFilter();
        void TriggerHeartBeat(float time, float maximumHitpoints, float hitpoints);

        // PC data starts at +0x5D8; the filter pointers intentionally shadow the base.
        bool m_bMissionComplete;
        RE_ADD_PADDING(3);
        Glacier::ZREF m_rTable;
        Glacier::ZREF m_rTrapDoor;
        bool m_bFirstFrame;
        bool m_bHitmanRevived;
        bool m_bHitmanLeftTable;
        RE_ADD_PADDING(1);
        float m_fLeftTableTime;
        float m_fLastHeartBeat;
        int m_sndHeartBeat;
        float m_fHeartBeatBoost;
        Glacier::ZVector3 m_vPreviousMoveSpeed;
        Glacier::ZREF m_rWheelChairGuy;
        Glacier::ZREF m_rJournalist;
        Glacier::ZREF m_rLimoDriver;
        Glacier::ZREF m_rPriest;
        Glacier::ZREF m_rEndCut;
        Glacier::ZREF m_rOutroMovie;
        bool m_bTriggerHumanShield;
        RE_ADD_PADDING(3);
        int m_iDeathToll;
        float m_fLevelCompleteTime;
        bool m_bTableMoving;
        RE_ADD_PADDING(3);
        ZPostFilterCollectionEvent* m_pPFCollection;
        ZPostFilterEvent* m_pPF;
        ZPostFilterSetEvent* m_pPFSet;
        ZPodiumController m_podiumControl;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM13, 0x668);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_bMissionComplete, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rTable, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rTrapDoor, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_bFirstFrame, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_bHitmanRevived, 0x5E5);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_bHitmanLeftTable, 0x5E6);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_fLeftTableTime, 0x5E8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_fLastHeartBeat, 0x5EC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_sndHeartBeat, 0x5F0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_fHeartBeatBoost, 0x5F4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_vPreviousMoveSpeed, 0x5F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rWheelChairGuy, 0x604);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rJournalist, 0x608);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rLimoDriver, 0x60C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rPriest, 0x610);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rEndCut, 0x614);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_rOutroMovie, 0x618);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_bTriggerHumanShield, 0x61C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_iDeathToll, 0x620);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_fLevelCompleteTime, 0x624);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_bTableMoving, 0x628);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_pPFCollection, 0x62C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_pPF, 0x630);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_pPFSet, 0x634);
    RE_VERIFY_OFFSET(ZHM3LevelControlM13, m_podiumControl, 0x638);
}