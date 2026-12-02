#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        void EventsActive(Glacier::ZGEOM* geom, bool active)
        {
            if (!geom->ChkEvents() || geom->m_pExData == reinterpret_cast<Glacier::ExGeomData*>(-2)) return;
            auto& events = geom->m_pExData->_Events;
            Glacier::ZGeomEventListBuffers::ValueRun run;
            events.InitValueRun(run);
            auto reference = events.GetValueFromValueRun(run);
            while (!run.m_bFin)
            {
                if (auto* event = Glacier::ZEventBuffer::Instance().ConvEventRefToPtr(reference))
                {
                    if (active) event->ActivateFrameUpdate(false);
                    else event->DeactivateFrameUpdate();
                }
                events.NextValueRun(run);
                reference = events.GetValueFromValueRun(run);
            }
        }
        void Offset(Glacier::ZSoundObject* sound, float offset)
        {
            // PC 0x5A9E00, misleadingly named fast_mod in IDA.
            const auto* wave = sound->GetWave();
            sound->SetStartOffset(wave && wave->m_fDuration > 0.0f ? std::fmod(offset, wave->m_fDuration) : 0.0f);
            sound->SetTimeLeft(sound->GetTimeLeft() - offset);
        }
        bool Playing(const Glacier::ZSoundObject* sound)
        { return !(sound->m_lSoundFlags & 0x40u) && static_cast<int>(sound->m_eState) == 1; }
    }
    void ZMusicController::ExitActionModeAtOnce()
    {
        // PC 0x6CA8C0.
        if (m_lMode == 1 && !m_bExitAction)
        {
            m_fActionExitTime.secs = Glacier::g_pSysInterface->FrameTime.secs;
            m_bExitAction = m_bFadeOutDelete = true;
        }
    }
    void ZMusicController::Register3DMusicObject(Glacier::ZREF object, unsigned channel)
    {
        // PC 0x6CE7F0.
        ZASSERT(channel < 3);
        ZASSERT(!m_r3DMusicObjects[channel]);
        m_r3DMusicObjects[channel] = object;
        m_r3DMusicSounds[channel] = 0;
        if (auto* geom = Glacier::ZGEOM::RefToPtr(object))
        {
            if (auto* sound = static_cast<Glacier::ZSNDOBJ*>(geom)->GetSoundObject())
            {
                sound->m_lSoundFlags = (sound->m_lSoundFlags & ~0x102u) | 0x100u;
                m_r3DMusicSounds[channel] = static_cast<Glacier::ZSoundDllBase*>(
                    Glacier::g_pSysInterface->m_pSoundDll)->SPtrToRef(sound);
            }
            EventsActive(geom, false);
        }
        Start3DMusicObject(channel, 1.0f, 0.0f, 0.0f);
    }
    Glacier::ZSoundObject* ZMusicController::Start3DMusicObject(unsigned channel, float fade, float, float offset)
    {
        // PC 0x6CD5A0; the third argument is genuinely unused.
        ZASSERT(channel < 3);
        auto* geom = Glacier::ZGEOM::RefToPtr(m_r3DMusicObjects[channel]);
        Glacier::ZSoundObject* sound = nullptr;
        if (geom)
        {
            EventsActive(geom, true);
            sound = Get3DMusicObjectSound(channel);
            if (sound)
            {
                sound->m_lSoundFlags &= ~0x180000u;
                sound->m_PathIndices[0] = sound->m_PathIndices[1] = sound->m_PathIndices[2] = 0;
                if (offset < 0.0f) offset = 0.0f;
                Offset(sound, offset);
                sound->m_lSoundFlags = (sound->m_lSoundFlags & ~0x180000u) | 0x80000u;
                sound->Start();
                if (fade != 0.0f) sound->SetVolumeAttenuation(0.0f);
                sound->SetFadeIn(fade, 0.0f, 1.0f);
                m_fCurrentVolume = static_cast<float>(sound->m_iVolume);
                m_fTargetVolume = m_fCurrentVolume;
                m_CurrentMusic.m_fVolume = m_fCurrentVolume;
            }
        }
        m_b3DStopNotified[channel] = false;
        return sound;
    }
    bool ZMusicController::Stop3DMusicObject(unsigned channel, float fade)
    {
        // PC 0x6CB390.
        ZASSERT(channel < 3);
        auto* geom = Glacier::ZGEOM::RefToPtr(m_r3DMusicObjects[channel]);
        if (!geom) return false;
        EventsActive(geom, false);
        static_cast<Glacier::ZSNDOBJ*>(geom)->Stop(fade);
        return true;
    }
    void ZMusicController::Begin3DMusicObject(unsigned channel)
    {
        // PC 0x6CB350.
        m_f3DMusicStartTimes[channel] = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
        m_b3DMusicStarted[channel] = true;
    }
    void ZMusicController::End3DMusicObject(unsigned channel)
    {
        // PC 0x6CB380.
        m_b3DMusicStarted[channel] = false;
    }
    Glacier::ZSoundObject* ZMusicController::Get3DMusicObjectSound(unsigned channel) const
    {
        // PC 0x6CB4D0.
        return Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(m_r3DMusicSounds[channel]);
    }
    bool ZMusicController::HasBegun3DMusicObject(unsigned channel) const
    {
        // PC 0x6CB4F0.
        return m_r3DMusicSounds[channel] && m_b3DMusicStarted[channel];
    }
    bool ZMusicController::Is3DMusicObjectPlaying(unsigned channel) const
    {
        // PC 0x6CD840 including false-return tail0x6CD885.
        if (!m_r3DMusicSounds[channel]) return false;
        return Playing(Get3DMusicObjectSound(channel));
    }
    bool ZMusicController::IsAny3DMusicObjectPlaying() const
    {
        // PC 0x6CD890.
        for (unsigned channel = 0; channel < 3; ++channel)
            if (m_r3DMusicSounds[channel] && Playing(Get3DMusicObjectSound(channel))) return true;
        return false;
    }
    void ZMusicController::StopInactive3DMusicObjects()
    {
        // PC 0x6CB510.
        for (unsigned channel = 0; channel < 3; ++channel)
            if (!m_r3DMusicSounds[channel] || !m_b3DMusicStarted[channel])
                if (auto* geom = Glacier::ZGEOM::RefToPtr(m_r3DMusicObjects[channel]))
                    static_cast<Glacier::ZSNDOBJ*>(geom)->GetSoundObject()->Stop();
    }
}
