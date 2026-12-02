#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM10.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver ActivateDelayed("ActivateDelayed"), DeactivateDelayed("DeactivateDelayed");
        Glacier::ZMessageResolver Activate("Activate"), ActivateForGood("ActivateForGood");
        const char* Name(Glacier::ZGEOM* geom)
        {
            const char* name = geom->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }
        int Current(ZMusicController* music) { return static_cast<int>(music->m_CurrentMusic.m_eMusic); }
    }
    ZHM3LevelControlM10::ZHM3LevelControlM10() {} // PC inlined factory0x6C60B0 leaves own fields untouched.
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM10::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM10::GetProperties() const { return Info; }
    void ZHM3LevelControlM10::Init()
    {
        // PC 0x6C3E10.
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M10");
        }
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        m_M10_MissionComplete = engine->RegisterZMsg("M10_MissionComplete", 0, __FILE__, __LINE__);
        m_M10_HMPutDownSuitcase = engine->RegisterZMsg("evM10_HMPutDownSuitcase", 0, __FILE__, __LINE__);
        int reference = 0;
        engine->GetSceneCom()->GetVal("M10_Camera", &reference);
        m_pCamera = Glacier::ZGEOM::RefToPtr(reference);
        reference = 0;
        engine->GetSceneCom()->GetVal("M10_CameraFlash", &reference);
        m_pCameraFlash = Glacier::ZGEOM::RefToPtr(reference);
        m_pExitAction = nullptr;
        s_Music_FirstTimeOn7thFloor = true;
        s_Music_Zone5_Counter = s_Music_Zone6_Counter = s_Music_BehindToilet = 0;
        s_Music_HasGotKeycard = s_Music_InElevator = s_Music_OnTopOfElevator = false;
        s_Music_LobbyMusicStartetOnce = s_Music_HasBeenInLobby = false;
        s_Music_FadeBackVegas = s_Music_FadeBackAmbZone = s_Music_SaveZone = false;
        s_Music_AfrikaanerKilled = s_Music_ScientistKilled = s_Music_SheikKilled = s_Music_FakeCall = false;
        s_Music_InAfrikaanersRoom = s_Music_InSheiksRoom = false;
        s_Music_HasGotKeycardTimeOut.secs = s_Music_AmbZoneStartet.secs = 0;
        s_Music_AfrikaanerInRoom = s_Music_ScientistInRoom = false;
        s_Music_FirstTimeInElevator = true;
        s_Music_FirstItemPlaced = s_Music_MeetingWithSheik = false;
        s_Music_SuitcaseDNA = 1;
        s_Music_SuitcaseDiamonds = 0;
    }
    void ZHM3LevelControlM10::Init2()
    {
        // PC 0x6C3FE0.
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(2);
    }
    void ZHM3LevelControlM10::MusicInit()
    {
        // PC 0x6C4000.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->m_bUseGeneralRules = false;
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 54, 0, 0.0f, 2.0f, 0.0f);
        m_pMusicController->m_onLocation = MusicCallBackLocation;
        m_pMusicController->m_onStop = MusicCallBackStopped;
    }
    void ZHM3LevelControlM10::FrameUpdate()
    {
        // PC 0x6C4070.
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
        if (s_Music_InElevator)
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            if (hitman->m_bHMIsOnTopOfElevator)
            {
                if (!s_Music_OnTopOfElevator)
                {
                    if (Current(m_pMusicController) == 46)
                    {
                        m_pMusicController->SetVolume(m_pMusicController->m_CurrentMusic.m_fVolume * 0.5f, 0.5f);
                        m_pMusicController->FadeParameter(1.0f, 1.0f);
                    }
                    s_Music_OnTopOfElevator = true;
                }
            }
            else if (s_Music_OnTopOfElevator)
            {
                if (Current(m_pMusicController) == 46)
                {
                    m_pMusicController->SetVolume(m_pMusicController->m_CurrentMusic.m_fVolume, 0.5f);
                    m_pMusicController->FadeParameter(0.0f, 1.0f);
                }
                s_Music_OnTopOfElevator = false;
            }
        }
        if (!s_Music_LobbyMusicStartetOnce && s_Music_HasBeenInLobby && s_Music_SaveZone
            && Glacier::g_pSysInterface->FrameTime.secs > s_Music_HasGotKeycardTimeOut.secs)
        {
            s_Music_FadeBackVegas = true;
            MusicCallBackLocation(m_pMusicController, 1);
        }
    }
    void ZHM3LevelControlM10::CharacterKilled(Glacier::ZREF actor)
    {
        // PC 0x6C4410.
        ZHM3LevelControl::CharacterKilled(actor);
        Glacier::ZGEOM::RefToPtr(actor);
    }
    void ZHM3LevelControlM10::HitmanPickupItem(Glacier::ZItem* item)
    {
        // PC 0x6C4430.
        const char* name = Name(item);
        if (std::strcmp(name, "Items!Suitcase_DNA") == 0)
        {
            if (Current(m_pMusicController) != 11) m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
        }
        else if (std::strcmp(name, "Items!keycards!KeyCard_Universal_02") == 0 || std::strcmp(name, "Item_KeyCard_Universal_02") == 0)
            s_Music_HasGotKeycard = true;
        else if (std::strcmp(name, "Items!keycards!7th_floor!KeyCard_Hitman") == 0 || std::strcmp(name, "Items!keycards!KeyCard_Hitman") == 0)
        {
            s_Music_HasGotKeycard = true;
            MusicCallBackLocation(m_pMusicController, 1);
        }
        else if (Glacier::cstrcmp(name, "Suitcase_Diamond")) CompleteObjective(5, true);
    }
    void ZHM3LevelControlM10::HitmanDropItem(Glacier::ZItem* item)
    {
        // PC 0x6C4580: the 7th_floor key spelling is intentionally not in this list.
        const char* name = Name(item);
        if (std::strcmp(name, "Items!keycards!KeyCard_Universal_02") == 0
            || std::strcmp(name, "Item_KeyCard_Universal_02") == 0 || std::strcmp(name, "Items!keycards!KeyCard_Hitman") == 0)
            s_Music_HasGotKeycard = false;
        else if (Glacier::cstrcmp(name, "Suitcase_Diamond")) UnCompleteObjective(5);
    }
    void ZHM3LevelControlM10::OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item)
    {
        // PC 0x6C4630; preserve native wildcard spellings and the first-item latch.
        if (s_Music_FirstItemPlaced) return;
        if (Glacier::striwcmp(Name(container), "*diamond*") != 0 && Glacier::striwcmp(Name(container), "*dna*") != 0) return;
        s_Music_FirstItemPlaced = true;
        if ((item->GetObjectId() & ZHM3ItemBomb::m_Mask) != ZHM3ItemBomb::m_Id) return;
        if (!s_Music_ScientistKilled && Glacier::striwcmp(Name(container), "*diamond") == 0)
        {
            const int track = Current(m_pMusicController);
            if (track != 4 && track != 10 && track != 11) m_pMusicController->AddToPlayList(2, 4, 0, 0.0f, 2.0f, 0.0f);
            return;
        }
        if (s_Music_ScientistKilled && !m_pMusicController->m_bPlaying)
        { m_pMusicController->AddToPlayList(2, 14, 0, 0.0f, 2.0f, 0.0f); return; }
        m_pMusicController->AddToPlayList(2, !s_Music_AfrikaanerKilled || Current(m_pMusicController) == 11 ? 10 : 18,
            0, 0.0f, 2.0f, 0.0f);
    }
    bool ZHM3LevelControlM10::CanHMOperateElevatorButton(Glacier::ZAction* action, bool& handled)
    {
        // PC 0x6C42E0, helpers0x6C4230 /0x6C4290.
        handled = false;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        const char* name = action->m_szActionName.c_str();
        if (Glacier::cstrcmp(name, "7th"))
        {
            handled = true;
            return hitman->GetItemInInventory(static_cast<EHM3ItemType>(250))
                || hitman->GetItemInInventory(static_cast<EHM3ItemType>(227))
                || hitman->GetItemInInventory(static_cast<EHM3ItemType>(224))
                || hitman->GetItemInInventory(static_cast<EHM3ItemType>(150));
        }
        if (Glacier::cstrcmp(name, "8th"))
        {
            handled = true;
            return hitman->GetItemInInventory(static_cast<EHM3ItemType>(249))
                || hitman->GetItemInInventory(static_cast<EHM3ItemType>(252))
                || hitman->GetItemInInventory(static_cast<EHM3ItemType>(293));
        }
        return false;
    }
    void ZHM3LevelControlM10::BombExploded(ZHM3ItemBomb* bomb)
    {
        // PC 0x6C4B50.
        const auto trigger = [this, bomb](Glacier::ZREF boxRef, Glacier::ZREF switchRef, Glacier::ZREF alarmRef)
        {
            auto* box = Glacier::ZGEOM::RefToPtr(boxRef);
            if (!box) return false;
            Glacier::ZVector3 position{};
            bomb->GetRootPoint(position);
            box->GetLocalPoint(position);
            if (!box->CheckPointInside(position, 0.0f)) return false;
            ZASSERT(m_pBaseGeom); ZASSERT(ActivateDelayed.m_MessageID);
            m_pBaseGeom->SendCommand(switchRef, ActivateDelayed.m_MessageID, nullptr);
            ZASSERT(m_pBaseGeom); ZASSERT(ActivateForGood.m_MessageID);
            m_pBaseGeom->SendCommand(alarmRef, ActivateForGood.m_MessageID, nullptr);
            return true;
        };
        if (!trigger(m_r7thFloorBox, m_r7thFloorEmergencySwitch, m_r7thFloorFireAlarm))
            trigger(m_r8thFloorBox, m_r8thFloorEmergencySwitch, m_r8thFloorFireAlarm);
    }
    int ZHM3LevelControlM10::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6C47B0; iOS confirms names only, PC fixes action priority/range to200/0.
        ZHM3LevelControl::Command(command, data);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (command == m_M10_MissionComplete)
        {
            auto* suitcase = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rSuitcase_Diamonds));
            suitcase->GetObjectId();
            if (suitcase->GetItemOwner() == game->m_Hitman3) game->m_BriefingControl.CompleteObjective(5, true);
            MissionCompleted(); return 0;
        }
        if (command == m_M10_HMPutDownSuitcase) { game->m_Hitman3->StartActionPutDownSuitcase(); return 0; }
        switch (command)
        {
        case 2291:
            if (m_pExitAction) m_pExitAction->Show();
            else
            {
                const char* escape = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Actions", "Escape");
                const auto receiver = m_pBaseGeom->GetRef();
                m_pExitAction = Glacier::ZAction::AddAction(game->m_Hitman3, escape, escape, Glacier::AT_GENERIC,
                    m_M10_MissionComplete, receiver, 200, 0);
            }
            break;
        case 2292: if (m_pExitAction) m_pExitAction->Hide(); break;
        case 2293:
            ZASSERT(m_pBaseGeom); ZASSERT(Activate.m_MessageID);
            m_pBaseGeom->SendCommandRecursive(*static_cast<Glacier::ZREF*>(data), Activate.m_MessageID, nullptr);
            ZASSERT(m_pBaseGeom); ZASSERT(Activate.m_MessageID);
            m_pBaseGeom->SendCommand(m_pCameraFlash, Activate.m_MessageID, nullptr);
            break;
        case 2141:
            m_pMusicController->SetCurrentFade(3.0f);
            m_pMusicController->AddToPlayList(2, 3, 0, 0.0f, 2.0f, 0.0f); break;
        case 2295:
            s_Music_AfrikaanerKilled = true;
            if (Current(m_pMusicController) != 11)
            { m_pMusicController->SetCurrentFade(3.0f); m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f); }
            break;
        case 2296:
            s_Music_ScientistKilled = true;
            if (Current(m_pMusicController) == 10)
            { m_pMusicController->SetCurrentFade(4.0f); m_pMusicController->AddToPlayList(2, 18, 0, 0.0f, 2.0f, 0.0f); }
            else m_pMusicController->SetCurrentFade(10.0f);
            break;
        case 2297:
            s_Music_SheikKilled = true;
            if (s_Music_MeetingWithSheik && s_Music_ScientistKilled && s_Music_AfrikaanerKilled && m_pMusicController->m_lMode != 1)
            { m_pMusicController->SetCurrentFade(4.0f); m_pMusicController->AddToPlayList(2, 2, 0, 0.0f, 2.0f, 0.0f)->m_fStartTime = 241.30099487304688f; }
            break;
        case 2298: s_Music_FakeCall = true; m_pMusicController->AddToPlayList(2, 16, 0, 0.0f, 2.0f, 0.0f); break;
        case 2286: s_Music_AfrikaanerInRoom = *static_cast<uint8_t*>(data) != 0; break;
        case 2287: s_Music_ScientistInRoom = *static_cast<uint8_t*>(data) != 0; break;
        case 2288: s_Music_SuitcaseDNA = *static_cast<int*>(data); break;
        case 2289: s_Music_SuitcaseDiamonds = *static_cast<int*>(data); break;
        case 2290: s_Music_MeetingWithSheik = true; break;
        default: break;
        }
        return 0;
    }
    void ZHM3LevelControlM10::LoadObject(Glacier::IInputSerializerStream& stream)
    { ZHM3LevelControl::LoadObject(stream); ExchangeMusicState(stream); }
    void ZHM3LevelControlM10::SaveObject(Glacier::IOutputSerializerStream& stream)
    { ZHM3LevelControl::SaveObject(stream); ExchangeMusicState(stream); }

    namespace
    {
        using namespace Glacier::RTP;
#define M10_PROPERTY(Type, Name, Field, Next, Table) \
        ZDataProperty<Type> Name{.m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = 1}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM10, Field))};
        M10_PROPERTY(Glacier::ZGEOMREF, Diamonds, m_rSuitcase_Diamonds, nullptr, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZGEOMREF, Alarm8, m_r8thFloorFireAlarm, Diamonds, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZGEOMREF, Alarm7, m_r7thFloorFireAlarm, Alarm8, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZGEOMREF, Switch8, m_r8thFloorEmergencySwitch, Alarm7, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZGEOMREF, Switch7, m_r7thFloorEmergencySwitch, Switch8, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZGEOMREF, Box8, m_r8thFloorBox, Switch7, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZGEOMREF, Box7, m_r7thFloorBox, Box8, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, Box7, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32)
        M10_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF)
        M10_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner)
        M10_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32)
        M10_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, Clothes, Data_REFTAB32)
#undef M10_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM10, ZBoxPrimitive, LevelControlM10, 0x130, 1, 0x8092EC, Items, ZHM3LevelControl);
}
