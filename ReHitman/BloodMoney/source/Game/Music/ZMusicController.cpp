#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZDllSound.h>

#include <cmath>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        void ConstructEntry(SPlayListEntry& entry)
        {
            entry.m_fVolume = entry.m_fFadeIn = entry.m_fFadeOut = 0.0f;
            entry.m_lFlags = 0;
            entry.m_fPreemptTime = 0.0f;
            entry.m_lPlayTimes = 0;
            entry.m_fMixTarget = entry.m_fMixTime = 0.0f;
            entry.m_fDelay = 0.0f;
            entry.m_fStartTime = entry.m_fSaveTime = entry.m_fPauseTime = 0.0f;
            entry.m_lLoops = 0;
            entry.m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(0);
            entry.m_lPriority = 0;
        }
    }

    ZMusicController::ZMusicController()
    {
        // PC 0x6CD8F0. Do not blanket-zero the object: the two embedded
        // REFTAB32 objects are already constructed and own their block links.
        m_fEnterLocationTime.secs = m_fActionExitTime.secs = m_fCurrentMusicStartTime.secs = m_fLocationStall.secs = m_fSilenceStartTime.secs = 0;
        for (auto& entry : m_LocationList) ConstructEntry(entry);
        for (auto& entry : m_ActionList) ConstructEntry(entry);
        for (auto& entry : m_IdleList) ConstructEntry(entry);
        ConstructEntry(m_DummyEntry);
        ConstructEntry(m_CurrentMusic);
        ConstructEntry(m_EventQueue);
        m_bUseGeneralRules = 1;
        m_LocationTimeout.m_fEnterTime.secs = 0;
        m_onAction = nullptr;
        m_r3DMusic = 0;
        m_bEventCalled = 0;
        std::memset(m_LocationMusicBeforeEvent, 0, sizeof(m_LocationMusicBeforeEvent));
        m_onLocation = nullptr;
        m_onBeforeLocation = nullptr;
        m_onAmbient = nullptr;
        m_onStart = nullptr;
        m_onStop = nullptr;
        m_on3DStarted = nullptr;
        m_bPlaying = 0;
        m_eControllerState = 0;
        m_rMusic = m_rAlienSource = 0;
        m_lAlienResourceEnum = static_cast<Audio::Definitions::Project::Music::EType>(0);
        m_lLocation = m_lRoomLocationId = 0;
        m_bAreaControlled = 0;
        m_lActionEntries = m_lLocationEntries = m_lIdleEntries = m_lActionPlayIndex = m_lLocationPlayIndex = m_lIdlePlayIndex = 0;
        m_lCurrentLocationId = m_lPreviousLocationId = 0;
        m_bLocationChanged = m_bChangeMusicPending = 0;
        m_lMode = m_fActionExitTime.secs = 0;
        m_bExitAction = m_bFadeOutDelete = 0;
        m_PreviousMusicId = static_cast<Audio::Definitions::Project::Music::EType>(63);
        m_fActionTime = 10.0f;
        m_fAdditionalActionTime = 0.0f;
        m_pTrackObject = nullptr;
        m_fSilenceStartTime.secs = 0;
        m_bInitialized = 0;
        m_bLocationStall = 0;
        m_fIdleTime = 0;
        m_bIdleListEnabled = 0;
        m_fMaxIdleTime = 2.0f;
        std::memset(&m_CurrentMusic, 0, sizeof(m_CurrentMusic));
        ClearAllLists();
        m_CurrentMusic.m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(0);
        m_bQueuedEvent = 0;
        m_bLoopIdleList = 1;
        m_bLoopActionList = m_bLoopLocationList = m_bActionFadeout = m_LocationTimeout.m_bActive = m_bLocationPreventsAction = 0;
        m_bTransition = 0;
        m_fTargetVolume = 0;
        m_bLocationTimeOutCancelled = 0;
        m_fCurrentVolume = 0;
        m_bTerminated = 0;
        m_fCutsequenceVolume = 25.0f;
        m_fVolumeBackup = 0;
        m_bInCutsequence = 0;
        m_lDialogCode = 0;
        m_fMixAdd = m_fMixTarget = m_fCurrentMix = 0;
        m_bPlaylistUpdatesBlocked = 0;
        m_bEnabled = !Glacier::ZSysInterface::GetOption("DisableMusic", nullptr);
        m_bDeleteSourceObject = 1;
        m_rStartReceiver = 0;
        m_msgMusicStart = 0;
        m_r3DMusicObjects[0] = m_r3DMusicObjects[1] = m_r3DMusicObjects[2] = 0;
        m_r3DMusicSounds[0] = m_r3DMusicSounds[1] = m_r3DMusicSounds[2] = 0;
        m_f3DMusicStartTimes[0] = m_f3DMusicStartTimes[1] = m_f3DMusicStartTimes[2] = 0;
        for (auto& started : m_b3DMusicStarted) started = false;
        m_b3DStartNotified[0] = m_b3DStartNotified[1] = m_b3DStartNotified[2] = 1;
    }

    ZMusicController::~ZMusicController() = default;

    void ZMusicController::ClearAllLists()
    {
        m_lLocationEntries = m_lLocationPlayIndex = 0;
        std::memset(m_LocationList, 0, sizeof(m_LocationList));
        std::memset(m_ActionList, 0, sizeof(m_ActionList));
        std::memset(&m_EventQueue, 0, sizeof(m_EventQueue));
        std::memset(m_IdleList, 0, sizeof(m_IdleList));
        if (!m_CurrentMusic.m_eMusic)
        {
            m_fSilenceStartTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
            m_eControllerState = 0;
        }
    }

    void ZMusicController::ResetActionList()
    {
        m_lActionEntries = m_lActionPlayIndex = 0;
    }

    void ZMusicController::ClearPlayList(int list)
    {
        switch (list)
        {
        case 0:
            m_lLocationEntries = m_lLocationPlayIndex = 0;
            std::memset(m_LocationList, 0, sizeof(m_LocationList));
            break;
        case 1: std::memset(m_ActionList, 0, sizeof(m_ActionList)); break;
        case 2: std::memset(&m_EventQueue, 0, sizeof(m_EventQueue)); break;
        case 3: std::memset(m_IdleList, 0, sizeof(m_IdleList)); break;
        default: break;
        }
        if (!m_CurrentMusic.m_eMusic)
        {
            m_fSilenceStartTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
            m_eControllerState = 0;
        }
    }

    SPlayListEntry* ZMusicController::AddToPlayList(int list, int music, uint8_t priority,
                                                 float fadeIn, float fadeOut, float delay)
    {
        SPlayListEntry* entries;
        int index;
        switch (list)
        {
        case 0: index = m_lLocationEntries++; entries = m_LocationList; break;
        case 1:
            if (m_bLocationPreventsAction) return nullptr;
            index = m_lActionEntries++; entries = m_ActionList; break;
        case 2:
            if (m_bPlaying && (m_CurrentMusic.m_lFlags & 0x20000000u))
            {
                if (static_cast<int>(priority) <= static_cast<int>(m_EventQueue.m_lPriority)) return nullptr;
                StopCurrentMusic(3.0f);
            }
            m_bQueuedEvent = 1;
            m_bLocationStall = 1;
            index = 0; entries = &m_EventQueue; break;
        case 3:
            if (m_bLocationPreventsAction) return nullptr;
            index = m_lIdleEntries++; entries = m_IdleList; priority = 0; break;
        default: return &m_DummyEntry;
        }
        // PC checks >12, not >=12. Preserve that boundary rather than adding
        // a capacity policy that changes the shipped controller behavior.
        if (index > 12) return &m_DummyEntry;
        auto* entry = &entries[index];
        std::memset(entry, 0, sizeof(*entry));
        entry->m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(music);
        entry->m_fFadeIn = fadeIn;
        entry->m_fFadeOut = fadeOut;
        entry->m_fVolume = 100.0f;
        entry->m_fDelay = delay;
        entry->m_lPriority = static_cast<int8_t>(priority);
        const uint32_t category[] = {0x40000000u, 0x10000000u, 0x20000000u, 0x80000000u};
        entry->m_lFlags = category[list] | 0x20000u;
        return entry;
    }

    // PC 0x6CE700: Update uses the zero-music entry's volume slot as its duration.
    SPlayListEntry* ZMusicController::AddSilenceToPlayList(int list, float duration)
    {
        auto* entry = AddToPlayList(list, 0, 0, 0.0f, 2.0f, 0.0f);
        if (entry)
        {
            entry->m_fFadeIn = 0.0f;
            entry->m_fFadeOut = 0.0f;
            entry->m_fVolume = duration;
            entry->m_lFlags = 0;
        }
        return entry;
    }

    // PC 0x6CB280, including the progress calculation at 0x6CACA0.
    bool ZMusicController::TryKeepLocationMusic(int& response)
    {
        if (m_CurrentMusic.m_eMusic && m_lMode == 0 && m_bPlaying
            && !(m_CurrentMusic.m_lFlags & 0x20000000u))
        {
            const auto elapsedTicks = static_cast<int32_t>(
                Glacier::g_pSysInterface->FrameTime.secs - m_fCurrentMusicStartTime.secs);
            const double elapsed = static_cast<double>(elapsedTicks) * (1.0 / 1024.0);
            auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(m_rMusic);
            const double remaining = sound ? sound->GetTimeLeft() : 0.0;
            if (!(elapsed * 100.0 / (elapsed + remaining) >= 75.0))
            {
                response = 2;
                return true;
            }
        }
        ClearPlayList(0);
        return false;
    }

    void ZMusicController::Initialize(Glacier::ZSDOwner&, Glacier::ZGEOM* owner)
    {
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        const auto started = engine->RegisterZMsg("MSG_SOUNDNOTIFYSTARTED", 0, __FILE__, __LINE__);
        const auto stopped = engine->RegisterZMsg("MSG_SOUNDNOTIFYSTOPPED", 0, __FILE__, __LINE__);
        m_msgStarted = started;
        m_msgStopped = stopped;
        const auto dialog = engine->RegisterZMsg("MSG_DIALOGPLAYING", 0, __FILE__, __LINE__);
        m_msgDialog = dialog;
        m_pTrackObject = owner;
        m_bInitialized = 1;
        std::memset(m_Music, 0, sizeof(m_Music));
    }

    void ZMusicController::AddSound(Glacier::ZSDOwner& sounds, int index)
    {
        if (!Glacier::g_pSysInterface->m_pSoundDll || !m_bEnabled)
            return;
        auto& definition = m_Music[index];
        definition.m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(index);
        definition.m_lWaveIdx = sounds.GetSoundFromEnumIndex(static_cast<uint8_t>(index));
        definition.m_lTimesPlayed = 0;
        definition.m_fLastPlayed = definition.m_fLastPauseTime = 0.0f;
    }

    int ZMusicController::GetMusicFromSound(int sound) const
    {
        for (const auto& definition : m_Music)
            if (definition.m_lWaveIdx == sound) return static_cast<int>(definition.m_eMusic);
        return 0;
    }

    bool ZMusicController::ActionEnd()
    {
        if (m_lMode != 1 || m_bExitAction) return false;
        m_fActionExitTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
        m_bExitAction = 1;
        return true;
    }

    void ZMusicController::SetLocation(Glacier::ZREF location, bool forced)
    {
        LocationSelect(forced ? location : static_cast<Glacier::ZREF>(m_lRoomLocationId));
        m_bAreaControlled = forced;
    }

    void ZMusicController::SetMusicMarker(int marker, float time, int music)
    {
        float duration = 0.0f;
        if (Glacier::g_pSysInterface->m_pSoundDll)
            duration = static_cast<Glacier::ZDllSound*>(Glacier::g_pSysInterface->m_pSoundDll)->GetWaveDuration(m_Music[music].m_lWaveIdx);
        if (duration >= time)
            m_Music[music].m_fStartOffsets[marker] = time;
    }

    bool ZMusicController::FadeVolume(float target, float fadeIn, float fadeOut, float)
    {
        m_fTargetVolume = target;
        if (fadeIn == 0.0f) fadeIn = 1.0f;
        if (fadeOut == 0.0f) fadeOut = 1.0f;
        const float difference = std::fabs(m_fCurrentVolume - target);
        if (m_fCurrentVolume < target)
        {
            m_eFadeState = 0;
            m_fVolumeAdd = difference / fadeIn;
            return true;
        }
        if (m_fCurrentVolume > target)
        {
            m_eFadeState = 1;
            m_fVolumeAdd = -difference / fadeOut;
            return true;
        }
        m_eFadeState = 2;
        return false;
    }

    bool ZMusicController::FadeParameter(float target, float interval)
    {
        m_fMixTarget = target;
        if (interval == 0.0f) interval = 1.0f;
        m_fMixAdd = (target - m_fCurrentMix) / interval;
        return m_fMixAdd != 0.0f;
    }

    void ZMusicController::SetCurrentFade(float fade)
    {
        auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(static_cast<Glacier::SREF>(m_rMusic));
        if (sound && sound->GetTimeLeft() < fade)
            fade = sound->GetTimeLeft();
        m_CurrentMusic.m_fFadeOut = fade > 0.0f ? fade : 0.0f;
    }

    void ZMusicController::StopCurrentMusic(float fade)
    {
        if (fade > 0.0f)
            FadeVolume(0.0f, 0.0f, fade, m_CurrentMusic.m_fVolume);
        m_bTerminated = 1;
    }

    void ZMusicController::ActionBegin()
    {
        if (m_bLocationPreventsAction) return;
        if (m_lMode == 1)
        {
            m_bExitAction = 0;
            m_bActionFadeout = 0;
            return;
        }
        m_lIdlePlayIndex = 0;
        SetCurrentFade(0.40000001f);
        m_bChangeMusicPending = 1;
        m_LocationTimeout.m_bActive = 0;
        m_lMode = 1;
    }

    void ZMusicController::SetDucking(int operation)
    {
        if (m_lDialogCode == 0 && (operation == 2 || operation == 4)) return;
        if (operation == 1 || operation == 3)
        {
            if (m_bInCutsequence) return;
            m_lDialogCode = operation;
            m_bInCutsequence = 1;
            if (m_fCurrentVolume <= m_fCutsequenceVolume)
                m_fVolumeBackup = 0.0f;
            else
            {
                m_fVolumeBackup = m_fTargetVolume;
                FadeVolume(m_CurrentMusic.m_fVolume * 0.5f, 0.80000001f, 0.80000001f,
                           m_CurrentMusic.m_fVolume);
            }
            return;
        }
        if (!m_bInCutsequence) return;
        if ((operation == 2 && m_lDialogCode != 1) || (operation == 4 && m_lDialogCode != 3)) return;
        m_bInCutsequence = 0;
        FadeVolume(m_fVolumeBackup, 2.0f, 2.0f, m_CurrentMusic.m_fVolume);
        m_lDialogCode = 0;
    }

    void ZMusicController::Command(Glacier::ZMSGID message, void* data)
    {
        if (!m_bInitialized) return;
        const auto started = m_msgStarted;
        const auto stopped = m_msgStopped;
        const auto dialog = m_msgDialog;
        if (message == stopped)
        {
            const auto* notification = static_cast<const Glacier::SSndMsg*>(data);
            if (!notification || notification->rObject != static_cast<Glacier::ZREF>(m_rMusic) || !m_rMusic) return;
            m_bPlaying = m_LocationTimeout.m_bActive = m_bActionFadeout = 0;
            const int music = GetMusicFromSound(static_cast<int>(notification->rSound));
            if (m_onStop) m_onStop(this, music);
            if (music == m_CurrentMusic.m_eMusic)
            {
                SPlayListEntry* entry = nullptr;
                if (m_lMode == 0 && m_lLocationPlayIndex) entry = &m_LocationList[m_lLocationPlayIndex - 1];
                if (m_lMode == 3 && m_lIdlePlayIndex) entry = &m_IdleList[m_lIdlePlayIndex - 1];
                if (entry)
                {
                    std::memset(entry, 0, sizeof(*entry));
                    if (!m_CurrentMusic.m_eMusic)
                        m_fSilenceStartTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
                }
            }
            m_eControllerState = 0;
        }
        else if (message != started && message == dialog)
        {
            if (data == reinterpret_cast<void*>(1)) SetDucking(1);
            else if (m_lDialogCode == 1 && m_bInCutsequence) SetDucking(2);
        }
    }

    void ZMusicController::LocationSelect(Glacier::ZREF location)
    {
        if (location == static_cast<Glacier::ZREF>(m_lCurrentLocationId)) return;
        m_lNewLocationId = static_cast<int>(location);
        if (m_onBeforeLocation) m_onBeforeLocation(this, m_lCurrentLocationId);
        if (!m_onLocation) return;
        SPlayListEntry previous[12];
        std::memcpy(previous, m_LocationList, sizeof(previous));
        const int count = m_lLocationEntries;
        const int selected = m_lLocationPlayIndex;
        const int previousLocation = m_lPreviousLocationId;
        m_lLocationEntries = m_lLocationPlayIndex = 0;
        m_lPreviousLocationId = m_lCurrentLocationId;
        switch (m_onLocation(this, location))
        {
        case 0:
            m_bLocationChanged = 1;
            m_fEnterLocationTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
            m_lCurrentLocationId = static_cast<int>(location);
            m_lIdlePlayIndex = 0;
            if (m_lMode == 3) m_lMode = 0;
            break;
        case 1:
            m_lPreviousLocationId = previousLocation;
            std::memcpy(m_LocationList, previous, sizeof(previous));
            m_lLocationPlayIndex = selected;
            m_lLocationEntries = count;
            break;
        case 2:
            std::memcpy(m_LocationList, previous, sizeof(previous));
            m_lLocationPlayIndex = selected;
            m_lCurrentLocationId = static_cast<int>(location);
            m_lLocationEntries = count;
            break;
        case 3: m_lCurrentLocationId = static_cast<int>(location); break;
        default: break;
        }
    }
}
