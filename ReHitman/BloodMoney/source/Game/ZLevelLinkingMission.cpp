#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>
#include <algorithm>
#include <cstring>

namespace Hitman
{
    namespace
    {
        bool IncludeTrainingStatistics()
        {
            char* tag = nullptr;
            return !Glacier::ZSysInterface::GetOption("BuildTag", &tag) || !tag || Glacier::strcasecmp(tag, "Demo") == 0;
        }
        int StatisticsIndex(int level)
        {
            return level > 0 && !IncludeTrainingStatistics() ? level - 1 : level;
        }
        // PC 0x818250, pointer column +4, 13 records of 0x20 bytes.
        const char* const Unlocks[13] = {"", "M03", "M04", "M05", "M06", "M02",
                                        "M08", "M09", "M10", "M11", "M12", "M13", ""};
    }

    void ZLevelLinking::SaveProfile()
    {
        auto* global = Glacier::ZEngineDataBase::GetGlobalCom();
        m_pCom = global;
        global->SetVal("dataProfile", reinterpret_cast<const char*>(&m_sProfile), 24208,
                       static_cast<Glacier::CCOMType>(1));
    }

    bool ZLevelLinking::IsLevelPreviouslyCompleted(int level) const
    {
        ZASSERT(level >= 0 && level <= 12);
        if (!level) return m_sProfile.m_bProfileFlag5C08;
        return (m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_lCompletedLevels & (1u << level)) != 0;
    }

    bool ZLevelLinking::GetLevelStats(int level, SLevelStats& stats) const
    {
        if (level < 0 || level > 12) return false;
        if (!level && !IncludeTrainingStatistics()) return false;
        if (!IsLevelPreviouslyCompleted(level)) return false;
        const auto& stored = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_aLevelStats[StatisticsIndex(level)];
        std::memcpy(&stats, &stored, sizeof(stats));
        return true;
    }

    bool ZLevelLinking::GetLevelStats(const char* level, SLevelStats& stats) const
    {
        return GetLevelStats(LevelNameToNum(level), stats);
    }

    void ZLevelLinking::RecordLevelStats(const SLevelStats& stats)
    {
        m_pCom = Glacier::ZEngineDataBase::GetGlobalCom();
        auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        if (!difficulty.m_iCurrentLevel) m_sProfile.m_bProfileFlag5C08 = true;
        SLevelStats previous;
        const int level = static_cast<int>(stats.m_lCurrentLevel);
        if (!GetLevelStats(level, previous)) ++difficulty.m_iNumRecordedLevels;
        ZASSERT(level >= 0 && level <= 12);
        std::memcpy(&difficulty.m_aLevelStats[StatisticsIndex(level)], &stats, sizeof(stats));
        SaveProfile();
    }

    void ZLevelLinking::SetCurrentLevelStats(const SLevelStats& stats)
    {
        auto& destination = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_sStats;
        std::memcpy(&destination, &stats, sizeof(stats));
    }

    uint32_t ZLevelLinking::GetNotoriety() const
    {
        return m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_iNotoriety;
    }

    void ZLevelLinking::IncNotoriety(int amount)
    {
        auto& notoriety = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_iNotoriety;
        const int32_t total = static_cast<int32_t>(notoriety + static_cast<uint32_t>(amount));
        notoriety = static_cast<uint32_t>((std::clamp)(total, 0, 100));
    }

    void ZLevelLinking::FinishCurrentLevel()
    {
        auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        const int level = difficulty.m_iCurrentLevel;
        ZASSERT(level >= 0);
        difficulty.m_lCompletedLevels |= 1u << level;
        for (int i = 0; i < 13; ++i)
            if (Glacier::cstrcmp(Unlocks[level], LevelNumToName(i))) difficulty.m_lUnlockedLevels |= 1u << i;
        difficulty.m_iLastCompletedLevel = level;
        char* tag = nullptr;
        const bool demo = Glacier::ZSysInterface::GetOption("BuildTag", &tag) && tag && Glacier::strcasecmp(tag, "Demo") == 0;
        if (!level && !demo)
        {
            m_sProfile.m_bProfileFlag5C08 = true;
            m_sProfile.m_bNextSceneHideout = true;
        }
        ZASSERT(level <= 12);
        tag = nullptr;
        difficulty.m_lSceneType = !level && Glacier::ZSysInterface::GetOption("BuildTag", &tag) &&
                                 tag && Glacier::strcasecmp(tag, "Demo") != 0 ? 6u : 0u;
        difficulty.m_iCurrentLevel = level == 12 ? 1 : level + 1;
        SaveProfile();
    }
}
