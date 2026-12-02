#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/System/ZSysInterface.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZSoundObject* Sound(Glacier::SREF ref)
        {
            return Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(ref);
        }
        void SetStartOffset(Glacier::ZSoundObject* sound, float offset)
        {
            // PC's misleadingly named fast_mod is a sound-object operation.
            const auto* wave = sound->GetWave();
            sound->SetStartOffset(wave && wave->m_fDuration > 0.0f ? std::fmod(offset, wave->m_fDuration) : 0.0f);
            sound->SetTimeLeft(sound->GetTimeLeft() - offset);
        }
        void SetSoundVolume(Glacier::ZSoundObject* sound, float volume)
        {
            sound->SetVolumeAttenuation((std::clamp)(volume, 0.0f, 1.0f));
        }
        void SetMix(Glacier::ZSoundObject* sound, float mix)
        {
            // PC 0x6CA5C0 clamps before converting to the signed 7-bit parameter.
            sound->SetLowpassCross(mix >= 0.0f ? (std::min)(mix, 1.0f) : 0.0f);
        }
    }

    float ZMusicController::Duration(int music) const
    {
        // PC 0x6CB110.
        auto* sound = Glacier::g_pSysInterface->m_pSoundDll;
        return sound ? static_cast<Glacier::ZDllSound*>(sound)->GetWaveDuration(m_Music[music].m_lWaveIdx) : 0.0f;
    }

    void ZMusicController::SetVolume(float volume, float fade)
    {
        // PC 0x6CAD70; the equal-volume path does not call FadeVolume.
        if (m_fCurrentVolume < volume) FadeVolume(volume, fade, 0.0f, m_fCurrentVolume);
        else if (m_fCurrentVolume > volume) FadeVolume(volume, 0.0f, fade, m_fCurrentVolume);
    }

    int ZMusicController::TimesPlayed(int music) const
    {
        return m_Music[music].m_lTimesPlayed;
    }

    void ZMusicController::StallLocation(float duration)
    {
        // PC 0x6CAC50.
        if (duration > 0.0f)
        {
            m_fLocationStall.secs = Glacier::g_pSysInterface->FrameTime.secs;
            m_fLocationStall.secs += static_cast<uint64_t>(duration * 1024.0);
            m_bLocationStall = true;
        }
    }

    namespace
    {
        void SetMusicEventsActive(Glacier::ZGEOM* geom, bool active)
        {
            if (!geom->ChkEvents()) return;
            auto* extra = geom->m_pExData;
            if (extra == reinterpret_cast<Glacier::ExGeomData*>(-2)) return;
            Glacier::ZGeomEventListBuffers::ValueRun run;
            auto& events = extra->_Events;
            events.InitValueRun(run);
            auto reference = events.GetValueFromValueRun(run);
            while (!run.m_bFin)
            {
                auto* event = Glacier::ZEventBuffer::Instance().ConvEventRefToPtr(reference);
                if (event)
                {
                    if (active) event->ActivateFrameUpdate(false);
                    else event->DeactivateFrameUpdate();
                }
                events.NextValueRun(run);
                reference = events.GetValueFromValueRun(run);
            }
        }
    }

    bool ZMusicController::Stop3DMusic(float fade)
    {
        // PC 0x6CB150.
        auto* geom = Glacier::ZGEOM::RefToPtr(m_r3DMusic);
        if (!geom) return false;
        SetMusicEventsActive(geom, false);
        static_cast<Glacier::ZSNDOBJ*>(geom)->Stop(fade);
        return true;
    }

    bool ZMusicController::Resume3DMusic(float fade)
    {
        // PC 0x6CD290.
        if (!(m_CurrentMusic.m_lFlags & 0x30000000u)) return false;
        auto* geom = Glacier::ZGEOM::RefToPtr(m_r3DMusic);
        if (!geom) return false;
        SetMusicEventsActive(geom, true);
        auto* proxy = static_cast<Glacier::ZSNDOBJ*>(geom);
        proxy->Play(0.0f);
        auto* sound = proxy->GetSoundObject();
        if (!sound) return false;
        if (fade != 0.0f) sound->SetVolumeAttenuation(0.0f);
        sound->SetFadeIn(fade, 0.0f, 1.0f);
        const auto* wave = sound->GetWave();
        const float duration = wave ? wave->m_fDuration : 0.0f;
        wave = sound->GetWave();
        const float start = wave ? wave->m_fDuration : 0.0f;
        const float random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        SetStartOffset(sound, random * (duration - 25.0f) + start);
        return true;
    }

    int ZMusicController::SelectLocationMusic(int music, uint8_t priority, float fadeIn, float fadeOut)
    {
        // PC 0x6CD4A0.
        int response = 0;
        if (m_bPlaying && m_CurrentMusic.m_eMusic)
        {
            ClearPlayList(0);
            if (m_lMode != 0) response = 3;
            else
            {
                auto* sound = Sound(m_rMusic);
                if ((sound ? sound->GetTimeLeft() : 0.0f) > 15.0f) return 2;
            }
        }
        AddToPlayList(0, music, priority, fadeIn, fadeOut, 0.0f);
        return response;
    }

    float ZMusicController::CurrentElapsed() const
    {
        return static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs - m_fCurrentMusicStartTime.secs) * (1.0f / 1024.0f);
    }

    float ZMusicController::GetMusicStartOffset(float time, int music) const
    {
        if (time == 0.0f) return 0.0f;
        for (int i = 0; i < 9; ++i)
            if (m_Music[music].m_fStartOffsets[i] >= time)
                return m_Music[music].m_fStartOffsets[i];
        return 0.0f;
    }

    void ZMusicController::Update3DSources()
    {
        const auto& references = m_r3DMusicSounds;
        for (int i = 0; i < 3; ++i)
        {
            auto* sound = Sound(references[i]);
            if (sound && !m_b3DStopNotified[i] && sound->m_eState == static_cast<Glacier::ESoundObject_State>(11))
            {
                if (m_on3DStopped) m_on3DStopped(this, i);
                m_b3DStopNotified[i] = true;
            }
        }
    }

    bool ZMusicController::Fade()
    {
        const float volume = m_fCurrentVolume + Glacier::g_pSysInterface->DeltaFrameTime * m_fVolumeAdd;
        m_fCurrentVolume = volume;
        const bool finished = m_eFadeState == 0 ? volume >= m_fTargetVolume : volume <= m_fTargetVolume;
        if (finished) m_fCurrentVolume = m_fTargetVolume;
        const float gain = m_fCurrentVolume * 0.0099999998f;
        if (auto* sound = Sound(m_rMusic)) SetSoundVolume(sound, gain);
        Glacier::RefRun run;
        m_rtExternalSources.RunInitNxtRef(&run);
        for (auto ref = m_rtExternalSources.RunNxtRef(&run); run; ref = m_rtExternalSources.RunNxtRef(&run))
            if (auto* sound = Sound(static_cast<int>(ref))) SetSoundVolume(sound, gain);
        const auto& references = m_r3DMusicSounds;
        for (auto ref : references)
        {
            if (!ref) continue;
            auto* sound = Sound(ref);
            if (!(sound->m_lSoundFlags & 0x40u) && sound->m_eState == Glacier::STATE_PLAYING)
            {
                if (auto* resolved = Sound(ref))
                {
                    SetSoundVolume(resolved, gain);
                    break;
                }
            }
        }
        return finished;
    }

    bool ZMusicController::ControlMix()
    {
        const float value = m_fCurrentMix + Glacier::g_pSysInterface->DeltaFrameTime * m_fMixAdd;
        m_fCurrentMix = value;
        const bool finished = m_fMixAdd > 0.0f ? value >= m_fMixTarget : value <= m_fMixTarget;
        if (finished) m_fCurrentMix = m_fMixTarget;
        auto* current = Sound(m_rMusic);
        if (!current || !(m_CurrentMusic.m_lFlags & 4u)) return finished;
        const float mix = (100.0f - m_fCurrentMix) * 0.0099999998f;
        SetMix(current, mix);
        Glacier::RefRun run;
        m_rtExternalSources.RunInitNxtRef(&run);
        for (auto ref = m_rtExternalSources.RunNxtRef(&run); run; ref = m_rtExternalSources.RunNxtRef(&run))
        {
            if (auto* sound = Sound(static_cast<int>(ref)))
            {
                sound->m_lSoundFlags |= 0x200000u;
                SetMix(sound, mix);
            }
        }
        return finished;
    }

    void ZMusicController::StopMusic()
    {
        if (auto* sound = Sound(m_rMusic))
        {
            const int ticks = Glacier::g_pSysInterface->m_fRealTime.secs -
                              static_cast<int>(sound->GetLatency() * 1024.0f) - sound->GetCreateTime().secs;
            m_Music[static_cast<int>(m_CurrentMusic.m_eMusic)].m_fLastPauseTime =
                static_cast<float>(ticks) * (1.0f / 1024.0f) + sound->GetStartOffset();
            m_CurrentMusic.m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(0);
            if (m_bDeleteSourceObject) Glacier::ZSoundObject::DestroyAndRelease(sound);
        }
        m_bTerminated = m_bPlaying = 0;
    }

    SPlayListEntry* ZMusicController::PeekNextEntry()
    {
        if (m_lMode == 0)
        {
            if (m_lLocationPlayIndex >= m_lLocationEntries)
            {
                if (!m_bLoopLocationList || !m_lLocationEntries) return nullptr;
                m_lLocationPlayIndex = 0;
            }
            return &m_LocationList[m_lLocationPlayIndex];
        }
        if (m_lMode == 1)
        {
            if (m_lActionPlayIndex >= m_lActionEntries) return nullptr;
            auto* entry = &m_ActionList[m_lActionPlayIndex];
            if (m_onAction) m_onAction(this, entry);
            return entry;
        }
        if (m_lMode == 3 && m_lIdlePlayIndex < m_lIdleEntries)
            return &m_IdleList[m_lIdlePlayIndex];
        return nullptr;
    }

    bool ZMusicController::CanPreempt(const SPlayListEntry* entry) const
    {
        if (!entry) return false;
        const uint32_t flags = m_CurrentMusic.m_lFlags;
        if (m_lMode == 1)
        {
            bool allowed = (entry->m_lFlags & 0x10000000u) || (entry->m_lFlags & 0x10u);
            if (flags & 0xC0u) allowed = false;
            return allowed;
        }
        const auto& definition = m_Music[static_cast<int>(m_CurrentMusic.m_eMusic)];
        if (flags & 0x20000000u)
        {
            bool allowed = definition.m_lTimesPlayed < m_CurrentMusic.m_lPlayTimes && (entry->m_lFlags & 8u);
            if (entry->m_lFlags & 0x20u) allowed = true;
            if ((entry->m_lFlags & 0x40000000u) && (flags & 0x100u)) allowed = true;
            if (entry->m_lFlags & 0x10u) allowed = true;
            return (flags & 0x40u) ? false : allowed;
        }
        if (flags & 0xC0000000u)
        {
            bool allowed = definition.m_lTimesPlayed >= m_CurrentMusic.m_lPlayTimes;
            if (definition.m_lTimesPlayed < m_CurrentMusic.m_lPlayTimes && (entry->m_lFlags & 8u)) allowed = true;
            if (entry->m_lFlags & 0x20u) allowed = true;
            if ((entry->m_lFlags & 0x40000000u) && (flags & 0x80u)) allowed = false;
            if (entry->m_lFlags & 0x10u) allowed = true;
            return (flags & 0x200u) ? false : allowed;
        }
        return true;
    }

    bool ZMusicController::GetNextEntry()
    {
        if (m_lMode != 1 && m_bQueuedEvent)
        {
            m_PreviousMusicId = m_CurrentMusic.m_eMusic;
            m_CurrentMusic = m_EventQueue;
            m_bQueuedEvent = 0;
            if (m_onStart) m_onStart(this, &m_CurrentMusic, m_lCurrentLocationId);
            return true;
        }
        SPlayListEntry* entry = nullptr;
        if (m_lMode == 0)
        {
            if (m_lLocationPlayIndex >= m_lLocationEntries)
            {
                if (!m_bLoopLocationList || !m_lLocationEntries) return false;
                m_lLocationPlayIndex = 0;
            }
            entry = &m_LocationList[m_lLocationPlayIndex++];
        }
        else if (m_lMode == 1 && m_lActionPlayIndex < m_lActionEntries) entry = &m_ActionList[m_lActionPlayIndex++];
        else if (m_lMode == 3 && m_lIdlePlayIndex < m_lIdleEntries) entry = &m_IdleList[m_lIdlePlayIndex++];
        if (!entry) return false;
        m_PreviousMusicId = m_CurrentMusic.m_eMusic;
        m_CurrentMusic = *entry;
        return true;
    }

    SPlayListEntry* ZMusicController::EventMusic(int music, int8_t priority)
    {
        m_bLocationStall = 0;
        m_bQueuedEvent = 1;
        m_lLocationPlayIndex = 0;
        if (m_bPlaying && (m_CurrentMusic.m_lFlags & 0x20000000u))
        {
            if (static_cast<int>(static_cast<uint8_t>(priority)) <= static_cast<int>(m_EventQueue.m_lPriority)) return nullptr;
            StopCurrentMusic(3.0f);
        }
        m_bQueuedEvent = m_bLocationStall = 1;
        std::memset(&m_EventQueue, 0, sizeof(m_EventQueue));
        m_EventQueue.m_eMusic = static_cast<Audio::Definitions::Project::Music::EType>(music);
        m_EventQueue.m_fFadeOut = 2.0f;
        m_EventQueue.m_fVolume = 100.0f;
        m_EventQueue.m_lPriority = priority;
        m_EventQueue.m_lFlags = 0x20020000u;
        return &m_EventQueue;
    }

    void ZMusicController::StartMusic()
    {
        auto* dll = Glacier::g_pSysInterface->GetSoundDll();
        if (!dll) return;
        if (auto* previous = Sound(m_rMusic))
        {
            if (m_bDeleteSourceObject) Glacier::ZSoundObject::DestroyAndRelease(previous);
            else SetSoundVolume(previous, 0.0f);
        }
        const auto flags = m_CurrentMusic.m_lFlags;
        const int music = static_cast<int>(m_CurrentMusic.m_eMusic);
        auto& definition = m_Music[music];
        m_rMusic = (flags & 0x2000u) ? m_rAlienSource : dll->AddSound2d(definition.m_lWaveIdx);
        m_bDeleteSourceObject = !(flags & 0x4000u);
        auto* sound = Sound(m_rMusic);
        if (!sound) return;
        if (flags & 0x20000u) sound->m_lSoundFlags = (sound->m_lSoundFlags & 0xFFFFFE7Fu) | 0x100u;
        else if (flags & 0x10000u) sound->m_lSoundFlags = (sound->m_lSoundFlags & 0xFFFFFE7Fu) | 0x80u;
        sound->SetSourceType(Glacier::ZSoundObject::SOURCE_MUSIC);
        sound->AddNotifyTarget(static_cast<Glacier::ZREF>(m_rNotifyTarget));
        sound->SetDelay(m_CurrentMusic.m_fDelay);
        Glacier::RefRun run;
        m_rtMusicStartReceivers.RunInitNxtRef(&run);
        for (auto ref = m_rtMusicStartReceivers.RunNxtRef(&run); run; ref = m_rtMusicStartReceivers.RunNxtRef(&run))
        {
            sound->AddNotifyStarted(ref);
            sound->m_lSoundFlags |= 0x20000000u;
        }
        m_rtMusicStartReceivers.Clear();
        m_bPlaying = 1;
        if (flags & 1u) { sound->SetLooping(true); sound->SetLoops(1); }
        if (m_CurrentMusic.m_fStartTime == 0.0f)
        {
            if (m_lMode == 1)
            {
                const float offset = GetMusicStartOffset(definition.m_fLastPauseTime, music);
                SetStartOffset(sound, offset);
            }
            else if (definition.m_fLastPauseTime != 0.0f)
            {
                if (definition.m_fLastPlayed > 300.0f)
                {
                    SetStartOffset(sound, 0.0f);
                    m_CurrentMusic.m_fFadeIn = 1.0f;
                }
                else if (sound->GetTimeLeft() > definition.m_fLastPlayed)
                {
                    SetStartOffset(sound, definition.m_fLastPauseTime);
                    m_CurrentMusic.m_fFadeIn = 1.0f;
                }
            }
        }
        else
        {
            definition.m_fLastPauseTime = 0.0f;
            SetStartOffset(sound, m_CurrentMusic.m_fStartTime);
        }
        if (flags & 0x1000u)
        {
            sound->m_lSoundFlags |= 0x800000u;
            sound->m_lChainIdxGroup = dll->AddToRefChain(0, static_cast<Glacier::ZREF>(m_rMusic));
        }
        if (m_CurrentMusic.m_fMixTarget != 0.0f && (flags & 4u))
        {
            sound->m_lSoundFlags |= 0x200000u;
            SetMix(sound, (100.0f - m_CurrentMusic.m_fMixTarget) * 0.0099999998f);
            m_fCurrentMix = m_CurrentMusic.m_fMixTarget;
        }
        m_fCurrentMusicStartTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
        ++definition.m_lTimesPlayed;
        definition.m_fLastPlayed = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
        if (m_rStartReceiver)
        {
            if (flags & 0x8000u)
                if (auto* receiver = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(m_rStartReceiver)))
                    receiver->SendCommand(static_cast<Glacier::ZMSGID>(m_msgMusicStart), reinterpret_cast<void*>(static_cast<uintptr_t>(m_rMusic)), nullptr);
            m_rStartReceiver = 0;
            m_msgMusicStart = 0;
        }
        m_rtExternalSources.RunInitNxtRef(&run);
        for (auto ref = m_rtExternalSources.RunNxtRef(&run); run; ref = m_rtExternalSources.RunNxtRef(&run))
        {
            auto* external = Sound(static_cast<int>(ref));
            if (!external) continue;
            SetSoundVolume(external, m_fCurrentVolume * 0.0099999998f);
            external->SetSourceType(Glacier::ZSoundObject::SOURCE_MUSIC);
            external->SetDelay(m_CurrentMusic.m_fDelay);
            if (flags & 1u) { external->SetLooping(true); external->SetLoops(1); }
            if (m_CurrentMusic.m_fMixTarget != 0.0f && (flags & 4u))
            {
                external->m_lSoundFlags |= 0x200000u;
                SetMix(external, (100.0f - m_CurrentMusic.m_fMixTarget) * 0.0099999998f);
            }
            SetStartOffset(external, sound->GetStartOffset());
        }
    }

    void ZMusicController::Update()
    {
        if (!m_bInitialized) return;
        Update3DSources();
        if (m_fCurrentVolume != m_fTargetVolume)
        {
            if (m_eFadeState == 2) m_eFadeState = m_fCurrentVolume >= m_fTargetVolume;
            if (Fade())
            {
                if (m_bTransition)
                {
                    m_bTransition = 0;
                    if (m_eFadeState == 0) m_eControllerState = 1;
                    else
                    {
                        if (m_onStop) m_onStop(this, static_cast<int>(m_CurrentMusic.m_eMusic));
                        StopMusic();
                        m_eControllerState = 0;
                    }
                }
                else if (m_bActionFadeout && m_eFadeState)
                {
                    m_bActionFadeout = 0;
                    m_lMode = 0;
                    StopMusic();
                }
                else if (m_bTerminated && m_eFadeState)
                {
                    m_bTerminated = 0;
                    StopMusic();
                }
                m_eFadeState = 2;
            }
        }
        if (m_fCurrentMix != m_fMixTarget) ControlMix();
        if (m_bInCutsequence || m_bPlaylistUpdatesBlocked || !m_pTrackObject) return;
        auto* room = m_pTrackObject->BaseGeom()->GetOwnerRoom();
        const auto location = room->m_lMusicId;
        if (room != Glacier::g_pSysInterface->m_pEngineData->m_pRoot)
        {
            m_lRoomLocationId = static_cast<int>(location);
            if (!m_bAreaControlled) LocationSelect(location);
        }
        if (m_onStart && (m_CurrentMusic.m_lFlags & 0x20000000u) && !m_bEventCalled &&
            (!m_bUseGeneralRules || (m_bPlaying && CurrentElapsed() >
                m_LocationMusicBeforeEvent[static_cast<int>(m_CurrentMusic.m_eMusic)])))
        {
            auto* sound = Sound(m_rMusic);
            if (sound && sound->m_eState == Glacier::STATE_PLAYING)
            {
                m_onStart(this, &m_CurrentMusic, m_lCurrentLocationId);
                m_bEventCalled = 1;
            }
        }
        const float frameTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
        if (m_LocationTimeout.m_bActive &&
            frameTime - static_cast<float>(m_LocationTimeout.m_fEnterTime.secs) * (1.0f / 1024.0f) >= m_LocationTimeout.m_fTimeout)
        {
            m_LocationTimeout.m_bActive = false;
            StopMusic();
        }
        if (m_lMode == 1)
        {
            m_bLocationStall = 0;
            if (m_bExitAction &&
                (m_fAdditionalActionTime + m_fActionTime < frameTime - static_cast<float>(m_fActionExitTime.secs) * (1.0f / 1024.0f) || m_bFadeOutDelete))
            {
                m_bFadeOutDelete = m_bExitAction = 0;
                m_lLocationPlayIndex = m_lActionPlayIndex = 0;
                m_bActionFadeout = 1;
                m_bChangeMusicPending = 1;
                m_lMode = 0;
                m_CurrentMusic.m_lFlags &= 0xFFFFF007u;
            }
        }
        else if (m_lMode == 0)
        {
            if (m_bLocationStall && m_fLocationStall.secs <= Glacier::g_pSysInterface->FrameTime.secs)
            {
                m_bLocationStall = 0;
                m_bChangeMusicPending = 1;
            }
            else if (m_bLocationChanged)
            {
                bool change = true;
                if (m_bLocationTimeOutCancelled)
                {
                    change = m_LocationTimeout.m_lEnterRoomId != m_lCurrentLocationId;
                    m_bLocationTimeOutCancelled = 0;
                }
                else if (m_bLocationStall || m_LocationTimeout.m_bActive) change = false;
                if (change) m_bChangeMusicPending = 1;
                m_bLocationChanged = 0;
            }
        }
        if (m_eControllerState || m_LocationTimeout.m_bActive || m_bLocationStall) m_fIdleTime = 0.0f;
        m_fIdleTime += Glacier::g_pSysInterface->DeltaFrameTime;
        if (m_bChangeMusicPending)
        {
            auto* entry = PeekNextEntry();
            if (entry)
            {
                if (entry->m_eMusic != m_CurrentMusic.m_eMusic)
                    m_bChangeMusicPending = CanPreempt(entry);
                else
                {
                    FadeParameter(entry->m_fMixTarget, entry->m_fMixTime);
                    if (m_eFadeState == 1)
                    {
                        FadeVolume(entry->m_fVolume, entry->m_fFadeIn, entry->m_fFadeOut, entry->m_fVolume);
                        m_bChangeMusicPending = 0;
                    }
                    else if (!entry->m_eMusic) m_bChangeMusicPending = 0;
                    else
                    {
                        FadeVolume(entry->m_fVolume, entry->m_fFadeIn, entry->m_fFadeOut,
                                   std::fabs(entry->m_fVolume - m_fCurrentVolume));
                        if (m_bPlaying) m_bChangeMusicPending = 0;
                    }
                }
            }
            else if (m_eControllerState)
            {
                const auto flags = m_CurrentMusic.m_lFlags;
                if (flags & 0x20000000u)
                {
                    if (!(flags & 0x40000u))
                    {
                        FadeVolume(m_CurrentMusic.m_fVolume, m_CurrentMusic.m_fFadeIn,
                                   m_CurrentMusic.m_fFadeOut, m_fCurrentVolume);
                        FadeParameter(m_CurrentMusic.m_fMixTarget, m_CurrentMusic.m_fMixTime);
                    }
                    m_bChangeMusicPending = 0;
                }
                if (flags & 0x400u) m_bChangeMusicPending = 0;
            }
            if (m_bChangeMusicPending)
            {
                m_bTransition = 1;
                m_bChangeMusicPending = 0;
                if (!FadeVolume(0.0f, m_CurrentMusic.m_fFadeIn,
                                m_CurrentMusic.m_fFadeOut, m_CurrentMusic.m_fVolume))
                    m_eControllerState = 0;
            }
            else if (entry && (entry->m_lFlags & 2u)) m_bQueuedEvent = 0;
        }
        if (!m_eControllerState)
        {
            if (GetNextEntry())
            {
                m_fCurrentVolume = 0.0f;
                m_Music[static_cast<int>(m_CurrentMusic.m_eMusic)].m_fLastPlayed = -1.0f;
                if (m_CurrentMusic.m_eMusic)
                {
                    StartMusic();
                    m_eControllerState = 1;
                    FadeVolume(m_CurrentMusic.m_fVolume, m_CurrentMusic.m_fFadeIn,
                               m_CurrentMusic.m_fFadeOut, m_CurrentMusic.m_fVolume);
                }
                else
                {
                    m_fSilenceStartTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
                    m_eControllerState = 2;
                }
            }
            else if (m_bIdleListEnabled && m_fIdleTime > m_fMaxIdleTime)
            {
                m_bChangeMusicPending = 1;
                m_lIdlePlayIndex = m_lLocationPlayIndex = 0;
                m_lMode = 3;
                if (m_lIdleEntries <= 0)
                {
                    if (m_onAmbient)
                    {
                        switch (m_onAmbient(this))
                        {
                        case 0: case 1: m_lIdlePlayIndex = 0; break;
                        case 2: m_lIdleEntries = 0; m_bChangeMusicPending = 0; break;
                        case 3: m_bIdleListEnabled = 0; [[fallthrough]];
                        case 4:
                            m_lIdlePlayIndex = 0;
                            if (m_lMode == 3) m_lMode = 0;
                            m_bChangeMusicPending = 1;
                            break;
                        default: break;
                        }
                    }
                    else if (m_bLoopIdleList) m_lIdlePlayIndex = 0;
                }
            }
        }
        if (m_eControllerState == 2 &&
            frameTime - static_cast<float>(m_fSilenceStartTime.secs) * (1.0f / 1024.0f) >= m_CurrentMusic.m_fVolume)
        {
            if (m_onStop) m_onStop(this, 0);
            m_eControllerState = 0;
        }
        if (m_eControllerState == 1)
        {
            auto* sound = Sound(m_rMusic);
            if (!sound || sound->GetTimeLeft() == 0.0f)
            {
                if (m_onStop) m_onStop(this, static_cast<int>(m_CurrentMusic.m_eMusic));
                m_eControllerState = 0;
            }
        }
    }
}
