#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM01.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3ClothBundle.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        bool ChangedClothes, BrokeUtilBox, ChangedToWorker, ChangedToGuard, ChangedToSoldier, EnteredCellar;
        Glacier::ZMessageResolver ActivateForGood("ActivateForGood");
        Glacier::ZMessageResolver Deactivate("Deactivate");

        Glacier::ZSNDOBJ* Cello()
        {
            int reference = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("CelloMusic", &reference);
            auto* geom = Glacier::ZGEOM::RefToPtr(reference);
            return geom && (geom->GetObjectId() & Glacier::ZSNDOBJ::m_Mask) == Glacier::ZSNDOBJ::m_Id
                ? static_cast<Glacier::ZSNDOBJ*>(geom) : nullptr;
        }
        bool CelloPlaying()
        {
            // PC 0x6B68C0, not the sound's unrelated IsPlaying flag.
            auto* proxy = Cello();
            if (!proxy || !proxy->m_bPlayable) return false;
            auto* sound = proxy->GetSoundObject();
            return sound && (((sound->m_lSoundFlags & 0x40u) == 0
                && static_cast<int>(sound->m_eState) == 1) || static_cast<int>(sound->m_eState) == 10);
        }
        void CelloPlayable(bool playable)
        {
            // PC 0x6B6960.
            if (auto* proxy = Cello()) proxy->m_bPlayable = playable;
        }
        void InitializeCello()
        {
            // PC 0x6B6830, tail-called by Init2.
            if (auto* proxy = Cello())
            {
                proxy->MakeActive();
                proxy->Stop(0.0f);
                if (auto* sound = proxy->GetSoundObject())
                    sound->m_lSoundFlags = (sound->m_lSoundFlags & ~0x180u) | 0x100u;
            }
        }
        int SelectLocation(ZMusicController* music, Glacier::ZREF location)
        {
            // PC 0x6B69D0.
            int response = static_cast<int>(location);
            if ((music->m_lMode != 0 || location != 0) && location != 4
                && music->TryKeepLocationMusic(response)) return response;
            switch (location)
            {
            case 0: music->SetCurrentFade(6.0f); return 0;
            case 1: music->AddToPlayList(0, 14, 0, 0.0f, 2.0f, 0.0f); return 0;
            case 2:
                if (!ZHM3LevelControlM01::IsDonSonKilled())
                { music->AddToPlayList(0, 14, 0, 0.0f, 2.0f, 0.0f); return 0; }
                [[fallthrough]];
            case 3:
                music->AddSilenceToPlayList(0, 20.0f);
                music->AddToPlayList(0, 10, 0, 0.0f, 2.0f, 0.0f); return 0;
            case 4:
                music->SetCurrentFade(6.0f);
                music->ClearPlayList(0);
                music->AddToPlayList(0, 13, 0, 0.0f, 2.0f, 0.0f)->m_fStartTime = 24.0f;
                return 0;
            case 5:
                if (!CelloPlaying()) music->AddToPlayList(2, 60, 0, 0.0f, 2.0f, 0.0f);
                return 2;
            case 6:
                if (!EnteredCellar && !static_cast<ZHM3LevelControlM01*>(
                    static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)->m_bDonKilled)
                {
                    music->AddToPlayList(2, 16, 0, 0.0f, 2.0f, 0.0f);
                    EnteredCellar = true;
                }
                return 2;
            default: return 2;
            }
        }
        int MusicStopped(ZMusicController* music, int)
        {
            // PC 0x6B6B40.
            if (music->m_lMode == 0 || music->m_lMode == 3) music->Resume3DMusic(8.0f);
            else CelloPlayable(false);
            return 0;
        }
        int MusicAction(ZMusicController* music, SPlayListEntry* entry)
        {
            // PC 0x6B6B80; shared with the event-start callback.
            CelloPlayable(true);
            music->Stop3DMusic(6.0f);
            entry->m_fDelay = 7.0f;
            return 0;
        }
        int MusicStarted(ZMusicController* music, SPlayListEntry* entry, int)
        { return MusicAction(music, entry); }

        void ExchangeMusicEvents(Glacier::ISerializerStream& stream)
        {
            // PC 0x6B6E30 / 0x6B6F50, decoded from machine bytes.
            if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
            stream.Exchange("g_MusicControllerM01__Event__ChangedClothes", ChangedClothes);
            stream.Exchange("g_MusicControllerM01__Event__BreakUtilBox", BrokeUtilBox);
            stream.Exchange("g_MusicControllerM01__Event__ChangedClothes_Worker", ChangedToWorker);
            stream.Exchange("g_MusicControllerM01__Event__ChangedClothes_Guard", ChangedToGuard);
            stream.Exchange("g_MusicControllerM01__Event__ChangedClothes_Guard_VIP", ChangedToSoldier);
        }
    }

    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM01, bool, m_bDonSonKilled, 0x009B3FF0, false);

    ZHM3LevelControlM01::ZHM3LevelControlM01()
    {
        // PC 0x6B7080 inlined derived construction.
        m_bDonKilled = false;
        m_bDonSonKilled = false;
    }
    bool ZHM3LevelControlM01::IsDonSonKilled() { return m_bDonSonKilled; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM01::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM01::GetProperties() const { return Info; }

    void ZHM3LevelControlM01::Init()
    {
        // PC 0x6B6390.
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M01");
        }
        int reference = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("M01_Camera", &reference);
        m_pCamera = Glacier::ZGEOM::RefToPtr(reference);
        reference = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("M01_CameraFlash", &reference);
        m_pCameraFlash = Glacier::ZGEOM::RefToPtr(reference);
        m_bAllTargetsDead = false;
        m_M01_MissionComplete = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "M01_MissionComplete", 0, __FILE__, __LINE__);
    }
    void ZHM3LevelControlM01::Init2()
    {
        // PC 0x6B6BB0 -> 0x6B6830.
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
                    static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(2);
        InitializeCello();
    }
    void ZHM3LevelControlM01::FrameUpdate()
    {
        // PC 0x6B6690. M01_Camera is the SLR camera item, not a ZCAMERA.
        ZHM3LevelControl::FrameUpdate();
        if (!m_pCamera || !m_pCameraFlash) return;
        Glacier::ZVector3 position{};
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix.data);
        static_cast<Glacier::ZItem*>(m_pCamera)->GetMainItemRootTM(matrix.data, position);
        Glacier::ZMat3x3 turn;
        Glacier::mreset(turn.data);
        Glacier::mrotaxis(turn.data, 180.0f, 0.0f, 1.0f, 0.0f);
        Glacier::mmmul(matrix.data, turn.data);
        m_pCameraFlash->SetRootTM(matrix, position);
    }
    void ZHM3LevelControlM01::MusicInit()
    {
        // PC 0x6B64A0.
        ZHM3LevelControl::MusicInit();
        auto* music = m_pMusicController;
        music->ResetActionList();
        music->AddToPlayList(1, 56, 0, 1.5f, 3.0f, 0.0f);
        music->AddToPlayList(1, 57, 0, 1.5f, 3.0f, 0.0f);
        music->m_onLocation = SelectLocation;
        music->m_onStop = MusicStopped;
        music->m_onStart = MusicStarted;
        music->m_onAction = MusicAction;
        music->StallLocation(4.0f);
        music->m_fAdditionalActionTime = 8.0f;
        ChangedClothes = BrokeUtilBox = ChangedToWorker = ChangedToGuard = ChangedToSoldier = EnteredCellar = false;
    }
    void ZHM3LevelControlM01::OnHitmanBreakUtilBox(Glacier::ZGEOM* box)
    {
        // PC 0x6B6560.
        auto reference = box->GetRef();
        Glacier::ZGEOM::RefToPtr(m_rGuardHouseGuard)->SendCommand(2155, &reference, nullptr);
        if (!BrokeUtilBox)
        {
            m_pMusicController->AddToPlayList(2, 14, 0, 0.0f, 2.0f, 0.0f);
            BrokeUtilBox = true;
        }
    }
    void ZHM3LevelControlM01::OnUtilBoxRepaired(Glacier::ZGEOM*)
    {
        // PC 0x6B65D0.
        Glacier::ZGEOM::RefToPtr(m_rGuardHouseGuard)->SendCommand(2127, nullptr, nullptr);
    }
    void ZHM3LevelControlM01::CompleteObjective(int objective)
    {
        // PC 0x6B6600; slot 101, distinct from the inherited two-argument method.
        ZHM3LevelControl::CompleteObjective(objective, true);
        if (objective == 1) m_pMusicController->AddToPlayList(2, 53, 0, 0.0f, 2.0f, 0.0f);
        else if (objective == 2)
            m_pMusicController->AddToPlayList(2, 23, 0, 0.0f, 2.0f, 0.0f)->m_fStartTime = 140.0f;
    }
    void ZHM3LevelControlM01::OnBombPlaced(ZHM3ItemBomb*)
    {
        // PC 0x6B6660.
        if (m_pMusicController->m_lMode != 1)
            m_pMusicController->AddToPlayList(2, 48, 0, 0.0f, 0.0f, 8.0f);
    }
    void ZHM3LevelControlM01::CharacterKilled(Glacier::ZREF actorRef)
    {
        // PC 0x6B6740: preserve the shipped substring ordering, even for DonChileanSon.
        ZHM3LevelControl::CharacterKilled(actorRef);
        auto* actor = Glacier::ZGEOM::RefToPtr(actorRef);
        const char* name = actor->m_baseGeom->ParentGroup()->m_baseGeom->m_Name;
        if (std::strstr(name ? name : "<NONAME>", "DonChilean"))
        {
            m_bDonKilled = true;
            m_pMusicController->AddSilenceToPlayList(2, 6.0f);
            m_pMusicController->AddToPlayList(2, 17, 0, 0.0f, 2.0f, 0.0f);
        }
        else
        {
            name = actor->m_baseGeom->ParentGroup()->m_baseGeom->m_Name;
            if (std::strstr(name ? name : "<NONAME>", "DonChileanSon"))
            {
                m_bDonSonKilled = true;
                m_pMusicController->AddSilenceToPlayList(2, 6.0f);
                m_pMusicController->AddToPlayList(2, 49, 0, 0.0f, 2.0f, 0.0f);
            }
        }
        if (m_bDonKilled && m_bDonSonKilled && !m_bAllTargetsDead) m_bAllTargetsDead = true;
    }
    int ZHM3LevelControlM01::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6B6BE0, including the instruction tail at 0x6B6C61.
        ZHM3LevelControl::Command(command, data);
        if (command == 2204) MissionCompleted();
        else if (command == 2194)
        {
            ZASSERT(m_pBaseGeom);
            ZASSERT(ActivateForGood.m_MessageID);
            m_pBaseGeom->SendCommandRecursive(*static_cast<Glacier::ZREF*>(data), ActivateForGood.m_MessageID, nullptr);
            ZASSERT(m_pBaseGeom);
            ZASSERT(ActivateForGood.m_MessageID);
            m_pBaseGeom->SendCommand(m_pCameraFlash, ActivateForGood.m_MessageID, nullptr);
        }
        else
        {
            ZASSERT(Deactivate.m_MessageID);
            if (command == Deactivate.m_MessageID && CelloPlaying()) m_pMusicController->StopCurrentMusic(3.0f);
        }
        return 0;
    }
    void ZHM3LevelControlM01::OnHitmanChangeClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* actor)
    {
        // PC 0x6B6CB0. The worker latch is read but never set by this body.
        ZHM3LevelControl::OnHitmanChangeClothes(clothes, actor);
        if (CelloPlaying() || !actor || (actor->GetObjectId() & ZHM3Actor::m_Mask) != ZHM3Actor::m_Id) return;
        const char* name = clothes->GetClothBundle()->m_baseGeom->m_Name;
        if (!name) name = "<NONAME>";
        if (!ChangedToWorker && (std::strstr(name, "Worker") || std::strstr(name, "TVCrew")))
        {
            if (m_pMusicController->m_lMode == 2) m_pMusicController->AddSilenceToPlayList(2, 20.0f);
            m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
        }
        else if (!ChangedToGuard && std::strstr(name, "Guard"))
        {
            m_pMusicController->AddToPlayList(2, 4, 0, 0.0f, 2.0f, 0.0f);
            ChangedToGuard = true;
        }
        else if (!ChangedToSoldier && std::strstr(name, "Soldier"))
        {
            if (!m_pMusicController->TimesPlayed(4)) m_pMusicController->AddToPlayList(2, 4, 0, 0.0f, 2.0f, 0.0f);
            else if (!m_pMusicController->TimesPlayed(11)) m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
            else
            {
                m_pMusicController->AddToPlayList(2, 29, 0, 0.0f, 2.0f, 0.0f);
                ChangedToSoldier = true;
            }
        }
    }
    void ZHM3LevelControlM01::LoadObject(Glacier::IInputSerializerStream& stream)
    { ZHM3LevelControl::LoadObject(stream); ExchangeMusicEvents(stream); }
    void ZHM3LevelControlM01::SaveObject(Glacier::IOutputSerializerStream& stream)
    { ZHM3LevelControl::SaveObject(stream); ExchangeMusicEvents(stream); }

    namespace
    {
        using namespace Glacier::RTP;
        ZDataProperty<Glacier::ZGEOMREF> WaterSplash{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM01, m_rWaterSplashParticleSystem))};
        ZDataProperty<Glacier::ZGEOMREF> Guard{
            .m_Node = {.m_Next = WaterSplash, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM01, m_rGuardHouseGuard))};
        ZDataProperty<bool> AllDead{
            .m_Node = {.m_Next = Guard, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM01, m_bAllTargetsDead)};
        ZDataProperty<bool> DonKilled{
            .m_Node = {.m_Next = AllDead, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM01, m_bDonKilled)};
        ZDataProperty<Glacier::REFTAB32> Suitcases{
            .m_Node = {.m_Next = DonKilled, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM01, m_rtSuitcaseBoxes)};
        ZDataProperty<Glacier::ZGEOMREF> SecurityDevice{
            .m_Node = {.m_Next = Suitcases, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM01, m_rSecurityDevice))};
        ZDataProperty<Glacier::ZSDOwner> Music{
            .m_Node = {.m_Next = SecurityDevice, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZSDOwner, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM01, m_Music)};
        ZDataProperty<Glacier::REFTAB32> Clothes{
            .m_Node = {.m_Next = Music, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM01, m_rtClothlist)};
        ZDataProperty<Glacier::REFTAB32> Items{
            .m_Node = {.m_Next = Clothes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM01, m_BeginningItems)};
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM01, ZBoxPrimitive, LevelControlM01,
        0x130, 1, 0x0080D244, Items, ZHM3LevelControl);
}
