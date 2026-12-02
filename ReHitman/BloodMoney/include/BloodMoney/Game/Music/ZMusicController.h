#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Audio/ZMusicControllerBase.h>

namespace Audio::Definitions::Project::Music
{
    // PC Local Type 336; enumerators vary by project/platform.
    enum EType : int32_t;
    static_assert(sizeof(EType) == 4);
}

namespace Hitman
{
    struct SPlayListEntry
    {
        float m_fVolume;
        float m_fFadeIn;
        float m_fFadeOut;
        uint32_t m_lFlags;
        float m_fPreemptTime;
        int32_t m_lPlayTimes;
        float m_fMixTarget;
        float m_fMixTime;
        float m_fDelay;
        float m_fStartTime;
        float m_fSaveTime;
        float m_fPauseTime;
        uint16_t m_lLoops;
        RE_ADD_PADDING(2);
        Audio::Definitions::Project::Music::EType m_eMusic;
        int8_t m_lPriority;
        RE_ADD_PADDING(3);

        void Exchange(Glacier::ISerializerStream& stream);
    };

    struct SMusic
    {
        int32_t m_lWaveIdx;
        int32_t m_lTimesPlayed;
        float m_fLastPlayed;
        float m_fLastPauseTime;
        Audio::Definitions::Project::Music::EType m_eMusic;
        bool m_bPlaying;
        RE_ADD_PADDING(3);
        float m_fStartOffsets[10];
        void Exchange(Glacier::ISerializerStream& stream);
    };

    struct SLocationTimeout
    {
        Glacier::TIMETYPE m_fEnterTime;
        bool m_bActive;
        RE_ADD_PADDING(3);
        float m_fFadeInTime;
        float m_fFadeInVolume;
        float m_fThreshold;
        float m_fTimeout;
        int32_t m_lEnterRoomId;
        int32_t m_Music;
        void Exchange(Glacier::ISerializerStream& stream);
    };

    RE_VERIFY_SIZE(SMusic, 0x40);
    RE_VERIFY_SIZE(SLocationTimeout, 0x20);
    RE_VERIFY_SIZE(SPlayListEntry, 0x3C);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fVolume, 0x00);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fFadeIn, 0x04);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fFadeOut, 0x08);
    RE_VERIFY_OFFSET(SPlayListEntry, m_lFlags, 0x0C);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fPreemptTime, 0x10);
    RE_VERIFY_OFFSET(SPlayListEntry, m_lPlayTimes, 0x14);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fMixTarget, 0x18);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fMixTime, 0x1C);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fDelay, 0x20);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fStartTime, 0x24);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fSaveTime, 0x28);
    RE_VERIFY_OFFSET(SPlayListEntry, m_fPauseTime, 0x2C);
    RE_VERIFY_OFFSET(SPlayListEntry, m_lLoops, 0x30);
    RE_VERIFY_OFFSET(SPlayListEntry, m_eMusic, 0x34);
    RE_VERIFY_OFFSET(SPlayListEntry, m_lPriority, 0x38);

    class ZMusicController : public Glacier::ZMusicControllerBase
    {
    public:
        static constexpr size_t kMaxPlayListEntries = 12;
        static constexpr size_t kMusicCount = 63;
        static constexpr size_t k3DMusicChannels = 3;

        void SetLocation(Glacier::ZREF ref, bool forced) override;

        ZMusicController();
        ~ZMusicController();
        void LoadSave(Glacier::ISerializerStream& stream);
        void ClearAllLists();
        void ResetActionList();
        void ClearPlayList(int list);
        SPlayListEntry* AddToPlayList(int list, int music, uint8_t priority, float fadeIn, float fadeOut, float delay);
        SPlayListEntry* AddSilenceToPlayList(int list, float duration);
        bool TryKeepLocationMusic(int& response);
        void Initialize(Glacier::ZSDOwner& sounds, Glacier::ZGEOM* owner);
        void AddSound(Glacier::ZSDOwner& sounds, int index);
        void SetMusicMarker(int marker, float time, int music);
        void Command(Glacier::ZMSGID message, void* data);
        void Update();
        bool ActionEnd();
        void ActionBegin();
        void SetDucking(int operation);
        void LocationSelect(Glacier::ZREF location);
        void StopCurrentMusic(float fade);
        int GetMusicFromSound(int sound) const;
        bool FadeVolume(float target, float fadeIn, float fadeOut, float delta);
        void SetCurrentFade(float fade);
        void StallLocation(float duration);
        bool Stop3DMusic(float fade);
        bool Resume3DMusic(float fade);
        int TimesPlayed(int music) const;
        float Duration(int music) const;
        void SetVolume(float volume, float fade);
        int SelectLocationMusic(int music, uint8_t priority, float fadeIn, float fadeOut);
        bool FadeParameter(float target, float interval);
        void Update3DSources();
        void Register3DMusicObject(Glacier::ZREF object, unsigned channel);
        Glacier::ZSoundObject* Start3DMusicObject(unsigned channel, float fade, float wait, float offset);
        bool Stop3DMusicObject(unsigned channel, float fade);
        void Begin3DMusicObject(unsigned channel);
        void End3DMusicObject(unsigned channel);
        Glacier::ZSoundObject* Get3DMusicObjectSound(unsigned channel) const;
        bool HasBegun3DMusicObject(unsigned channel) const;
        bool Is3DMusicObjectPlaying(unsigned channel) const;
        bool IsAny3DMusicObjectPlaying() const;
        void StopInactive3DMusicObjects();
        void ExitActionModeAtOnce();
        bool Fade();
        bool ControlMix();
        void StopMusic();
        void StartMusic();
        SPlayListEntry* PeekNextEntry();
        bool GetNextEntry();
        bool CanPreempt(const SPlayListEntry* entry) const;
        float CurrentElapsed() const;
        float GetMusicStartOffset(float time, int music) const;
        SPlayListEntry* EventMusic(int music, int8_t priority);

        Glacier::REFTAB32 m_rtExternalSources; // +0x04
        Glacier::REFTAB32 m_rtMusicStartReceivers; // +0xB0
        Glacier::ZMSGID m_msgStarted; // +0x15C
        Glacier::ZMSGID m_msgStopped; // +0x15E
        Glacier::SREF m_rMusic; // +0x160
        Glacier::SREF m_rAlienSource; // +0x164
        Audio::Definitions::Project::Music::EType m_lAlienResourceEnum; // +0x168
        bool m_bDeleteSourceObject; // +0x16C
        RE_ADD_PADDING(3);
        int32_t m_eControllerState; // +0x170
        int32_t m_eFadeState; // +0x174
        int32_t m_lLocation; // +0x178
        int32_t m_lPreIdleLocation; // +0x17C
        Audio::Definitions::Project::Music::EType m_lPreIdleLocationMusic; // +0x180
        Glacier::ZGEOM* m_pTrackObject; // +0x184
        Glacier::ZMSGID m_msgDialog; // +0x188
        bool m_bPlaying; // +0x18A
        bool m_bLocationPreventsAction; // +0x18B
        Glacier::TIMETYPE m_fEnterLocationTime; // +0x18C
        float m_fActionTime; // +0x190
        float m_fAdditionalActionTime; // +0x194
        int32_t m_lMode; // +0x198
        Glacier::TIMETYPE m_fActionExitTime; // +0x19C
        Glacier::TIMETYPE m_fCurrentMusicStartTime; // +0x1A0
        bool m_bExitAction; // +0x1A4
        bool m_bFadeOutDelete; // +0x1A5
        bool m_bTerminated; // +0x1A6
        bool m_bPlaylistUpdatesBlocked; // +0x1A7, PC Update early-return gate
        bool m_bLocationChanged; // +0x1A8
        bool m_bChangeMusicPending; // +0x1A9
        bool m_bInitialized; // +0x1AA, PC Initialize/Command/Update
        bool m_bLoopIdleList; // +0x1AB
        bool m_bLoopLocationList; // +0x1AC
        bool m_bLoopActionList; // +0x1AD
        RE_ADD_PADDING(2);
        int32_t m_lCurrentLocationId; // +0x1B0
        int32_t m_lPreviousLocationId; // +0x1B4
        int32_t m_lActionEntries; // +0x1B8
        int32_t m_lLocationEntries; // +0x1BC
        int32_t m_lIdleEntries; // +0x1C0
        int32_t m_lActionPlayIndex; // +0x1C4
        int32_t m_lLocationPlayIndex; // +0x1C8
        int32_t m_lIdlePlayIndex; // +0x1CC
        bool m_bIdleListEnabled; // +0x1D0
        RE_ADD_PADDING(3);
        float m_fMaxIdleTime; // +0x1D4
        float m_fIdleTime; // +0x1D8
        bool m_bLocationStall; // +0x1DC
        RE_ADD_PADDING(3);
        Glacier::TIMETYPE m_fLocationStall; // +0x1E0
        Glacier::TIMETYPE m_fSilenceStartTime; // +0x1E4
        Glacier::ZREF m_rNotifyTarget; // +0x1E8
        Glacier::ZREF m_rStartReceiver; // +0x1EC
        Glacier::ZMSGID m_msgMusicStart; // +0x1F0
        RE_ADD_PADDING(2);
        float m_fMixAdd; // +0x1F4
        float m_fMixTarget; // +0x1F8
        float m_fCurrentMix; // +0x1FC
        float m_fCurrentVolume; // +0x200
        float m_fVolumeAdd; // +0x204
        float m_fCutsequenceVolume; // +0x208
        float m_fVolumeBackup; // +0x20C
        float m_fTargetVolume; // +0x210
        bool m_bTransition; // +0x214
        bool m_bInCutsequence; // +0x215
        RE_ADD_PADDING(2);
        int32_t m_lDialogCode; // +0x218
        SPlayListEntry m_LocationList[kMaxPlayListEntries]; // +0x21C
        SPlayListEntry m_ActionList[kMaxPlayListEntries]; // +0x4EC
        SPlayListEntry m_IdleList[kMaxPlayListEntries]; // +0x7BC
        SMusic m_Music[kMusicCount]; // +0xA8C
        SPlayListEntry m_DummyEntry; // +0x1A4C
        SPlayListEntry m_CurrentMusic; // +0x1A88
        SPlayListEntry m_EventQueue; // +0x1AC4
        Audio::Definitions::Project::Music::EType m_PreviousMusicId; // +0x1B00
        bool m_bQueuedEvent; // +0x1B04
        bool m_bUseGeneralRules; // +0x1B05
        RE_ADD_PADDING(2);
        float m_LocationMusicBeforeEvent[kMusicCount]; // +0x1B08
        SLocationTimeout m_LocationTimeout; // +0x1C04
        bool m_bLocationTimeOutCancelled; // +0x1C24
        RE_ADD_PADDING(3);
        int (*m_onAction)(ZMusicController*, SPlayListEntry*); // +0x1C28
        int (*m_onLocation)(ZMusicController*, Glacier::ZREF); // +0x1C2C
        int (*m_onBeforeLocation)(ZMusicController*, int); // +0x1C30
        int (*m_onAmbient)(ZMusicController*); // +0x1C34
        int (*m_onStart)(ZMusicController*, SPlayListEntry*, int); // +0x1C38
        int (*m_onStop)(ZMusicController*, int); // +0x1C3C
        int (*m_on3DStopped)(ZMusicController*, int); // +0x1C40
        bool m_bActionFadeout; // +0x1C44
        bool m_bAreaControlled; // +0x1C45
        RE_ADD_PADDING(2);
        int32_t m_lNewLocationId; // +0x1C48
        int32_t m_lRoomLocationId; // +0x1C4C
        bool m_bEnabled; // +0x1C50, !DisableMusic option
        RE_ADD_PADDING(3);
        Glacier::ZREF m_r3DMusic; // +0x1C54
        Glacier::ZREF m_r3DMusicObjects[k3DMusicChannels]; // +0x1C58
        Glacier::SREF m_r3DMusicSounds[k3DMusicChannels]; // +0x1C64, PC SRefToPtr inputs
        float m_f3DMusicStartTimes[k3DMusicChannels]; // +0x1C70
        bool m_b3DMusicStarted[k3DMusicChannels]; // +0x1C7C
        RE_ADD_PADDING(1);
        int32_t m_lPending3DMusicTransition; // +0x1C80, M11 stop-callback transition selector
        bool m_b3DStopNotified[k3DMusicChannels]; // +0x1C84, PC one-shot stop-notification latch
        bool m_bEventCalled; // +0x1C87
    };

    RE_VERIFY_SIZE(ZMusicController, 0x1C88);
    RE_VERIFY_OFFSET(ZMusicController, m_rtExternalSources, 0x04);
    RE_VERIFY_OFFSET(ZMusicController, m_rtMusicStartReceivers, 0xB0);
    RE_VERIFY_OFFSET(ZMusicController, m_msgStarted, 0x15C);
    RE_VERIFY_OFFSET(ZMusicController, m_msgStopped, 0x15E);
    RE_VERIFY_OFFSET(ZMusicController, m_rMusic, 0x160);
    RE_VERIFY_OFFSET(ZMusicController, m_lAlienResourceEnum, 0x168);
    RE_VERIFY_OFFSET(ZMusicController, m_pTrackObject, 0x184);
    RE_VERIFY_OFFSET(ZMusicController, m_msgDialog, 0x188);
    RE_VERIFY_OFFSET(ZMusicController, m_fAdditionalActionTime, 0x194);
    RE_VERIFY_OFFSET(ZMusicController, m_fActionExitTime, 0x19C);
    RE_VERIFY_OFFSET(ZMusicController, m_lCurrentLocationId, 0x1B0);
    RE_VERIFY_OFFSET(ZMusicController, m_msgMusicStart, 0x1F0);
    RE_VERIFY_OFFSET(ZMusicController, m_LocationList, 0x21C);
    RE_VERIFY_OFFSET(ZMusicController, m_ActionList, 0x4EC);
    RE_VERIFY_OFFSET(ZMusicController, m_IdleList, 0x7BC);
    RE_VERIFY_OFFSET(ZMusicController, m_Music, 0xA8C);
    RE_VERIFY_OFFSET(ZMusicController, m_DummyEntry, 0x1A4C);
    RE_VERIFY_OFFSET(ZMusicController, m_CurrentMusic, 0x1A88);
    RE_VERIFY_OFFSET(ZMusicController, m_EventQueue, 0x1AC4);
    RE_VERIFY_OFFSET(ZMusicController, m_PreviousMusicId, 0x1B00);
    RE_VERIFY_OFFSET(ZMusicController, m_LocationMusicBeforeEvent, 0x1B08);
    RE_VERIFY_OFFSET(ZMusicController, m_LocationTimeout, 0x1C04);
    RE_VERIFY_OFFSET(ZMusicController, m_onAction, 0x1C28);
    RE_VERIFY_OFFSET(ZMusicController, m_on3DStopped, 0x1C40);
    RE_VERIFY_OFFSET(ZMusicController, m_bEnabled, 0x1C50);
    RE_VERIFY_OFFSET(ZMusicController, m_r3DMusicObjects, 0x1C58);
    RE_VERIFY_OFFSET(ZMusicController, m_r3DMusicSounds, 0x1C64);
    RE_VERIFY_OFFSET(ZMusicController, m_f3DMusicStartTimes, 0x1C70);
    RE_VERIFY_OFFSET(ZMusicController, m_b3DMusicStarted, 0x1C7C);
    RE_VERIFY_OFFSET(ZMusicController, m_lPending3DMusicTransition, 0x1C80);
    RE_VERIFY_OFFSET(ZMusicController, m_b3DStopNotified, 0x1C84);
    RE_VERIFY_OFFSET(ZMusicController, m_bEventCalled, 0x1C87);
}
