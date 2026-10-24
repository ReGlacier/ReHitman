#include <BloodMoney/Game/UI/Elements/ZPostMissionElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Hitman
{
    namespace
    {
        uint32_t AtMostTwenty(uint32_t value) { return value > 20 ? 20 : value; }
        int32_t AbsMoney(int32_t value) { return value < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(value)) : value; }
        Glacier::zstring Money(int32_t value, bool negative)
        {
            Glacier::zstring digits;
            digits.format("%d", value);
            return FormatMenuMoney(digits, negative);
        }
    }

    Glacier::zstring FormatMenuMoney(const Glacier::zstring& number, bool negative)
    {
        Glacier::zstring text(negative && std::atoi(number.c_str()) ? "-$" : "$");
        const uint32_t length = number.length();
        for (uint32_t i = 0; i < length; ++i)
        {
            text.append(number.c_str() + i, 1);
            if (i + 1 != length && (length - i - 1) % 3 == 0)
                text.append(",", 1);
        }
        return text;
    }

    int32_t ZMoneySystem::GetDamageControlCost(const SLevelStats& stats) const
    {
        if (!static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_iDifficulty)
            return 0;
        return static_cast<int32_t>(AtMostTwenty(stats.m_iCiviliansCleanedUp) * static_cast<uint32_t>(m_sPrices.iInnocentDamageControl) +
            AtMostTwenty(stats.m_iPolicemenCleanedUp) * static_cast<uint32_t>(m_sPrices.iPoliceDamageControl));
    }

    int32_t ZMoneySystem::GetCustomWeaponsRetrievalCost(const SLevelStats& stats) const
    {
        return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_iDifficulty ?
            static_cast<int32_t>(stats.m_iCustomWeapons * static_cast<uint32_t>(m_sPrices.iRetrieveWeapons)) : 0;
    }

    int32_t ZMoneySystem::GetSuitRetrievalCost(const SLevelStats& stats) const
    {
        return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_iDifficulty ?
            static_cast<int32_t>(stats.m_iSuitRetrieval * static_cast<uint32_t>(m_sPrices.iReplacementSuit)) : 0;
    }

    int32_t ZMoneySystem::GetTotalExpenses(const SLevelStats& stats) const
    {
        return static_cast<int32_t>(static_cast<uint32_t>(GetDamageControlCost(stats)) +
            static_cast<uint32_t>(GetCustomWeaponsRetrievalCost(stats)) + static_cast<uint32_t>(GetSuitRetrievalCost(stats)));
    }

    const char* ZRatingSystem::GetRatingName(uint32_t violence, uint32_t noise, uint32_t special)
    {
        ZASSERT(special <= 20);
        ZASSERT(violence <= 6);
        ZASSERT(noise <= 6);
        char key[128];
        if (special)
            std::sprintf(key, "NewsPaper/Statistics/Rating/SpecialRating%d", special);
        else
            std::sprintf(key, "NewsPaper/Statistics/Rating/%dx%d", violence, noise);
        const char* name = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", key);
        return name == key ? "** ERROR **" : name;
    }

    int32_t ZRatingSystem::GetRatingBonus(uint32_t violence, uint32_t noise, uint32_t special)
    {
        static const int32_t normal[7][7]{
            {150000, 100000, 75000, 50000, 20000, 15000, 10000},
            {100000, 75000, 50000, 25000, 15000, 10000, 5000},
            {75000, 50000, 25000, 15000, 10000, 5000, 1000},
            {50000, 25000, 15000, 10000, 5000, 1000, 0},
            {20000, 15000, 10000, 5000, 1000, 0, 0},
            {15000, 10000, 5000, 1000, 0, 0, 0},
            {10000, 5000, 1000, 0, 0, 0, 0}
        };
        // PC permits special20, whose indexed word is the adjacent error-string bytes.
        static const int32_t specialBonus[]{0, 80000, 75000, 100000, 90000, 70000, 65000,
            50000, 50000, 100000, 80000, 50000, 100000, 55000, 40000, 55000, 60000,
            65000, 55000, 80000, 0x45202A2A};
        return special ? specialBonus[special] : normal[noise][violence];
    }

    void ZPostMissionTextBlock::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZTextBlock::readParams(params, elements);
        Glacier::GuiOption::readString(m_sID, "ID", params);
    }

    void ZPostMissionTextBlock::SetText()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        Glacier::zstring text("UNKNOWN");
        if (std::strcmp(m_sID.c_str(), "AccountBalance") == 0)
            text = game ? Money(static_cast<int32_t>(game->m_LevelLinking.GetHitmanMoney()), false) : Glacier::zstring("LEVEL MISSING");
        if (std::strcmp(m_sID.c_str(), "YourRating") == 0)
        {
            SLevelStats stats{};
            game->m_LevelLinking.GetCurrentLevelStats(stats);
            text = Glacier::zstring(ZRatingSystem::GetRatingName(stats.m_eViolenceRating, stats.m_eNoiseRating, stats.m_eSpecialRating));
        }
        m_pWinGroupText->SetText(text.c_str());
    }

    ZMissionBreakDown::ZMissionBreakDown() {}

    void ZMissionBreakDown::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZTextBlock::readParams(params, elements);
        char id[256];
        Glacier::ZGUI::ReadText(id, "ID", params);
        m_sID = Glacier::zstring(id);
    }

    Glacier::ZGUIElementLink ZMissionBreakDown::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_bObjectiveCompleted = false;
        const char* id = m_sID.c_str();
        if (std::strcmp(id, "ObjectiveText1") == 0 || std::strcmp(id, "Objective1") == 0 ||
            std::strcmp(id, "ObjectiveText2") == 0 || std::strcmp(id, "Objective2") == 0 ||
            std::strcmp(id, "ObjectiveText3") == 0 || std::strcmp(id, "Objective3") == 0)
        {
            auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            m_bObjectiveCompleted = game.m_BriefingControl.IsObjectiveCompleted(id[std::strlen(id) - 1] - '0');
            m_pColorSet = game.m_pMenuElements->GetColorSet(m_bObjectiveCompleted ? "MegaGreen" : "MegaRed");
        }
        return ZTextBlock::Setup(position, resources, parent);
    }

    void ZMissionBreakDown::SetText()
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        SLevelStats stats{};
        game.m_LevelLinking.GetCurrentLevelStats(stats);
        auto* money = game.m_pMoneySystem;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* id = m_sID.c_str();
        const auto is = [id](const char* name) { return std::strcmp(id, name) == 0; };
        Glacier::zstring text("FIXME"); // Native default for an unrecognized ID.
        if (is("Expenses"))
        {
            const auto& prices = money->m_sPrices;
            const int32_t expenses = static_cast<int32_t>(AtMostTwenty(stats.m_iCiviliansCleanedUp) * static_cast<uint32_t>(prices.iInnocentDamageControl) +
                AtMostTwenty(stats.m_iPolicemenCleanedUp) * static_cast<uint32_t>(prices.iPoliceDamageControl) +
                (stats.m_iSuitRetrieval ? static_cast<uint32_t>(prices.iReplacementSuit) : 0u) +
                stats.m_iCustomWeapons * static_cast<uint32_t>(prices.iRetrieveWeapons));
            text.format(expenses ? "-%d" : "0", expenses);
        }
        if (is("LevelTime") || is("Time"))
        {
            const uint32_t seconds = stats.m_lTime / 1000u;
            text.format("%02i:%02i:%02i", seconds / 3600u, seconds % 3600u / 60u, seconds % 60u);
        }
        if (is("Saves")) text.format("%d", stats.m_lNumSaves);
        if (is("txtTotalKills")) text.format("%d", static_cast<uint32_t>(stats.m_iGuardsKilled) +
            static_cast<uint32_t>(stats.m_iPolicemenKilled) + static_cast<uint32_t>(stats.m_iCiviliansKilled) + static_cast<uint32_t>(stats.m_iTargetsKilled));
        if (is("ShotsFired") || is("txtShotsFired")) text.format("%d", stats.m_lShotsFired);
        if (is("txtShotsHit")) text.format("%d", stats.m_iShotsHit);
        if (is("txtAccidentKills")) text.format("%d", stats.m_iAccidentKills);
        if (is("txtHeadShots")) text.format("%d", stats.m_iHeadShots);
        if (is("txtCoversBlown")) text.format("%d", stats.m_lCoverBlown);
        if (is("txtWitnesses")) text.format("%d", stats.m_lWitnesses);
        if (is("txtCameraCaught")) text.format("%s", locale->GetResourceText("AllLevels/Interface", stats.m_lCaughtOnTape ? "Yes2" : "No2"));
        if (is("Accuracy")) text.format("%2.02f%%", stats.m_lShotsFired ? static_cast<double>(static_cast<uint32_t>(stats.m_iShotsHit)) * 100.0 / stats.m_lShotsFired : 0.0);
        if (is("Enemies")) text.format("%d", stats.m_iGuardsKilled);
        if (is("PoliceKills")) text.format("%d", stats.m_iPolicemenKilled);
        if (is("CiviKills")) text.format("%d", stats.m_iCiviliansKilled);
        if (is("Changes")) text.format("%d", stats.m_lDisguisesUsed);
        if (is("BodieFound") || is("txtBodiesFound")) text.format("%d", stats.m_lBodiesFound + stats.m_lTargetBodiesFound);
        if (is("CloseKills") || is("txtCombatKills")) text.format("%d", stats.m_lCloseCombatKills);
        if (is("LevelRank") || is("Rating")) text = Glacier::zstring(ZRatingSystem::GetRatingName(stats.m_eViolenceRating, stats.m_eNoiseRating, stats.m_eSpecialRating));
        if (is("NotorietyValue")) text.format("%d/100", game.m_LevelLinking.GetNotoriety());
        if (money && is("DamageControl")) text = Money(AbsMoney(money->GetDamageControlCost(stats)), true);
        if (is("PrimaryTargets"))
        {
            const int32_t amount = static_cast<int32_t>(stats.m_lMoney - static_cast<uint32_t>(ZRatingSystem::GetRatingBonus(
                stats.m_eViolenceRating, stats.m_eNoiseRating, stats.m_eSpecialRating)) + static_cast<uint32_t>(money->GetTotalExpenses(stats)));
            text = Money(AbsMoney(amount), false);
        }
        if (is("Gross")) text = Glacier::zstring("600000");
        if (is("RatingBonus")) text = Money(ZRatingSystem::GetRatingBonus(stats.m_eViolenceRating, stats.m_eNoiseRating, stats.m_eSpecialRating), false);
        if (is("SuitRetrieval")) text = Money(AbsMoney(money->GetSuitRetrievalCost(stats)), true);
        if (is("CustomWeaponsRetrieval")) text = Money(AbsMoney(money->GetCustomWeaponsRetrievalCost(stats)), true);
        if (is("TotalPayment")) text = Money(static_cast<int32_t>(stats.m_lMoney), false);
        if (money && is("Objective1"))
        {
            const auto& profile = game.m_LevelLinking.m_sProfile;
            const int level = profile.m_aDifficulties[profile.m_iDifficulty].m_iLastCompletedLevel;
            text.format("%d", m_bObjectiveCompleted ? money->m_sPrices.iObjectivePrices[level][1] : 0);
        }
        if (m_pWinGroupText)
            m_pWinGroupText->SetText(text.c_str());
    }
}
