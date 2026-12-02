#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM11.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM11, bool, s_Music_PlayKaraoke, 0x9B4908, false);
    int ZHM3LevelControlM11::MusicCallBackLocation(ZMusicController* music, Glacier::ZREF location)
    {
        // PC 0x6C69C0. PC has only the original 2/6 and 3/7 zone pairs; iOS adds others.
        const int previous = music->m_lPreviousLocationId;
        if (music->m_bPlaying) static_cast<void>(music->m_CurrentMusic.m_eMusic);
        if ((previous == 2 || previous == 6) && location != 2 && location != 6)
        {
            music->Stop3DMusicObject(0, 2.0f);
            music->End3DMusicObject(0);
            if (music->m_lPending3DMusicTransition != 54) music->m_lPending3DMusicTransition = 0;
        }
        else if ((previous == 3 || previous == 7) && location != 3 && location != 7)
        {
            if (music->HasBegun3DMusicObject(1))
            { music->Stop3DMusicObject(1, 2.0f); music->End3DMusicObject(1); }
            if (music->HasBegun3DMusicObject(2)) music->Stop3DMusicObject(2, 3.0f);
            music->m_lPending3DMusicTransition = 0;
        }
        const float now = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
        switch (location)
        {
        case 1: return music->TimesPlayed(28) ? 2 : music->SelectLocationMusic(28, 0, 0.0f, 4.0f);
        case 2: case 6:
            if (previous == 2 || previous == 6) return 2;
            if (!music->m_bPlaying)
            {
                music->Start3DMusicObject(0, 3.0f, 0.0f, now);
                music->Begin3DMusicObject(0);
                music->ExitActionModeAtOnce();
                music->m_bLocationPreventsAction = true;
            }
            else { music->StopCurrentMusic(2.0f); music->m_lPending3DMusicTransition = 6; }
            return 2;
        case 3: case 7:
            if (previous != 3 && previous != 7)
            {
                if (!music->HasBegun3DMusicObject(2))
                {
                    if (music->m_bPlaying) { music->StopCurrentMusic(4.0f); music->m_lPending3DMusicTransition = 5; }
                    else { music->Start3DMusicObject(1, 3.0f, 0.0f, now); music->Begin3DMusicObject(1); }
                }
                else if (music->m_bPlaying) { music->StopCurrentMusic(2.0f); music->m_lPending3DMusicTransition = 41; }
                else s_Music_PlayKaraoke = true;
                music->ExitActionModeAtOnce();
                music->m_bLocationPreventsAction = true;
            }
            return 2;
        default: return 2;
        }
    }
    int ZHM3LevelControlM11::MusicCallBackStopped(ZMusicController* music, int track)
    {
        // PC 0x6C6D60.
        if (!track) return 0;
        const int location = music->m_lCurrentLocationId;
        const float now = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
        switch (music->m_lPending3DMusicTransition)
        {
        case 0: if (!music->IsAny3DMusicObjectPlaying()) music->m_bLocationPreventsAction = false; break;
        case 5:
            if (location == 3 || location == 7)
            {
                music->Start3DMusicObject(1, 3.0f, 0.0f, now); music->Begin3DMusicObject(1);
                music->ExitActionModeAtOnce(); music->m_bLocationPreventsAction = true;
            }
            break;
        case 6: case 54:
            if (location == 2 || location == 6)
            {
                music->Start3DMusicObject(0, 3.0f, 0.0f, now); music->Begin3DMusicObject(0);
                music->ExitActionModeAtOnce(); music->m_bLocationPreventsAction = true;
            }
            break;
        case 41: s_Music_PlayKaraoke = true; break;
        default: break;
        }
        music->m_lPending3DMusicTransition = 0;
        return 0;
    }
    int ZHM3LevelControlM11::Music3dCallBackStopped(ZMusicController* music, int channel)
    {
        // PC callback0x6C6BF0 is code misclassified as data in IDA; byte stream checked.
        if (!channel) return 0;
        const int location = music->m_lCurrentLocationId;
        const float now = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
        switch (music->m_lPending3DMusicTransition)
        {
        case 5:
            if (location == 3 || location == 7)
            {
                music->Start3DMusicObject(1, 3.0f, 0.0f, now); music->Begin3DMusicObject(1);
                music->ExitActionModeAtOnce(); music->m_bLocationPreventsAction = true;
            }
            break;
        case 6:
            if (location == 2 || location == 6)
            {
                music->Start3DMusicObject(0, 3.0f, 0.0f, now); music->Begin3DMusicObject(0);
                music->ExitActionModeAtOnce(); music->m_bLocationPreventsAction = true;
            }
            break;
        case 41: s_Music_PlayKaraoke = true; break;
        case 53: music->EventMusic(53, 1); break;
        case 54:
            music->ExitActionModeAtOnce(); music->m_bLocationPreventsAction = true;
            music->EventMusic(54, 3); break;
        case 0: if (!music->IsAny3DMusicObjectPlaying()) music->m_bLocationPreventsAction = false; break;
        default: break;
        }
        return 0;
    }
    int ZHM3LevelControlM11::MusicCallBackAction(ZMusicController* music, SPlayListEntry*)
    {
        // PC 0x6C6EB0.
        if (music->IsAny3DMusicObjectPlaying()) { music->StopCurrentMusic(0.0f); music->ExitActionModeAtOnce(); }
        return 0;
    }
    void ZHM3LevelControlM11::PlayKaraokeMusic()
    {
        // PC 0x6C66A0.
        if (!m_pMusicController->HasBegun3DMusicObject(2))
        {
            m_pMusicController->Begin3DMusicObject(2);
            m_bKaraokeMusicPlaying = true;
            m_TimeKaraokeStarted = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625);
        }
        const int location = m_pMusicController->m_lCurrentLocationId;
        if (location == 3 || location == 7)
        {
            if (auto* sound = m_pMusicController->Get3DMusicObjectSound(2))
            {
                const auto start = static_cast<uint64_t>((m_pMusicController->m_f3DMusicStartTimes[2] + sound->m_fLatency) * 1024.0);
                const double elapsed = static_cast<int32_t>(Glacier::g_pSysInterface->FrameTime.secs - start) * 0.0009765625;
                m_pMusicController->Start3DMusicObject(2, elapsed > 1.0 ? 3.0f : 0.0f, 0.0f, static_cast<float>(elapsed));
                sound->AddNotifyStarted(m_rKaraokeSinger);
                sound->AddNotifyTarget(m_rKaraokeSinger);
                sound->m_lSoundFlags |= 0x20000000u;
            }
        }
        s_Music_PlayKaraoke = false;
    }
    void ZHM3LevelControlM11::StopKaraoke()
    {
        // PC 0x6C67C0.
        if (!m_bKaraokeMusicPlaying) return;
        if (m_pMusicController->Is3DMusicObjectPlaying(2))
        {
            m_pMusicController->Stop3DMusicObject(2, 0.0f);
            m_pMusicController->m_lPending3DMusicTransition = 5;
        }
        else
        {
            m_pMusicController->Stop3DMusicObject(2, 0.0f);
            const int location = m_pMusicController->m_lCurrentLocationId;
            if (location == 3 || location == 7)
            {
                m_pMusicController->Start3DMusicObject(1, 6.0f, 0.0f, 0.0f);
                m_pMusicController->Begin3DMusicObject(1);
            }
        }
        m_bKaraokeMusicPlaying = false;
        m_TimeKaraokeStarted = 0.0f;
        m_pMusicController->End3DMusicObject(2);
    }
}
