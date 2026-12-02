#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        // PC 0x6CD4A0 with priority=0, fadeIn=0, fadeOut=4. Unlike ordinary
        // AddToPlayList, a playing location track can reject this request.
        int RequestLocationMusic(ZMusicController* music, int track)
        {
            int response = 0;
            if (music->m_bPlaying && music->m_CurrentMusic.m_eMusic)
            {
                music->ClearPlayList(0);
                if (music->m_lMode)
                    response = 3;
                else
                {
                    auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(music->m_rMusic);
                    const double remaining = sound ? sound->GetTimeLeft() : 0.0;
                    if (remaining > 15.0)
                        return 2;
                }
            }
            music->AddToPlayList(0, track, 0, 0.0f, 4.0f, 0.0f);
            return response;
        }

        // PC 0x6B35D0. Its discarded GetCurrentMusic call is a pure field read
        // (0x6CADD0), so no additional side effects need reproducing here.
        int SelectM00LocationMusic(ZMusicController* music, Glacier::ZREF location)
        {
            switch (location)
            {
            case 1:
                return RequestLocationMusic(music, 10);
            case 2:
                if (!music->m_Music[7].m_lTimesPlayed)
                {
                    music->EventMusic(7, 0);
                    return 0;
                }
                break;
            case 3:
                return RequestLocationMusic(music, 31);
            }
            return 2;
        }

        int StopM00Music(ZMusicController*, int)
        {
            // VERIFIED WITH PC AT 0x6B3640
            return 0;
        }
    }

    void ZHM3LevelControlM00::MusicInit()
    {
        // VERIFIED WITH PC AT 0x6B33D0
        ZHM3LevelControl::MusicInit();
        m_pMusicController->m_bUseGeneralRules = true;
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 54, 0, 0.0f, 2.0f, 0.0f)->m_fFadeOut = 3.0f;
        m_pMusicController->m_fActionTime = 10.0f;
        m_pMusicController->m_onLocation = SelectM00LocationMusic;
        m_pMusicController->m_onStop = StopM00Music;
    }

    void ZHM3LevelControlM00::MissionCompleted()
    {
        // VERIFIED WITH PC AT 0x6B36E0
        // Existing profile field: 0xA58 + 0x08 + 0x5C08 = PC game-data +0x6668.
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_bProfileFlag5C08 = true;
        ZHM3LevelControl::MissionCompleted();
    }

    void ZHM3LevelControlM00::OnHitmanChangeClothes(ZHM3HmAs* disguise, Glacier::ZGEOM* clothBundle)
    {
        // VERIFIED WITH PC AT 0x6B3920
        ZHM3LevelControl::OnHitmanChangeClothes(disguise, clothBundle);
        const char* name = disguise->m_baseGeom->m_Name;
        if (Glacier::cstrcmp(name ? name : "<NONAME>", "chemist"))
        {
            const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "MSG_UNLOCKDOOR", 0, __FILE__, __LINE__);
            // PC 0x6B3979/0x6B3996 narrows each door REF and passes it as the
            // message, with the registered unlock ID in the target-REF position.
            m_pBaseGeom->SendCommand(static_cast<Glacier::ZREF>(message),
                static_cast<Glacier::ZMSGID>(m_rTestingRoomDoor1), nullptr);
            m_pBaseGeom->SendCommand(static_cast<Glacier::ZREF>(message),
                static_cast<Glacier::ZMSGID>(m_rTestingRoomDoor2), nullptr);
        }
    }

    void ZHM3LevelControlM00::OnHitmanBreakUtilBox(Glacier::ZGEOM* utilityBox)
    {
        // VERIFIED WITH PC AT 0x6B4D00
        utilityBox->GetRef();
        ZASSERT(m_pBaseGeom);
        const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "SetActive", 0, __FILE__, __LINE__);
        m_pBaseGeom->SendCommand(m_rFactoryRoom, message, nullptr);
        ShowTutorialHint("H24_DrugFactory", false);
        Glacier::ZREF reference = utilityBox->GetRef();
        m_pBaseGeom->SendCommand(2155, &reference, nullptr);
        m_pMusicController->AddToPlayList(2, 53, 0, 0.0f, 2.0f, 0.0f);
    }

    void ZHM3LevelControlM00::OnUtilBoxRepaired(Glacier::ZGEOM* utilityBox)
    {
        // VERIFIED WITH PC AT 0x6B3850
        ZASSERT(m_pBaseGeom);
        const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "SetActive", 0, __FILE__, __LINE__);
        // The PC leaves the literal 1 on the stack as ZDATA, not &active.
        m_pBaseGeom->SendCommand(m_rFactoryRoom, message, reinterpret_cast<void*>(uintptr_t{1}));
        Glacier::ZREF reference = utilityBox->GetRef();
        m_pBaseGeom->SendCommand(2156, &reference, nullptr);
    }
}
