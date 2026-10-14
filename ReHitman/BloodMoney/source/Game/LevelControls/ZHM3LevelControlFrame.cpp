#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/CInventory.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::Action::ZHandle CompleteLevelCheat("CompleteLevel"); // PC 0x74A840
    }

    void ZHM3LevelControl::InitializeInventoryPostFilter()
    {
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        int reference = 0;
        engine->GetSceneCom()->GetVal("InventoryPFCollection", &reference);
        ZASSERT(reference != 0);
        auto* geom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(reference));
        m_pPFCollection = static_cast<Glacier::ZPostFilterCollectionEvent*>(geom->FindEvent("PostFilterCollection"));
        ZASSERT(m_pPFCollection);
        m_pPF = static_cast<Glacier::ZPostFilterEvent*>(
            gameData->m_Hitman3->m_pInventoryEvent->m_pBaseGeom->FindEvent("PostFilter"));
        reference = 0;
        engine->GetSceneCom()->GetVal("InventoryPFSet", &reference);
        ZASSERT(reference != 0);
        geom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(reference));
        m_pPFSet = static_cast<Glacier::ZPostFilterSetEvent*>(geom->FindEvent("PostFilterSet"));
        if (engine->m_LoadingGame)
        {
            m_fPFBlend = 0.0f;
            m_PFFadeDir = 0;
            return;
        }
        if (m_pPFSet) m_pPFSet->SetPriority(Glacier::CAMERAEFFECT);
        if (std::strcmp(gameData->m_LevelLinking.GetCurrentLevelName(), "M00") == 0)
        {
            m_fPFBlend = 0.0f;
            m_PFFadeDir = 0;
            if (m_pPFSet) m_pPFSet->SetiPrim(0);
        }
        else
        {
            m_fPFBlend = 1.0f;
            m_PFFadeDir = 1;
            if (m_pPFSet)
            {
                m_pPFSet->SetiPrim(static_cast<int32_t>(m_pPFCollection->GetPostfilterIndex(3)));
                m_pPFSet->SetfPriorityBlend(m_fPFBlend);
            }
            gameData->m_OSD->DrawOSD(false, false, false);
        }
    }

    void ZHM3LevelControl::UpdateInventoryPostFilter()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (m_PFFadeDir == 1)
        {
            m_fPFBlend -= Glacier::g_pSysInterface->DeltaFrameTime;
            if (m_fPFBlend <= 0.0f)
            {
                m_fPFBlend = 0.0f;
                m_PFFadeDir = 0;
                gameData->m_OSD->DrawOSD(true, false, false);
                if (m_pPFSet)
                {
                    m_pPFSet->SetfPriorityBlend(m_fPFBlend);
                    m_pPFSet->SetiPrim(0);
                }
                return;
            }
        }
        else if (m_PFFadeDir == 2)
        {
            m_fPFBlend += gameData->m_LevelLinking.GetCurrentLevelNum() == 12
                ? Glacier::g_pSysInterface->ActualFrameTimeDelta() : Glacier::g_pSysInterface->DeltaFrameTime;
            if (m_fPFBlend >= 1.0f)
            {
                m_fPFBlend = 1.0f;
                m_PFFadeDir = 0;
                MissionCompleted2();
            }
        }
        else return;
        if (m_pPFSet) m_pPFSet->SetfPriorityBlend(m_fPFBlend);
    }

    void ZHM3LevelControl::FrameUpdate()
    {
        UpdateInventoryPostFilter();
        auto* system = Glacier::g_pSysInterface;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (m_fHitmanDiedAt > 0.0f)
        {
            const int elapsed = system->FrameTime.secs - static_cast<int>(m_fHitmanDiedAt * 1024.0);
            const int timeout = static_cast<int>(system->GetTimeMultiplier() * 7.0 * 1024.0);
            if (elapsed > timeout) MissionFailed("AllLevels/Interface/MissionFailed/HitmanDied");
        }
        if (CompleteLevelCheat.Digital())
        {
            const bool cheats = Glacier::CConfiguration::m_bCheatsEnabled;
            system->GetConfiguration();
            if (cheats)
            {
                for (int i = 1; i < 7; ++i) CompleteObjective(i, true);
                MissionCompleted2();
            }
        }
        if (static_cast<int>(gameData->m_fTension) <= 90) m_pMusicController->ActionEnd();
        else m_pMusicController->ActionBegin();
        if (system && system->WindowFirst)
            m_pMusicController->SetDucking(system->WindowFirst->m_lInCutSequence ? 3 : 4);
        if (system->m_pSoundDll) m_pMusicController->Update();
        if (!m_bShowNotoriety || system->FrameTime.secs <= 5120) return;
        m_bShowNotoriety = false;
        auto* osd = gameData->m_OSD;
        if (!osd) return;
        auto* resources = system->m_pEngineData->m_pLocaleResources;
        Glacier::zstring text(resources->GetResourceText("AllLevels/Info/", "PlayThroughNotoriety"));
        Glacier::zstring suffix;
        suffix.format(" %d/100", static_cast<int>(gameData->m_LevelLinking.GetNotoriety()));
        text.append(suffix.c_str(), suffix.length());
        osd->AddInfo(text.c_str(), true);
        SLevelStats previous{};
        if (gameData->m_LevelLinking.GetLevelStats(gameData->m_LevelLinking.GetCurrentLevelName(), previous))
        {
            text = Glacier::zstring(resources->GetResourceText("AllLevels/Info/", "LastMissionNotoriety"));
            suffix.format(" %d/100", static_cast<int>(previous.m_lNotoriety));
            text.append(suffix.c_str(), suffix.length());
            osd->AddInfo(text.c_str(), true);
        }
    }
}
