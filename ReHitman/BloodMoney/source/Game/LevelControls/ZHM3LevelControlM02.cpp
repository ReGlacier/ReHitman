#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM02.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CCOMType.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/CCheckInside.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Items/ZItemTemplate.h>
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
        Glacier::ZMessageResolver JumpBalcony("msgBalconyJump"), UseAphro("M02_UseAphrodisiac");
        Glacier::ZMessageResolver PourChampagne("M02_PourChampagne"), JacuzziCrash("M02_JacuzziCrash");
        Glacier::ZMessageResolver ExitHelipad("M02_ExitBoxHelipad"), ExitPier("M02_ExitBoxPier");
        Glacier::ZMessageResolver DeathCut("msgDeathCutM02"), CutEnd("CutEnd");
        // PC0x6B83A6 stores a pointer to0x818570 before item processing. No read xrefs to the slot.
        const uint8_t DropItemMarkerBytes[]{0xEC,0xAF,0xCA,0x36,0xB7,0x0D,0x39,0xE7,
            0xFD,0xEA,0x23,0x75,0x0E,0x7F,0x9D,0xB1,0x8C,0x44,0x83,0x72,0x0D,0x2A,0x5A,0x70,
            0xEC,0x09,0xB3,0xD9,0x4E,0xBE,0xAB,0x81};
        const char* Name(Glacier::ZGEOM* geom)
        { const char* name = geom->m_baseGeom->m_Name; return name ? name : "<NONAME>"; }
        void Send(Glacier::ZGEOM* host, Glacier::ZREF target, const char* name, void* data = nullptr)
        {
            ZASSERT(host);
            const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__);
            host->SendCommand(target, message, data);
        }
    }
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControlM02, const uint8_t*, s_DropItemMarker, 0x9B40E0, nullptr);
    ZHM3LevelControlM02::ZHM3LevelControlM02() {} // Native factory0x6B8AB0 only constructs the base.
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM02::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM02::GetProperties() const { return Info; }
    Glacier::ZREF ZHM3LevelControlM02::GetJacuzziWaterBox() const { return m_rJacuzziWaterBox; }
    void ZHM3LevelControlM02::Init()
    {
        // PC0x6B7250.
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M02");
        }
        m_JacuzziGoner = false;
        m_bPornBossDead = m_bGovenorSonDead = m_bVideoTapeRetrieved = m_bCompletedAfterMovie = false;
        m_bHeliKeyRetrieved = true;
        s_Music_FirstTimeInFilmRoom = s_Music_AlarmOn = true;
        s_Music_PornBossKilled = s_Music_GovenerSonKilled = s_Music_JacuzziCrash = s_Music_LaserBeamFront = false;
        ZASSERT(m_pBaseGeom);
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal("CutDeathM02",
            static_cast<int>(m_pBaseGeom->GetRef()), Glacier::CCOM_TYPE_REF);
    }
    void ZHM3LevelControlM02::Init2()
    {
        // PC0x6B7330.
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(2);
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
#define M02_MESSAGE(Field, Name) Field = engine->RegisterZMsg(Name, 0, __FILE__, __LINE__)
        M02_MESSAGE(m_msgJumpBalcony, "msgBalconyJump");
        M02_MESSAGE(msg_CheckInsideEnter, "CheckInsideEnter"); M02_MESSAGE(msg_CheckInsideLeave, "CheckInsideLeave");
        M02_MESSAGE(msg_M02_UseAphrodisiac, "M02_UseAphrodisiac");
        M02_MESSAGE(msg_M02_UseAphrodisiacAlternativ, "M02_UseAphrodisiacAlternative");
        M02_MESSAGE(msg_M02_PourChampagne, "M02_PourChampagne"); M02_MESSAGE(msg_M02_Jacuzzicrash, "M02_JacuzziCrash");
        M02_MESSAGE(msg_M02_ExitBoxPier, "M02_ExitBoxPier"); M02_MESSAGE(msg_M02_ExitBoxHelipad, "M02_ExitBoxHelipad");
        M02_MESSAGE(msg_M02_HeliKeyCheck, "M02_HeliKeyCheck"); M02_MESSAGE(msg_M02_CompleteLevelHelipad, "M02_CompleteLevelHelipad");
#undef M02_MESSAGE
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        m_pAniHMPoisonBottle = hitman->GetAnimHeaderFromHandleName("/_Special/Poison_Martini");
        int reference = 0;
        engine->GetSceneCom()->GetVal("M02PFCollection", &reference);
        if (auto* geom = Glacier::ZGEOM::RefToPtr(reference))
        {
            m_pPFCollection = static_cast<ZPostFilterCollectionEvent*>(geom->FindEvent("PostFilterCollection"));
            ZASSERT(m_pPFCollection);
            m_pPF = static_cast<ZPostFilterEvent*>(hitman->m_pCameraControl->m_pBaseGeom->FindEvent("PostFilter"));
            if (m_pPF)
            { const auto prim = m_pPFCollection->GetPostfilterIndex(0); m_pPF->SetiPrim(prim); }
        }
        SetTargetNum(m_rPornBoss, 1); SetTargetNum(m_rGovernorSon, 2);
        Send(m_pBaseGeom, m_rExitBoxPier, "ActionHide");
        Send(m_pBaseGeom, m_rExitBoxHelipad, "ActionHide");
    }
    void ZHM3LevelControlM02::CheckForObjectives()
    {
        // PC0x6B7A80.
        if (!m_bVideoTapeRetrieved)
        { Send(m_pBaseGeom, m_rExitBoxPier, "ActionHide"); Send(m_pBaseGeom, m_rExitBoxHelipad, "ActionHide"); }
        if (m_bPornBossDead && m_bGovenorSonDead && m_bVideoTapeRetrieved)
        { Send(m_pBaseGeom, m_rExitBoxPier, "ActionShow"); Send(m_pBaseGeom, m_rExitBoxHelipad, "ActionShow"); }
    }
    void ZHM3LevelControlM02::AddJacuzziPathfinderCutout()
    {
        // PC0x6B8420 closes a pathfinder exit; do not transplant iOS's different dynamic-obstacle body.
        auto* pathfinder = Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        auto* geom = Glacier::ZGEOM::RefToPtr(m_rJacuzziPathfinderCutout);
        ZASSERT(geom && (geom->GetObjectId() & Glacier::ZGEOM::m_Mask) == Glacier::ZGEOM::m_Id);
        Glacier::ZVector3 position;
        geom->GetPos(position);
        pathfinder->CloseExit(position);
        m_JacuzziGoner = true;
    }
    void ZHM3LevelControlM02::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    { ZHM3LevelControl::LoadSave(stream, saving); if (!saving && m_JacuzziGoner) AddJacuzziPathfinderCutout(); }
    void ZHM3LevelControlM02::LoadObject(Glacier::IInputSerializerStream& stream)
    { ZHM3LevelControl::LoadObject(stream); ExchangeMusicState(stream); }
    void ZHM3LevelControlM02::SaveObject(Glacier::IOutputSerializerStream& stream)
    { ZHM3LevelControl::SaveObject(stream); ExchangeMusicState(stream); }
    void ZHM3LevelControlM02::CharacterKilled(Glacier::ZREF actor)
    {
        // PC0x6B8220.
        ZHM3LevelControl::CharacterKilled(actor);
        if (actor == m_rPornBoss)
        {
            m_bPornBossDead = true; CompleteObjective(1, true); CheckForObjectives();
            s_Music_PornBossKilled = true; m_pMusicController->AddToPlayList(2, 60, 0, 0.0f, 2.0f, 0.0f);
        }
        else if (actor == m_rGovernorSon)
        {
            m_bGovenorSonDead = true; CompleteObjective(2, true); CheckForObjectives();
            s_Music_GovenerSonKilled = true;
            m_pMusicController->AddToPlayList(2, s_Music_JacuzziCrash ? 60 : 53, 0, 0.0f, 2.0f, 0.0f);
        }
    }
    void ZHM3LevelControlM02::HitmanPickupItem(Glacier::ZItem* item)
    {
        // PC0x6B82D0 uses template names, not instantiated item names.
        if (Glacier::cstrcmp(Name(item->GetItemTemplate()), "VHSCassette_01"))
        { m_bVideoTapeRetrieved = true; CompleteObjective(3, true); CheckForObjectives(); }
        if (Glacier::cstrcmp(Name(item->GetItemTemplate()), "aphro"))
            if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rPianoBartender))
                geom->SendCommand(Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                    "M02_HitmanHasAphrodisiac", 0, __FILE__, __LINE__), nullptr, nullptr);
    }
    void ZHM3LevelControlM02::HitmanDropItem(Glacier::ZItem* item)
    {
        // PC0x6B83A0, including the native pointer-marker write before the template lookup.
        s_DropItemMarker = DropItemMarkerBytes;
        if (Glacier::cstrcmp(Name(item->GetItemTemplate()), "VHSCassette_01"))
        { m_bVideoTapeRetrieved = false; UnCompleteObjective(3); CheckForObjectives(); }
    }
    void ZHM3LevelControlM02::HitmanThrowItem(Glacier::ZItem* item)
    {
        // PC0x6B71D0.
        if (m_rLaserBeamCheckInside)
            if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rLaserBeamCheckInside))
                if (auto* check = static_cast<Glacier::CCheckInside*>(geom->FindEvent("CheckInside"))) check->m_rObject = item->GetRef();
    }
    void ZHM3LevelControlM02::DisguiseUsed(Glacier::ZREF disguise)
    {
        // PC0x6B7E70: base accounting is after both independent substring checks.
        if (std::strstr(Name(Glacier::ZGEOM::RefToPtr(disguise)), "Santa"))
        { auto* e = m_pMusicController->AddToPlayList(0, 10, 0, 0.0f, 2.0f, 0.0f); e->m_lFlags = 0; e->m_fFadeIn = 0.5f; e->m_fFadeOut = 4.0f; }
        if (std::strstr(Name(Glacier::ZGEOM::RefToPtr(disguise)), "_VIP"))
        { auto* e = m_pMusicController->AddToPlayList(0, 2, 0, 0.0f, 2.0f, 0.0f); e->m_lFlags = 0; e->m_fFadeIn = 0.5f; e->m_fFadeOut = 4.0f; }
        ZHM3LevelControl::DisguiseUsed(disguise);
    }
    void ZHM3LevelControlM02::OnHitmanBreakUtilBox(Glacier::ZGEOM* box)
    {
        // PC0x6B79C0.
        auto reference = box->GetRef();
        Send(m_pBaseGeom, m_rStaffFuseboxGuard, "BreakUtilBox", &reference);
        reference = box->GetRef();
        m_pBaseGeom->SendCommand(2155, &reference, nullptr);
        if (!m_pMusicController->m_bPlaying || static_cast<int>(m_pMusicController->m_CurrentMusic.m_eMusic) != 4)
            m_pMusicController->AddToPlayList(2, 14, 0, 0.0f, 2.0f, 0.0f);
    }
    void ZHM3LevelControlM02::OnUtilBoxRepaired(Glacier::ZGEOM* box)
    { auto reference = box->GetRef(); m_pBaseGeom->SendCommand(2156, &reference, nullptr); } // PC0x6BE160.
    bool ZHM3LevelControlM02::CanHitmanOperateGenericAction(Glacier::ZAction* action, bool& handled)
    {
        // PC0x6B7670, including the initial oriented-box gate.
        handled = false;
        auto* geom = action->m_pBaseGeom;
        ZASSERT(geom);
        Glacier::ZMat3x3 actionMatrix, hitmanMatrix;
        Glacier::ZVector3 actionPosition, center, size, hitmanPosition;
        geom->GetRootTM(actionMatrix, actionPosition);
        ZASSERT(action->m_pBaseGeom); action->m_pBaseGeom->GetCen(center);
        ZASSERT(action->m_pBaseGeom); action->m_pBaseGeom->GetSize(size);
        size.y += 20.0f;
        Glacier::vmmul(center, actionMatrix.data);
        actionPosition += center;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        hitman->GetRootCenter(hitmanMatrix, hitmanPosition);
        const Glacier::ZVector3 hitmanSize{90.0f, 40.0f, 90.0f};
        if (!Glacier::rectBoxColi(hitmanMatrix.data, hitmanPosition, hitmanSize, actionMatrix.data, actionPosition, size)) return false;
        if (Glacier::cstrcmp(Name(geom), "Food_GovenorSonDrink_01"))
        {
            handled = true;
            Glacier::ZVector3 h{}, g{}; geom->GetRootPoint(g); hitman->GetRootPoint(h);
            if (Glacier::vdist(g, h) > 150.0f) return false;
            geom->GetLocalPoint(h); hitman->GetLocalPoint(g);
        }
        auto* drink = Glacier::ZGEOM::RefToPtr(m_rGovSonDrink);
        auto* aphro = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rAphrodisiac));
        auto* bottle = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rBottleChampagne));
        if (drink && aphro && bottle && hitman)
        {
            ZASSERT(action->m_pBaseGeom);
            if (action->m_pBaseGeom == drink)
            { handled = true; return aphro->GetItemOwner() == hitman || bottle->GetItemOwner() == hitman; }
        }
        auto* vipDrink = static_cast<ZHM3Item*>(Glacier::ZGEOM::RefToPtr(m_rVIPDrink));
        if (!Glacier::ZGEOM::RefToPtr(m_rBottleChampagne) || !vipDrink) return false;
        bool poisoned = false;
        vipDrink->GetPropertyPoisonInfected(poisoned);
        ZASSERT(action->m_pBaseGeom);
        if (action->m_pBaseGeom != vipDrink) return false;
        handled = true;
        if (poisoned) return false;
        auto* right = hitman->GetRHandItem(); auto* left = hitman->GetLHandItem();
        return (right && geom_cast<ZHM3Item>(right) && right->GetRef() == m_rBottleChampagne)
            || (left && geom_cast<ZHM3Item>(left) && left->GetRef() == m_rBottleChampagne);
    }
    int ZHM3LevelControlM02::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC0x6B84C0; PC case order and calls win over iOS additions.
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* hitman = game->m_Hitman3;
        ZHM3LevelControl::Command(command, data);
        ZASSERT(JumpBalcony.m_MessageID);
        if (command == JumpBalcony.m_MessageID) { hitman->StartActionBalconyJump(nullptr); return 0; }
        ZASSERT(ExitPier.m_MessageID);
        if (command == ExitPier.m_MessageID)
        { if (m_bGovenorSonDead && m_bPornBossDead && m_bVideoTapeRetrieved) MissionCompleted(); return 0; }
        ZASSERT(ExitHelipad.m_MessageID);
        if (command == ExitHelipad.m_MessageID)
        {
            if (m_bGovenorSonDead && m_bPornBossDead && m_bVideoTapeRetrieved && m_bHeliKeyRetrieved)
            {
                game->m_pEventCamera->ClearEvents();
                ZASSERT(m_pBaseGeom);
                const auto caller = m_pBaseGeom->GetRef();
                Send(m_pBaseGeom, m_rEscapeVideoPlayer, "CutSequence_StartScene", reinterpret_cast<void*>(static_cast<uintptr_t>(caller)));
                m_bCompletedAfterMovie = true;
            }
            return 0;
        }
        ZASSERT(UseAphro.m_MessageID);
        if (command == UseAphro.m_MessageID)
        {
            auto* drink = Glacier::ZGEOM::RefToPtr(m_rGovSonDrink);
            if (auto* item = geom_cast<ZHM3Item>(drink)) item->m_ItemProperties |= 8u;
            auto* bottle = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rBottleChampagne));
            auto* aphro = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rAphrodisiac));
            Glacier::ZItem* held = nullptr;
            if (hitman && bottle && aphro)
            {
                if (hitman->GetLHandItem() == aphro) held = aphro;
                else if (hitman->GetLHandItem() == bottle) held = bottle;
                else if (aphro->GetItemOwner() == hitman) held = aphro;
                else if (bottle->GetItemOwner() == hitman) held = bottle;
            }
            if (!hitman || !held || !geom_cast<ZHM3Item>(held)) return 0;
            hitman->StartActionPoisonBottle(held, drink);
            Glacier::ZGEOM::RefToPtr(m_rPilot)->SendCommand(2199, nullptr, nullptr);
            Send(m_pBaseGeom, m_rGovSonDrink, "ActionHide");
            Send(m_pBaseGeom, m_rGovernorSon, "M02_DrinkAphro");
            m_bAphroUsed = true;
            return 0;
        }
        ZASSERT(PourChampagne.m_MessageID);
        if (command == PourChampagne.m_MessageID)
        {
            bool poisoned = false;
            if (auto* bottle = geom_cast<ZHM3Item>(Glacier::ZGEOM::RefToPtr(m_rBottleChampagne))) bottle->GetPropertyPoisonInfected(poisoned);
            auto* drink = Glacier::ZGEOM::RefToPtr(m_rVIPDrink);
            if (poisoned) if (auto* item = geom_cast<ZHM3Item>(drink)) item->m_ItemProperties |= 1u;
            Send(m_pBaseGeom, drink ? drink->GetRef() : 0, "ActionHide");
            Send(m_pBaseGeom, m_rVIPGuest, "evM02_DrinkServed");
            return 0;
        }
        ZASSERT(JacuzziCrash.m_MessageID);
        if (command == JacuzziCrash.m_MessageID)
        {
            s_Music_JacuzziCrash = true;
            const Glacier::ZREF* targets[]{&m_rGovernorSon, &m_rPilot, &m_rSlapGirl, &m_rJacuzziGirl1, &m_rJacuzziGirl2, &m_rJacuzziGirl3};
            for (auto* target : targets)
            { ZASSERT(m_pBaseGeom); ZASSERT(JacuzziCrash.m_MessageID); m_pBaseGeom->SendCommand(*target, JacuzziCrash.m_MessageID, nullptr); }
            AddJacuzziPathfinderCutout();
            return 0;
        }
        ZASSERT(DeathCut.m_MessageID);
        if (command == DeathCut.m_MessageID) { MissionFailed("AllLevels/Interface/MissionFailed/HitmanDied"); return 0; }
        ZASSERT(CutEnd.m_MessageID);
        if (command == CutEnd.m_MessageID) { if (m_bCompletedAfterMovie) MissionCompleted(); }
        else if (command == 2504) s_Music_AlarmOn = true;
        else if (command == 2505) s_Music_AlarmOn = false;
        return 0;
    }
}
