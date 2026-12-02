#pragma once

#include <Glacier/EventBase/ZBaseConRout.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Glacier
{
    class ZLNKWHANDS;
}

namespace Hitman
{
    class ZHM3DialogControl : public Glacier::ZBaseConRout
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3DialogControl, ZGEOM, DialogControl, 48, 0);

        struct SpeechHistoryEntry
        {
            uint32_t m_lOriginalSound;
            int32_t m_lLastPlayedTicks;
        };

        enum EDialogFlags : uint16_t
        {
            Playing = 0x001,
            OneLiner = 0x002,
            AnimateFirst = 0x004,
            AnimateSecond = 0x008,
            AdvancePending = 0x010,
            Skippable = 0x020,
            HMPositionSpecified = 0x040,
            TrackFirstLookAt = 0x080,
            TrackSecondLookAt = 0x100,
            CameraSetupPending = 0x200,
            WaitingForReady = 0x400,
        };

        ZHM3DialogControl();
        ~ZHM3DialogControl() override = default;

        void PostSave(Glacier::ISerializerStream& stream) override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void StartDialog(Glacier::ZLNKWHANDS* first, Glacier::ZLNKWHANDS* second,
            const char* baseName, const char* firstRoleSuffix, const char* secondRoleSuffix,
            int firstLine, bool turnFirst, bool turnSecond, bool animateFirst, bool animateSecond);
        void StopDialog();
        void DoStopDialog();
        bool Next();
        void SetLookAt(Glacier::ZLNKWHANDS* first, Glacier::ZLNKWHANDS* second);
        void TurnActor(Glacier::ZLNKWHANDS* first, Glacier::ZLNKWHANDS* second);
        void SetDialogSkipable(bool value);
        bool IsPlaying() const;
        uint32_t GetDialogFlags() const;
        void NotifyOnEnd(Glacier::ZREF target, Glacier::ZMSGID event);
        void SetHMPositionBeforeDialog(const Glacier::ZVector3& position);
        int32_t GetLastTimeOfSpeech(uint32_t originalSound) const;
        void SetLastTimeOfSpeech(uint32_t originalSound, int32_t ticks);

        Glacier::ZLNKWHANDS* m_pFirstActor;                  // 0x30
        Glacier::ZLNKWHANDS* m_pSecondActor;                 // 0x34
        Glacier::ZLNKWHANDS* m_pCurrentSpeaker;              // 0x38
        Glacier::ZRTString m_FirstRoleSuffix;               // 0x3C
        Glacier::ZRTString m_SecondRoleSuffix;              // 0x40
        Glacier::ZRTString m_DialogBaseName;                // 0x44
        int m_iNextLine;                                   // 0x48
        float m_fAdvanceDelay;                             // 0x4C
        Glacier::SREF m_rDialogSound;                       // 0x50
        uint16_t m_lDialogFlags;                           // 0x54
        RE_ADD_PADDING(2);
        Glacier::ZVector3 m_vHMPositionBeforeDialog;        // 0x58
        Glacier::ZMSGID m_msgDialogPlaying;                // 0x64
        RE_ADD_PADDING(2);
        Glacier::ZREF m_rEndNotifyTarget;                   // 0x68
        Glacier::ZMSGID m_msgEndNotify;                    // 0x6C
        RE_ADD_PADDING(2);
        Glacier::ZStackArray<200, SpeechHistoryEntry> m_SpeechHistory; // 0x70
    };

    RE_VERIFY_SIZE(ZHM3DialogControl::SpeechHistoryEntry, 0x8);
    RE_VERIFY_OFFSET(ZHM3DialogControl::SpeechHistoryEntry, m_lOriginalSound, 0x0);
    RE_VERIFY_OFFSET(ZHM3DialogControl::SpeechHistoryEntry, m_lLastPlayedTicks, 0x4);
    RE_VERIFY_SIZE(ZHM3DialogControl, 0x6B4);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_pFirstActor, 0x30);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_pSecondActor, 0x34);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_pCurrentSpeaker, 0x38);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_FirstRoleSuffix, 0x3C);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_SecondRoleSuffix, 0x40);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_DialogBaseName, 0x44);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_iNextLine, 0x48);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_fAdvanceDelay, 0x4C);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_rDialogSound, 0x50);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_lDialogFlags, 0x54);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_vHMPositionBeforeDialog, 0x58);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_msgDialogPlaying, 0x64);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_rEndNotifyTarget, 0x68);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_msgEndNotify, 0x6C);
    RE_VERIFY_OFFSET(ZHM3DialogControl, m_SpeechHistory, 0x70);
}
