#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    namespace
    {
        const char* Clothes()
        {
            auto* suit = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCurrentSuit;
            return suit->m_baseGeom->m_Name ? suit->m_baseGeom->m_Name : "<NONAME>";
        }
    }
    int ZHM3LevelControlM04::MusicLocation(ZMusicController* music, Glacier::ZREF location)
        {
            // PC 0x6BBFC0.
            const int previous = music->m_lPreviousLocationId;
            const int current = music->m_bPlaying ? static_cast<int>(music->m_CurrentMusic.m_eMusic) : 0;
            const char* clothes = Clothes();
            music->ClearPlayList(0);
            switch (location)
            {
            case 0: case 1: case 2: case 5: case 6: return 2;
            case 3:
                if (previous == 8 && current != 9) music->m_bLocationPreventsAction = false;
                music->m_bIdleListEnabled = true;
                music->m_fMaxIdleTime = 120;
                if (!Glacier::cstrcmp(clothes, "Patient")) return 2;
                return music->SelectLocationMusic(47, 0, 0, 4);
            case 4:
                if (previous == 8)
                {
                    music->m_bLocationPreventsAction = false;
                    music->m_fActionTime = 10;
                    return 2;
                }
                if (music->TimesPlayed(11)) return music->SelectLocationMusic(28, 0, 0, 4);
                music->m_bLocationPreventsAction = true;
                return music->SelectLocationMusic(11, 0, 0, 4);
            case 7: case 8:
                music->FadeVolume(0, 0, 3, music->m_CurrentMusic.m_fVolume);
                music->m_bTerminated = true;
                music->ClearAllLists();
                music->ActionEnd();
                music->m_bLocationPreventsAction = true;
                music->AddSilenceToPlayList(0, 30);
                return 3;
            default: ZASSERT(location == 99); return 2;
            }
        }
    int ZHM3LevelControlM04::MusicStopped(ZMusicController* music, int track)
        {
            // PC 0x6BAF00.
            if (track == 9 || track == 11) music->m_bLocationPreventsAction = false;
            return 0;
        }
    int ZHM3LevelControlM04::MusicAmbient(ZMusicController* music)
        {
            // PC 0x6BC1D0.
            if (!music->m_bPlaying && music->m_lCurrentLocationId == 3)
            {
                if (ZHM3LevelControlM04::s_Music_M04_DruggedAgent)
                { music->SelectLocationMusic(5, 0, 0, 4); return 4; }
                if (!Glacier::cstrcmp(Clothes(), "patient"))
                { music->SelectLocationMusic(4, 0, 0, 4); return 4; }
                if (music->TimesPlayed(47) < 2)
                { music->SelectLocationMusic(47, 0, 0, 4); return 4; }
            }
            music->m_bIdleListEnabled = false;
            music->m_fMaxIdleTime = 120;
            return 2;
        }
    void ZHM3LevelControlM04::MusicInit()
    {
        // PC 0x6BA720.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 56, 0, 0, 3, 0);
        m_pMusicController->m_onLocation = MusicLocation;
        m_pMusicController->m_onStop = MusicStopped;
        m_pMusicController->m_onAmbient = MusicAmbient;
    }
    void ZHM3LevelControlM04::TargetKilledMusic()
    {
        // PC 0x6BAF20: native counter is an unchecked uint8, indexed before increment.
        const int music[] = {16, 17, 18};
        m_pMusicController->AddToPlayList(2, music[s_Music_M04_TargetsKilled++], 2, 0, 2, 0);
    }
}
