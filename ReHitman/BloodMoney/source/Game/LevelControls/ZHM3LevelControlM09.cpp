#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM09.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3ClothBundle.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Physics/Fysix/ZWaterBox.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    namespace
    {
        bool PriestClothes, GuestClothes, WeddingBell, BibleBomb, Invitation;
        Glacier::ZMessageResolver WeddingActivated("WeddingbellActivated");
        Glacier::ZMessageResolver WeddingDeactivated("WeddingbellDeactivated");
        Glacier::ZMessageResolver Fatness("Fatness");
        const char* Name(Glacier::ZGEOM* geom)
        {
            const char* name = geom->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }
        int SelectLocation(ZMusicController* music, Glacier::ZREF location)
        {
            // PC 0x6C3270.
            if (music->m_lMode == 0 && music->m_lPreviousLocationId == 6)
            { music->SetCurrentFade(6.0f); return 0; }
            int response = static_cast<int>(location);
            if (location != 1 && location != 6 && music->TryKeepLocationMusic(response)) return response;
            auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            auto* level = static_cast<ZHM3LevelControlM09*>(game->m_LevelControl);
            switch (location)
            {
            case 0: music->SetCurrentFade(6.0f); return 0;
            case 1:
                if (music->m_lMode != 0) return 2;
                music->SetCurrentFade(6.0f); return 0;
            case 2: music->AddToPlayList(0, 8, 0, 12.0f, 2.0f, 0.0f); return 0;
            case 3:
                if (!game->m_Hitman3->IsCarryingSuitcase(true) || !level->m_bIsGroomOnBandstan) return 2;
                music->AddToPlayList(0, 28, 0, 10.0f, 2.0f, 0.0f); return 0;
            case 5:
                if (!level->m_bIsGroomOnBandstan) return 2;
                [[fallthrough]];
            case 4: music->AddToPlayList(0, 4, 0, 15.0f, 2.0f, 0.0f); return 0;
            case 6: music->AddToPlayList(0, 36, 0, 15.0f, 2.0f, 0.0f); return 0;
            default: return 2;
            }
        }
        int MusicStopped(ZMusicController* music, int)
        {
            // Shared PC 0x6C1A80.
            if (music->m_lMode == 0 || music->m_lMode == 3) music->Resume3DMusic(8.0f);
            return 0;
        }
        int MusicAction(ZMusicController* music, SPlayListEntry* entry)
        {
            // PC 0x6C33F0.
            music->Stop3DMusic(6.0f);
            entry->m_fDelay = 7.0f;
            return 0;
        }
        int MusicStarted(ZMusicController* music, SPlayListEntry* entry, int)
        { return MusicAction(music, entry); }
        void ExchangeMusicEvents(Glacier::ISerializerStream& stream)
        {
            // PC 0x6C39D0 / 0x6C3AF0, machine-code verified token order.
            if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame)) return;
            stream.Exchange("g_MusicControllerM09__Event__ChangedClothes__Priest", PriestClothes);
            stream.Exchange("g_MusicControllerM09__Event__ChangedClothes__Guests", GuestClothes);
            stream.Exchange("g_MusicControllerM09__Event__WeddingBell", WeddingBell);
            stream.Exchange("g_MusicControllerM09__Event__PlacedBomb", BibleBomb);
            stream.Exchange("g_MusicControllerM09__Event__PickupInvitation", Invitation);
        }
    }

    ZHM3LevelControlM09::ZHM3LevelControlM09()
        : m_rtAlligators(3, 0), m_fWaterBoxSendTime(0.0f), m_rtNoobs(1, 0),
          m_bBoatArriveDone(false), m_rtFemaleDancers(1, 0)
    {
        // VERIFIED WITH PC AT 0x6C3C10
    }
    ZHM3LevelControlM09::~ZHM3LevelControlM09() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM09::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM09::GetProperties() const { return Info; }
    bool ZHM3LevelControlM09::IsGroomOnBandstand() { return m_bIsGroomOnBandstan; }

    void ZHM3LevelControlM09::Init()
    {
        // PC 0x6C2D70.
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M09");
        }
        m_bIsGroomOnBandstan = false;
        m_bNoobsDone = false;
        m_bCanHitmanDance = false;
        m_bDancing = false;
        m_fDanceWaitTimer = 0.0f;
        m_rDancePartner = 0;
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(2);
    }
    void ZHM3LevelControlM09::PostInit2()
    {
        // PC 0x6C2E10.
        ZHM3LevelControl::PostInit2();
        m_pAnimSquareDance = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3
            ->GetAnimHeaderFromHandleName("/_Special/SquareDance");
    }
    void ZHM3LevelControlM09::MusicInit()
    {
        // PC 0x6C3100.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 54, 0, 1.5f, 3.0f, 0.0f);
        m_pMusicController->m_onLocation = SelectLocation;
        m_pMusicController->m_onStop = MusicStopped;
        m_pMusicController->m_onStart = MusicStarted;
        m_pMusicController->m_onAction = MusicAction;
        PriestClothes = GuestClothes = WeddingBell = BibleBomb = Invitation = false;
    }
    void ZHM3LevelControlM09::OnHitmanBreakUtilBox(Glacier::ZGEOM* box)
    {
        // PC 0x6C3190.
        if (box->GetRef() == m_rFuseBox01)
        {
            auto reference = box->GetRef();
            Glacier::ZGEOM::RefToPtr(m_rFuseBoxGuard01)->SendCommand(2155, &reference, nullptr);
        }
    }
    void ZHM3LevelControlM09::CompleteObjective(int objective)
    {
        // PC 0x6C31E0.
        ZHM3LevelControl::CompleteObjective(objective, true);
        if (objective == 1)
        {
            if (static_cast<int>(m_pMusicController->m_CurrentMusic.m_eMusic) == 5)
                m_pMusicController->ClearPlayList(0);
            m_pMusicController->AddToPlayList(2, 23, 0, 0.0f, 2.0f, 0.0f);
        }
        else if (objective == 2) m_pMusicController->AddToPlayList(2, 13, 0, 0.0f, 2.0f, 0.0f);
    }
    void ZHM3LevelControlM09::OnBombPlaced(ZHM3ItemBomb*)
    { m_pMusicController->AddToPlayList(2, 18, 0, 0.0f, 2.0f, 0.0f); }
    void ZHM3LevelControlM09::HitmanPickupItem(Glacier::ZItem* item)
    {
        // PC 0x6C3410.
        ZHM3LevelControl::HitmanPickupItem(item);
        if (!Invitation && Glacier::cstrcmp(Name(item), "invitation"))
        {
            m_pMusicController->AddToPlayList(2, 12, 0, 0.0f, 2.0f, 0.0f);
            Invitation = true;
        }
    }
    void ZHM3LevelControlM09::OnHitmanChangeClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* actor)
    {
        // PC 0x6C3470.
        ZHM3LevelControl::OnHitmanChangeClothes(clothes, actor);
        if (m_pMusicController->m_lMode == 1 || !actor
            || (actor->GetObjectId() & ZHM3Actor::m_Mask) != ZHM3Actor::m_Id) return;
        const char* name = Name(clothes->GetClothBundle());
        if (!PriestClothes && Glacier::cstrcmp(name, "priest"))
        {
            PriestClothes = true;
            m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
        }
        if (!GuestClothes && Glacier::cstrcmp(name, "guest"))
        {
            GuestClothes = true;
            m_pMusicController->AddToPlayList(2, 12, 0, 0.0f, 2.0f, 0.0f);
        }
    }
    void ZHM3LevelControlM09::OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item)
    {
        // PC 0x6C3550.
        const char* containerName = Name(container);
        const char* itemName = Name(item);
        if (!BibleBomb && Glacier::cstrcmp(itemName, "bomb") && Glacier::cstrcmp(containerName, "bible"))
        {
            m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
            BibleBomb = true;
        }
    }
    int ZHM3LevelControlM09::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6C2E40: deliberately does not call base Command.
        ZASSERT(WeddingActivated.m_MessageID);
        if (command == WeddingActivated.m_MessageID)
        {
            if (!WeddingBell)
            {
                m_pMusicController->AddToPlayList(2, 49, 0, 0.0f, 2.0f, 0.0f);
                WeddingBell = true;
            }
            return 0;
        }
        ZASSERT(WeddingDeactivated.m_MessageID);
        if (command == WeddingDeactivated.m_MessageID) return 0;
        switch (command)
        {
        case 0x8E5: m_bIsGroomOnBandstan = true; return 0;
        case 0x8E6: m_bIsGroomOnBandstan = false; return 0;
        case 0x811:
            if (auto* box = static_cast<Glacier::ZWaterBox*>(Glacier::ZGEOM::RefToPtr(m_rWaterBox)))
                if (const auto reference = *static_cast<Glacier::ZREF*>(data)) box->Remove(reference);
            return 0;
        case 0x8E2:
            if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
                osd->AddInfo(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources
                    ->GetResourceText("AllLevels/Info", "NeedKeyToEscape"), true);
            return 0;
        default: break;
        }
        ZASSERT(Fatness.m_MessageID);
        if (command == Fatness.m_MessageID && !m_bNoobsDone)
        {
            m_bNoobsDone = true;
            Glacier::RefRun run;
            m_rtNoobs.RunInitNxtRef(&run);
            for (auto reference = m_rtNoobs.RunNxtRef(&run); run; reference = m_rtNoobs.RunNxtRef(&run))
            {
                if (auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(reference)))
                {
                    actor->OnChangeNude();
                    actor->SendCommand(2272, nullptr, nullptr);
                }
            }
            return 0;
        }
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        switch (command)
        {
        case 0x8E9: m_bCanHitmanDance = true; break;
        case 0x8EA: m_bCanHitmanDance = false; break;
        case 0x8EC:
            if (m_fDanceWaitTimer == 999.0f)
            {
                if (!hitman->GetLHandItem() && !hitman->GetRHandItem())
                {
                    hitman->StopAllAnims(true);
                    hitman->ActivateAnim(m_pAnimSquareDance, 5);
                    m_bDancing = true;
                }
            }
            else if (m_rDancePartner)
                Glacier::ZGEOM::RefToPtr(m_rDancePartner)->SendCommand(2285, nullptr, nullptr);
            break;
        case 0x8ED:
            m_fDanceWaitTimer = 0.0f;
            if (m_bDancing) { m_bDancing = false; hitman->StopAllAnims(true); }
            break;
        default: break;
        }
        return 0;
    }
    void ZHM3LevelControlM09::LoadObject(Glacier::IInputSerializerStream& stream)
    { ZHM3LevelControl::LoadObject(stream); ExchangeMusicEvents(stream); }
    void ZHM3LevelControlM09::SaveObject(Glacier::IOutputSerializerStream& stream)
    { ZHM3LevelControl::SaveObject(stream); ExchangeMusicEvents(stream); }

    namespace
    {
        using namespace Glacier::RTP;
#define M09_PROPERTY(Type, Name, Field, Next, Table, Filter) \
        ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, \
            .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM09, Field))};
        M09_PROPERTY(Glacier::ZGEOMREF, Partner, m_rDancePartner, nullptr, Data_ZGEOMREF, 2)
        M09_PROPERTY(float, DanceTime, m_fDanceWaitTimer, Partner, Data_float, 2)
        M09_PROPERTY(bool, Dancing, m_bDancing, DanceTime, Data_bool, 2)
        M09_PROPERTY(bool, CanDance, m_bCanHitmanDance, Dancing, Data_bool, 2)
        M09_PROPERTY(Glacier::REFTAB, Dancers, m_rtFemaleDancers, CanDance, Data_REFTAB, 1)
        M09_PROPERTY(bool, BoatDone, m_bBoatArriveDone, Dancers, Data_bool, 2)
        M09_PROPERTY(uint32_t, BoatSound, m_rSoundBoatArrive, BoatDone, Data_uint, 1)
        M09_PROPERTY(bool, NoobsDone, m_bNoobsDone, BoatSound, Data_bool, 2)
        M09_PROPERTY(Glacier::REFTAB, Noobs, m_rtNoobs, NoobsDone, Data_REFTAB, 1)
        M09_PROPERTY(float, PollTime, m_fWaterBoxSendTime, Noobs, Data_float, 2)
        M09_PROPERTY(bool, Groom, m_bIsGroomOnBandstan, PollTime, Data_bool, 2)
        M09_PROPERTY(Glacier::ZGEOMREF, WaterBox, m_rWaterBox, Groom, Data_ZGEOMREF, 1)
        M09_PROPERTY(Glacier::REFTAB, Alligators, m_rtAlligators, WaterBox, Data_REFTAB, 1)
        M09_PROPERTY(Glacier::ZGEOMREF, Guard, m_rFuseBoxGuard01, Alligators, Data_ZGEOMREF, 1)
        M09_PROPERTY(Glacier::ZGEOMREF, Fuse, m_rFuseBox01, Guard, Data_ZGEOMREF, 1)
        M09_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, Fuse, Data_ZGEOMREF, 1)
        M09_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32, 1)
        M09_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF, 1)
        M09_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner, 1)
        M09_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32, 1)
        M09_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, Clothes, Data_REFTAB32, 1)
#undef M09_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM09, ZBoxPrimitive, LevelControlM09,
        0x130, 1, 0x00811518, Items, ZHM3LevelControl);
}
