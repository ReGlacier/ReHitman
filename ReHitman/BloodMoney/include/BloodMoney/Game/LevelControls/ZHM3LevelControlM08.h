#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHM3LevelControlM08 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM08);
        ZHM3LevelControlM08();
        ~ZHM3LevelControlM08() override;
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void FrameUpdate() override;
        void MusicInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void CharacterKilled(Glacier::ZREF actorRef) override;
        void HitmanPickupItem(Glacier::ZItem* item) override;
        void HitmanDropItem(Glacier::ZItem* item) override;
        void OnHitmanBreakUtilBox(Glacier::ZGEOM* box) override;
        void OnUtilBoxRepaired(Glacier::ZGEOM* box) override;
        void OnPickLockOpenDoor(Glacier::ZGEOM* door) override;
        void OnHitmanChangeClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* actor) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        using ZHM3LevelControl::CompleteObjective;
        virtual void CompleteObjective(int iObjectiveIdx);
        void MoveRiverbanks();
        
        // data
        Glacier::ZLIST* m_pRiverBanksList;
        Glacier::ZREF m_rPowerboxGuard;
        Glacier::ZREF m_rRightSidePiston;
        Glacier::ZREF m_rRightSidePlejelstang;
        Glacier::ZREF m_rRightSideValveStick;
        Glacier::REFTAB m_pRightSidePropellarObject;
        Glacier::ZREF m_rDeathBox1;
        Glacier::ZREF m_rDeathBox2;
        Glacier::ZREF m_rLeftSidePiston;
        Glacier::ZREF m_rLeftSidePlejelstang;
        Glacier::ZREF m_rLeftSideValveStick;
        Glacier::REFTAB m_pLeftSidePropellarObjects;
        Glacier::ZREF m_rLeftPartitlesystem1;
        Glacier::ZREF m_rCake;
        Glacier::ZREF m_rCakeHack;
        Glacier::ZREF m_rUtilBoxControlledThings;
        Glacier::ZREF m_rFoodCycleController;
        Glacier::ZREF m_rBuffetOne;
        Glacier::ZREF m_rBuffetTwo;
        Glacier::ZREF m_rCakeGoesHere;
        Glacier::ZREF m_rBoss;
        Glacier::ZItem* m_pCake;
        Glacier::ZItem* m_pCakeHack;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM08, 0x664);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_pRiverBanksList, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rPowerboxGuard, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rRightSidePiston, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rRightSidePlejelstang, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rRightSideValveStick, 0x5E8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_pRightSidePropellarObject, 0x5EC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rDeathBox1, 0x608);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rDeathBox2, 0x60C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rLeftSidePiston, 0x610);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rLeftSidePlejelstang, 0x614);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rLeftSideValveStick, 0x618);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_pLeftSidePropellarObjects, 0x61C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rLeftPartitlesystem1, 0x638);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rCake, 0x63C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rCakeHack, 0x640);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rUtilBoxControlledThings, 0x644);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rFoodCycleController, 0x648);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rBuffetOne, 0x64C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rBuffetTwo, 0x650);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rCakeGoesHere, 0x654);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_rBoss, 0x658);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_pCake, 0x65C);
    RE_VERIFY_OFFSET(ZHM3LevelControlM08, m_pCakeHack, 0x660);
}