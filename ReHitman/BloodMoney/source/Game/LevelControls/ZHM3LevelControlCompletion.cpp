#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <algorithm>
#include <cmath>


namespace Hitman
{
    namespace
    {
        // PC 0x7B0CF8, 34 float32 coefficients; no extrapolated tail values.
        constexpr float Severity[] = {0.0f,1.0f,1.5f,2.0f,2.5f,3.0f,3.25f,3.5f,3.75f,4.0f,
            4.13f,4.25f,4.38f,4.5f,4.63f,4.75f,4.88f,5.0f,5.06f,5.13f,5.19f,5.25f,
            5.31f,5.38f,5.44f,5.5f,5.56f,5.63f,5.69f,5.75f,5.81f,5.88f,5.94f,6.0f};
        constexpr int Bonus[7][7] = { // PC 0x7B0D80
            {150000,100000,75000,50000,20000,15000,10000},
            {100000,75000,50000,25000,15000,10000,5000},
            {75000,50000,25000,15000,10000,5000,1000},
            {50000,25000,15000,10000,5000,1000,0},
            {20000,15000,10000,5000,1000,0,0},
            {15000,10000,5000,1000,0,0,0},
            {10000,5000,1000,0,0,0,0}
        };
        constexpr int SpecialBonus[] = {0,80000,75000,100000,90000,70000,65000,50000,50000,
            100000,80000,50000,100000,55000,40000,55000,60000,65000,55000,80000}; // PC 0x7B0E48
        double Weight(uint32_t count) { return Severity[(std::min)(count, 33u)]; }
        int RatingBonus(const SLevelStats& stats)
        {
            return stats.m_eSpecialRating ? SpecialBonus[stats.m_eSpecialRating] : Bonus[stats.m_eNoiseRating][stats.m_eViolenceRating];
        }
        void Rate(SLevelStats& stats, int difficulty)
        {
            float noise = static_cast<float>(Weight(stats.m_lGhostFailed) * 6.0 + Weight(stats.m_lBloodTrailsFound) * 6.0 +
                Weight(difficulty > 1 ? stats.m_lBodiesFound + stats.m_lTargetBodiesFound : stats.m_lBodiesFound) * 6.0 +
                Weight(stats.m_lCoverBlown) * 6.0 + Weight(stats.m_lWitnesses) * 8.0 + Weight(stats.m_lCaughtOnTape) * 10.0);
            if (difficulty == 3)
            {
                if (stats.m_iCustomWeapons) noise += 5.0f;
                if (stats.m_iSuitRetrieval) noise += 5.0f;
            }
            noise = (std::min)(noise, 100.0f);
            // PC truncates before its +0.5 conversion; do not replace with lround.
            stats.m_lNoise = static_cast<uint32_t>(static_cast<double>(static_cast<int>(noise)) + 0.5);
            stats.m_eNoiseRating = static_cast<uint32_t>(std::ceil(noise * 0.0099999998 * 6.0));
            float violence = static_cast<float>(Weight(static_cast<uint32_t>(stats.m_iCiviliansKilled)) * 12.0 +
                Weight(static_cast<uint32_t>(stats.m_iCiviliansHarmed)) * 6.0 + Weight(static_cast<uint32_t>(stats.m_iGuardsKilled)) * 6.0 +
                Weight(static_cast<uint32_t>(stats.m_iGuardsHarmed)) * 3.0 + Weight(static_cast<uint32_t>(stats.m_iPolicemenKilled)) * 9.0 +
                Weight(static_cast<uint32_t>(stats.m_iPolicemenHarmed)) * 5.0);
            violence = (std::min)(violence, 100.0f);
            stats.m_lViolence = static_cast<uint32_t>(static_cast<double>(static_cast<int>(violence)) + 0.5);
            stats.m_eViolenceRating = static_cast<uint32_t>(std::ceil(violence * 0.0099999998 * 6.0));
            stats.m_lRatingScore = static_cast<uint32_t>((100.0 - violence) * (100.0 - noise));
        }
        uint32_t SpecialRating(ZHM3LevelControl& level, const SLevelStats& stats)
        {
            const double actors = static_cast<uint32_t>(level.m_iActorCount);
            const double kills = stats.m_lPreferredWeaponKills;
            const EHM3ItemType weapon = stats.m_ePreferredWeapon;
            const uint32_t noise = stats.m_lNoise;
            const auto range = [&](uint32_t low, uint32_t high) { return noise > low && noise < high; };
            const auto weaponKills = [&](EHM3ItemType type) { return static_cast<uint32_t>(level.GetWeaponKills(type)); };
            if (weapon == EHM3ItemType::eHM3Gun_NailGun_01 && actors * 0.8 < kills && range(20,80)) return 1;
            const uint32_t sniped = weaponKills(EHM3ItemType::eHM3SniperRifle_SakoTRG_01) +
                weaponKills(EHM3ItemType::eHM3SniperRifle_Dragunov_01) + weaponKills(EHM3ItemType::eHM3SniperRifle_Browning_01) +
                weaponKills(EHM3ItemType::eHM3Sniper) + weaponKills(EHM3ItemType::eHM3CustomSniper);
            if (sniped > actors * 0.5 && range(30,80)) return 2;
            if (static_cast<uint32_t>(stats.m_iAccidentKills) > actors * 0.5 && range(20,70)) return 3;
            if (weapon == EHM3ItemType::eHM3CC_FiberWire_01 && kills > actors * 0.5 && noise < 40) return 4;
            if (weapon == EHM3ItemType::eHM3CC_FiberWire_01 && kills > actors * 0.5 && noise > 40) return 5;
            if ((weapon == EHM3ItemType::eHM3CC_HedgeCutter_01 || weapon == EHM3ItemType::eHM3CC_HedgeCutter_Used_01) && actors * 0.65 < kills && range(20,80)) return 6;
            if (weapon == EHM3ItemType::eHM3CC_Knife_Kitchen_01 && actors * 0.65 < kills && range(20,80)) return 7;
            if (weapon == EHM3ItemType::eHM3CC_Knife_Bowie_01 && actors * 0.65 < kills && range(20,65)) return 8;
            if (weapon == EHM3ItemType::eHM3CC_PitchFork_01 && actors * 0.65 < kills && range(15,45)) return 9;
            if (weapon == EHM3ItemType::eHM3CC_PitchFork_01 && actors * 0.65 < kills && range(45,80)) return 10;
            if (weapon == EHM3ItemType::eHM3CC_Sword_Marine_01 && actors * 0.75 < kills && range(20,70)) return 11;
            const uint32_t syringed = weaponKills(EHM3ItemType::eHM3CC_Syringe_Poison_01) +
                weaponKills(EHM3ItemType::eHM3CC_Syringe_Laxative_01) + weaponKills(EHM3ItemType::eHM3CC_Syringe_HeartAttack_01) +
                weaponKills(EHM3ItemType::eHM3CC_Syringe_Anastetic_01);
            if (syringed > actors * 0.65 && range(15,55)) return 12;
            if ((weapon == EHM3ItemType::eHM3CC_PickAxe_01 || weapon == EHM3ItemType::eHM3CC_PickAxe_Used_01) && actors * 0.75 < kills && range(30,85)) return 13;
            if ((weapon == EHM3ItemType::eHM3CCHammer || weapon == EHM3ItemType::eHM3CC_Hammer_Used_01) && actors * 0.75 < kills && range(20,75)) return 14;
            if ((weapon == EHM3ItemType::eHM3CC_FireExtinguisher_01 || weapon == EHM3ItemType::eHM3CC_FireExtinguisher_Used_01) && kills > actors * 0.65 && range(20,70)) return 15;
            if ((weapon == EHM3ItemType::eHM3CCScrewdriver01 || weapon == EHM3ItemType::eHM3CC_Screwdriver_Used_01) && kills > actors * 0.65 && range(20,60)) return 16;
            if (weapon == EHM3ItemType::eHM3CC_NailFile_01 && kills > actors * 0.65 && range(15,55)) return 17;
            if ((weapon == EHM3ItemType::eHM3CC_BaseballBat_01 || weapon == EHM3ItemType::eHM3CC_BaseballBat_Used_01) && actors * 0.75 < kills && range(25,80)) return 18;
            if (weapon == EHM3ItemType::eHM3CC_StunGun_01 && actors * 0.75 < kills && range(15,65)) return 19;
            return stats.m_eSpecialRating;
        }
        int ObjectiveReward(const sPricesStruct& prices, ZHM3BriefingControl& briefing, const SLevelStats& stats)
        {
            int amount = 0;
            for (int i = 0; i <= 6; ++i)
            {
                if (!briefing.ObjectiveExists(i + 1, static_cast<int>(stats.m_lCurrentLevel), true)) break;
                if (briefing.IsObjectiveCompleted(i + 1)) amount += prices.iObjectivePrices[stats.m_lCurrentLevel][i];
            }
            return amount;
        }
        int Expenses(const sPricesStruct& prices, const SLevelStats& stats, int difficulty)
        {
            if (!difficulty) return 0;
            return static_cast<int>((std::min)(static_cast<uint32_t>(stats.m_iCiviliansKilled), 20u)) * prices.iInnocentDamageControl +
                   static_cast<int>((std::min)(static_cast<uint32_t>(stats.m_iPolicemenKilled), 20u)) * prices.iPoliceDamageControl +
                   static_cast<int>(stats.m_iCustomWeapons) * prices.iRetrieveWeapons + static_cast<int>(stats.m_iSuitRetrieval) * prices.iReplacementSuit;
        }
        uint32_t CalculateNotoriety(const sNotorietyModifiers& modifiers, SLevelStats& stats, int difficulty)
        {
            if (!difficulty || !stats.m_lCurrentLevel) { stats.m_lNotoriety = 0; return 0; }
            if (stats.m_lCaughtOnTape == 1) stats.m_lNotoriety += modifiers.iCaughtOnTapeDisguised;
            else if (stats.m_lCaughtOnTape == 2) stats.m_lNotoriety += modifiers.iCaughtOnTapeNotDisguised;
            uint32_t amount = 0;
            if (stats.m_lWitnesses)
            {
                amount = modifiers.iWitness1;
                if (stats.m_lWitnesses > 1) amount += modifiers.iWitness2;
                if (stats.m_lWitnesses > 2) amount += modifiers.iWitness3;
                if (stats.m_lWitnesses > 3) amount += modifiers.iWitness4;
                if (stats.m_lWitnesses > 4)
                {
                    const int maximum = difficulty == 1 ? modifiers.iMaxWitnessesNormal :
                                        difficulty == 2 ? modifiers.iMaxWitnessesExpert : modifiers.iMaxWitnessesProfessional;
                    amount += modifiers.iWitnessx * ((std::min)(stats.m_lWitnesses, static_cast<uint32_t>(maximum)) - 4);
                }
            }
            stats.m_lNotoriety = (std::min)(stats.m_lNotoriety + amount, 100u);
            return stats.m_lNotoriety;
        }
        bool RetainWeaponType(EHM3ItemType type)
        {
            switch (type)
            {
            case EHM3ItemType::eHM3Gun_DesertEagle_01:
            case EHM3ItemType::eHM3Gun_HKusp_01:
            case EHM3ItemType::eHM3Gun_HKusp_Silenced_01:
            case EHM3ItemType::eHM3Gun_NailGun_01:
            case EHM3ItemType::eHM3Gun_SixShooter_01:
            case EHM3ItemType::eHM3Gun_StubNosed_01:
            case EHM3ItemType::eHM3Gun_Taurus_01:
            case EHM3ItemType::eHM3Rifle_Airrifle_Tranquilizer_01:
            case EHM3ItemType::eHM3Rifle_Enfield_01:
            case EHM3ItemType::eHM3Rifle_FN2000_01:
            case EHM3ItemType::eHM3Rifle_M14_01:
            case EHM3ItemType::eHM3Rifle_Remington_01:
            case EHM3ItemType::eHM3Rifle_SG552_01:
            case EHM3ItemType::eHM3SniperRifle_Browning_01:
            case EHM3ItemType::eHM3SniperRifle_Dragunov_01:
            case EHM3ItemType::eHM3SniperRifle_SakoTRG_01:
            case EHM3ItemType::eHM3SMG_FamaeSAF_01:
            case EHM3ItemType::eHM3SMG_MP5_01:
            case EHM3ItemType::eHM3SMG_MP7_01:
            case EHM3ItemType::eHM3SMG_RugerMP9_01:
            case EHM3ItemType::eHM3SMG_SteyrTMP_01: return true;
            default: return false;
            }
        }
        void RecordAvailableWeapon(ZLevelLinking& linking, ZHM3ItemWeapon* weapon, bool update)
        {
            sSuitcaseItem item{};
            item.m_eItemType = static_cast<int>(ZHM3ItemTool::GetHM3Type(weapon));
            item.m_lUpgradeMask = 0xFFFFFFFFu;
            linking.AddAvailableItem(item, update);
        }
    }

    void ZHM3LevelControl::EmptyHMInventory()
    {
        auto& gameData = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* inventory = gameData.m_Hitman3->m_pInventory;
        if (!inventory) return;
        const auto record = [&](Glacier::ZREF ref)
        {
            auto* item = Glacier::ZGEOM::RefCast<Glacier::ZItem>(ref);
            auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(item);
            if (weapon && RetainWeaponType(ZHM3ItemTool::GetHM3Type(weapon)))
                RecordAvailableWeapon(gameData.m_LevelLinking, weapon, true);
        };
        Glacier::RefRun run;
        inventory->RunInitNxtRef(&run);
        for (auto ref = inventory->RunNxtRef(&run); run; ref = inventory->RunNxtRef(&run))
        {
            auto* item = Glacier::ZGEOM::RefCast<Glacier::ZItem>(ref);
            if (!item) continue;
            if (Glacier::geom_cast<ZHM3ItemWeapon>(item)) record(ref);
            else if (auto* container = Glacier::geom_cast<ZHM3ItemContainer>(item))
            {
                const auto* contents = container->GetContainedItems();
                if (!contents) continue;
                Glacier::RefRun contentRun;
                contents->RunInitNxtRef(&contentRun);
                for (auto child = contents->RunNxtRef(&contentRun); contentRun; child = contents->RunNxtRef(&contentRun)) record(child);
            }
        }
    }

    void ZHM3LevelControl::MissionCompleted2()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* system = Glacier::g_pSysInterface;
        gameData->m_pEventCamera->ClearEvents();
        auto& linking = gameData->m_LevelLinking;
        int stored = 0;
        if (m_pNormalWeaponStorage)
        {
            m_pNormalWeaponStorage->EmptyStorage(&linking);
            stored = m_pNormalWeaponStorage->GetCustomWeaponCount();
        }
        if (m_pSmuggleWeaponStorage)
        {
            m_pSmuggleWeaponStorage->EmptyStorage(&linking);
            stored += m_pSmuggleWeaponStorage->GetCustomWeaponCount();
        }
        if (linking.GetCurrentLevelNum()) EmptyHMInventory();
        m_stats.m_lStatisticC0 = 0;
        m_stats.m_iShotsMissed = static_cast<int32_t>(m_stats.m_lShotsFired - static_cast<uint32_t>(m_stats.m_iShotsHit));
        m_stats.m_lCurrentLevel = static_cast<uint32_t>(linking.GetCurrentLevelNum());
        SLevelStats previous{};
        linking.GetLevelStats(static_cast<int>(m_stats.m_lCurrentLevel), previous);
        Glacier::RefRun run;
        m_rtWitnesses.RunInitNxtRef(&run);
        for (auto ref = m_rtWitnesses.RunNxtRef(&run); run; ref = m_rtWitnesses.RunNxtRef(&run))
        {
            auto* actor = Glacier::ZGEOM::RefCast<ZHM3Actor>(ref);
            ZASSERT(actor);
            if (!actor->IsDead()) ++m_stats.m_lWitnesses;
        }
        for (int i = 0; i < 6; ++i)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(m_arTargetsKilledWith[i]);
            if (auto* item = Glacier::geom_cast<ZHM3Item>(geom)) m_stats.m_aTargetKilledWith[i] = item->GetHM3ItemType();
            else if (auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(geom)) m_stats.m_aTargetKilledWith[i] = weapon->GetHM3ItemType();
            else m_stats.m_aTargetKilledWith[i] = EHM3ItemType::eHM3NoType;
        }
        if (auto* weapon = GetMostUsedWeapon())
        {
            m_stats.m_ePreferredWeapon = weapon->GetHM3ItemType();
            const int key = static_cast<int>(weapon->GetRef());
            if (auto* count = m_WeaponsUsedToKill.Get(key)) m_stats.m_lPreferredWeaponKills = *count;
        }
        m_stats.m_lNoisyShots = static_cast<uint32_t>(GetNoisyShots());
        CalculateExtraStats();
        m_stats.m_iCustomWeapons = static_cast<uint32_t>(m_iCustomWeaponsStart - stored - GetCustomWeaponsInventoryCount());
        m_stats.m_lDisguisesUsed = static_cast<uint32_t>(m_iNumDisguisesUsed);
        m_stats.m_lTime = static_cast<uint32_t>(system->FrameTime.secs); // PC 0x6AF799, raw ticks
        m_stats.m_iSuitRetrieval = gameData->m_Hitman3->m_pCurrentSuit != gameData->m_Hitman3->m_pHMAsHM;
        const int difficulty = linking.m_sProfile.m_iDifficulty;
        Rate(m_stats, difficulty);
        m_stats.m_eSpecialRating = SpecialRating(*this, m_stats);
        const auto& prices = gameData->m_pMoneySystem->m_sPrices;
        const int objectives = ObjectiveReward(prices, gameData->m_BriefingControl, m_stats);
        const int bonus = RatingBonus(m_stats);
        const int expenses = Expenses(prices, m_stats, difficulty);
        m_stats.m_lMoney = static_cast<uint32_t>(objectives + bonus - expenses);
        const uint32_t notoriety = CalculateNotoriety(gameData->m_pNororietySystem->m_sNotorietyModifiers, m_stats, difficulty);
        auto& profile = linking.m_sProfile.m_aDifficulties[difficulty];
        if (profile.m_bMissionPreviouslyCompleted)
        {
            linking.IncMoney(bonus);
            const int remainder = objectives - expenses;
            const int previousRemainder = static_cast<int>(previous.m_lMoney) - RatingBonus(previous);
            if (remainder > previousRemainder) linking.IncMoney(remainder - previousRemainder);
            linking.IncNotoriety(static_cast<int>((std::min)(notoriety, previous.m_lNotoriety)));
        }
        else
        {
            if (m_stats.m_lCurrentLevel)
            {
                linking.IncMoney(objectives);
                linking.IncMoney(bonus);
                linking.IncMoney(-expenses);
            }
            else
                for (auto& entry : linking.m_sProfile.m_aDifficulties) entry.m_iMoney += m_stats.m_lMoney;
            linking.IncNotoriety(static_cast<int>(notoriety));
        }
        m_stats.m_lTotalNotoriety = linking.GetNotoriety();
        if (!profile.m_bMissionPreviouslyCompleted) linking.RecordLevelStats(m_stats);
        else if (m_stats.m_lMoney > previous.m_lMoney || notoriety < previous.m_lNotoriety)
        {
            SLevelStats best = m_stats;
            best.m_lMoney = (std::max)(best.m_lMoney, previous.m_lMoney);
            best.m_lNotoriety = (std::min)(best.m_lNotoriety, previous.m_lNotoriety);
            linking.RecordLevelStats(best);
        }
        Glacier::ZSysInterface::GetOption("SaveStats", nullptr);
        linking.FinishCurrentLevel();
        linking.SetCurrentLevelStats(m_stats);
        if (linking.IsGameInProgress())
        {
            const auto scene = linking.GetNextSceneName();
            system->m_pEngineData->UnloadScene();
            system->m_pEngineData->LoadScene(scene.c_str());
        }
        else system->m_pEngineData->UnloadScene();
        static_cast<ZHM3MenuElements*>(gameData->m_pMenuElements)->m_pSaveInterface->KeepSave();
    }
}
