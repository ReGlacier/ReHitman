#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM11.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZKnifeThrower.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CCOMType.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Physics/Fysix/ZWaterBox.h>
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
        Glacier::ZMessageResolver Activate("Activate"), KaraokeStarted("KaraokeStarted"), DeathCut("msgDeathCutM11");
        const char* Name(Glacier::ZGEOM* geom)
        {
            const char* name = geom->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }
        int Current(ZMusicController* music) { return static_cast<int>(music->m_CurrentMusic.m_eMusic); }
        int MusicEvent(ZMusicController*, SPlayListEntry*, int) { return 0; } // Authentic PC0x6B3640 zero callback.
    }
    ZHM3LevelControlM11::ZHM3LevelControlM11() : m_lNoDisarm(4, 0), m_lPuke(1, 0), m_lBurn(6, 0)
    {
        // PC 0x6C7D80.
        m_rBarfingGuy = m_rPartyGirlArranger = 0;
        m_bColiCheckArranger = m_bColiCheckAngel = false;
        m_pArranger = m_pAngel = nullptr;
        m_fTimeNoDamage = m_fWaterBoxSendTime = 0.0f;
        m_bBurnArranger = false;
        m_fTimeBurnArranger = 0.0f;
        m_rSpittingPerson = 0;
        m_bProjectorRunning = false;
        m_TimeKaraokeStarted = 0.0f;
        m_rCrowdController = 0;
        for (unsigned i = 0; i < 3; ++i)
        { m_pColiCheckItem[i] = nullptr; m_pColiCheckActor[i] = nullptr; m_fColiCheckLength[i] = 0.0f; }
        m_rKaraokeSinger = m_rKaraokeVocals = 0;
        m_pMusicController->m_lPending3DMusicTransition = 0;
        s_Music_PlayKaraoke = false;
    }
    ZHM3LevelControlM11::~ZHM3LevelControlM11() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM11::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM11::GetProperties() const { return Info; }
    void ZHM3LevelControlM11::Init()
    {
        // PC 0x6C6EE0 is unrecognized as a function by IDA; all160 instruction bytes inspected.
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M11");
        }
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        ZASSERT(m_pBaseGeom);
        engine->GetSceneCom()->SetVal("CutDeathM11", static_cast<int>(m_pBaseGeom->GetRef()), Glacier::CCOM_TYPE_REF);
        m_msg_evM11_EscapeCutEnd = engine->RegisterZMsg("evM11_EscapeCutEnd", 0, __FILE__, __LINE__);
    }
    void ZHM3LevelControlM11::Init2()
    {
        // PC 0x6C6180.
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(1);
        int reference = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rCrowd", &reference);
        m_rCrowdController = reference;
    }
    void ZHM3LevelControlM11::PostInit2()
    {
        // PC 0x6C61E0.
        ZHM3LevelControl::PostInit2();
        if (Glacier::g_pSysInterface->m_pSoundDll) m_pMusicController->StopInactive3DMusicObjects();
    }
    void ZHM3LevelControlM11::MusicInit()
    {
        // PC 0x6C6210.
        ZHM3LevelControl::MusicInit();
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 58, 0, 1.5f, 3.0f, 0.0f);
        m_pMusicController->m_onLocation = MusicCallBackLocation;
        m_pMusicController->m_onStart = MusicEvent;
        m_pMusicController->m_onStop = MusicCallBackStopped;
        m_pMusicController->m_onAction = MusicCallBackAction;
        m_pMusicController->m_on3DStopped = Music3dCallBackStopped;
        m_pMusicController->Register3DMusicObject(m_rHellMusic, 0);
        m_pMusicController->Register3DMusicObject(m_rHeavenMusic, 1);
        m_pMusicController->Register3DMusicObject(m_rKaraokeMusic, 2);
    }
    bool ZHM3LevelControlM11::OnHitmanMayDisarmTarget(ZHM3Actor* actor)
    {
        // PC 0x6C63D0.
        Glacier::RefRun run;
        m_lNoDisarm.RunInitNxtRef(&run);
        for (auto reference = m_lNoDisarm.RunNxtRef(&run); run; reference = m_lNoDisarm.RunNxtRef(&run))
            if (reference && actor == Glacier::ZGEOM::RefToPtr(reference)) return false;
        return true;
    }
    bool ZHM3LevelControlM11::CanHMPutItemIntoElevator(Glacier::ZGEOM*)
    {
        // PC 0x6C6F80.
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        const auto forbidden = [](Glacier::ZItem* item)
        {
            return item && (item->GetObjectId() & ZHM3ItemContainer::m_Mask) == ZHM3ItemContainer::m_Id
                && static_cast<int>(static_cast<ZHM3ItemContainer*>(item)->GetHM3ItemType()) == 99;
        };
        const bool right = forbidden(hitman->GetRHandItem());
        const bool left = forbidden(hitman->GetLHandItem());
        return right || left;
    }
    bool ZHM3LevelControlM11::CanHitmanOperateGenericAction(Glacier::ZAction* action, bool& handled)
    {
        // PC 0x6C7020.
        handled = false;
        auto* geom = action->m_pBaseGeom;
        const char* name = Name(geom);
        float range;
        const bool projector = Glacier::cstrcmp(name, "Projectorswitch") != nullptr;
        if (projector) range = 150.0f;
        else if (Glacier::cstrcmp(Name(geom), "LaptopInfo")) range = 120.0f;
        else return false;
        handled = true;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        Glacier::ZVector3 geomPosition{}, hitmanPosition{};
        geom->GetRootPoint(geomPosition);
        hitman->GetRootPoint(hitmanPosition);
        const float distance = Glacier::vdist(geomPosition, hitmanPosition);
        if (projector ? !(distance <= range) : distance > range) return false;
        geom->GetLocalPoint(hitmanPosition);
        hitman->GetLocalPoint(geomPosition);
        return hitmanPosition.z < 0.0f && geomPosition.z < 0.0f;
    }
    void ZHM3LevelControlM11::CompleteObjective(int objective, bool show)
    {
        // PC 0x6C6880, override of the two-argument base slot65.
        ZHM3LevelControl::CompleteObjective(objective, show);
        if (objective == 3) m_pMusicController->EventMusic(53, 1);
    }
    void ZHM3LevelControlM11::OnActorDropItemsInHand(ZHM3Actor* actor)
    {
        // PC 0x6C6930.
        if (actor != Glacier::ZGEOM::RefToPtr(m_rPartyGirlArranger)) return;
        auto* first = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rArrangerSword1));
        auto* third = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rArrangerSword3));
        if (actor->GetRHandItem() == third)
        {
            actor->AttachRHandItem(0);
            third->SetState(static_cast<Glacier::ITEMSTATE>(2), nullptr);
            first->SetMoving(false);
            first->MakeActive();
            actor->ForceRHandItem(first, false);
        }
    }
    void ZHM3LevelControlM11::DisguiseUsed(Glacier::ZREF disguise)
    {
        // PC 0x6C7200.
        ZHM3LevelControl::DisguiseUsed(disguise);
        const char* name = Name(Glacier::ZGEOM::RefToPtr(disguise));
        if (m_pMusicController->IsAny3DMusicObjectPlaying()) return;
        if (Glacier::cstrcmp(name, "GuestMale_01_Hell"))
        { if (m_pMusicController->m_lCurrentLocationId == 5) m_pMusicController->EventMusic(4, -1); }
        else if (Glacier::cstrcmp(name, "GuestMale_01_Heaven"))
        { if (m_pMusicController->m_lCurrentLocationId == 5) m_pMusicController->EventMusic(49, -1); }
        else if (Glacier::cstrcmp(name, "PartyGuard"))
        { if (!m_pMusicController->IsAny3DMusicObjectPlaying()) m_pMusicController->EventMusic(12, -1); }
        else if (std::strcmp(name, "HM3AS_GuestMale_01_CIA") == 0)
        { if (!m_pMusicController->IsAny3DMusicObjectPlaying()) m_pMusicController->EventMusic(10, 1); }
        else if (Glacier::cstrcmp(name, "chef"))
        { if (!m_pMusicController->IsAny3DMusicObjectPlaying()) m_pMusicController->EventMusic(7, -1); }
    }
    void ZHM3LevelControlM11::CharacterKilled(Glacier::ZREF actor)
    {
        // PC 0x6C7330.
        ZHM3LevelControl::CharacterKilled(actor);
        const char* name = Name(Glacier::ZGEOM::RefToPtr(actor)->m_baseGeom->ParentGroup());
        if (actor == m_rKaraokeSinger)
        { StopKaraoke(); if (Current(m_pMusicController) == 58) m_pMusicController->StopCurrentMusic(10.0f); }
        else if (std::strcmp(name, "Specials!BartenderAssassin!BartenderAssassin") == 0 && Current(m_pMusicController) == 54)
        { m_pMusicController->StopCurrentMusic(10.0f); m_pMusicController->m_lPending3DMusicTransition = 0; }
    }
    int ZHM3LevelControlM11::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6C73D0.
        ZHM3LevelControl::Command(command, data);
        switch (command)
        {
        case 2299:
            ZASSERT(m_pBaseGeom); ZASSERT(Activate.m_MessageID);
            m_pBaseGeom->SendCommandRecursive(*static_cast<Glacier::ZREF*>(data), Activate.m_MessageID, nullptr);
            break;
        case 2307: m_bBurnArranger = true; break;
        case 2300: if (data && *static_cast<Glacier::ZREF*>(data)) m_rSpittingPerson = *static_cast<Glacier::ZREF*>(data); break;
        case 2301:
            m_rKaraokeSinger = *static_cast<Glacier::ZREF*>(data);
            if (m_pMusicController->Is3DMusicObjectPlaying(1))
            { m_pMusicController->Stop3DMusicObject(1, 1.0f); m_pMusicController->m_lPending3DMusicTransition = 41; }
            else if (m_pMusicController->m_bPlaying)
            { m_pMusicController->StopCurrentMusic(2.0f); m_pMusicController->m_lPending3DMusicTransition = 41; }
            else PlayKaraokeMusic();
            break;
        default: break;
        }
        ZASSERT(KaraokeStarted.m_MessageID);
        if (command == KaraokeStarted.m_MessageID) return 0;
        if (command == 2302) { StopKaraoke(); return 0; }
        if (command == 2309)
        {
            if (m_pMusicController->Is3DMusicObjectPlaying(0))
            {
                m_pMusicController->Stop3DMusicObject(0, 0.0f);
                m_pMusicController->End3DMusicObject(0);
                m_pMusicController->m_lPending3DMusicTransition = 54;
            }
            else m_pMusicController->EventMusic(54, 3);
            return 0;
        }
        if (command == 2310)
        { if (!m_pMusicController->IsAny3DMusicObjectPlaying()) m_pMusicController->EventMusic(58, 3); }
        else
        {
            ZASSERT(DeathCut.m_MessageID);
            if (command == DeathCut.m_MessageID) { MissionFailed("/AllLevels/Interface/MissionFailed/HitmanDied"); return 0; }
            if (command == m_msg_evM11_EscapeCutEnd) MissionCompleted();
        }
        return 0;
    }
    void ZHM3LevelControlM11::FrameUpdate()
    {
        // PC 0x6C7FF0.
        ZHM3LevelControl::FrameUpdate();
        ColiCheckForItems();
        if (auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rBarfingGuy)))
        {
            if (static_cast<int>(actor->GetActorState()) != 0)
            {
                Glacier::RefRun run; m_lPuke.RunInitNxtRef(&run);
                for (auto emitter = m_lPuke.RunNxtRef(&run); run; emitter = m_lPuke.RunNxtRef(&run))
                    if (emitter) SetEmitterPosDir(m_rBarfingGuy, emitter, 7);
            }
        }
        auto* spitter = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rSpittingPerson));
        if (m_rSpittingPerson && spitter && static_cast<int>(spitter->GetActorState()) != 0)
            SetEmitterPosDir(m_rSpittingPerson, m_rSpitDrink, 7);
        BurnArranger();
        ProjectorFrameupdate();
        PollWaterBox();
        if (s_Music_PlayKaraoke) PlayKaraokeMusic();
    }
    void ZHM3LevelControlM11::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        // PC0x6C7B20, explicit machine-byte SavedGame gate.
        ZHM3LevelControl::LoadObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            stream.Exchange("ZHM3LevelControlM11::s_Music_PlayKaraoke", s_Music_PlayKaraoke);
    }
    void ZHM3LevelControlM11::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        // PC0x6C7B80.
        ZHM3LevelControl::SaveObject(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            stream.Exchange("ZHM3LevelControlM11::s_Music_PlayKaraoke", s_Music_PlayKaraoke);
    }
    void ZHM3LevelControlM11::AddItemForColiCheck(ZHM3Item* item, ZHM3Actor* actor, float length)
    {
        if (!item || !actor || length == 0.0f) return;
        for (unsigned i = 0; i < 3; ++i) if (!m_pColiCheckItem[i])
        { m_pColiCheckItem[i] = item; m_fColiCheckLength[i] = length; m_pColiCheckActor[i] = actor; return; }
    }
    void ZHM3LevelControlM11::RemoveItemForColiCheck(ZHM3Item* item)
    {
        for (unsigned i = 0; i < 3; ++i) if (m_pColiCheckItem[i] == item)
        { m_pColiCheckItem[i] = nullptr; m_pColiCheckActor[i] = nullptr; m_fColiCheckLength[i] = 0.0f; return; }
    }
    void ZHM3LevelControlM11::ActivateColiForActor(ZHM3Actor* actor)
    { if (actor == m_pArranger) m_bColiCheckArranger = true; else if (actor == m_pAngel) m_bColiCheckAngel = true; }
    void ZHM3LevelControlM11::DeActivateColiForActor(ZHM3Actor* actor)
    { if (actor == m_pArranger) m_bColiCheckArranger = false; else if (actor == m_pAngel) m_bColiCheckAngel = false; }
    void ZHM3LevelControlM11::SetArranger(ZHM3Actor* actor) { m_pArranger = actor; }
    void ZHM3LevelControlM11::SetAngel(ZHM3Actor* actor) { m_pAngel = actor; }
    void ZHM3LevelControlM11::StartProjector(bool enabled) { m_bProjectorRunning = enabled; }
    void ZHM3LevelControlM11::RemoveFromWaterBox(Glacier::ZREF geom)
    { if (geom) if (auto* box = static_cast<Glacier::ZWaterBox*>(Glacier::ZGEOM::RefToPtr(m_rWaterBox))) box->Remove(geom); }
    float ZHM3LevelControlM11::KarokeTimePlayed()
    { return m_TimeKaraokeStarted == 0.0f ? 0.0f : static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625 - m_TimeKaraokeStarted); }
    void ZHM3LevelControlM11::DisableCrowdFrameupdate(bool disabled)
    {
        if (auto* crowd = Glacier::ZGEOM::RefToPtr(m_rCrowdController))
        { if (disabled) crowd->DisableClassCall(16); else crowd->EnableClassCall(16); }
    }
    void ZHM3LevelControlM11::ThrowKnife(Glacier::ZREF reference)
    {
        // PC0x6C7850; called SI implementation was already present.
        auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(reference));
        bool knife = false;
        if (geom_cast<Glacier::ZItemWeapon>(item))
            knife = static_cast<Glacier::ZItemTemplateWeapon*>(item->GetItemTemplate())->GetWeaponType() == Glacier::WT_KNIFE;
        auto* itemOwner = item->GetItemOwner();
        const auto ownerRef = itemOwner ? itemOwner->GetRef() : 0;
        auto* owner = geom_cast<ZHM3Actor>(Glacier::ZGEOM::RefToPtr(ownerRef));
        if (!knife || !owner) return;
        auto* thrower = static_cast<ZKnifeThrower*>(item->AddEvent("ZGEOM_KnifeThrower"));
        if (!thrower) return;
        Glacier::ZVector3 target{};
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->GetRootPoint(target);
        target.y += 100.0f;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        item->GetMainItemRootTM(matrix.data, position);
        owner->AttachRHandItem(0);
        item->SetItemOwner(0, owner->GetOwner(false), true, true);
        item->SetState(Glacier::eIS_NORMAL, nullptr);
        item->SetWorldPosition(position);
        thrower->InitializeThrow(target);
        thrower->m_rOwner = ownerRef;
    }
}
