#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>

namespace Hitman
{
    ZOnlineLevelStats::ZOnlineLevelStats() = default;

    ZOnlineLevelStats::~ZOnlineLevelStats() = default;

    void ZOnlineLevelStats::GetCellText(int iIndex, int iColumn, Glacier::zstring& rText)
    {
        auto& gameData = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        SLevelStats stats{};
        gameData.m_LevelLinking.GetCurrentLevelStats(stats);

        const uint32_t iCivilians = stats.m_iCiviliansCleanedUp > 20u
            ? 20u : stats.m_iCiviliansCleanedUp;
        const uint32_t iPolicemen = stats.m_iPolicemenCleanedUp > 20u
            ? 20u : stats.m_iPolicemenCleanedUp;
        const auto& prices = gameData.m_pMoneySystem->m_sPrices;

        if (iColumn == 0)
        {
            switch (iIndex)
            {
            case 0:
                rText.format("%d CIVILIANS CLEANED UP", static_cast<int32_t>(iCivilians));
                break;
            case 1:
                rText.format("%d POLICEMEN CLEANED UP", static_cast<int32_t>(iPolicemen));
                break;
            case 2:
                rText.format("%d CUSTOM WEAPONS", static_cast<int32_t>(stats.m_iCustomWeapons));
                break;
            case 3:
                rText = Glacier::zstring(stats.m_iSuitRetrieval
                    ? "SUIT RETRIEVAL" : "SUIT RETRIEVAL NOT NECESSARY");
                break;
            default:
                break;
            }
        }
        else if (iColumn == 1)
        {
            switch (iIndex)
            {
            case 0:
                // PC IMUL keeps the low 32 bits, including for overflowing costs.
                rText.format("%d", static_cast<int32_t>(iCivilians
                    * static_cast<uint32_t>(prices.iInnocentDamageControl)));
                break;
            case 1:
                rText.format("%d", static_cast<int32_t>(iPolicemen
                    * static_cast<uint32_t>(prices.iPoliceDamageControl)));
                break;
            case 2:
                rText.format("%d", static_cast<int32_t>(stats.m_iCustomWeapons
                    * static_cast<uint32_t>(prices.iRetrieveWeapons)));
                break;
            case 3:
                if (stats.m_iSuitRetrieval)
                    rText.format("%d", prices.iReplacementSuit);
                else
                    rText = Glacier::zstring("0");
                break;
            default:
                break;
            }
        }
    }

    void ZOnlineLevelStats::Begin()
    {
    }

    int ZOnlineLevelStats::GetNumOfItems()
    {
        return 4;
    }
}
