#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    struct SPlayListEntry;
    class ZHM3LevelControlM03 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM03);
        ZHM3LevelControlM03();
        ~ZHM3LevelControlM03() override;
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void FrameUpdate() override;
        void MusicInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void CharacterKilled(Glacier::ZREF actor) override;
        bool IsIgnoredWeapon(Glacier::ZItemWeapon* weapon) override;
        bool HitmanHideWeapon() override;
        void BombAddedToHitman(Glacier::ZItem* bomb) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        void Easter();
        void MakeEasterDynamic(bool enabled);
        void ExchangeMusicState(Glacier::ISerializerStream& stream);
        static int MusicCallBackEvent(ZMusicController* music, SPlayListEntry* entry, int location);
        static int MusicCallBackLocation(ZMusicController* music, Glacier::ZREF location);
        static int MusicCallBackStopped(ZMusicController* music, int track);
        STATIC_CLASS_VAR(ZHM3LevelControlM03, bool, s_Music_OperaSingerKilled);
        STATIC_CLASS_VAR(ZHM3LevelControlM03, bool, s_Music_AmbassadorKilled);
        STATIC_CLASS_VAR(ZHM3LevelControlM03, bool, s_Music_AmbZoneStarted);
        STATIC_CLASS_VAR(ZHM3LevelControlM03, bool, s_Music_ApocalypseStarted);

        // data
        Glacier::ZREF    m_rChandelierDebris;
        Glacier::ZREF    m_rMauserClothes;
        Glacier::ZREF    m_rBoxHitmanBomb1;
        Glacier::ZREF    m_rBoxHitmanBomb2;
        Glacier::REFTAB m_rtFightRats;
        Glacier::REFTAB m_rtFightRatsGloves;
        Glacier::REFTAB m_rtPokerRats;
        Glacier::REFTAB m_rtPokerRatsCards;
        Glacier::REFTAB m_rtPokerRatsHats;
        Glacier::REFTAB m_rtPokerRatsCigars;
        Glacier::REFTAB m_rtWaitressRats;
        Glacier::REFTAB m_rtWaitressRatsTrays;
        Glacier::ZREF    m_rOperaSinger;
        Glacier::ZREF    m_rAmbassador;
        Glacier::ZGEOM* m_pCamera;
        Glacier::ZGEOM* m_pCameraFlash;
        bool   m_bIgnoreWeapons;
        bool   m_bHitmanInRatRoom;
        int8_t m_iBombAddedToHitmanGeomNumbe;
        Glacier::ZMSGID m_msg_evM03_EscapeCutEnd;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM03, 0x6E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rChandelierDebris, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rMauserClothes, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rBoxHitmanBomb1, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rBoxHitmanBomb2, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtFightRats, 0x5E8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtFightRatsGloves, 0x604);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtPokerRats, 0x620);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtPokerRatsCards, 0x63C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtPokerRatsHats, 0x658);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtPokerRatsCigars, 0x674);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtWaitressRats, 0x690);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rtWaitressRatsTrays, 0x6AC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rOperaSinger, 0x6C8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_rAmbassador, 0x6CC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_pCamera, 0x6D0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_pCameraFlash, 0x6D4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_bIgnoreWeapons, 0x6D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_bHitmanInRatRoom, 0x6D9);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_iBombAddedToHitmanGeomNumbe, 0x6DA);
    RE_VERIFY_OFFSET(ZHM3LevelControlM03, m_msg_evM03_EscapeCutEnd, 0x6DC);
}