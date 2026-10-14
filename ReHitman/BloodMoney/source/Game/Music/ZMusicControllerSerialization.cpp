#include <BloodMoney/Game/Music/ZMusicController.h>
#include <type_traits>

namespace Hitman
{
    void SPlayListEntry::Exchange(Glacier::ISerializerStream& stream)
    {
        const auto token = Glacier::ZToken::Void;
        stream.Exchange(token, m_fVolume);
        stream.Exchange(token, m_fFadeIn);
        stream.Exchange(token, m_fFadeOut);
        stream.Exchange(token, m_lFlags);
        stream.Exchange(token, m_fPreemptTime);
        stream.Exchange(token, m_lPlayTimes);
        stream.Exchange(token, m_fMixTarget);
        stream.Exchange(token, m_fMixTime);
        // Both PC 0x6CB570 and the PS2 Exchange omit m_fDelay.
        stream.Exchange(token, m_fStartTime);
        stream.Exchange(token, m_fSaveTime);
        stream.Exchange(token, m_fPauseTime);
        stream.Exchange(token, m_lLoops);
        uint8_t music = static_cast<uint8_t>(m_eMusic);
        stream.Exchange(token, music);
        m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(music);
        char priority = static_cast<char>(m_lPriority);
        stream.Exchange(token, priority);
        m_lPriority = static_cast<int8_t>(priority);
    }

    void SMusic::Exchange(Glacier::ISerializerStream& stream)
    {
        const auto token = Glacier::ZToken::Void;
        stream.Exchange(token, m_lWaveIdx);
        stream.Exchange(token, m_lTimesPlayed);
        stream.Exchange(token, m_fLastPlayed);
        stream.Exchange(token, m_fLastPauseTime);
        uint8_t music = static_cast<uint8_t>(m_eMusic);
        stream.Exchange(token, music);
        m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(music);
        stream.Exchange(token, m_bPlaying);
        stream.ExchangeArray(token, m_fStartOffsets, 10);
    }

    void SLocationTimeout::Exchange(Glacier::ISerializerStream& stream)
    {
        const auto token = Glacier::ZToken::Void;
        stream.Exchange(token, m_fEnterTime.secs);
        stream.Exchange(token, m_bActive);
        stream.Exchange(token, m_fFadeInTime);
        stream.Exchange(token, m_fFadeInVolume);
        stream.Exchange(token, m_fThreshold);
        stream.Exchange(token, m_fTimeout);
        stream.Exchange(token, m_lEnterRoomId);
        stream.Exchange(token, m_Music);
    }

    void ZMusicController::LoadSave(Glacier::ISerializerStream& stream)
    {
        // PC 0x6CB9C0: order and wire widths are significant, including repeated
        // queued-event state. No object-address arithmetic is used to exchange it.
        const auto token = Glacier::ZToken::Void;
        const auto exchangeU8 = [&](auto& field)
        {
            uint8_t value = static_cast<uint8_t>(field);
            stream.Exchange(token, value);
            field = static_cast<std::remove_reference_t<decltype(field)>>(value);
        };
        stream.Exchange(token, m_bInCutsequence);
        stream.Exchange(token, m_fCutsequenceVolume);
        stream.Exchange(token, m_fVolumeBackup);
        stream.Exchange(token, m_bTerminated);
        stream.Exchange(token, m_bTransition);
        stream.Exchange(token, m_fTargetVolume);
        stream.Exchange(token, m_bLocationTimeOutCancelled);
        stream.Exchange(token, m_bLocationPreventsAction);
        stream.Exchange(token, m_bPlaying);
        exchangeU8(m_lMode);
        m_CurrentMusic.Exchange(stream);
        m_EventQueue.Exchange(stream);
        m_LocationTimeout.Exchange(stream);
        stream.Exchange(token, m_bQueuedEvent);
        stream.Exchange(token, m_rMusic);
        stream.Exchange(token, m_fEnterLocationTime.secs);
        stream.Exchange(token, m_fActionTime);
        stream.Exchange(token, m_fAdditionalActionTime);
        stream.Exchange(token, m_fActionExitTime.secs);
        stream.Exchange(token, m_bExitAction);
        stream.Exchange(token, m_bFadeOutDelete);
        stream.Exchange(token, m_bLocationChanged);
        stream.Exchange(token, m_bChangeMusicPending);
        stream.Exchange(token, m_bLoopIdleList);
        stream.Exchange(token, m_bLoopLocationList);
        stream.Exchange(token, m_bLoopActionList);
        stream.Exchange(token, m_lCurrentLocationId);
        stream.Exchange(token, m_lPreviousLocationId);
        stream.Exchange(token, m_lActionEntries);
        stream.Exchange(token, m_lLocationEntries);
        stream.Exchange(token, m_lIdleEntries);
        stream.Exchange(token, m_lActionPlayIndex);
        stream.Exchange(token, m_lLocationPlayIndex);
        stream.Exchange(token, m_lIdlePlayIndex);
        stream.Exchange(token, m_bIdleListEnabled);
        stream.Exchange(token, m_fMaxIdleTime);
        stream.Exchange(token, m_fIdleTime);
        stream.Exchange(token, m_bLocationStall);
        stream.Exchange(token, m_fLocationStall.secs);
        stream.Exchange(token, m_fSilenceStartTime.secs);
        stream.Exchange(token, m_fCurrentVolume);
        stream.Exchange(token, m_fVolumeAdd);
        stream.Exchange(token, m_rNotifyTarget);
        exchangeU8(m_PreviousMusicId);
        stream.Exchange(token, m_bQueuedEvent);
        stream.Exchange(token, m_bActionFadeout);
        stream.Exchange(token, m_msgStopped);
        stream.Exchange(token, m_msgStarted);
        exchangeU8(m_eControllerState);
        exchangeU8(m_eFadeState);
        stream.Exchange(token, m_lLocation);
        stream.Exchange(token, m_fMixAdd);
        stream.Exchange(token, m_fMixTarget);
        stream.Exchange(token, m_fCurrentMix);
        stream.Exchange(token, m_msgDialog);
        stream.Exchange(token, m_lDialogCode);
        stream.Exchange(token, m_bUseGeneralRules);
        stream.Exchange(token, m_rAlienSource);
        int32_t alienMusic = static_cast<int32_t>(m_lAlienResourceEnum);
        stream.Exchange(token, alienMusic);
        m_lAlienResourceEnum = static_cast<Audio::Definitions::Project::Music::EType>(alienMusic);
        stream.Exchange(token, m_bDeleteSourceObject);
        stream.Exchange(token, m_rStartReceiver);
        stream.Exchange(token, m_msgMusicStart);
        stream.Exchange(token, m_r3DMusic);
        stream.Exchange(token, m_bEventCalled);
        stream.ExchangeArray("ExternalSources", &m_rtExternalSources, 1);
        for (auto& entry : m_LocationList) entry.Exchange(stream);
        for (auto& entry : m_ActionList) entry.Exchange(stream);
        for (auto& entry : m_IdleList) entry.Exchange(stream);
        for (auto& definition : m_Music) definition.Exchange(stream);
        // PC has three 3D-music channels, not PS2's four.
        stream.Exchange(token, m_f3DMusicStartTimes[0]);
        stream.Exchange(token, m_b3DMusicStarted[0]);
        stream.Exchange(token, m_r3DMusicSounds[0]);
        stream.Exchange(token, m_b3DStartNotified[0]);
        stream.Exchange(token, m_f3DMusicStartTimes[1]);
        stream.Exchange(token, m_b3DMusicStarted[1]);
        stream.Exchange(token, m_r3DMusicSounds[1]);
        stream.Exchange(token, m_b3DStartNotified[1]);
        stream.Exchange(token, m_f3DMusicStartTimes[2]);
        stream.Exchange(token, m_b3DMusicStarted[2]);
        stream.Exchange(token, m_r3DMusicSounds[2]);
        stream.Exchange(token, m_b3DStartNotified[2]);
    }
}
