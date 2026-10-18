#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    struct SCutSequencePlayerQueueEntry
    {
        Glacier::ZREF m_Caller;
        uint32_t m_Message;
    };
    RE_VERIFY_SIZE(SCutSequencePlayerQueueEntry, 0x8);

    class ZCutSequencePlayer : public Glacier::CBaseEvent<Glacier::ZLIST>
    {
    public:
        DECLARE_ROUT_CLASS(ZCutSequencePlayer, ZLIST, CutSequencePlayer, 0x30, 0);

        ZCutSequencePlayer();
        ~ZCutSequencePlayer() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void PlayCutScene();

        int32_t field_30;
        Glacier::ZMSGID m_MSG_CutEnd;
        Glacier::ZMSGID m_MSG_ReplyWhenReady;
        Glacier::ZMSGID m_MSG_CutSequence_StartScene;
        Glacier::ZMSGID m_MSG_CutSequence_Start;
        int32_t field_3C;
        int32_t field_40;
        int32_t field_44;
        void* field_48;
        void* field_4C;
        void* field_50;
        int32_t field_54;
        bool m_isPlaying;
        RE_ADD_PADDING(3);
        int32_t field_5C;
        Glacier::ZREF field_60;
        Glacier::ZREF m_isWaitingForReady;
        Glacier::SREF m_activeSound;
        bool field_6C;
        bool field_6D;
        RE_ADD_PADDING(2);
        uint32_t m_sound;
    };
    RE_VERIFY_SIZE(ZCutSequencePlayer, 0x74);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, m_MSG_CutEnd, 0x34);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, m_MSG_CutSequence_StartScene, 0x38);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, field_48, 0x48);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, m_isPlaying, 0x58);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, field_5C, 0x5C);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, field_60, 0x60);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, m_isWaitingForReady, 0x64);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, m_activeSound, 0x68);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, field_6C, 0x6C);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, field_6D, 0x6D);
    RE_VERIFY_OFFSET(ZCutSequencePlayer, m_sound, 0x70);
}
