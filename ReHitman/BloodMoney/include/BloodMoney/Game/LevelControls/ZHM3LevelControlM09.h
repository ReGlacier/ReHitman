#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZHash.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHM3LevelControlM09 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM09);
        ZHM3LevelControlM09();
        ~ZHM3LevelControlM09() override;
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void PostInit2() override;
        void FrameUpdate() override;
        void MusicInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void HitmanPickupItem(Glacier::ZItem* item) override;
        void OnHitmanBreakUtilBox(Glacier::ZGEOM* box) override;
        void OnHitmanChangeClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* actor) override;
        void OnBombPlaced(ZHM3ItemBomb* bomb) override;
        void OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        using ZHM3LevelControl::CompleteObjective;
        virtual void CompleteObjective(int iObjectiveIdx);
        bool IsGroomOnBandstand();
        void PollWaterBox();

        // data
        Glacier::Animation::Header* m_pAnimSquareDance;
        Glacier::ZREF m_rFuseBox01;
        Glacier::ZREF m_rFuseBoxGuard01;
        Glacier::REFTAB m_rtAlligators;
        Glacier::ZREF m_rWaterBox;
        bool m_bIsGroomOnBandstan;
        float m_fWaterBoxSendTime;
        Glacier::REFTAB m_rtNoobs;
        bool m_bNoobsDone;
        Glacier::ZAUDIOREF m_rSoundBoatArrive;
        bool m_bBoatArriveDone;
        Glacier::REFTAB m_rtFemaleDancers;
        bool m_bCanHitmanDance;
        bool m_bDancing;
        float m_fDanceWaitTimer;
        Glacier::ZREF m_rDancePartner;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM09, 0x65C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_pAnimSquareDance, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rFuseBox01, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rFuseBoxGuard01, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rtAlligators, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rWaterBox, 0x600);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_bIsGroomOnBandstan, 0x604);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_fWaterBoxSendTime, 0x608);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rtNoobs, 0x60C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_bNoobsDone, 0x628);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rSoundBoatArrive, 0x62C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_bBoatArriveDone, 0x630);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rtFemaleDancers, 0x634);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_bCanHitmanDance, 0x650);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_bDancing, 0x651);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_fDanceWaitTimer, 0x654);
    RE_VERIFY_OFFSET(ZHM3LevelControlM09, m_rDancePartner, 0x658);
}