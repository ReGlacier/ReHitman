#include <BloodMoney/Game/ZHM3BriefingControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        ZHM3GameData& GameData() { return *static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
    }

    ZHM3BriefingControl::ZHM3BriefingControl()
        : m_iSpeaking(0), m_iCurrentSpeechIdx(0), m_iCurrentHint(0), m_bSpoken(false),
          m_lObjectiveHiddenFlags(0), m_lObjectiveCompletedFlags(0)
    {
        for (int i = 0; i < 6; ++i)
        {
            m_aszChangedObjectiveTexts[i] = static_cast<char*>(ZUniMemory::Allocate(128));
            m_aszChangedObjectiveTexts[i][0] = '\0';
            m_aszChangedObjectivePaths[i] = static_cast<char*>(ZUniMemory::Allocate(128));
            m_aszChangedObjectivePaths[i][0] = '\0';
        }
        // PC 0x6CE990 initializes these five tail sound slots, not the entire array.
        for (int i = 6; i < 11; ++i) m_aiSoundRefs[i] = 0;
    }

    ZHM3BriefingControl::~ZHM3BriefingControl()
    {
        for (int i = 0; i < 6; ++i)
        {
            ZUniMemory::Free(m_aszChangedObjectiveTexts[i]);
            ZUniMemory::Free(m_aszChangedObjectivePaths[i]);
        }
    }

    bool ZHM3BriefingControl::ObjectiveExists(int objectiveId, int level, bool includeHidden)
    {
        Glacier::zstring key;
        key.format("/%s/MissionObjectives/%d/Type", ZLevelLinking::LevelNumToName(level), objectiveId);
        if (!Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->HasResource(key.c_str())) return false;
        return includeHidden || !(static_cast<uint8_t>(m_lObjectiveHiddenFlags) & static_cast<uint8_t>(1u << (objectiveId - 1)));
    }

    bool ZHM3BriefingControl::ObjectiveExists(int objectiveId, bool includeHidden)
    {
        return ObjectiveExists(objectiveId, GameData().m_LevelLinking.GetCurrentLevelNum(), includeHidden);
    }

    bool ZHM3BriefingControl::IsObjectiveCompleted(int objectiveId)
    {
        return ObjectiveExists(objectiveId, true) &&
               (static_cast<uint8_t>(m_lObjectiveCompletedFlags) & static_cast<uint8_t>(1u << (objectiveId - 1))) != 0;
    }

    void ZHM3BriefingControl::CompleteObjective(int objectiveId, bool showNotification)
    {
        ZASSERT(objectiveId > 0);
        if (!ObjectiveExists(objectiveId, true)) return;
        m_lObjectiveCompletedFlags |= static_cast<int8_t>(1u << (objectiveId - 1));
        if (showNotification) GameData().m_OSD->AddTickoffMark();
    }

    void ZHM3BriefingControl::UnCompleteObjective(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        if (ObjectiveExists(objectiveId, true))
            m_lObjectiveCompletedFlags &= static_cast<int8_t>(~(1u << (objectiveId - 1)));
    }

    void ZHM3BriefingControl::HideObjective(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        if (ObjectiveExists(objectiveId, true))
            m_lObjectiveHiddenFlags |= static_cast<int8_t>(1u << (objectiveId - 1));
    }

    void ZHM3BriefingControl::UnHideObjective(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        if (ObjectiveExists(objectiveId, true))
            m_lObjectiveHiddenFlags &= static_cast<int8_t>(~(1u << (objectiveId - 1)));
    }

    void ZHM3BriefingControl::ChangeObjectiveText(int objectiveId, const char* text)
    {
        ZASSERT(objectiveId > 0);
        if (ObjectiveExists(objectiveId, true))
            std::strcpy(m_aszChangedObjectiveTexts[objectiveId - 1],
                Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", text));
    }
    void ZHM3BriefingControl::ClearChangedObjectiveText(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        if (ObjectiveExists(objectiveId, true)) m_aszChangedObjectiveTexts[objectiveId - 1][0] = '\0';
    }
    void ZHM3BriefingControl::ChangeObjectivePath(int objectiveId, const char* path)
    {
        ZASSERT(objectiveId > 0);
        if (ObjectiveExists(objectiveId, true)) std::strcpy(m_aszChangedObjectivePaths[objectiveId - 1], path);
    }
    void ZHM3BriefingControl::ClearChangedObjectivePath(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        if (ObjectiveExists(objectiveId, true)) m_aszChangedObjectivePaths[objectiveId - 1][0] = '\0';
    }

    const char* ZHM3BriefingControl::GetChangedObjectiveText(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        return ObjectiveExists(objectiveId, true) ? m_aszChangedObjectiveTexts[objectiveId - 1] : nullptr;
    }

    const char* ZHM3BriefingControl::GetChangedObjectivePath(int objectiveId)
    {
        ZASSERT(objectiveId > 0);
        return ObjectiveExists(objectiveId, true) ? m_aszChangedObjectivePaths[objectiveId - 1] : nullptr;
    }

    bool ZHM3BriefingControl::HintExists(int hintId)
    {
        Glacier::zstring key;
        key.format("/%s/MissionObjectives/Hints/Hint%d", GameData().m_LevelLinking.GetCurrentLevelName(), hintId);
        return Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->HasResource(key.c_str());
    }

    int8_t ZHM3BriefingControl::GetNumberOfTargetObjectives(int level)
    {
        int8_t count = 0;
        Glacier::zstring key;
        const char* levelName = ZLevelLinking::LevelNumToName(level);
        for (int objectiveId = 1; objectiveId <= 6 && ObjectiveExists(objectiveId, level, false); ++objectiveId)
        {
            key.format("/%s/MissionObjectives/%d/Type", levelName, objectiveId);
            if (*Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", key.c_str()) == 'T')
                ++count;
        }
        return count;
    }

    void ZHM3BriefingControl::HideInitialObjectives()
    {
        if (!GameData().m_LevelLinking.IsGameInProgress()) return;
        const char* level = GameData().m_LevelLinking.GetCurrentLevelName();
        // PC 0x819298: only these three missions have initially hidden objectives.
        static const struct { const char* level; uint8_t hidden; } initialObjectives[] = {
            {"M04", 0x30}, {"M06", 0x20}, {"M11", 0x18}
        };
        for (const auto& entry : initialObjectives)
        {
            if (std::strcmp(level, entry.level) != 0) continue;
            for (int objectiveId = 1; objectiveId <= 6; ++objectiveId)
            {
                if (entry.hidden & (1u << (objectiveId - 1))) HideObjective(objectiveId);
            }
            break;
        }
    }

    void ZHM3BriefingControl::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        char hidden = static_cast<char>(m_lObjectiveHiddenFlags);
        char completed = static_cast<char>(m_lObjectiveCompletedFlags);
        stream.Exchange("m_lObjectiveHiddenFlags", hidden);
        stream.Exchange("m_lObjectiveCompletedFlags", completed);
        m_lObjectiveHiddenFlags = static_cast<int8_t>(hidden);
        m_lObjectiveCompletedFlags = static_cast<int8_t>(completed);
        stream.Exchange("m_bSpoken", m_bSpoken);
        const auto exchangeString = [&](char* text)
        {
            uint32_t length = saving ? static_cast<uint32_t>(std::strlen(text)) : 0;
            stream.Exchange("length", length);
            if (length) stream.ExchangeRaw("str", text, length + 1);
        };
        for (int i = 0; i < 6; ++i)
        {
            exchangeString(m_aszChangedObjectiveTexts[i]);
            exchangeString(m_aszChangedObjectivePaths[i]);
        }
    }

    void ZHM3BriefingControl::PlaySpeech(bool registerSpeechAsSpoken)
    {
        if (registerSpeechAsSpoken) m_bSpoken = false;
        if (m_iSpeaking) { m_bSpoken = true; return; }
        if (m_bSpoken) return;
        for (int i = 0; i < 11; ++i) m_aiSoundRefs[i] = 0;
        m_iCurrentSpeechIdx = 0;
        m_bSpoken = true;
        if (!Glacier::g_pSysInterface->m_pSoundDll) return;
        auto* resources = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        Glacier::zstring number;
        Glacier::zstring key;
        for (int i = 1; i < 12; ++i)
        {
            number.format(i >= 10 ? "%d" : "0%d", i);
            const auto* level = GameData().m_LevelLinking.GetCurrentLevelName();
            key.format("%s/MissionBriefing/%s_MB_%sD", level, level, number.c_str());
            if (!resources->HasResource(key.c_str())) break;
            Glacier::Resource resource;
            resources->GetResource(key.c_str(), &resource);
            m_aiSoundRefs[i - 1] = resource.GetSoundResourceId();
        }
        if (m_aiSoundRefs[0])
        {
            m_iSpeaking = 3;
            m_fStartTime = static_cast<float>(Glacier::g_pSysInterface->m_fActualTime.secs) * (1.0f / 1024.0f);
        }
    }

    const char* ZHM3BriefingControl::GetBriefingSpeechText(int8_t speechId)
    {
        Glacier::zstring number;
        Glacier::zstring key;
        number.format(speechId >= 10 ? "%d" : "0%d", speechId);
        const char* level = GameData().m_LevelLinking.GetCurrentLevelName();
        key.format("%s/MissionBriefing/%s_MB_%sD", level, level, number.c_str());
        auto* resources = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        return resources->HasResource(key.c_str()) ? resources->GetResourceText("", key.c_str()) : nullptr;
    }

    void ZHM3BriefingControl::Update()
    {
        if (!m_iSpeaking) return;
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        const auto addSound = [](uint32_t soundId)
        {
            auto* dll = Glacier::g_pSysInterface->GetSoundDll();
            return dll ? dll->AddSound2d(static_cast<int>(soundId)) : 0u;
        };
        const auto configureSound = [engine](Glacier::ZSoundObject* sound, uint32_t ref)
        {
            engine->GetSceneCom()->SetVal("MissionBriefing", static_cast<int>(ref), Glacier::CCOM_TYPE_INT32);
            sound->SetPriority(8);
            sound->m_fVolumeAttenuation[0] = 1.0f;
        };
        if (m_iSpeaking > 1)
        {
            if (--m_iSpeaking != 1) return;
            // Native writes the first slot here, even though it reads the current index.
            m_aiSoundRefs[0] = addSound(m_aiSoundRefs[m_iCurrentSpeechIdx]);
            if (auto* sound = engine->SRefToPtr(m_aiSoundRefs[0])) configureSound(sound, m_aiSoundRefs[0]);
        }
        if (!m_aiSoundRefs[m_iCurrentSpeechIdx])
        {
            m_iSpeaking = 0;
            return;
        }
        if (!engine->SRefToPtr(m_aiSoundRefs[m_iCurrentSpeechIdx]))
        {
            ++m_iCurrentSpeechIdx;
            auto& ref = m_aiSoundRefs[m_iCurrentSpeechIdx];
            if (ref)
            {
                ref = addSound(ref);
                m_fStartTime = static_cast<float>(Glacier::g_pSysInterface->m_fActualTime.secs) * (1.0f / 1024.0f);
                if (auto* sound = engine->SRefToPtr(ref)) configureSound(sound, ref);
            }
        }
    }

    void ZHM3BriefingControl::StopSpeech()
    {
        m_iSpeaking = 0;
        for (int i = 0; m_aiSoundRefs[i]; ++i)
        {
            if (auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(m_aiSoundRefs[i]))
            {
                sound->Stop();
                Glacier::ZSoundObject::DestroyAndRelease(sound);
            }
            m_aiSoundRefs[i] = 0;
        }
    }
}
