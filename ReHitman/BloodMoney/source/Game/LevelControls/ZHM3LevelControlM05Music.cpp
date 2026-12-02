#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM05.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    void ZHM3LevelControlM05::MusicInit()
    {
        // PC 0x6BE0B0.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->m_bUseGeneralRules = true;
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 54, 0, 0, 3, 0);
        m_pMusicController->m_fActionTime = 10;
        m_pMusicController->m_onLocation = MusicLocation;
        m_pMusicController->m_onStop = MusicStopped;
        m_pMusicController->m_onAmbient = MusicIdle;
    }
    int ZHM3LevelControlM05::MusicStopped(ZMusicController* music, int track)
    {
        // VERIFIED WITH PC AT 0x6BE640
        if (track == 23) music->EventMusic(34, 0);
        return 0;
    }
    int ZHM3LevelControlM05::MusicIdle(ZMusicController* music)
    {
        // VERIFIED WITH PC AT 0x6BE660
        if (music->m_bPlaying || music->m_lCurrentLocationId != 3) return 2;
        const int previous = static_cast<int>(music->m_PreviousMusicId);
        if (previous == 7) { music->SelectLocationMusic(8, 0, 0, 4); return 3; }
        if (previous != 8) return 2;
        music->SelectLocationMusic(7, 0, 0, 4);
        return 3;
    }
    int ZHM3LevelControlM05::MusicLocation(ZMusicController* music, Glacier::ZREF location)
    {
        // PC 0x6BE8F0.
        const int previous = music->m_lPreviousLocationId;
        switch (location)
        {
        case 0:
            if (music->m_bPlaying && (music->m_CurrentMusic.m_lFlags & 0x40000000u)) music->StopCurrentMusic(10);
            music->ClearPlayList(0);
            music->ClearPlayList(2);
            return 3;
        case 2:
            if (music->m_bPlaying || previous) return 2;
            return music->SelectLocationMusic(10, 0, 0, 4);
        case 3:
            if (previous == 11)
            {
                if (music->m_bPlaying) return 2;
            }
            else if (previous != 1) return 2;
            return music->SelectLocationMusic(7, 0, 0, 4);
        case 4: case 10: return music->SelectLocationMusic(28, 0, 0, 4);
        case 5: return music->SelectLocationMusic(14, 0, 0, 4);
        case 6: case 8:
        {
            auto* suit = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCurrentSuit;
            const char* name = suit->m_baseGeom->m_Name ? suit->m_baseGeom->m_Name : "<NONAME>";
            const bool garbage = Glacier::cstrcmp(name, "garbage");
            if ((location == 6 && !garbage) || (location == 8 && garbage)) return 2;
            if (music->TimesPlayed(15) >= 2) return 2;
            return music->SelectLocationMusic(15, 0, 0, 4);
        }
        case 9: return music->SelectLocationMusic(18, 0, 0, 4);
        default: return 2;
        }
    }
}
