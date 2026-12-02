#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM12.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/CCheckInside.h>
#include <Glacier/EventBase/ZRelayMessage.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver Activate("Activate");
        const char* Name(Glacier::ZGEOM* geom)
        {
            const char* name = geom->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }
        int MusicStopped(ZMusicController* music, int)
        {
            // PC 0x6C8740.
            music->m_bIdleListEnabled = true;
            music->m_fMaxIdleTime = 120.0f;
            return 0;
        }
        int AmbientMusic(ZMusicController* music)
        {
            // PC 0x6C8760.
            if (music->m_lCurrentLocationId == 3)
            {
                music->SelectLocationMusic(music->TimesPlayed(9) >= 2 ? 28 : 9, 0, 0.0f, 4.0f);
                return 3;
            }
            if (static_cast<int>(music->m_CurrentMusic.m_eMusic) == 23)
            {
                music->SelectLocationMusic(60, 0, 0.0f, 4.0f);
                return 3;
            }
            return 2;
        }
        int SelectLocation(ZMusicController* music, Glacier::ZREF location)
        {
            // PC 0x6C8CB0.
            const int current = music->m_bPlaying ? static_cast<int>(music->m_CurrentMusic.m_eMusic) : 0;
            const char* clothes = Name(static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCurrentSuit);
            switch (location)
            {
            case 0: return 2;
            case 1:
                if (!Glacier::cstrcmp(clothes, "HMAS_MuseumStaffMale")) return 0;
                return music->SelectLocationMusic(23, 0, 0.0f, 4.0f);
            case 2:
                if ((current && current != 23) || music->TimesPlayed(10) >= 1) return 0;
                return music->SelectLocationMusic(10, 0, 0.0f, 4.0f);
            case 3:
                if (current) return 0;
                return music->SelectLocationMusic(9, 0, 0.0f, 4.0f);
            default: return 0;
            }
        }
        void SetCheckObject(Glacier::ZREF check, Glacier::ZREF object)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(check);
            if (!geom || !object) return;
            if (auto* event = static_cast<Glacier::CCheckInside*>(geom->FindEvent("CheckInside")))
                event->m_rObject = object;
        }
    }

    // PC 0x6C8EA0 inlines derived construction; Init establishes the runtime state.
    ZHM3LevelControlM12::ZHM3LevelControlM12() {}
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM12::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM12::GetProperties() const { return Info; }
    bool ZHM3LevelControlM12::MoveObjectReady() const { return m_rMoveObject == 0; }

    void ZHM3LevelControlM12::Init()
    {
        // PC 0x6C8130: clear move/high-noon state before the base's virtual MusicInit.
        m_rMoveObject = 0;
        m_bHighNoonActive = false;
        m_bHighNoonSilenced = false;
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M12");
        }
        int reference = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("M12_Camera", &reference);
        m_pCamera = Glacier::ZGEOM::RefToPtr(reference);
        reference = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("M12_CameraFlash", &reference);
        m_pCameraFlash = Glacier::ZGEOM::RefToPtr(reference);
    }
    void ZHM3LevelControlM12::AddRelayMessageController(Glacier::ZREF object, Glacier::ZREF receiver)
    {
        // PC 0x6C87D0 inlined helper: reuse an existing relay; receiver is truncated.
        if (!object) return;
        if (auto* geom = Glacier::ZGEOM::RefToPtr(object))
            if (auto* event = static_cast<Glacier::ZRelayMessage*>(geom->FindEvent("RelayMessage")))
                event->m_rObject = static_cast<uint16_t>(receiver);
    }
    void ZHM3LevelControlM12::Init2()
    {
        // PC 0x6C87D0.
        AddRelayMessageController(m_rMontre, m_rMontreAlarm);
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(2);
        if (m_pCameraFlash) m_pCameraFlash->MakeActive();
    }
    void ZHM3LevelControlM12::MusicInit()
    {
        // PC 0x6C8200.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->m_bUseGeneralRules = true;
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 57, 0, 0.0f, 8.0f, 0.0f);
        m_pMusicController->AddToPlayList(1, 56, 0, 0.0f, 8.0f, 0.0f);
        m_pMusicController->m_fActionTime = 10.0f;
        m_pMusicController->m_onLocation = SelectLocation;
        m_pMusicController->m_onStop = MusicStopped;
        m_pMusicController->m_onAmbient = AmbientMusic;
    }
    void ZHM3LevelControlM12::FlashMove_frameupdate()
    {
        // PC 0x6C8520.
        if (!m_pCamera || !m_pCameraFlash) return;
        Glacier::ZVector3 position{};
        Glacier::ZMat3x3 matrix, rotation;
        Glacier::mreset(matrix.data);
        static_cast<Glacier::ZItem*>(m_pCamera)->GetMainItemRootTM(matrix.data, position);
        Glacier::mreset(rotation.data);
        Glacier::mrotaxis(rotation.data, 180.0f, 0.0f, 1.0f, 0.0f);
        Glacier::mmmul(matrix.data, rotation.data);
        m_pCameraFlash->SetRootTM(matrix, position);
    }
    void ZHM3LevelControlM12::FrameUpdate()
    {
        // PC 0x6C8720: base update is last, unlike M01/M08.
        MoveObject_frameupdate();
        FlashMove_frameupdate();
        ZHM3LevelControl::FrameUpdate();
    }
    int ZHM3LevelControlM12::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6C8840.
        ZHM3LevelControl::Command(command, data);
        if (command == 2321)
        {
            ZASSERT(m_pBaseGeom);
            ZASSERT(Activate.m_MessageID);
            m_pBaseGeom->SendCommandRecursive(*static_cast<Glacier::ZREF*>(data), Activate.m_MessageID, nullptr);
            ZASSERT(m_pBaseGeom);
            ZASSERT(Activate.m_MessageID);
            m_pBaseGeom->SendCommand(m_pCameraFlash, Activate.m_MessageID, nullptr);
        }
        else if (command == 2323) m_bHighNoonSilenced = true;
        else if (command == 2324) m_bHighNoonSilenced = false;
        return 0;
    }
    void ZHM3LevelControlM12::MoveObject(Glacier::ZREF object, Glacier::ZREF from,
        Glacier::ZREF to, float duration, float delay)
    {
        // PC 0x6C88F0. The PC overload has a delay in addition to the PS2 arguments.
        if (m_rMoveObject) return;
        if (Glacier::cstrcmp(Name(Glacier::ZGEOM::RefToPtr(object)), "suitcase")) m_fXrayYOffset = 4.0f;
        Glacier::ZVector3 start, end;
        Glacier::ZGEOM::RefToPtr(from)->GetPos(start);
        Glacier::ZGEOM::RefToPtr(to)->GetPos(end);
        m_rMoveObject = object;
        m_vMoveTo = end;
        m_vMoveFrom = start;
        m_fMoveTime = duration;
        m_fMoveStartTime = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs)
            * 0.0009765625 + delay);
    }
    void ZHM3LevelControlM12::MoveObject_frameupdate()
    {
        // PC 0x6C8280.
        const auto start = static_cast<uint64_t>(m_fMoveStartTime * 1024.0);
        float progress = static_cast<float>(static_cast<int32_t>(Glacier::g_pSysInterface->FrameTime.secs - start)
            * 0.0009765625);
        if (!m_rMoveObject || !(progress >= 0.0f)) return;
        const double ratio = static_cast<double>(progress) / m_fMoveTime;
        progress = static_cast<float>(ratio);
        if (ratio >= 0.0) { if (progress > 1.0f) progress = 1.0f; }
        else progress = 0.0f;
        Glacier::ZVector3 position = m_vMoveTo - m_vMoveFrom;
        Glacier::vaddscalar(position, m_vMoveFrom, position, progress);
        auto* geom = Glacier::ZGEOM::RefToPtr(m_rMoveObject);
        position.y += m_fXrayYOffset;
        geom->SetPos(position);
        if (progress == 1.0f)
        {
            if (auto* body = geom->AddEvent("ZGEOM_QRigidBody"))
            {
                auto material = static_cast<Glacier::ZItem*>(geom)->GetItemTemplate()->GetMaterial();
                auto* engine = Glacier::g_pSysInterface->m_pEngineData;
                body->Call(32, nullptr, engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__));
                body->Call(32, &material, engine->RegisterZMsg("SetMaterial", 0, __FILE__, __LINE__));
                bool impactEvents = false;
                body->Call(32, &impactEvents, engine->RegisterZMsg("SendImpactEvent", 0, __FILE__, __LINE__));
                Glacier::SRigidBodyVelocity velocity;
                geom->GetRootTM(velocity.m_mOldMat, velocity.m_vOldPos);
                velocity.m_mMat = velocity.m_mOldMat;
                velocity.m_vPos = velocity.m_vOldPos;
                velocity.m_fTime = 0.035f;
                const Glacier::ZVector3 direction{-1.0f, 0.0f, 0.0f};
                Glacier::vaddscalar(velocity.m_vPos, velocity.m_vPos, direction, 0.035f);
                body->Call(32, &velocity, engine->RegisterZMsg("SetVelocity", 0, __FILE__, __LINE__));
            }
            m_rMoveObject = 0;
        }
    }
    bool ZHM3LevelControlM12::OnHitmanMayDisarmTarget(ZHM3Actor* actor)
    {
        // PC 0x6C86E0.
        return actor != Glacier::ZGEOM::RefToPtr(m_rMrX) && actor != Glacier::ZGEOM::RefToPtr(m_rAlbino);
    }
    void ZHM3LevelControlM12::HitmanThrowItem(Glacier::ZItem* item)
    {
        // PC 0x6C89E0.
        if (!item) return;
        if (m_rCheckInsideMontre)
        {
            if ((item->GetObjectId() & ZHM3ItemTemplateWeapon::m_Mask) == ZHM3ItemTemplateWeapon::m_Id
                || (item->GetObjectId() & ZHM3ItemWeapon::m_Mask) == ZHM3ItemWeapon::m_Id
                || static_cast<int>(item->GetItemTemplate()->GetItemSize()) == 1)
                SetCheckObject(m_rCheckInsideMontre, item->GetRef());
        }
        if (m_rCheckInsideEntrance) SetCheckObject(m_rCheckInsideEntrance, item->GetRef());
        if (m_rCheckInsideEntranceTo) SetCheckObject(m_rCheckInsideEntranceTo, item->GetRef());
    }
    void ZHM3LevelControlM12::BombExploded(ZHM3ItemBomb* bomb)
    {
        // PC 0x6C8B10.
        ZASSERT(m_pBaseGeom);
        auto reference = bomb->GetRef();
        m_pBaseGeom->SendCommand(2322, &reference, nullptr);
        m_pMusicController->EventMusic(60, 0);
    }
    void ZHM3LevelControlM12::DisguiseUsed(Glacier::ZREF disguise)
    {
        // PC 0x6C8B60.
        ZHM3LevelControl::DisguiseUsed(disguise);
        const char* name = Name(Glacier::ZGEOM::RefToPtr(disguise));
        if (Glacier::cstrcmp(name, "Carpenter")) m_pMusicController->AddToPlayList(0, 11, 0, 0.0f, 2.0f, 0.0f);
        else if (Glacier::cstrcmp(name, "MuseumStaffMale")) m_pMusicController->AddToPlayList(0, 4, 0, 0.0f, 2.0f, 0.0f);
        else if (Glacier::cstrcmp(name, "SoldierUSMarine")) m_pMusicController->AddToPlayList(0, 10, 0, 0.0f, 2.0f, 0.0f);
        else if (Glacier::cstrcmp(name, "BodyguardSecretService")) m_pMusicController->AddToPlayList(0, 9, 0, 0.0f, 2.0f, 0.0f);
    }
    void ZHM3LevelControlM12::OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item)
    {
        // PC 0x6C8C40.
        if (Glacier::cstrcmp(Name(container), "TouristSuitcase"))
            m_pMusicController->EventMusic(Glacier::cstrcmp(Name(item), "Equip_Bomb_01") ? 48 : 18, 0);
    }
    void ZHM3LevelControlM12::CharacterKilled(Glacier::ZREF actorRef)
    {
        // PC 0x6C8D80: the designated Albino victim does not alter normal kill statistics.
        if (actorRef == m_rAlbinoVictim)
        {
            auto* actor = Glacier::ZGEOM::RefToPtr(actorRef);
            ChangeToDeadIcon(actor && (actor->GetObjectId() & ZHM3Actor::m_Mask) == ZHM3Actor::m_Id
                ? static_cast<ZHM3Actor*>(actor) : nullptr);
        }
        else ZHM3LevelControl::CharacterKilled(actorRef);
        auto* parent = Glacier::ZGEOM::RefToPtr(actorRef)->m_baseGeom->ParentGroup();
        const char* name = Name(parent);
        if (actorRef == m_rAlbinoVictim) return;
        if (std::strcmp(name, "Targets!AlbinoAssassin!AssassinAlbino_01") == 0)
        {
            m_bHighNoonActive = false;
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pEventCamera->SetPipCamEnabled(true);
            m_pMusicController->AddToPlayList(2, 53, 4, 0.0f, 2.0f, 0.0f);
        }
        else if (std::strcmp(name, "Targets!MrX!MrX_01") == 0)
        {
            if (!m_pMusicController->TimesPlayed(11)) m_pMusicController->EventMusic(11, 1);
            else if (!m_pMusicController->TimesPlayed(12)) m_pMusicController->EventMusic(12, 1);
        }
    }
    void ZHM3LevelControlM12::DisplayBombHint()
    {
        // PC 0x6C8660.
        if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
            osd->AddInfo(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources
                ->GetResourceText("M12/Info/", "AlbinoDisarmBomb"), true);
    }

    namespace
    {
        using namespace Glacier::RTP;
#define M12_PROPERTY(Type, Name, Field, Next, Table, Filter) \
        ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, \
            .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM12, Field))};
        M12_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, nullptr, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner, 1)
        M12_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32, 1)
        M12_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, Clothes, Data_REFTAB32, 1)
        M12_PROPERTY(Glacier::ZGEOM*, CameraFlash, m_pCameraFlash, Items, Data_ZGEOM_ptr, 2)
        M12_PROPERTY(Glacier::ZGEOM*, Camera, m_pCamera, CameraFlash, Data_ZGEOM_ptr, 2)
        M12_PROPERTY(bool, Silenced, m_bHighNoonSilenced, Camera, Data_bool, 2)
        M12_PROPERTY(bool, HighNoon, m_bHighNoonActive, Silenced, Data_bool, 2)
        M12_PROPERTY(float, XrayOffset, m_fXrayYOffset, HighNoon, Data_float, 2)
        M12_PROPERTY(float, MoveStart, m_fMoveStartTime, XrayOffset, Data_float, 2)
        M12_PROPERTY(float, MoveTime, m_fMoveTime, MoveStart, Data_float, 2)
        ZDataProperty<float[3]> MoveFrom{
            .m_Node = {.m_Next = MoveTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3LevelControlM12, m_vMoveFrom))};
        ZDataProperty<float[3]> MoveTo{
            .m_Node = {.m_Next = MoveFrom, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3LevelControlM12, m_vMoveTo))};
        M12_PROPERTY(Glacier::ZGEOMREF, MoveObject, m_rMoveObject, MoveTo, Data_ZGEOMREF, 2)
        M12_PROPERTY(Glacier::ZGEOMREF, EntranceTo, m_rCheckInsideEntranceTo, MoveObject, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, Entrance, m_rCheckInsideEntrance, EntranceTo, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, MontreCheck, m_rCheckInsideMontre, Entrance, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, Alarm, m_rMontreAlarm, MontreCheck, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, Montre, m_rMontre, Alarm, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, Victim, m_rAlbinoVictim, Montre, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, Albino, m_rAlbino, Victim, Data_ZGEOMREF, 1)
        M12_PROPERTY(Glacier::ZGEOMREF, MrX, m_rMrX, Albino, Data_ZGEOMREF, 1)
#undef M12_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM12, ZBoxPrimitive, LevelControlM12,
        0x130, 1, 0x00807228, MrX, ZHM3LevelControl);
}
