#include <BloodMoney/Game/ZHM3GameData.h>

#include <cstring>
#include <type_traits>

namespace Hitman
{
    static_assert(std::is_trivially_copyable<SLevelStats>::value,
        "The PC level statistics snapshot must be byte-copyable");

    void ZLevelLinking::UnCompleteLevel(int8_t level)
    {
        auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        difficulty.m_lCompletedLevels &= ~(1u << (static_cast<uint8_t>(level) & 31));
    }

    bool ZLevelLinking::IsHintPurchased(int8_t hint) const
    {
        const auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        ZASSERT(difficulty.m_iCurrentLevel > -1);
        return hint <= difficulty.m_aiPurchasedHints[difficulty.m_iCurrentLevel];
    }

    void ZLevelLinking::PurchaseHint(int8_t hint)
    {
        auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        ZASSERT(difficulty.m_iCurrentLevel > -1);
        difficulty.m_aiPurchasedHints[difficulty.m_iCurrentLevel] = hint;
    }

    void ZLevelLinking::GetCurrentLevelStats(SLevelStats& stats) const
    {
        const auto& currentStats = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty].m_sStats;
        std::memcpy(&stats, &currentStats, sizeof(stats));
    }

    void ZLevelLinking::GetControlBinding(int iIndex, int& iDevice, int& iControl) const
    {
        const auto& binding = m_sProfile.m_aBindings[iIndex];
        iDevice = binding.iDevice;
        iControl = binding.iControl;
    }
}
