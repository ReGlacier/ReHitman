#include <BloodMoney/Game/ZHM3BriefingControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Audio/ZSoundObject.h>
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
