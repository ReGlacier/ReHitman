#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{
    class ZHM3LevelControlM01 : public ZHM3LevelControl
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelControlM01);
        ZHM3LevelControlM01();
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void FrameUpdate() override;
        void MusicInit() override;
        void CharacterKilled(Glacier::ZREF actorRef) override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void OnHitmanBreakUtilBox(Glacier::ZGEOM* box) override;
        void OnHitmanChangeClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* actor) override;
        void OnUtilBoxRepaired(Glacier::ZGEOM* box) override;
        void OnBombPlaced(ZHM3ItemBomb* bomb) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        using ZHM3LevelControl::CompleteObjective;
        virtual void CompleteObjective(int iObjectiveIdx);
        static bool IsDonSonKilled();
        STATIC_CLASS_VAR(ZHM3LevelControlM01, bool, m_bDonSonKilled);

        // data
        bool m_bDonKilled;
        bool m_bAllTargetsDead;
        Glacier::ZREF m_rGuardHouseGuard;
        Glacier::ZMSGID m_M01_MissionComplete;
        Glacier::ZGEOM* m_pCamera;
        Glacier::ZGEOM* m_pCameraFlash;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM01, 0x5EC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM01, m_bDonKilled, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM01, m_bAllTargetsDead, 0x5D9);
    RE_VERIFY_OFFSET(ZHM3LevelControlM01, m_rGuardHouseGuard, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM01, m_M01_MissionComplete, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM01, m_pCamera, 0x5E4);
    RE_VERIFY_OFFSET(ZHM3LevelControlM01, m_pCameraFlash, 0x5E8);
}