#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHM3LevelControlM12 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM12);
        ZHM3LevelControlM12();
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void FrameUpdate() override;
        void MusicInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void CharacterKilled(Glacier::ZREF actorRef) override;
        bool OnHitmanMayDisarmTarget(ZHM3Actor* actor) override;
        void HitmanThrowItem(Glacier::ZItem* item) override;
        void BombExploded(ZHM3ItemBomb* bomb) override;
        void DisguiseUsed(Glacier::ZREF disguise) override;
        void OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item) override;
        bool MoveObjectReady() const;
        void MoveObject(Glacier::ZREF object, Glacier::ZREF from, Glacier::ZREF to, float duration, float delay);
        void MoveObject_frameupdate();
        void FlashMove_frameupdate();
        void AddRelayMessageController(Glacier::ZREF object, Glacier::ZREF receiver);
        static void DisplayBombHint();

        // data
        Glacier::ZREF m_rMrX;
        Glacier::ZREF m_rAlbino;
        Glacier::ZREF m_rAlbinoVictim;
        Glacier::ZREF m_rMontre;
        Glacier::ZREF m_rMontreAlarm;
        Glacier::ZREF m_rCheckInsideMontre;
        Glacier::ZREF m_rCheckInsideEntrance;
        Glacier::ZREF m_rCheckInsideEntranceTo;
        Glacier::ZREF m_rMoveObject;
        Glacier::ZVector3 m_vMoveTo;
        Glacier::ZVector3 m_vMoveFrom;
        float m_fMoveTime;
        float m_fMoveStartTime;
        float m_fXrayYOffset;
        bool m_bHighNoonActive;
        bool m_bHighNoonSilenced;
        Glacier::ZGEOM* m_pCamera;
        Glacier::ZGEOM* m_pCameraFlash;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM12, 0x62C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rMrX, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rAlbino, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rAlbinoVictim, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rMontre, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rMontreAlarm, 0x5E8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rCheckInsideMontre, 0x5EC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rCheckInsideEntrance, 0x5F0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rCheckInsideEntranceTo, 0x5F4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_rMoveObject, 0x5F8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_vMoveTo, 0x5FC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_vMoveFrom, 0x608);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_fMoveTime, 0x614);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_fMoveStartTime, 0x618);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_fXrayYOffset, 0x61C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_bHighNoonActive, 0x620);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_bHighNoonSilenced, 0x621);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_pCamera, 0x624);
    RE_VERIFY_OFFSET(ZHM3LevelControlM12, m_pCameraFlash, 0x628);
}