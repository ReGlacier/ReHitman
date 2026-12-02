#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM03.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Debug/ZDebugInt.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/EventBase/CCheckInside.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver Activate("Activate"), OperaAboutToStart("OperaAboutToStart");
        // PS2 xexe _zmsg_m03_startoperamusic, independently confirmed by PC2229 accesses0/4/8.
        struct _zmsg_m03_startoperamusic
        {
            char blong;
            RE_ADD_PADDING(3);
            Glacier::ZREF rsinger;
            Glacier::ZREF rsender;
        };
        RE_VERIFY_SIZE(_zmsg_m03_startoperamusic, 12);
        RE_VERIFY_OFFSET(_zmsg_m03_startoperamusic, rsinger, 4);
        RE_VERIFY_OFFSET(_zmsg_m03_startoperamusic, rsender, 8);
        int Current(ZMusicController* music) { return static_cast<int>(music->m_CurrentMusic.m_eMusic); }
    }
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM03, bool, s_Music_OperaSingerKilled, 0x9B4218, false);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM03, bool, s_Music_AmbassadorKilled, 0x9B4219, false);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM03, bool, s_Music_AmbZoneStarted, 0x9B421A, false);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM03, bool, s_Music_ApocalypseStarted, 0x9B421B, false);

    ZHM3LevelControlM03::ZHM3LevelControlM03()
        : m_rtFightRats(4, 0), m_rtFightRatsGloves(8, 0), m_rtPokerRats(4, 0),
          m_rtPokerRatsCards(4, 0), m_rtPokerRatsHats(4, 0), m_rtPokerRatsCigars(4, 0),
          m_rtWaitressRats(2, 0), m_rtWaitressRatsTrays(2, 0)
    {
        // PC0x6B9DF0.
        m_rOperaSinger = m_rAmbassador = 0;
        m_bIgnoreWeapons = m_bHitmanInRatRoom = false;
        m_iBombAddedToHitmanGeomNumbe = 0;
    }
    ZHM3LevelControlM03::~ZHM3LevelControlM03() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM03::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM03::GetProperties() const { return Info; }
    void ZHM3LevelControlM03::Init()
    {
        // PC0x6B8B80.
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M03");
        }
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        int reference = 0;
        engine->GetSceneCom()->GetVal("M03_Camera", &reference);
        m_pCamera = Glacier::ZGEOM::RefToPtr(reference);
        reference = 0;
        engine->GetSceneCom()->GetVal("M03_CameraFlash", &reference);
        m_pCameraFlash = Glacier::ZGEOM::RefToPtr(reference);
        m_msg_evM03_EscapeCutEnd = engine->RegisterZMsg("evM03_EscapeCutEnd", 0, __FILE__, __LINE__);
        s_Music_OperaSingerKilled = s_Music_AmbassadorKilled = s_Music_AmbZoneStarted = s_Music_ApocalypseStarted = false;
    }
    void ZHM3LevelControlM03::Init2()
    {
        // PC0x6B8C80.
        ZHM3LevelControl::Init2();
        if (m_pCameraFlash) m_pCameraFlash->MakeActive();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(1);
    }
    void ZHM3LevelControlM03::FrameUpdate()
    {
        // PC0x6B9900.
        ZHM3LevelControl::FrameUpdate();
        if (m_pCamera && m_pCameraFlash)
        {
            Glacier::ZMat3x3 matrix, rotation;
            Glacier::ZVector3 position{};
            Glacier::mreset(matrix.data);
            static_cast<Glacier::ZItem*>(m_pCamera)->GetMainItemRootTM(matrix.data, position);
            Glacier::mreset(rotation.data);
            Glacier::mrotaxis(rotation.data, 180.0f, 0.0f, 1.0f, 0.0f);
            Glacier::mmmul(matrix.data, rotation.data);
            m_pCameraFlash->SetRootTM(matrix, position);
        }
        Easter();
    }
    void ZHM3LevelControlM03::CharacterKilled(Glacier::ZREF actor)
    {
        // PC0x6B8CC0.
        ZHM3LevelControl::CharacterKilled(actor);
        if (actor == m_rOperaSinger)
        {
            s_Music_OperaSingerKilled = true;
            if ((!m_pMusicController->m_bPlaying || Current(m_pMusicController) != 22)
                && Current(m_pMusicController) != 21 && !s_Music_ApocalypseStarted)
            { m_pMusicController->AddToPlayList(2, 9, 0, 0.0f, 2.0f, 0.0f); s_Music_ApocalypseStarted = true; }
            m_rOperaSinger = 0;
        }
        else if (actor == m_rAmbassador)
        {
            s_Music_AmbassadorKilled = true;
            if ((!m_pMusicController->m_bPlaying || Current(m_pMusicController) != 22)
                && Current(m_pMusicController) != 21 && !s_Music_AmbZoneStarted)
            {
                if (auto* entry = m_pMusicController->AddToPlayList(2, 4, 0, 0.0f, 2.0f, 0.0f)) entry->m_lFlags |= 0x40000u;
                s_Music_AmbZoneStarted = true;
            }
        }
    }
    bool ZHM3LevelControlM03::IsIgnoredWeapon(Glacier::ZItemWeapon* weapon)
    {
        // PC0x6B8DC0, real HM3 item types, not generic weapon-type values.
        if (!m_bIgnoreWeapons) return false;
        return static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon)) == 15 || static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon)) == 14;
    }
    bool ZHM3LevelControlM03::HitmanHideWeapon()
    {
        // PC0x6B8E00.
        auto* clothes = Glacier::ZGEOM::RefToPtr(m_rMauserClothes);
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* weapon = hitman->GetRHandWeapon();
        return !weapon || hitman->m_pCurrentSuit != clothes
            || (static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon)) != 15 && static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon)) != 14);
    }
    void ZHM3LevelControlM03::BombAddedToHitman(Glacier::ZItem* bomb)
    {
        // PC0x6B96B0: advance only after finding the requested existing CheckInside.
        if (!bomb || m_iBombAddedToHitmanGeomNumbe >= 2) return;
        Glacier::ZREF box;
        if (m_iBombAddedToHitmanGeomNumbe == 0) box = m_rBoxHitmanBomb1;
        else if (m_iBombAddedToHitmanGeomNumbe == 1) box = m_rBoxHitmanBomb2;
        else return;
        if (auto* geom = Glacier::ZGEOM::RefToPtr(box))
            if (auto* check = static_cast<Glacier::CCheckInside*>(geom->FindEvent("CheckInside")))
            { check->m_rObject = bomb->GetRef(); ++m_iBombAddedToHitmanGeomNumbe; }
    }
    int ZHM3LevelControlM03::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC0x6B9FF0.
        ZHM3LevelControl::Command(command, data);
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        if (command == engine->RegisterZMsg("ContainerOpen", 0, __FILE__, __LINE__)) Glacier::g_lInvisible.m_iValue = 1;
        else if (command == engine->RegisterZMsg("ContainerClose", 0, __FILE__, __LINE__)) Glacier::g_lInvisible.m_iValue = 0;
        else if (command == 2229)
        {
            const auto& message = *static_cast<const _zmsg_m03_startoperamusic*>(data);
            int track;
            if (message.blong)
            {
                ZASSERT(OperaAboutToStart.m_MessageID); ZASSERT(m_pBaseGeom);
                m_pMusicController->m_rStartReceiver = m_pBaseGeom->GetRef();
                m_pMusicController->m_msgMusicStart = OperaAboutToStart.m_MessageID;
                m_rOperaSinger = message.rsinger;
                m_pMusicController->m_bLocationPreventsAction = true;
                m_pMusicController->ExitActionModeAtOnce();
                track = 21;
            }
            else track = 19;
            if (auto* entry = m_pMusicController->EventMusic(track, 1)) entry->m_lFlags = (entry->m_lFlags & 0xFFFC7DC7u) | 0x28238u;
            m_pMusicController->m_rtMusicStartReceivers.Add(message.rsender);
        }
        else
        {
            ZASSERT(OperaAboutToStart.m_MessageID);
            if (command == OperaAboutToStart.m_MessageID)
            {
                if (auto* singer = static_cast<Glacier::ZLNKWHANDS*>(Glacier::ZGEOM::RefToPtr(m_rOperaSinger)))
                {
                    const auto soundIndex = m_Music.GetSoundFromEnumIndex(22);
                    const auto singing = singer->Glacier::ZLNKWHANDS::PlaySpeechResource(soundIndex, 0);
                    Glacier::REFTAB32 sounds;
                    sounds.Add(singing);
                    sounds.Add(static_cast<Glacier::SREF>(reinterpret_cast<uintptr_t>(data)));
                    static_cast<Glacier::ZDllSound*>(Glacier::g_pSysInterface->m_pSoundDll)->GroupSounds(&sounds);
                    Glacier::RefRun run; sounds.RunInitNxtRef(&run);
                    for (auto ref = sounds.RunNxtRef(&run); run; ref = sounds.RunNxtRef(&run))
                        if (auto* sound = engine->SRefToPtr(ref)) sound->m_lSoundFlags |= 0x100u;
                }
            }
            else switch (command)
            {
            case 2230:
                if (m_rChandelierDebris)
                { ZASSERT(m_pBaseGeom); ZASSERT(Activate.m_MessageID); m_pBaseGeom->SendCommandRecursive(m_rChandelierDebris, Activate.m_MessageID, nullptr); }
                break;
            case 2236:
                ZASSERT(m_pBaseGeom); ZASSERT(Activate.m_MessageID);
                m_pBaseGeom->SendCommandRecursive(*static_cast<Glacier::ZREF*>(data), Activate.m_MessageID, nullptr);
                ZASSERT(m_pBaseGeom); ZASSERT(Activate.m_MessageID);
                m_pBaseGeom->SendCommand(m_pCameraFlash, Activate.m_MessageID, nullptr);
                break;
            case 2237: m_bIgnoreWeapons = *static_cast<uint8_t*>(data) != 0; break;
            case 2231: m_bHitmanInRatRoom = true; MakeEasterDynamic(true); break;
            case 2232: m_bHitmanInRatRoom = false; MakeEasterDynamic(false); break;
            default: if (command == m_msg_evM03_EscapeCutEnd) MissionCompleted(); break;
            }
        }
        return 0;
    }
    void ZHM3LevelControlM03::LoadObject(Glacier::IInputSerializerStream& stream)
    { ZHM3LevelControl::LoadObject(stream); ExchangeMusicState(stream); }
    void ZHM3LevelControlM03::SaveObject(Glacier::IOutputSerializerStream& stream)
    { ZHM3LevelControl::SaveObject(stream); ExchangeMusicState(stream); }
    void ZHM3LevelControlM03::ExchangeMusicState(Glacier::ISerializerStream& stream)
    {
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
        bool loaded = false;
        const auto exchange = [&stream, &loaded](const char* name, bool& value)
        { if (stream.IsSaving()) stream.Exchange(name, value); else { stream.Exchange(name, loaded); value = loaded; } };
#define M03_EXCHANGE(Name) exchange("s_Music_" #Name, s_Music_##Name)
        M03_EXCHANGE(OperaSingerKilled); M03_EXCHANGE(AmbassadorKilled); M03_EXCHANGE(AmbZoneStarted); M03_EXCHANGE(ApocalypseStarted);
#undef M03_EXCHANGE
    }
    void ZHM3LevelControlM03::MusicInit()
    {
        // PC0x6B8E70.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->ResetActionList();
        m_pMusicController->ClearPlayList(0);
        m_pMusicController->AddToPlayList(1, 58, 0, 0.0f, 2.0f, 0.0f);
        m_pMusicController->m_onStart = MusicCallBackEvent;
        m_pMusicController->m_onLocation = MusicCallBackLocation;
        m_pMusicController->m_onStop = MusicCallBackStopped;
    }
    int ZHM3LevelControlM03::MusicCallBackEvent(ZMusicController* music, SPlayListEntry* entry, int location)
    {
        // PC0x6B9720.
        if (Current(music) != 21 && Current(music) != 19) return 0;
        entry->m_fFadeIn = entry->m_fFadeOut = 1.0f;
        entry->m_fMixTime = 2.0f; entry->m_lFlags |= 4;
        switch (location)
        {
        case 2: entry->m_fVolume = 80.0f; entry->m_fMixTarget = 10.0f; break;
        case 3: entry->m_fVolume = 70.0f; entry->m_fMixTarget = 20.0f; break;
        case 4: entry->m_fVolume = 30.0f; entry->m_fMixTarget = 45.0f; break;
        case 5: entry->m_fVolume = 18.0f; entry->m_fMixTarget = 50.0f; break;
        default: entry->m_fVolume = 100.0f; entry->m_fMixTarget = 0.0f; break;
        }
        return 0;
    }
    int ZHM3LevelControlM03::MusicCallBackLocation(ZMusicController* music, Glacier::ZREF location)
    { MusicCallBackEvent(music, &music->m_CurrentMusic, static_cast<int>(location)); return Current(music) == 21 || Current(music) == 19 ? 0 : 3; }
    int ZHM3LevelControlM03::MusicCallBackStopped(ZMusicController* music, int track)
    {
        // PC0x6B9820.
        const auto apocalypse = [music]()
        { music->AddToPlayList(2, 9, 0, 0.0f, 2.0f, 0.0f); s_Music_ApocalypseStarted = true; };
        if (track != 22 && track != 21)
        { if (track == 19 && s_Music_OperaSingerKilled && !s_Music_ApocalypseStarted) apocalypse(); return 0; }
        music->m_bLocationPreventsAction = false;
        if (!s_Music_AmbassadorKilled)
        { if (s_Music_OperaSingerKilled && !s_Music_ApocalypseStarted) apocalypse(); return 0; }
        if (!s_Music_AmbZoneStarted)
        {
            if (auto* entry = music->AddToPlayList(2, 4, 0, 0.0f, 2.0f, 0.0f)) entry->m_lFlags |= 0x40000u;
            s_Music_AmbZoneStarted = true;
        }
        return 0;
    }
}
