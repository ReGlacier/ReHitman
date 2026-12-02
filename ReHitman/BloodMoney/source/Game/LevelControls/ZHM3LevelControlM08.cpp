#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM08.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    namespace
    {
        bool PicturesTaken, PowerboxBroken, CakeTaken, VIPPassTaken;
        int GangMembersKilled;
        bool DisableCakePickupOnFirstFrame = true; // PC 0x819194.
        const char* Name(Glacier::ZGEOM* geom)
        {
            const char* name = geom->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }
        int SelectLocation(ZMusicController* music, Glacier::ZREF location)
        {
            // PC 0x6C1940.
            int response = static_cast<int>(location);
            if (location != 1 && location != 6 && music->TryKeepLocationMusic(response)) return response;
            const int current = static_cast<int>(music->m_CurrentMusic.m_eMusic);
            switch (location)
            {
            case 1:
                if ((current >= 10 && current <= 11) || current == 18) return 2;
                music->SetCurrentFade(6.0f); return 0;
            case 2:
                if (current == 13) music->SetCurrentFade(3.0f);
                return 0;
            case 3:
                music->SetCurrentFade(2.0f);
                music->AddToPlayList(2, 4, 0, 0.0f, 2.0f, 0.0f); return 0;
            case 4:
                if (static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->IsHitmanAllowed()) return 2;
                music->AddToPlayList(0, 13, 0, 0.0f, 2.0f, 0.0f); return 0;
            case 5: music->AddToPlayList(0, 18, 0, 0.0f, 2.0f, 0.0f); return 0;
            case 6: music->AddToPlayList(0, 46, 0, 0.0f, 2.0f, 0.0f); return 0;
            default: return 2;
            }
        }
        int MusicStopped(ZMusicController* music, int)
        {
            // PC 0x6C1A80.
            if (music->m_lMode == 0 || music->m_lMode == 3) music->Resume3DMusic(8.0f);
            return 0;
        }
        int MusicAction(ZMusicController* music, SPlayListEntry* entry)
        {
            // PC 0x6C1AA0.
            music->Stop3DMusic(6.0f);
            entry->m_fDelay = 4.0f;
            return 0;
        }
        int MusicStarted(ZMusicController* music, SPlayListEntry* entry, int)
        { return MusicAction(music, entry); }
        void ExchangeMusicEvents(Glacier::ISerializerStream& stream)
        {
            // PC 0x6C28D0 / 0x6C29F0, decoded from machine bytes.
            if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
            stream.Exchange("g_MusicControllerM08__Event__Pictures", PicturesTaken);
            stream.Exchange("g_MusicControllerM08__Event__BrokeUtilsBox", PowerboxBroken);
            stream.Exchange("g_MusicControllerM08__Event__Cake", CakeTaken);
            stream.Exchange("g_MusicControllerM08__Event__VIPpass", VIPPassTaken);
            stream.Exchange("g_MusicControllerM08__Killed_GangMembers", GangMembersKilled);
        }
        void NotifyFoodPlacement(Glacier::ZGEOM* target, Glacier::ZREF item, Glacier::ZREF destination)
        {
            // PC 0x5D64C0.
            Glacier::ZREF placement[]{item, destination};
            target->SendCommand(2228, placement, nullptr);
        }
    }

    ZHM3LevelControlM08::ZHM3LevelControlM08()
        : m_pRightSidePropellarObject(4, 0), m_pLeftSidePropellarObjects(4, 0)
    {
        // VERIFIED WITH PC AT 0x6C2B10
    }
    ZHM3LevelControlM08::~ZHM3LevelControlM08() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM08::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM08::GetProperties() const { return Info; }

    void ZHM3LevelControlM08::Init()
    {
        // PC 0x6C1AC0.
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M08");
        }
        int reference = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("RiverBanksList", &reference);
        auto* list = Glacier::ZGEOM::RefToPtr(reference);
        if (!list) { Remove(); return; }
        if ((list->GetObjectId() & Glacier::ZLIST::m_Mask) == Glacier::ZLIST::m_Id)
            m_pRiverBanksList = static_cast<Glacier::ZLIST*>(list);
        float z = -180000.0f;
        for (int i = 0; i < m_pRiverBanksList->m_pZList->Count(); ++i)
        {
            Glacier::ZVector3 position{};
            if (auto* geom = Glacier::ZGEOM::RefToPtr(m_pRiverBanksList->m_pZList->GetRefNr(i)))
            {
                geom->GetRootPoint(position);
                position.z = z;
                z += 60000.0f;
                geom->SetWorldPosition(position);
            }
        }
    }
    void ZHM3LevelControlM08::Init2()
    {
        // PC 0x6C1700.
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(1);
        m_pCake = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rCake));
        m_pCakeHack = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rCakeHack));
    }
    void ZHM3LevelControlM08::MusicInit()
    {
        // PC 0x6C1750.
        ZHM3LevelControl::MusicInit();
        auto* music = m_pMusicController;
        music->ResetActionList();
        music->AddToPlayList(1, 54, 0, 0.0f, 2.0f, 0.0f);
        music->m_onLocation = SelectLocation;
        music->m_onStop = MusicStopped;
        music->m_onStart = MusicStarted;
        music->m_onAction = MusicAction;
        music->StallLocation(4.0f);
        music->m_fAdditionalActionTime = 4.0f;
        PicturesTaken = PowerboxBroken = CakeTaken = VIPPassTaken = false;
        GangMembersKilled = 0;
    }
    void ZHM3LevelControlM08::OnHitmanBreakUtilBox(Glacier::ZGEOM* box)
    {
        // PC 0x6C17F0.
        if (m_rPowerboxGuard)
        {
            auto reference = box->GetRef();
            Glacier::ZGEOM::RefToPtr(m_rPowerboxGuard)->SendCommand(2155, &reference, nullptr);
            if (!PowerboxBroken)
            {
                m_pMusicController->AddToPlayList(2, 18, 0, 0.0f, 2.0f, 0.0f);
                PowerboxBroken = true;
            }
        }
        Glacier::ZGEOM::RefToPtr(m_rUtilBoxControlledThings)->SendCommand(2128, nullptr, nullptr);
    }
    void ZHM3LevelControlM08::OnUtilBoxRepaired(Glacier::ZGEOM*)
    { Glacier::ZGEOM::RefToPtr(m_rUtilBoxControlledThings)->SendCommand(2127, nullptr, nullptr); }
    void ZHM3LevelControlM08::OnPickLockOpenDoor(Glacier::ZGEOM*)
    {
        // PC 0x6C18B0.
        if (m_pMusicController->m_lCurrentLocationId == 7)
            m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
    }
    void ZHM3LevelControlM08::CompleteObjective(int objective)
    {
        // PC 0x6C18E0.
        ZHM3LevelControl::CompleteObjective(objective, true);
        if (objective == 1) m_pMusicController->AddToPlayList(2, 53, 0, 0.0f, 2.0f, 0.0f);
        else if (objective == 2)
        {
            auto* entry = m_pMusicController->AddToPlayList(2, 57, 0, 0.0f, 2.0f, 0.0f);
            entry->m_fStartTime = 96.0f;
            entry->m_fFadeIn = 1.0f;
        }
    }
    void ZHM3LevelControlM08::CharacterKilled(Glacier::ZREF actorRef)
    {
        // PC 0x6C1C20.
        ZHM3LevelControl::CharacterKilled(actorRef);
        auto* group = Glacier::ZGEOM::RefToPtr(actorRef)->m_baseGeom->ParentGroup();
        if (Glacier::cstrcmp(Name(group), "BoatGangMember"))
        {
            switch (GangMembersKilled)
            {
            case 0: case 3: m_pMusicController->AddToPlayList(2, 16, 0, 0.0f, 2.0f, 0.0f); break;
            case 1: m_pMusicController->AddToPlayList(2, 17, 0, 0.0f, 2.0f, 0.0f); break;
            case 2: m_pMusicController->AddToPlayList(2, 18, 0, 0.0f, 2.0f, 0.0f); break;
            default: break;
            }
            ++GangMembersKilled;
        }
    }
    void ZHM3LevelControlM08::HitmanPickupItem(Glacier::ZItem* item)
    {
        // PC 0x6C23F0.
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (Glacier::cstrcmp(Name(item), "Item_Parcel_pictures_01"))
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(2267, nullptr, nullptr);
            if (!PicturesTaken)
            {
                m_pMusicController->AddToPlayList(2, 18, 0, 0.0f, 2.0f, 0.0f);
                PicturesTaken = true;
            }
        }
        else if (Glacier::cstrcmp(Name(item), "Item_Cake_01")
            && Glacier::cstrcmp(Name(hitman->m_pCurrentSuit), "WaiterVIP"))
        {
            if (!CakeTaken)
            {
                m_pMusicController->AddToPlayList(2, 28, 0, 0.0f, 2.0f, 0.0f);
                CakeTaken = true;
            }
        }
        else if (Glacier::cstrcmp(Name(item), "Item_VIP_pass") && !VIPPassTaken)
        {
            m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
            VIPPassTaken = true;
        }
    }
    void ZHM3LevelControlM08::HitmanDropItem(Glacier::ZItem* item)
    {
        // PC 0x6C2530.
        if (Glacier::cstrcmp(Name(item), "Item_Parcel_pictures_01"))
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(2268, nullptr, nullptr);
        }
        if (Glacier::cstrcmp(Name(item), "Item_Cake_01")) m_pCakeHack->EnablePickup(false);
    }
    void ZHM3LevelControlM08::OnHitmanChangeClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* geom)
    {
        // PC 0x6C25B0.
        ZHM3LevelControl::OnHitmanChangeClothes(clothes, geom);
        if (geom && (geom->GetObjectId() & ZHM3Actor::m_Mask) == ZHM3Actor::m_Id
            && static_cast<ZHM3Actor*>(geom)->m_eCharacterType != eCharacterType_Civilian)
            m_pMusicController->AddToPlayList(2, 10, 0, 0.0f, 2.0f, 0.0f);
    }
    int ZHM3LevelControlM08::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6C2610.
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        switch (command)
        {
        case 0x839:
        {
            auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(*static_cast<Glacier::ZREF*>(data)));
            ZASSERT(actor);
            actor->Die();
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(m_rDeathBox1, 2106, nullptr);
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(m_rDeathBox2, 2106, nullptr);
            break;
        }
        case 0x8DE: case 0x8DF:
            if (auto* item = hitman->GetRHandItem())
            {
                const auto destination = command == 0x8DE ? m_rBuffetOne : m_rBuffetTwo;
                hitman->StartActionPutDownBurgers(Glacier::ZGEOM::RefToPtr(destination));
                NotifyFoodPlacement(Glacier::ZGEOM::RefToPtr(m_rFoodCycleController), item->GetRef(), destination);
            }
            break;
        case 0x8DD:
            if (auto* item = hitman->GetRHandItem())
            {
                hitman->StartActionPutDownBurgers(Glacier::ZGEOM::RefToPtr(m_rCakeGoesHere));
                ZASSERT(m_pBaseGeom);
                NotifyFoodPlacement(m_pBaseGeom, item->GetRef(), 0);
                static_cast<ZHM3Item*>(item)->m_bForceUnpickable = true;
            }
            break;
        case 0x952:
            if (auto* list = Glacier::ZLIST::m_TrackLinkObjectsInstance)
            {
                if (auto* refs = list->m_pZList)
                {
                    Glacier::RefRun run;
                    refs->RunInitNxtRef(&run);
                    for (auto reference = refs->RunNxtRef(&run); run; reference = refs->RunNxtRef(&run))
                        if (auto* geom = Glacier::ZGEOM::RefToPtr(reference)) geom->SendCommand(0x952, nullptr, nullptr);
                }
            }
            break;
        default: break;
        }
        return ZHM3LevelControl::Command(command, data);
    }
    void ZHM3LevelControlM08::FrameUpdate()
    {
        // PC 0x6C2840.
        ZHM3LevelControl::FrameUpdate();
        if (DisableCakePickupOnFirstFrame)
        {
            if (m_pCakeHack) m_pCakeHack->EnablePickup(false);
            DisableCakePickupOnFirstFrame = false;
        }
        if (m_pCake && m_pCakeHack)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            m_pCake->GetMainItemRootTM(matrix.data, position);
            m_pCakeHack->SetRootTM(matrix, position);
        }
        MoveRiverbanks();
    }
    void ZHM3LevelControlM08::LoadObject(Glacier::IInputSerializerStream& stream)
    { ZHM3LevelControl::LoadObject(stream); ExchangeMusicEvents(stream); }
    void ZHM3LevelControlM08::SaveObject(Glacier::IOutputSerializerStream& stream)
    { ZHM3LevelControl::SaveObject(stream); ExchangeMusicEvents(stream); }

    namespace
    {
        using namespace Glacier::RTP;
#define M08_PROPERTY(Type, Name, Field, Next, Table) \
        ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = 1}, \
            .m_VirtualTable = &VirtualTables::Table, \
            .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM08, Field))};
        M08_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, nullptr, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32)
        M08_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner)
        M08_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32)
        M08_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, Clothes, Data_REFTAB32)
        M08_PROPERTY(Glacier::ZGEOMREF, Boss, m_rBoss, Items, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, CakeGoesHere, m_rCakeGoesHere, Boss, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, BuffetTwo, m_rBuffetTwo, CakeGoesHere, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, BuffetOne, m_rBuffetOne, BuffetTwo, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, FoodCycle, m_rFoodCycleController, BuffetOne, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, ControlledThings, m_rUtilBoxControlledThings, FoodCycle, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, CakeHack, m_rCakeHack, ControlledThings, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, Cake, m_rCake, CakeHack, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, Steam, m_rLeftPartitlesystem1, Cake, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::REFTAB, LeftPropellers, m_pLeftSidePropellarObjects, Steam, Data_REFTAB)
        M08_PROPERTY(Glacier::ZGEOMREF, LeftValve, m_rLeftSideValveStick, LeftPropellers, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, LeftRod, m_rLeftSidePlejelstang, LeftValve, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, LeftPiston, m_rLeftSidePiston, LeftRod, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, DeathBoxTwo, m_rDeathBox2, LeftPiston, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, DeathBoxOne, m_rDeathBox1, DeathBoxTwo, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::REFTAB, RightPropellers, m_pRightSidePropellarObject, DeathBoxOne, Data_REFTAB)
        M08_PROPERTY(Glacier::ZGEOMREF, RightValve, m_rRightSideValveStick, RightPropellers, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, RightRod, m_rRightSidePlejelstang, RightValve, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, RightPiston, m_rRightSidePiston, RightRod, Data_ZGEOMREF)
        M08_PROPERTY(Glacier::ZGEOMREF, Guard, m_rPowerboxGuard, RightPiston, Data_ZGEOMREF)
#undef M08_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM08, ZBoxPrimitive, LevelControlM08,
        0x130, 1, 0x00810514, Guard, ZHM3LevelControl);
}
