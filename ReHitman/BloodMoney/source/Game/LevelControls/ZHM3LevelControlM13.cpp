#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CCOMType.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/PostFilter.h>

#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver TriggerHumanShieldMessage("TriggerHumanShield");
        Glacier::ZMessageResolver CutEndMessage("CutEnd");
        Glacier::ZMessageResolver CutSequenceEndMessage("CutSequence_End");
    }

    // PC 0x6CA300: other mission members are initialized by properties or Init.
    ZHM3LevelControlM13::ZHM3LevelControlM13()
    {
        m_bTriggerHumanShield = false;
        m_bHitmanRevived = false;
        m_bFirstFrame = true;
        m_vPreviousMoveSpeed.Reset();
        m_bHitmanLeftTable = false;
        m_iDeathToll = 0;
        m_bMissionComplete = false;
        m_fLevelCompleteTime = -1.0f;
    }

    ZHM3LevelControlM13::~ZHM3LevelControlM13() = default;

    // PC 0x6C8F70.
    void ZHM3LevelControlM13::Init()
    {
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress())
                linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M13");
        }
        linking->ClearSuitcase();
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        engine->GetSceneCom()->SetVal("M13Table", static_cast<int>(m_rTable), Glacier::CCOM_TYPE_INT32);
        engine->GetSceneCom()->SetVal("M13Priest", static_cast<int>(m_rPriest), Glacier::CCOM_TYPE_INT32);
        m_fLeftTableTime = -10.0f;
        m_fLastHeartBeat = -10.0f;
        m_bTableMoving = false;
        m_fHeartBeatBoost = 0.0f;
    }

    void ZHM3LevelControlM13::Init2()
    {
        ZHM3LevelControl::Init2();
        SetTargetNum(m_rWheelChairGuy, 1);
    }

    // PC 0x6CA520 / 0x6CA560: the podium state follows normal property serialization.
    bool ZHM3LevelControlM13::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZEventBase::PostLoad(stream);
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            m_podiumControl.LoadSave(stream);
        return result;
    }

    void ZHM3LevelControlM13::PostSave(Glacier::ISerializerStream& stream)
    {
        if (stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            m_podiumControl.LoadSave(stream);
    }

    // PC 0x6C91D0: the final mission never exports its weapons to the profile.
    void ZHM3LevelControlM13::MissionCompleted2()
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.ClearSuitcase();
        ZHM3LevelControl::MissionCompleted2();
    }

    // PC 0x6C91F0.
    void ZHM3LevelControlM13::CharacterKilled(Glacier::ZREF actorRef)
    {
        ZHM3LevelControl::CharacterKilled(actorRef);
        ++m_iDeathToll;
        if (m_iDeathToll >= 13)
        {
            CompleteObjective(1, true);
            Glacier::TIMETYPE completionTime = Glacier::g_pSysInterface->FrameTime;
            completionTime.secs += 0x1400;
            m_fLevelCompleteTime = static_cast<float>(completionTime);
            Glacier::ZREF caller = m_pBaseGeom->GetRef();
            Glacier::ZGEOM::RefToPtr(m_rEndCut)->SendCommand(0x820, &caller, nullptr);
        }
    }

    // PC 0x6C9290 and 0x5F34A0. Do not abort the rest of the death sequence.
    void ZHM3LevelControlM13::SetBlackPostFilter()
    {
        if (!m_pPF || !m_pPFSet)
            return;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman->m_pPostFilterAnimDeathSequence)
        {
            hitman->m_pPostFilterAnimDeathSequence->StopPostFilterAnim();
            hitman->m_bDiePostfilterEnabled = false;
        }
        m_pPFSet->SetiPrim(static_cast<int32_t>(m_pPFCollection->GetPostfilterIndex(1)));
        m_pPFSet->SetPriority(Glacier::CAMERA);
        m_pPFSet->SetfPriorityBlend(1.0f);
    }

    // PC 0x6C9A50.
    void ZHM3LevelControlM13::TriggerHeartBeat(float time, float maximumHitpoints, float hitpoints)
    {
        m_fLastHeartBeat = time;
        if (m_sndHeartBeat)
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            auto* base = hitman->m_baseGeom;
            base->ParentGroup()->AddSound3d(reinterpret_cast<float*>(base), base->m_vPos.Get(),
                m_sndHeartBeat, 0, 0, 0);
        }
        if (static_cast<double>(hitpoints) / maximumHitpoints < 0.8f)
            m_fHeartBeatBoost = maximumHitpoints - hitpoints;
    }

    // PC 0x6C97F0.
    int ZHM3LevelControlM13::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZHM3LevelControl::Command(command, data);
        if (TriggerHumanShieldMessage == command)
        {
            m_bTriggerHumanShield = true;
            return 0;
        }
        switch (command)
        {
        case 2327:
            if (m_pPF && m_pPFSet)
                m_pPFSet->SetfPriorityBlend(0.0f);
            m_podiumControl.PodiumIntoOven(0.0f, 100.0f);
            return 0;
        case 2328:
            m_podiumControl.PodiumIntoOven(100.0f, 200.0f);
            return 0;
        case 2386:
            if (auto* list = Glacier::ZLIST::m_TrackLinkObjectsInstance)
            {
                if (auto* refs = list->m_pZList)
                {
                    Glacier::RefRun run;
                    refs->RunInitNxtRef(&run);
                    auto reference = refs->RunNxtRef(&run);
                    while (run)
                    {
                        if (auto* geom = Glacier::ZGEOM::RefToPtr(reference))
                            geom->SendCommand(0x952, nullptr, nullptr);
                        reference = refs->RunNxtRef(&run);
                    }
                }
            }
            return 0;
        }
        if (CutEndMessage != command)
        {
            if (CutSequenceEndMessage == command)
                m_bMissionComplete = true;
            return 0;
        }
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        int disableRender = 1;
        ZASSERT(m_pBaseGeom);
        Glacier::ZREF caller = m_pBaseGeom->GetRef();
        auto message = engine->RegisterZMsg("CutSequence_StartScene", 0, __FILE__, __LINE__);
        m_pBaseGeom->SendCommand(m_rOutroMovie, message,
                    reinterpret_cast<void*>(static_cast<uintptr_t>(caller)));
        ZASSERT(m_pBaseGeom);
        message = engine->RegisterZMsg("SetDisableRender", 0, __FILE__, __LINE__);
        m_pBaseGeom->SendCommand(m_rOutroMovie, message, &disableRender);
        SetBlackPostFilter();
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        game->m_Gui->Disable(false);
        game->m_OSD->m_bForceHideCrosshair = true;
        game->m_OSD->DrawOSD(false, false, false);
        game->m_Hitman3->m_bCameraToggleAllowed = false;
        return 0;
    }


}
