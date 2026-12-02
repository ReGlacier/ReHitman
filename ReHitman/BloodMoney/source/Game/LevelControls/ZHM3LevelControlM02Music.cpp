#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM02.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <cstring>

namespace Hitman
{
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM02, bool, s_Music_FirstTimeInFilmRoom, 0x818A20, true);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM02, bool, s_Music_PornBossKilled, 0x9B4100, false);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM02, bool, s_Music_GovenerSonKilled, 0x9B4101, false);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM02, bool, s_Music_JacuzziCrash, 0x9B4102, false);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM02, bool, s_Music_AlarmOn, 0x818A21, true);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM02, bool, s_Music_LaserBeamFront, 0x9B4103, false);
    void ZHM3LevelControlM02::MusicInit()
    {
        // PC0x6B7170.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->Stop3DMusic(0.0f);
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 58, 0, 0.0f, 2.0f, 0.0f);
        m_pMusicController->m_fAdditionalActionTime = 7.5f;
        m_pMusicController->m_onLocation = MusicCallBackLocation;
        m_pMusicController->m_onStop = MusicCallBackStopped;
    }
    int ZHM3LevelControlM02::MusicCallBackLocation(ZMusicController* music, Glacier::ZREF location)
    {
        // PC0x6B7C20.
        const auto suitContains = [](const char* substring)
        {
            auto* suit = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCurrentSuit;
            const char* name = suit->m_baseGeom->m_Name;
            return std::strstr(name ? name : "<NONAME>", substring) != nullptr;
        };
        SPlayListEntry* entry = nullptr;
        switch (location)
        {
        case 1:
            entry = music->AddToPlayList(0, 1, 0, 0.0f, 2.0f, 0.0f);
            entry->m_lFlags |= 1;
            break;
        case 2: entry = music->AddToPlayList(0, 2, 0, 0.0f, 2.0f, 0.0f); break;
        case 3:
            if (music->m_bPlaying && static_cast<int>(music->m_CurrentMusic.m_eMusic) == 4) return 3;
            entry = music->AddToPlayList(0, suitContains("Santa") ? 10 : 2, 0, 0.0f, 2.0f, 0.0f);
            entry->m_lFlags = 0;
            break;
        case 4: entry = music->AddToPlayList(0, suitContains("_VIP") ? 2 : 11, 0, 0.0f, 2.0f, 0.0f); break;
        case 5:
            if (s_Music_FirstTimeInFilmRoom)
            {
                s_Music_FirstTimeInFilmRoom = false;
                auto* first = music->AddToPlayList(0, 13, 0, 0.0f, 2.0f, 0.0f);
                first->m_lFlags = 0; first->m_fFadeIn = 0.5f; first->m_fFadeOut = 4.0f;
            }
            entry = music->AddToPlayList(0, 8, 0, 0.0f, 2.0f, 0.0f);
            break;
        case 6:
            if (suitContains("_VIP")) entry = music->AddToPlayList(0, 2, 0, 0.0f, 2.0f, 0.0f);
            break;
        case 7: music->SetCurrentFade(3.0f); music->Resume3DMusic(3.0f); return 0;
        case 8:
            if (s_Music_LaserBeamFront && !s_Music_AlarmOn && !music->m_bPlaying)
                music->AddToPlayList(0, 4, 0, 0.0f, 2.0f, 0.0f);
            s_Music_LaserBeamFront = false;
            return 0;
        case 9: s_Music_LaserBeamFront = true; return 0;
        default: return 0;
        }
        if (entry) { entry->m_fFadeIn = 0.5f; entry->m_fFadeOut = 4.0f; }
        return 0;
    }
    int ZHM3LevelControlM02::MusicCallBackStopped(ZMusicController* music, int track)
    {
        // PC0x6B7210.
        if (track == 60 && (s_Music_PornBossKilled || s_Music_GovenerSonKilled))
            music->AddToPlayList(2, 35, 0, 0.0f, 2.0f, 0.0f);
        return 0;
    }
    void ZHM3LevelControlM02::ExchangeMusicState(Glacier::ISerializerStream& stream)
    {
        // PC0x6B7F40 /0x6B80D0. Loading reuses one initially-false temporary.
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
        bool loaded = false;
        const auto exchange = [&stream, &loaded](const char* name, bool& value)
        {
            if (stream.IsSaving()) stream.Exchange(name, value);
            else { stream.Exchange(name, loaded); value = loaded; }
        };
#define M02_EXCHANGE(Name) exchange("s_Music_" #Name, s_Music_##Name)
        M02_EXCHANGE(FirstTimeInFilmRoom); M02_EXCHANGE(PornBossKilled); M02_EXCHANGE(GovenerSonKilled);
        M02_EXCHANGE(JacuzziCrash); M02_EXCHANGE(AlarmOn); M02_EXCHANGE(LaserBeamFront);
#undef M02_EXCHANGE
    }
}
