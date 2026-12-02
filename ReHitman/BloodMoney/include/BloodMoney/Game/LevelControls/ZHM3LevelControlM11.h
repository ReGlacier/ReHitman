#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHM3Actor;
    struct SPlayListEntry;

    class ZHM3LevelControlM11 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM11);
        ZHM3LevelControlM11();
        ~ZHM3LevelControlM11() override;
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void MusicInit() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void CharacterKilled(Glacier::ZREF actor) override;
        void DisguiseUsed(Glacier::ZREF disguise) override;
        void CompleteObjective(int objective, bool show) override;
        bool OnHitmanMayDisarmTarget(ZHM3Actor* actor) override;
        bool CanHMPutItemIntoElevator(Glacier::ZGEOM* geom) override;
        bool CanHitmanOperateGenericAction(Glacier::ZAction* action, bool& handled) override;
        void OnActorDropItemsInHand(ZHM3Actor* actor) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        void ColiCheckForItems();
        void DoColiCheck(ZHM3Item* item, ZHM3Actor* actor, float length);
        void DamageHitman(ZHM3Item* item, ZHM3Actor* actor, const Glacier::ZVector3& position);
        void SetEmitterPosDir(Glacier::ZREF actor, Glacier::ZREF emitter, unsigned bone);
        void BurnArranger();
        static unsigned GetArrangerBurnBones(uint8_t index);
        void ProjectorFrameupdate();
        void PollWaterBox();
        void PlayKaraokeMusic();
        void StopKaraoke();
        void AddItemForColiCheck(ZHM3Item* item, ZHM3Actor* actor, float length);
        void RemoveItemForColiCheck(ZHM3Item* item);
        void ActivateColiForActor(ZHM3Actor* actor);
        void DeActivateColiForActor(ZHM3Actor* actor);
        void SetArranger(ZHM3Actor* actor);
        void SetAngel(ZHM3Actor* actor);
        void ThrowKnife(Glacier::ZREF item);
        void StartProjector(bool enabled);
        void RemoveFromWaterBox(Glacier::ZREF geom);
        float KarokeTimePlayed();
        void DisableCrowdFrameupdate(bool disabled);
        static int MusicCallBackLocation(ZMusicController* music, Glacier::ZREF location);
        static int MusicCallBackStopped(ZMusicController* music, int track);
        static int Music3dCallBackStopped(ZMusicController* music, int channel);
        static int MusicCallBackAction(ZMusicController* music, SPlayListEntry* entry);
        STATIC_CLASS_VAR(ZHM3LevelControlM11, bool, s_Music_PlayKaraoke);

        // data
        Glacier::REFTAB m_lNoDisarm;
        Glacier::ZREF m_rBarfingGuy;
        Glacier::ZREF m_rPartyGirlArranger;
        Glacier::ZREF m_rArrangerSword1;
        Glacier::ZREF m_rArrangerSword3;
        Glacier::REFTAB m_lPuke;
        Glacier::REFTAB m_lBurn;
        Glacier::ZREF m_rSpitDrink;
        Glacier::ZREF m_rProjectorFilmRollTop;
        Glacier::ZREF m_rProjectorFilmRollBotto;
        Glacier::ZREF m_rEatingShark;
        Glacier::ZREF m_rWaterBox;
        Glacier::ZREF m_rHeavenMusic;
        Glacier::ZREF m_rHellMusic;
        Glacier::ZREF m_rKaraokeMusic;
        Glacier::ZREF m_rKaraokeVoice;
        Glacier::ZREF m_rHackValidHitmanPos;
        bool m_bKaraokeMusicPlaying;
        bool m_bKaraokeVoicePlaying;
        bool m_bColiCheckArranger;
        bool m_bColiCheckAngel;
        ZHM3Actor* m_pArranger;
        ZHM3Actor* m_pAngel;
        ZHM3Item* m_pColiCheckItem[3];
        ZHM3Actor* m_pColiCheckActor[3];
        float m_fColiCheckLength[3];
        float m_fTimeNoDamage;
        float m_fWaterBoxSendTime;
        bool m_bBurnArranger;
        float m_fTimeBurnArranger;
        Glacier::ZREF m_rSpittingPerson;
        bool m_bProjectorRunning;
        Glacier::SREF m_rKaraokeVocals;
        Glacier::ZREF m_rKaraokeSinger;
        float m_TimeKaraokeStarted;
        Glacier::ZREF m_rCrowdController;
        Glacier::ZMSGID m_msg_evM11_EscapeCutEnd;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM11, 0x6C0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_lNoDisarm, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rBarfingGuy, 0x5F4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rPartyGirlArranger, 0x5F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rArrangerSword1, 0x5FC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rArrangerSword3, 0x600);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_lPuke, 0x604);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_lBurn, 0x620);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rSpitDrink, 0x63C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rProjectorFilmRollTop, 0x640);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rProjectorFilmRollBotto, 0x644);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rEatingShark, 0x648);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rWaterBox, 0x64C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rHeavenMusic, 0x650);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rHellMusic, 0x654);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rKaraokeMusic, 0x658);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rKaraokeVoice, 0x65C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rHackValidHitmanPos, 0x660);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_bKaraokeMusicPlaying, 0x664);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_bKaraokeVoicePlaying, 0x665);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_bColiCheckArranger, 0x666);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_bColiCheckAngel, 0x667);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_pArranger, 0x668);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_pAngel, 0x66C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_pColiCheckItem, 0x670);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_pColiCheckActor, 0x67C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_fColiCheckLength, 0x688);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_fTimeNoDamage, 0x694);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_fWaterBoxSendTime, 0x698);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_bBurnArranger, 0x69C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_fTimeBurnArranger, 0x6A0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rSpittingPerson, 0x6A4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_bProjectorRunning, 0x6A8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rKaraokeVocals, 0x6AC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rKaraokeSinger, 0x6B0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_TimeKaraokeStarted, 0x6B4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_rCrowdController, 0x6B8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM11, m_msg_evM11_EscapeCutEnd, 0x6BC);
}