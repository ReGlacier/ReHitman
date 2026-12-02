#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM10.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>
#include <type_traits>

namespace Hitman
{
#define M10_STATIC(Type, Name, Address, Value) STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM10, Type, s_Music_##Name, Address, Value)
    M10_STATIC(bool, FirstTimeOn7thFloor, 0x8191E0, true);
    M10_STATIC(int, Zone5_Counter, 0x9B47F8, 0);
    M10_STATIC(int, Zone6_Counter, 0x9B47FC, 0);
    M10_STATIC(int, BehindToilet, 0x9B4800, 0);
    M10_STATIC(bool, HasBeenInLobby, 0x9B4808, false);
    M10_STATIC(bool, HasGotKeycard, 0x9B4804, false);
    M10_STATIC(bool, InElevator, 0x9B4805, false);
    M10_STATIC(bool, OnTopOfElevator, 0x9B4806, false);
    M10_STATIC(bool, LobbyMusicStartetOnce, 0x9B4807, false);
    M10_STATIC(bool, FadeBackVegas, 0x9B4809, false);
    M10_STATIC(bool, FadeBackAmbZone, 0x9B480A, false);
    M10_STATIC(bool, SaveZone, 0x9B480B, false);
    M10_STATIC(bool, AfrikaanerKilled, 0x9B480C, false);
    M10_STATIC(bool, ScientistKilled, 0x9B480D, false);
    M10_STATIC(bool, SheikKilled, 0x9B480E, false);
    M10_STATIC(bool, FakeCall, 0x9B480F, false);
    M10_STATIC(bool, InAfrikaanersRoom, 0x9B4810, false);
    M10_STATIC(bool, InSheiksRoom, 0x9B4811, false);
    M10_STATIC(bool, FirstTimeInElevator, 0x8191E1, true);
    M10_STATIC(bool, FirstItemPlaced, 0x9B4814, false);
    M10_STATIC(bool, MeetingWithSheik, 0x9B4815, false);
    M10_STATIC(bool, AfrikaanerInRoom, 0x9B4812, false);
    M10_STATIC(bool, ScientistInRoom, 0x9B4813, false);
    M10_STATIC(int, SuitcaseDNA, 0x8191E4, 1);
    M10_STATIC(int, SuitcaseDiamonds, 0x9B4818, 0);
    M10_STATIC(Glacier::TIMETYPE, HasGotKeycardTimeOut, 0x9B484C, Glacier::TIMETYPE(0));
    M10_STATIC(Glacier::TIMETYPE, AmbZoneStartet, 0x9B4850, Glacier::TIMETYPE(0));
#undef M10_STATIC

    namespace
    {
        int Current(ZMusicController* music) { return static_cast<int>(music->m_CurrentMusic.m_eMusic); }
        void Randomize(ZMusicController* music, SPlayListEntry* entry, int track, unsigned flags)
        {
            const float random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
            entry->m_fStartTime = random * music->Duration(track);
            entry->m_fFadeIn = 2.0f;
            entry->m_fFadeOut = 2.0f;
            entry->m_lFlags |= flags;
        }
    }

    int ZHM3LevelControlM10::MusicCallBackLocation(ZMusicController* music, Glacier::ZREF location)
    {
        // PC 0x6C4CF0: EAX returns recovered from instructions; iOS 0x1001DE458 confirms the branch structure.
        if (music->m_lMode != 0) return 2;
        s_Music_InAfrikaanersRoom = false;
        s_Music_InSheiksRoom = false;
        s_Music_InElevator = false;
        s_Music_SaveZone = false;
        s_Music_MeetingWithSheik = false;
        music->m_bLocationPreventsAction = false;
        switch (location)
        {
        case 0: case 18:
            if ((s_Music_FakeCall && Current(music) == 16) || Current(music) == 11 || Current(music) == 10) return 2;
            if (music->m_bPlaying)
            {
                if (Current(music) == 2) s_Music_FadeBackVegas = true;
                else if (Current(music) == 4) s_Music_FadeBackAmbZone = true;
            }
            music->StopCurrentMusic(location == 18 ? 6.0f : 3.0f);
            music->ClearPlayList(0);
            s_Music_Zone5_Counter = 0;
            s_Music_Zone6_Counter = 0;
            return 3;
        case 1:
            s_Music_SaveZone = true;
            if (!s_Music_HasBeenInLobby)
            {
                s_Music_HasGotKeycardTimeOut.secs = Glacier::g_pSysInterface->FrameTime.secs + 92160;
                s_Music_HasBeenInLobby = true;
            }
            if (s_Music_FadeBackVegas)
            {
                s_Music_LobbyMusicStartetOnce = true;
                s_Music_FadeBackVegas = false;
                music->ClearPlayList(0);
                music->AddToPlayList(0, 2, 0, 0.0f, 2.0f, 0.0f);
                return 0;
            }
            if (Current(music) == 46 || Current(music) == 24 || Current(music) == 28) return 0;
            if (!s_Music_LobbyMusicStartetOnce && s_Music_HasGotKeycard)
            {
                s_Music_LobbyMusicStartetOnce = true;
                music->ClearPlayList(0);
                music->AddToPlayList(0, 2, 0, 0.0f, 2.0f, 0.0f);
                return 0;
            }
            return 2;
        case 2: case 12:
            if (music->m_bPlaying && Current(music) == 2) s_Music_FadeBackVegas = true;
            if (s_Music_BehindToilet >= 3) music->SetCurrentFade(5.0f);
            else
            {
                music->ClearPlayList(0);
                music->AddToPlayList(0, 28, 0, 0.0f, 2.0f, 0.0f)->m_fStartTime = 72.5f;
            }
            ++s_Music_BehindToilet;
            if (music->m_bPlaying && Current(music) == 28) --s_Music_BehindToilet;
            return 0;
        case 3: music->AddToPlayList(0, 8, 0, 0.0f, 2.0f, 0.0f); return 0;
        case 4:
            if (music->m_bPlaying && Current(music) == 4
                && s_Music_AmbZoneStartet.secs < Glacier::g_pSysInterface->FrameTime.secs + 46080)
            {
                music->SetCurrentFade(3.0f);
                auto* entry = music->AddToPlayList(0, 46, 0, 0.0f, 2.0f, 0.0f);
                Randomize(music, entry, 46, 5);
                return 0;
            }
            s_Music_InElevator = true;
            if (music->m_bPlaying) return 2;
            {
                auto* entry = music->AddToPlayList(0, 46, 0, 0.0f, 2.0f, 0.0f);
                if (!s_Music_FirstTimeInElevator)
                {
                    const float random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                    entry->m_fStartTime = random * music->Duration(46);
                }
                s_Music_FirstTimeInElevator = false;
                entry->m_fFadeIn = entry->m_fFadeOut = 2.0f;
                entry->m_lFlags |= 5;
            }
            return 0;
        case 5:
            if (s_Music_FadeBackAmbZone)
            {
                music->ClearPlayList(0);
                s_Music_FadeBackAmbZone = false;
                music->AddToPlayList(0, 4, 0, 0.0f, 2.0f, 0.0f);
            }
            else if (s_Music_Zone5_Counter < 1)
            {
                music->ClearPlayList(0);
                ++s_Music_Zone5_Counter;
                music->AddSilenceToPlayList(0, 15.0f);
                music->AddToPlayList(0, 4, 0, 0.0f, 2.0f, 0.0f);
                s_Music_AmbZoneStartet.secs = Glacier::g_pSysInterface->FrameTime.secs;
            }
            return 0;
        case 6:
            if (s_Music_FadeBackVegas)
            {
                s_Music_FadeBackVegas = false;
                music->ClearPlayList(0);
                music->AddToPlayList(0, 2, 0, 0.0f, 2.0f, 0.0f);
                return 0;
            }
            if (s_Music_FirstTimeOn7thFloor)
            {
                auto* suit = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCurrentSuit;
                const char* name = suit->m_baseGeom->m_Name;
                if (std::strstr(name ? name : "<NONAME>", "Hitman") && !s_Music_HasGotKeycard) return 0;
                s_Music_FirstTimeOn7thFloor = false;
                if (Current(music) != 2)
                {
                    music->ClearPlayList(0);
                    music->AddToPlayList(0, 2, 0, 0.0f, 2.0f, 0.0f);
                    return 0;
                }
            }
            return Current(music) == 46 || Current(music) == 14 ? 0 : 2;
        case 7: music->AddToPlayList(0, 16, 0, 0.0f, 2.0f, 0.0f); return 0;
        case 8: music->AddToPlayList(0, 18, 0, 0.0f, 2.0f, 0.0f); return 0;
        case 9:
            if (music->m_bPlaying && Current(music) == 2) s_Music_FadeBackVegas = true;
            music->ClearPlayList(0);
            Randomize(music, music->AddToPlayList(0, 24, 0, 0.0f, 2.0f, 0.0f), 24, 1);
            return 0;
        case 10:
            music->StopCurrentMusic(6.0f);
            music->ClearPlayList(0);
            music->m_bLocationPreventsAction = true;
            return 3;
        case 11:
            if (!music->m_bPlaying || Current(music) == 2)
            {
                music->ClearPlayList(0);
                music->AddToPlayList(0, 28, 0, 0.0f, 2.0f, 0.0f);
            }
            return 0;
        case 13:
            if (music->m_bPlaying && Current(music) == 2) s_Music_FadeBackVegas = true;
            music->ClearPlayList(0);
            music->AddToPlayList(0, 14, 0, 0.0f, 2.0f, 0.0f);
            return 0;
        case 14:
            if (music->m_bPlaying && Current(music) == 2) s_Music_FadeBackVegas = true;
            return 0;
        case 15:
            s_Music_InAfrikaanersRoom = true;
            if (s_Music_AfrikaanerInRoom && !s_Music_AfrikaanerKilled)
            {
                music->ClearPlayList(0);
                music->AddToPlayList(0, 14, 0, 0.0f, 2.0f, 0.0f);
            }
            else if (s_Music_SuitcaseDNA == 1 && !s_Music_AfrikaanerInRoom)
            {
                music->ClearPlayList(0);
                music->AddToPlayList(0, 16, 0, 0.0f, 2.0f, 0.0f);
            }
            else if (music->m_bPlaying && Current(music) == 2) s_Music_FadeBackVegas = true;
            return 0;
        case 16:
            s_Music_InSheiksRoom = true;
            if (s_Music_ScientistInRoom)
            {
                music->ClearPlayList(0);
                music->AddToPlayList(0, 28, 0, 0.0f, 2.0f, 0.0f);
            }
            else if (s_Music_SuitcaseDiamonds == 1 && Current(music) != 3)
                music->AddToPlayList(2, 10, 0, 0.0f, 2.0f, 0.0f);
            return 0;
        case 17: case 19:
            if ((s_Music_FakeCall && Current(music) == 16) || Current(music) == 11
                || Current(music) == 10 || Current(music) == 3) return 2;
            if (music->m_bPlaying)
            {
                if (Current(music) == 2) s_Music_FadeBackVegas = true;
                else if (Current(music) == 4) s_Music_FadeBackAmbZone = true;
            }
            music->StopCurrentMusic(5.0f);
            music->ClearPlayList(0);
            return 3;
        default: return 0;
        }
    }

    int ZHM3LevelControlM10::MusicCallBackStopped(ZMusicController* music, int track)
    {
        // PC 0x6C4340.
        if (track == 16)
        {
            if (s_Music_FakeCall) { s_Music_FakeCall = false; return 0; }
        }
        else if (track == 3)
        {
            if (s_Music_InSheiksRoom) { music->AddToPlayList(2, 10, 0, 0.0f, 2.0f, 0.0f); return 0; }
        }
        else if (track == 54 && music->m_lCurrentLocationId == 9)
        {
            music->ClearPlayList(2);
            music->ClearPlayList(0);
            Randomize(music, music->AddToPlayList(0, 24, 0, 0.0f, 2.0f, 0.0f), 24, 1);
        }
        return 0;
    }

    void ZHM3LevelControlM10::ExchangeMusicState(Glacier::ISerializerStream& stream)
    {
        // PC Load0x6C5480 / Save0x6C5B00.
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
        const bool saving = stream.IsSaving();
        bool loadedBool = false;
        int loadedInt;
        const auto exchange = [&stream, saving, &loadedBool, &loadedInt](const char* name, auto& value)
        {
            using Value = std::remove_reference_t<decltype(value)>;
            if (saving) stream.Exchange(name, value);
            else if constexpr (std::is_same_v<Value, bool>)
            { stream.Exchange(name, loadedBool); value = loadedBool; }
            else { stream.Exchange(name, loadedInt); value = loadedInt; }
        };
#define M10_EXCHANGE(Name) exchange("s_Music_" #Name, s_Music_##Name)
        M10_EXCHANGE(FirstTimeOn7thFloor); M10_EXCHANGE(HasGotKeycard);
        M10_EXCHANGE(InElevator); M10_EXCHANGE(OnTopOfElevator); M10_EXCHANGE(LobbyMusicStartetOnce);
        M10_EXCHANGE(HasBeenInLobby); M10_EXCHANGE(FadeBackVegas); M10_EXCHANGE(FadeBackAmbZone);
        M10_EXCHANGE(SaveZone); M10_EXCHANGE(AfrikaanerKilled); M10_EXCHANGE(ScientistKilled);
        M10_EXCHANGE(SheikKilled); M10_EXCHANGE(FakeCall); M10_EXCHANGE(InAfrikaanersRoom);
        M10_EXCHANGE(InSheiksRoom); M10_EXCHANGE(AfrikaanerInRoom); M10_EXCHANGE(ScientistInRoom);
        M10_EXCHANGE(FirstTimeInElevator); M10_EXCHANGE(FirstItemPlaced); M10_EXCHANGE(MeetingWithSheik);
        M10_EXCHANGE(Zone5_Counter); M10_EXCHANGE(Zone6_Counter); M10_EXCHANGE(BehindToilet);
        M10_EXCHANGE(SuitcaseDNA); M10_EXCHANGE(SuitcaseDiamonds);
#undef M10_EXCHANGE
        float time = saving ? static_cast<float>(s_Music_HasGotKeycardTimeOut.secs * 0.0009765625) : 0.0f;
        stream.Exchange("s_Music_HasGotKeycardTimeOut", time);
        if (!saving) s_Music_HasGotKeycardTimeOut.secs = static_cast<uint64_t>(time * 1024.0);
        time = saving ? static_cast<float>(s_Music_AmbZoneStartet.secs * 0.0009765625) : 0.0f;
        stream.Exchange("s_Music_AmbZoneStartet", time);
        if (!saving) s_Music_AmbZoneStartet.secs = static_cast<uint64_t>(time * 1024.0);
    }
}
