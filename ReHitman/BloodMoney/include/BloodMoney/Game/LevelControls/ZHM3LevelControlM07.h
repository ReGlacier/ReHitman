#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZHash.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>


namespace Hitman
{

    class ZHM3LevelControlM07 : public ZHM3LevelControl
    {
    public:
        ZHM3LevelControlM07();
        DECLARE_ROUT_CLASS(ZHM3LevelControlM07);
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void FrameUpdate() override;
        void End() override;
        void MusicInit() override;
        void CharacterKilled(Glacier::ZREF actorRef) override;

        // PC 0x6C1420 / 0x6C14B0; construction leaves these untouched until Init.
        bool m_bNegotiatorKilled;
        bool m_bCrabBossKilled;
        bool m_bPilotKilled;
        bool m_bMessengerKilled;
        bool m_bGamblerKilled;
        bool m_bMissionCompleted;
    };
    RE_VERIFY_SIZE(ZHM3LevelControlM07, 0x5E0);
    RE_VERIFY_OFFSET(ZHM3LevelControlM07, m_bNegotiatorKilled, 0x5D8);
    RE_VERIFY_OFFSET(ZHM3LevelControlM07, m_bCrabBossKilled, 0x5D9);
    RE_VERIFY_OFFSET(ZHM3LevelControlM07, m_bPilotKilled, 0x5DA);
    RE_VERIFY_OFFSET(ZHM3LevelControlM07, m_bMessengerKilled, 0x5DB);
    RE_VERIFY_OFFSET(ZHM3LevelControlM07, m_bGamblerKilled, 0x5DC);
    RE_VERIFY_OFFSET(ZHM3LevelControlM07, m_bMissionCompleted, 0x5DD);
}