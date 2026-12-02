#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <Glacier/Geom/ZROOM.h>
#include <BloodMoney/Game/CIngameMap.h>

#include <Glacier/Animation/ZMatPosAnim.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>
#include <cmath>

namespace Hitman
{
    namespace
    {
        ZHM3GameData* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        const char* Name(Glacier::ZGEOM* geom)
        { return geom->m_baseGeom->m_Name ? geom->m_baseGeom->m_Name : "<NONAME>"; }
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
        Glacier::ZAction* Action(Glacier::ZREF ref)
        { return static_cast<Glacier::ZAction*>(Glacier::ZEventBuffer::m_Instance->ConvEventRefToPtr(ref)); }
        void RefreshIcon(Glacier::ZREF ref, int type)
        {
            auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(ref));
            actor->m_eCharacterType = static_cast<decltype(actor->m_eCharacterType)>(type);
            const int icon = actor->GetActorState() ? actor->GetNormalIcon() : actor->GetDeadIcon();
            if (auto* map = Game()->m_IngameMap)
            {
                if (auto* old = map->GetIcon(ref)) map->RemoveIcon(old);
                SIconInstance instance{};
                instance.rGeomObj = ref;
                instance.bVisible = true;
                instance.iIconIndex = icon;
                map->AddIcon(&instance, false);
            }
        }
    }

    bool ZHM3LevelControlM04::s_Music_M04_PickedGateLock;
    bool ZHM3LevelControlM04::s_Music_M04_BrokeInGuardRoom;
    bool ZHM3LevelControlM04::s_Music_M04_DruggedAgent;
    uint8_t ZHM3LevelControlM04::s_Music_M04_TargetsKilled;

    ZHM3LevelControlM04::ZHM3LevelControlM04()
        : m_rTargets(3, 0), m_rTargetPhotos(3, 0),
          m_bHMasBodyguardClothe(0, 0), m_bHMasPatientClothes(0, 0),
          m_bHMasGuardClothes(0, 0), m_bHMasWardenClothes(0, 0), m_bHMasTherapistClothe(0, 0)
    {
        // PC 0x6BCEA0. Scene references are populated by RTP, not this constructor.
        m_rFinalTargetRef = m_rFinalTargetPhoto = m_rOptTarget1 = m_rOptTarget2 = 0;
        m_eAgentState = eANormal;
        m_pEvCamPos1 = m_pEvCamPos2 = m_pGlobeLid = nullptr;
        m_rAgentAction = m_rGlobeAction = m_rGasAction = m_rDumbBellAction = 0;
        m_eGlobeLidState = eClosed;
        m_fAnimLength = 0.0f;
        m_iHitmanInMedWing = 0;
        m_Vars = {};
        m_pObstacle = nullptr;
        m_HMas.m_bHMasHitman = true;
        m_HMas.m_bHMasBodyguard = m_HMas.m_bHMasPatient = m_HMas.m_bHMasGuard = false;
        m_HMas.m_bHMasWarden = m_HMas.m_bHMasTherapist = false;
        m_msgEnterBoxEnter = Message("EnterBoxEnter");
        m_msgExitBoxEnter = Message("ExitBoxEnter");
        m_msgStartSplineMoving = Message("StartSplineMoving");
        s_Music_M04_PickedGateLock = s_Music_M04_BrokeInGuardRoom = s_Music_M04_DruggedAgent = false;
        s_Music_M04_TargetsKilled = 0;
    }
    // PC 0x6BD0D0: only the seven REFTABs and the base are destroyed.
    ZHM3LevelControlM04::~ZHM3LevelControlM04() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM04::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM04::GetProperties() const { return Info; }


    void ZHM3LevelControlM04::Init()
    {
        // PC 0x6BD180.
        ZHM3LevelControl::Init();
        auto* linking = &Game()->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress()) linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M04");
        }
        const float random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        const int target = random <= 0.33000001f ? 0 : random <= 0.66000003f ? 1 : 2;
        m_rFinalTargetRef = m_rTargets.GetRefNr(target);
        m_rFinalTargetPhoto = m_rTargetPhotos.GetRefNr(target);
        m_rOptTarget1 = m_rTargets.GetRefNr(target == 0 ? 1 : 0);
        m_rOptTarget2 = m_rTargets.GetRefNr(target == 2 ? 1 : 2);
        SetTargetNum(m_rFinalTargetRef, 2);
        SetTargetNum(m_rOptTarget1, 5);
        SetTargetNum(m_rOptTarget2, 6);
        m_Vars.m_bMainTargetDead = false;
        m_M04_MissionComplete = Message("M04_MissionComplete");
        InitCamPosBoxes();
        auto* globe = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(m_rGlobe));
        ZASSERT(globe);
        for (auto* child = globe->FirstChild(); child; child = child->Next())
            if (child->GetGeom()->FindEvent("MatPosAnim"))
            { m_pGlobeLid = child->GetGeom(); break; }
        ZASSERT(m_pGlobeLid);
        m_eGlobeLidState = eClosed;
    }
    void ZHM3LevelControlM04::InitCamPosBoxes()
    {
        // PC 0x6BC380.
        auto* root = Glacier::g_pSysInterface->m_pEngineData->m_pRoot;
        for (auto* node = root->m_baseGeom; node; root->RecurGetNext(&node))
        {
            auto* geom = node->GetGeom();
            const bool standardObject = geom
                ? (geom->GetObjectId() & Glacier::ZSTDOBJ::m_Mask) == Glacier::ZSTDOBJ::m_Id
                : node->IsDerivedFromStdObj(Glacier::ZSTDOBJ::m_Id);
            if (standardObject)
            {
                if (Glacier::cstrcmp(Name(geom), "EvCamPos1")) m_pEvCamPos1 = geom;
                if (Glacier::cstrcmp(Name(geom), "EvCamPos2")) m_pEvCamPos2 = geom;
                if (m_pEvCamPos1 && m_pEvCamPos2) break;
            }
        }
        ZASSERT(m_pEvCamPos1 && m_pEvCamPos2);
        if (m_pEvCamPos1 && m_pEvCamPos2)
            for (auto* camera : {m_pEvCamPos1, m_pEvCamPos2})
            {
                Glacier::ZMat3x3 matrix;
                Glacier::ZVector3 position;
                camera->GetRootTM(matrix, position);
                Glacier::ZVector3 facing(matrix.data[0], matrix.data[1], matrix.data[2]);
                Glacier::vneg(facing);
                Glacier::createmat(matrix.data, facing, 0);
                camera->SetRootTM(matrix, position);
            }
    }
    void ZHM3LevelControlM04::Init2()
    {
        // PC 0x6BA430.
        ZHM3LevelControl::Init2();
        if (auto* sound = Glacier::g_pSysInterface->m_pSoundDll)
            static_cast<Glacier::ZSoundDllBase*>(sound)->SetMaxGraphReflections(2);
        Glacier::RefRun run;
        m_rTargetPhotos.RunInitNxtRef(&run);
        for (auto ref = m_rTargetPhotos.RunNxtRef(&run); run._RunPtr; ref = m_rTargetPhotos.RunNxtRef(&run))
            if (auto* geom = Glacier::ZGEOM::RefToPtr(ref)) static_cast<Glacier::ZItem*>(geom)->SetState(Glacier::IS_HIDE, nullptr);
        auto* anim = static_cast<Glacier::ZMatPosAnim*>(m_pGlobeLid->FindEvent("MatPosAnim"));
        ZASSERT(anim);
        m_fAnimLength = anim->m_RunMatPosAnim.m_fFrameEnd - anim->m_RunMatPosAnim.m_fFrameStart;
        ZASSERT(m_rActionEscape);
        Glacier::ZGEOM::RefToPtr(m_rActionEscape)->SendCommand(2128, nullptr, nullptr);
        Game()->m_BriefingControl.HideObjective(5);
        Game()->m_BriefingControl.HideObjective(6);
        m_pBaseGeom->SendCommand(m_rsGasTankSound, Message("DeactivateSound"), nullptr);
    }
    void ZHM3LevelControlM04::PostInit2()
    {
        // PC 0x6BA570.
        ZHM3LevelControl::PostInit2();
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const auto receiver = m_pBaseGeom->GetRef();
        if (!m_rGlobeAction)
        {
            auto* action = Glacier::ZAction::AddAction(m_pGlobeLid, locale->GetResourceText("M04/Actions", "OpenGlobe"),
                "OpenGlobe", Glacier::AT_GENERIC, 2217, receiver, 1000, 0);
            m_rGlobeAction = action ? action->GetRef() : 0;
            ZASSERT(m_rGlobeAction);
        }
        if (!m_rGasAction)
        {
            auto* action = Glacier::ZAction::AddAction(Glacier::ZGEOM::RefToPtr(m_rGasTank),
                locale->GetResourceText("M04/Actions", "SabotageGas"), "SabotageGas",
                Glacier::AT_GENERIC, 2223, receiver, 1000, 0);
            m_rGasAction = action ? action->GetRef() : 0;
            ZASSERT(m_rGasAction);
        }
        if (!m_rDumbBellAction)
        {
            ZASSERT(Glacier::ZGEOM::RefToPtr(m_rDumbBell));
            auto* action = Glacier::ZAction::AddAction(Glacier::ZGEOM::RefToPtr(m_rDumbBell),
                locale->GetResourceText("M04/Actions", "DropWeight"), "DropWeight",
                Glacier::AT_GENERIC, 2220, receiver, 1000, 0);
            m_rDumbBellAction = action ? action->GetRef() : 0;
            ZASSERT(action);
            action->m_msgActionShow = 2221;
            action->m_msgActionHide = 2222;
            action->Hide();
        }
        static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rMobilePhone))->SetState(Glacier::IS_HIDE, nullptr);
    }
    bool ZHM3LevelControlM04::IsGlobeOpen() const
    { return m_eGlobeLidState == eOpened || m_eGlobeLidState == eOpening; }
    void ZHM3LevelControlM04::OpenGlobe()
    {
        // PC 0x6BB4B0.
        auto* action = Action(m_rGlobeAction);
        if (m_eGlobeLidState == eOpened) return;
        auto* anim = static_cast<Glacier::ZMatPosAnim*>(m_pGlobeLid->FindEvent("MatPosAnim"));
        ZASSERT(anim);
        float frame = 0.0f;
        if (m_eGlobeLidState != eClosed)
            m_pGlobeLid->SendCommand(Message("MSG_GetMatPosFrameNr"), &frame, nullptr);
        anim->m_lFrameStart = static_cast<int>(frame);
        anim->m_RunMatPosAnim.SetFrameStart(anim->m_lFrameStart);
        anim->m_lFrameEnd = static_cast<int>(m_fAnimLength);
        anim->m_RunMatPosAnim.SetFrameEnd(anim->m_lFrameEnd);
        m_pGlobeLid->SendCommand(Message("Activate"), nullptr, nullptr);
        m_eGlobeLidState = eOpening;
        action->SetNames(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("M04/Actions", "CloseGlobe"), "CloseGlobe");
        action->SetMessage(2218);
        auto* base = m_pGlobeLid->m_baseGeom;
        base->ParentGroup()->AddSound3d(reinterpret_cast<float*>(base), base->m_vPos.Get(), m_rGlobeOpenSound, 0, 0, 0);
    }
    void ZHM3LevelControlM04::CloseGlobe()
    {
        // PC 0x6BB640.
        auto* action = Action(m_rGlobeAction);
        if (m_eGlobeLidState == eClosed) return;
        auto* anim = static_cast<Glacier::ZMatPosAnim*>(m_pGlobeLid->FindEvent("MatPosAnim"));
        ZASSERT(anim);
        float frame = m_fAnimLength;
        if (m_eGlobeLidState != eOpened)
            m_pGlobeLid->SendCommand(Message("MSG_GetMatPosFrameNr"), &frame, nullptr);
        anim->m_lFrameStart = static_cast<int>(frame);
        anim->m_RunMatPosAnim.SetFrameStart(anim->m_lFrameStart);
        anim->m_lFrameEnd = 0;
        anim->m_RunMatPosAnim.SetFrameEnd(0);
        m_pGlobeLid->SendCommand(Message("Activate"), nullptr, nullptr);
        m_eGlobeLidState = eClosing;
        action->SetNames(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("M04/Actions", "OpenGlobe"), "OpenGlobe");
        action->SetMessage(2217);
        auto* base = m_pGlobeLid->m_baseGeom;
        base->ParentGroup()->AddSound3d(reinterpret_cast<float*>(base), base->m_vPos.Get(), m_rGlobeCloseSound, 0, 0, 0);
    }
    void ZHM3LevelControlM04::UpdateTargetMapicon(Glacier::ZREF actor) { RefreshIcon(actor, 3); } // PC 0x6BA880
    void ZHM3LevelControlM04::UpdateOptionalTargetMapicon(Glacier::ZREF actor) { RefreshIcon(actor, 6); } // PC 0x6BA920
    void ZHM3LevelControlM04::UpdateTargetBriefing()
    {
        // PC 0x6BA7F0.
        auto& briefing = Game()->m_BriefingControl;
        briefing.CompleteObjective(1, true);
        briefing.ChangeObjectivePath(2, m_rFinalTargetRef == m_rTargets.GetRefNr(0) ? "RehabTarget1" :
            m_rFinalTargetRef == m_rTargets.GetRefNr(1) ? "RehabTarget2" : "RehabTarget3");
        if (m_Vars.m_bMainTargetDead) briefing.CompleteObjective(2, true);
    }
    void ZHM3LevelControlM04::UpdateOptionalTargetBriefing()
    {
        // PC 0x6BB3B0.
        auto& briefing = Game()->m_BriefingControl;
        const bool first = m_rFinalTargetRef == m_rTargets.GetRefNr(0);
        const bool second = !first && m_rFinalTargetRef == m_rTargets.GetRefNr(1);
        briefing.ChangeObjectivePath(5, first ? "RehabTarget2Optional" : "RehabTarget1Optional");
        briefing.ChangeObjectivePath(6, first || second ? "RehabTarget3Optional" : "RehabTarget2Optional");
        if (m_Vars.m_bOptTarget1Dead) briefing.CompleteObjective(5, true);
        if (m_Vars.m_bOptTarget2Dead) briefing.CompleteObjective(6, true);
        briefing.UnHideObjective(5);
        briefing.UnHideObjective(6);
        UpdateOptionalTargetMapicon(m_rOptTarget1);
        UpdateOptionalTargetMapicon(m_rOptTarget2);
    }
    void ZHM3LevelControlM04::CharacterKilled(Glacier::ZREF actor)
    {
        // PC 0x6BB1D0.
        ZASSERT(m_rFinalTargetRef);
        if (actor == m_rFinalTargetRef)
        {
            m_Vars.m_bMainTargetDead = true;
            TargetKilledMusic();
            if (m_Vars.m_HMTalkedToAgent) Game()->m_BriefingControl.CompleteObjective(2, true);
        }
        else if (actor == m_rAgentSmith)
        {
            m_eAgentState = eADead;
            Game()->m_BriefingControl.UnCompleteObjective(3);
            MissionFailed("AllLevels/Interface/MissionFailed/m04_agentdied");
        }
        else if (actor == m_rOptTarget1 || actor == m_rOptTarget2)
        {
            if (actor == m_rOptTarget1) m_Vars.m_bOptTarget1Dead = true;
            else m_Vars.m_bOptTarget2Dead = true;
            Game()->m_BriefingControl.CompleteObjective(actor == m_rOptTarget1 ? 5 : 6, true);
            TargetKilledMusic();
        }
        ZHM3LevelControl::CharacterKilled(actor);
    }
    int ZHM3LevelControlM04::GetTargetIndex()
    {
        // PC 0x6BADF0.
        Glacier::ZREF target = 0;
        for (int i = 0; i < 3; ++i)
        {
            target = m_rTargets.GetRefNr(i);
            if (target == m_rFinalTargetRef) return i;
        }
        ZASSERT(false);
        return static_cast<int>(target);
    }
    void ZHM3LevelControlM04::CalculateExtraStats()
    {
        // PC 0x6BB490.
        ZHM3LevelControl::CalculateExtraStats();
        m_stats.m_lStatisticC0 = GetTargetIndex() + 1;
    }
    void ZHM3LevelControlM04::HitmanPickupItem(Glacier::ZItem* item)
    {
        // PC 0x6BAF70.
        auto* hitman = Game()->m_Hitman3;
        if ((item->GetObjectId() & Glacier::ZItemWeapon::m_Mask) == Glacier::ZItemWeapon::m_Id)
            item->SetVisibleToNPCs(true);
        const char* clothes = Name(hitman->m_pCurrentSuit);
        const bool patient = Glacier::cstrcmp(clothes, "HitmanTemplate") || Glacier::cstrcmp(clothes, "CivilianPatientMale");
        const bool guardCard = Glacier::cstrcmp(Name(item), "KeyCardForMetalDoorInGuardRoom") && m_rMetalDoorGuard && patient;
        if (guardCard)
        {
            auto ref = item->GetRef();
            Glacier::ZGEOM::RefToPtr(m_rMetalDoorGuard)->SendCommand(2209, &ref, nullptr);
        }
        if (guardCard || (Glacier::cstrcmp(Name(item), "KeyCardForMetalDoor#01") && patient))
        {
            hitman->m_Actions.m_bInjecting = true;
            hitman->m_Actions.m_fInjectingTime = 0;
            hitman->UpdateObjectVisibleFlags();
            hitman->SendObjectVisibleUpdate();
            hitman->m_Actions.m_bInjecting = false;
            hitman->m_Actions.m_fInjectingTime = 0;
            hitman->UpdateObjectVisibleFlags();
        }
        else if (Glacier::cstrcmp(Name(item), "Admission_Paper") && m_rBalconyGuy)
        {
            auto ref = item->GetRef();
            Glacier::ZGEOM::RefToPtr(m_rBalconyGuy)->SendCommand(2226, &ref, nullptr);
            if (!std::strcmp(clothes, "HitmanTemplate")) m_pMusicController->AddToPlayList(2, 49, 0, 0, 2, 0);
        }
        else if (Glacier::cstrcmp(Name(item), "KeyClinicCell")) m_pMusicController->AddToPlayList(2, 16, 0, 0, 2, 0);
    }
    void ZHM3LevelControlM04::HitmanDropItem(Glacier::ZItem* item)
    {
        // PC 0x6BB190.
        if (m_Vars.m_bHMInLocker && (item->GetObjectId() & Glacier::ZItemWeapon::m_Mask) == Glacier::ZItemWeapon::m_Id)
            item->SetVisibleToNPCs(false);
    }
    bool ZHM3LevelControlM04::CanHMPlaceItemToContainer(Glacier::ZItemContainer* container, bool& handled)
    {
        // PC 0x6BB2C0: always returns false; admission holder only sets handled in disguise.
        handled = false;
        if (Glacier::cstrcmp(Name(container), "AdmissionPaperHolder") && Game()->m_Hitman3->m_pCurrentSuit != Game()->m_Hitman3->m_pHMAsHM)
            handled = true;
        return false;
    }
    void ZHM3LevelControlM04::OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem* item)
    {
        // PC 0x6BB320.
        if (Glacier::cstrcmp(Name(item), "Admission_Paper") && Glacier::cstrcmp(Name(container), "AdmissionPaperHolder"))
        {
            Glacier::ZGEOM::RefToPtr(m_rReceptionNurse)->SendCommand(2205, nullptr, nullptr);
            container->EnablePlaceRetrieve(false);
            static_cast<ZHM3Item*>(item)->m_bForceUnpickable = true;
        }
    }
    void ZHM3LevelControlM04::OnObjectExplode(Glacier::ZGEOM* object)
    {
        // PC 0x6BA770.
        if (object->GetRef() != m_rGasTank) return;
        Glacier::ZGEOM::RefToPtr(m_rTargets.GetRefNr(2))->SendCommand(2224, nullptr, nullptr);
        m_pBaseGeom->SendCommand(m_rsGasTankSound, Message("DeactivateSound"), nullptr);
    }
    void ZHM3LevelControlM04::OnHitmanBreakUtilBox(Glacier::ZGEOM* object)
    {
        // PC 0x6BAC60.
        auto ref = object->GetRef();
        Glacier::ZGEOM::RefToPtr(m_rMetalDoorGuard)->SendCommand(2155, &ref, nullptr);
        m_pMusicController->AddToPlayList(2, 28, 0, 0, 2, 0);
    }
    void ZHM3LevelControlM04::HMSayNoToSyringe()
    {
        // PC 0x6BACC0.
        auto* hitman = Game()->m_Hitman3;
        if (hitman->IsSpeechPlaying()) return;
        Glacier::Resource resource{};
        Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResource(
            "M04/Oneliners/HMUsesFeignDeathWrong/M04_HMUFDW_01HM", &resource);
        if (auto sound = resource.GetSoundResourceId()) hitman->PlaySpeechResource(sound, false);
    }
    bool ZHM3LevelControlM04::CanHMSyringeItem(ZHM3Item*, ZHM3ItemWeapon* syringe)
    {
        // PC 0x6BAD30.
        if (static_cast<int>(syringe->GetHM3ItemType()) != 52) return true;
        HMSayNoToSyringe();
        return false;
    }
    bool ZHM3LevelControlM04::CanHMSyringeTarget(ZHM3Actor* actor, ZHM3ItemWeapon* syringe)
    {
        // PC 0x6BAD60.
        if (actor->GetRef() == m_rAgentSmith) return false;
        if (actor->GetRef() != m_rAgentSmith && static_cast<int>(syringe->GetHM3ItemType()) == 52)
        { HMSayNoToSyringe(); return false; }
        return true;
    }
    void ZHM3LevelControlM04::DisguiseUsed(Glacier::ZREF clothes)
    {
        // PC 0x6BC140.
        ZHM3LevelControl::DisguiseUsed(clothes);
        const char* name = Name(Glacier::ZGEOM::RefToPtr(clothes));
        if (!std::strcmp(name, "ClothBundles!HMAs!HMASCivilianPatientMale_02") && m_pMusicController->m_lCurrentLocationId == 1)
        { m_pMusicController->AddToPlayList(2, 23, 255, 0, 2, 0); return; }
        if (!std::strcmp(name, "ClothBundles!HMAs!HMASTherapist_01")) m_pMusicController->AddToPlayList(2, 10, 0, 0, 2, 0);
    }
    void ZHM3LevelControlM04::OnPickLockOpenDoor(Glacier::ZGEOM* door)
    {
        // PC 0x6BC2A0.
        if (!std::strcmp(Name(door), "Do04A_DDoor_Port_A_01") && !s_Music_M04_PickedGateLock)
        {
            if (!m_pMusicController->m_bPlaying) m_pMusicController->AddToPlayList(2, 53, 0, 0, 2, 0);
            s_Music_M04_PickedGateLock = true;
        }
    }
    void ZHM3LevelControlM04::OnOpenedDoorWithKeycard(Glacier::ZGEOM* door)
    {
        // PC 0x6BC300.
        if (std::strcmp(Name(door), "Al11_KeyCardReader_A_01") || s_Music_M04_BrokeInGuardRoom) return;
        s_Music_M04_BrokeInGuardRoom = true;
        if (m_pMusicController->TimesPlayed(11))
        {
            m_pMusicController->AddToPlayList(0, 11, 0, 0, 2, 0);
            m_pMusicController->m_bLocationPreventsAction = true;
        }
        else m_pMusicController->AddToPlayList(0, 28, 0, 0, 2, 0);
    }
}
