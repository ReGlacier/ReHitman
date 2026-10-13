#include <BloodMoney/Game/ZHM3GameData.h>

#include <cstring>
#include <type_traits>

namespace Hitman
{
    static_assert(std::is_trivially_copyable<SLevelStats>::value,
        "The PC level statistics snapshot must be byte-copyable");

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
