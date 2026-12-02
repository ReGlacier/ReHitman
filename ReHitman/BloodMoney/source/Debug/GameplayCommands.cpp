#include <BloodMoney/Debug/GameplayCommands.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>

#include <cerrno>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Hitman
{
    namespace
    {
        using namespace Glacier;

        struct UpgradeName
        {
            const char* name;
            EUpgradeType type;
        };

        // PS2 aUpgradeNames 0x955410, matched by name/value against PC RTP entries
        // 0x808D3C..0x808F40. Do not use the PS2 table index as a PC enum value.
        constexpr UpgradeName UpgradeNames[] = {
            {"Dummy", UT_Dummy}, {"AmmoACP", UT_AmmoACP}, {"AmmoArmorPiercing", UT_AmmoArmorPiercing},
            {"Ammo127mm", UT_Ammo127mm}, {"AmmoMagnum", UT_AmmoMagnum},
            {"AmmoFlechetteSlugs", UT_AmmoFlechetteSlugs}, {"AmmoGaugesSlugs", UT_AmmoGaugesSlugs},
            {"AmmoLowVelocity", UT_AmmoLowVelocity}, {"Magazine", UT_Magazine},
            {"Silencer1", UT_Silencer1}, {"Silencer2", UT_Silencer2}, {"LaserSight", UT_LaserSight},
            {"DualAction", UT_DualAction}, {"DualActionAuto", UT_DualActionAuto},
            {"DoubleCapMag", UT_DoubleCapMag}, {"FullAuto", UT_FullAuto}, {"ReloadBoost", UT_ReloadBoost},
            {"BeltFeeding", UT_BeltFeeding}, {"BiPod", UT_BiPod}, {"ScopeType1", UT_ScopeType1},
            {"ScopeType2", UT_ScopeType2}, {"ScopeType3", UT_ScopeType3}, {"NightVision", UT_NightVision},
            {"Lightweight", UT_Lightweight}, {"DefaultAmmo", UT_DefaultAmmo}, {"DefaultNoScope", UT_DefaultNoScope},
            {"DefaultBarrel", UT_DefaultBarrel}, {"DefaultMagazine", UT_DefaultMagazine}, {"RailMount", UT_RailMount},
            {"CarbonBarrel", UT_CarbonBarrel}, {"Buttstock", UT_Buttstock}, {"Suitcase", UT_Suitcase},
            {"DefaultButtStock", UT_DefaultButtStock}, {"DefaultGrip", UT_DefaultGrip},
            {"DefaultHandguard", UT_DefaultHandguard}, {"DefaultHandle", UT_DefaultHandle}, {"DefaultSight", UT_DefaultSight},
            {"BoltAction", UT_BoltAction}, {"RedDotSight", UT_RedDotSight}, {"ShortBarrel", UT_ShortBarrel},
            {"PistolGrip", UT_PistolGrip}, {"HandGuard", UT_HandGuard}, {"RapidFire", UT_RapidFire}, {"LongSlide", UT_LongSlide}
        };

        const char* SkipSpace(const char* text)
        {
            while (std::isspace(static_cast<unsigned char>(*text)))
                ++text;
            return text;
        }

        bool HasArgument(uint32_t argc, const char** argv)
        {
            return argc >= 2 && argv && argv[1] && *argv[1];
        }

        bool ParseInteger(uint32_t argc, const char** argv, int& value)
        {
            if (!HasArgument(argc, argv))
                return false;
            char* end = nullptr;
            errno = 0;
            const long parsed = std::strtol(argv[1], &end, 10);
            if (end == argv[1] || errno == ERANGE || *SkipSpace(end) || parsed < INT_MIN || parsed > INT_MAX)
                return false;
            value = static_cast<int>(parsed);
            return true;
        }

        bool ParsePosition(uint32_t argc, const char** argv, ZVector3& position)
        {
            if (!HasArgument(argc, argv))
                return false;
            const char* text = argv[1];
            for (int i = 0; i < 3; ++i)
            {
                char* end = nullptr;
                errno = 0;
                const float value = std::strtof(text, &end);
                if (end == text || errno == ERANGE || !std::isfinite(value))
                    return false;
                position.Get()[i] = value;
                text = SkipSpace(end);
                if (i != 2)
                {
                    if (*text != ',')
                        return false;
                    ++text;
                }
            }
            return !*text;
        }

        const UpgradeName* FindUpgrade(const char* name)
        {
            if (name && *name)
            {
                for (const auto& upgrade : UpgradeNames)
                {
                    const char* a = name;
                    const char* b = upgrade.name;
                    while (*a && std::tolower(static_cast<unsigned char>(*a)) == std::tolower(static_cast<unsigned char>(*b)))
                    {
                        ++a;
                        ++b;
                    }
                    if (!*a && !*b)
                        return &upgrade;
                }
            }
            return nullptr;
        }

        const char* UpgradeDisplayName(uint32_t type)
        {
            for (const auto& upgrade : UpgradeNames)
                if (static_cast<uint32_t>(upgrade.type) == type)
                    return upgrade.name;
            return "Unknown";
        }

        // Avoid RefToPtr's assertion on base-only slots and unchecked direct offsets.
        ZGEOM* Resolve(ZREF ref)
        {
            auto* buffer = ZGeomBuffer::m_Instance;
            if (!ref || !buffer || !buffer->m_BaseGeomMemoryManager)
                return nullptr;
            auto* memory = buffer->m_BaseGeomMemoryManager;
            if (!memory->GetCapacity())
                return nullptr;
            if (ref & 0x40000000u)
            {
                const uint32_t offset = ref & 0x3FFFFFFFu;
                if (offset % sizeof(ZBaseGeom) || offset / sizeof(ZBaseGeom) >= memory->GetCapacity())
                    return nullptr;
            }
            auto* base = buffer->GeomRefToBasePtr(ref);
            return base && memory->IsAllocated(base) ? base->GetGeom() : nullptr;
        }

        ZPlayer* RequirePlayer(const char* command, bool hitmanOnly = false)
        {
            auto* engine = g_pSysInterface ? g_pSysInterface->m_pEngineData : nullptr;
            if (!engine || !engine->m_pScene || !engine->m_pGeomBuffer ||
                engine->m_pGeomBuffer != ZGeomBuffer::m_Instance || !g_pGameData)
            {
                printf("%s: player runtime is unavailable\n", command);
                return nullptr;
            }
            auto* game = hitmanOnly ? dynamic_cast<ZHM3GameData*>(g_pGameData) : nullptr;
            ZPlayer* player = hitmanOnly ? (game ? game->m_Hitman3 : nullptr) : g_pGameData->GetPlayer(0);
            if (!player || !player->BaseGeom() || Resolve(player->GetRef()) != player)
            {
                printf("%s: player is unavailable\n", command);
                return nullptr;
            }
            return player;
        }

        ZHM3GameData* RequireGameData(const char* command)
        {
            auto* data = dynamic_cast<ZHM3GameData*>(g_pGameData);
            if (!data)
                printf("%s: Blood Money game data is unavailable\n", command);
            return data;
        }

        ZLevelLinking* RequireLinking(const char* command)
        {
            auto* data = RequireGameData(command);
            if (!data)
                return nullptr;
            if (static_cast<unsigned int>(data->m_LevelLinking.m_sProfile.m_iDifficulty) >= 4)
            {
                printf("%s: profile difficulty is invalid\n", command);
                return nullptr;
            }
            return &data->m_LevelLinking;
        }

        ZHM3ItemWeapon* RequireWeapon(const char* command)
        {
            auto* player = RequirePlayer(command, true);
            if (!player || !geom_cast<ZHitman3>(player))
                return nullptr;
            // GetRHandItem uses an unchecked cast internally; resolve its public ref instead.
            const auto& hand = player->m_RHand.m_HandInfo;
            auto* weapon = hand.m_bIKItemEnabled ? geom_cast<ZHM3ItemWeapon>(Resolve(hand.m_rItem)) : nullptr;
            if (!weapon)
                printf("%s: no valid HM3 weapon in the right hand\n", command);
            return weapon;
        }

        ZHM3ItemWeaponCustom* RequireCustomWeapon(const char* command)
        {
            auto* weapon = geom_cast<ZHM3ItemWeaponCustom>(RequireWeapon(command));
            if (!weapon)
                return nullptr;
            auto* itemTemplate = geom_cast<ZHM3ItemWeaponCustomTemplate>(Resolve(weapon->m_rItemTemplate));
            if (!itemTemplate || !itemTemplate->m_pUpgrades)
            {
                printf("%s: custom weapon template or upgrade table is unavailable\n", command);
                return nullptr;
            }
            return weapon;
        }

        bool CanModify(ZHM3ItemWeaponCustom* weapon, const char* command)
        {
            if (!RequireGameData(command))
                return false;
            auto* itemTemplate = weapon->GetHM3WeaponTemplate();
            if (itemTemplate->m_AmmoTemplate.Count() == 0 ||
                !geom_cast<ZItemTemplateAmmo>(Resolve(itemTemplate->m_AmmoTemplate.GetRefNr(0))) ||
                (weapon->m_rAmmoTemplate && !geom_cast<ZItemTemplateAmmo>(Resolve(weapon->m_rAmmoTemplate))))
            {
                printf("%s: weapon ammunition template is unavailable\n", command);
                return false;
            }
            if (weapon->m_pGround &&
                (Resolve(weapon->m_pGround->GetRef()) != weapon->m_pGround ||
                    !geom_cast<ZLNKOBJ>(weapon->m_pGround) || !weapon->m_pGround->GetBoneDefinitions() || !weapon->m_pGround->m_pBoneModify))
            {
                printf("%s: weapon ground bones are unavailable\n", command);
                return false;
            }
            return true;
        }

        template <size_t N>
        const char* EnumName(const char* const (&names)[N], int value)
        {
            return value >= 0 && static_cast<size_t>(value) < N ? names[value] : "Unknown";
        }
    }

    CConsoleCommandSetCheatsEnabled::CConsoleCommandSetCheatsEnabled(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandSetCheatsEnabled::Execute(uint32_t argc, const char** argv)
    {
        int value;
        if (!ParseInteger(argc, argv, value))
            return;
        auto* config = g_pSysInterface ? g_pSysInterface->GetConfiguration() : nullptr;
        if (config)
            config->SetCheatsEnabled(value == 1);
        else
            printf("Cheats: configuration is unavailable\n");
    }

    CConsoleCommandGoto::CConsoleCommandGoto(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandGoto::Execute(uint32_t argc, const char** argv)
    {
        ZVector3 position;
        if (!ParsePosition(argc, argv, position))
            return;
        auto* player = RequirePlayer("Goto");
        if (!player)
            return;
        ZMat3x3 matrix;
        ZVector3 oldPosition;
        player->BaseGeom()->GetMatPos(matrix, oldPosition);
        player->BaseGeom()->SetMatPos(matrix.Get(), position.Get());
    }

    CConsoleCommandWeaponProperties::CConsoleCommandWeaponProperties(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandWeaponProperties::Execute(uint32_t, const char**)
    {
        auto* weapon = RequireWeapon("weaponprop");
        if (!weapon)
            return;
        auto* itemTemplate = geom_cast<ZHM3ItemTemplateWeapon>(Resolve(weapon->m_rItemTemplate));
        if (!itemTemplate)
        {
            printf("weaponprop: HM3 weapon template is unavailable\n");
            return;
        }
        constexpr const char* recoil[] = {"NoRandom", "XRandom", "YRandom", "XYRandom"};
        constexpr const char* scope[] = {"NoScope", "Normal", "HighTech"};
        // PC has five silencer kinds, unlike the PS2 debug build's three.
        constexpr const char* silencer[] = {"NotSilent", "SilentLowVelocityAmmo", "SilentUpTo20", "SilentOver20", "SilentWithNoEvent"};
        printf("Dumping properties for weapon %s\n", itemTemplate->Name());
        printf(" - Near range %f\n", itemTemplate->GetNearRange());
        printf(" - Far range %f\n", itemTemplate->GetFarRange());
        printf(" - Precision %f\n", itemTemplate->GetPrecisionDegrees());
        // PS2 IsUndetectable classifies these types; PC IsDetectable is an unrelated constant-true virtual.
        const EHM3ItemType type = weapon->GetHM3ItemType();
        const bool undetectable = type == EHM3ItemType::eHM3CC_FiberWire_01 ||
            type == EHM3ItemType::eHM3CC_Syringe_Anastetic_01 || type == EHM3ItemType::eHM3CC_Syringe_HeartAttack_01 ||
            type == EHM3ItemType::eHM3CC_Syringe_Laxative_01 || type == EHM3ItemType::eHM3CC_Syringe_Poison_01;
        printf(" - IsUndetectable %s\n", undetectable ? "true" : "false");
        printf(" - Recoil is %s\n", EnumName(recoil, static_cast<int>(itemTemplate->GetRecoilRandom())));
        printf(" - RecoilStrengthX %f\n", itemTemplate->GetRecoilStrengthX());
        printf(" - RecoilStrengthY %f\n", itemTemplate->GetRecoilStrengthY());
        printf(" - Has scope %s\n", itemTemplate->HasSniperMode() ? "true" : "false");
        printf(" - Scope type %s\n", EnumName(scope, static_cast<int>(itemTemplate->GetScope())));
        printf(" - Silencer %s\n", EnumName(silencer, static_cast<int>(itemTemplate->GetSilencerType())));
    }

    CConsoleCommandCustomDisplayInfo::CConsoleCommandCustomDisplayInfo(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandCustomDisplayInfo::Execute(uint32_t, const char**)
    {
        auto* weapon = RequireCustomWeapon("custominfo");
        if (!weapon)
            return;
        auto* itemTemplate = weapon->GetHM3WeaponTemplate();
        printf("Weapon upgrades for weapon %s\n", itemTemplate->Name());
        if (!itemTemplate->m_pUpgrades->Count())
            printf("- none -\n");
        for (uint32_t upgrade : *itemTemplate->m_pUpgrades)
            printf("- %s\n", UpgradeDisplayName(upgrade));
    }

    CConsoleCommandCustomClearUpgrades::CConsoleCommandCustomClearUpgrades(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandCustomClearUpgrades::Execute(uint32_t, const char**)
    {
        auto* weapon = RequireCustomWeapon("customclr");
        if (weapon && CanModify(weapon, "customclr"))
            weapon->ClearUpgrades();
    }

    CConsoleCommandCustomAddUpgrade::CConsoleCommandCustomAddUpgrade(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandCustomAddUpgrade::Execute(uint32_t argc, const char** argv)
    {
        if (!HasArgument(argc, argv))
            return;
        // Validate the entire replacement before clearing any live upgrades.
        for (uint32_t i = 1; i < argc; ++i)
        {
            if (!FindUpgrade(argv[i]))
            {
                printf("customapply: unknown or missing upgrade\n");
                return;
            }
        }
        auto* weapon = RequireCustomWeapon("customapply");
        if (!weapon || !CanModify(weapon, "customapply"))
            return;
        auto* game = RequireGameData("customapply");
        auto* control = game ? static_cast<ZHM3WeaponsControl*>(game->m_Hitman3) : nullptr;
        if (!control || control->Hitman() != game->m_Hitman3)
        {
            printf("customapply: weapon control is not initialized; initialize Hitman's weapon control first\n");
            return;
        }
        weapon->ClearUpgrades();
        for (uint32_t i = 1; i < argc; ++i)
        {
            const UpgradeName* upgrade = FindUpgrade(argv[i]);
            weapon->AddUpgrade(upgrade->type);
            printf("- applying %s\n", upgrade->name);
        }
        weapon->ApplyUpgrades(true);
        control->UpdateWeaponInfo(&control->m_RHandWeaponInfo, weapon);
    }

    CConsoleCommandAddMoney::CConsoleCommandAddMoney(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandAddMoney::Execute(uint32_t argc, const char** argv)
    {
        int amount;
        if (!ParseInteger(argc, argv, amount))
            return;
        auto* linking = RequireLinking("AddMoney");
        if (!linking)
            return;
        // IncMoney performs signed addition before clamping at zero.
        const int64_t total = static_cast<int64_t>(static_cast<int32_t>(linking->GetHitmanMoney())) + amount;
        if (total < INT_MIN || total > INT_MAX)
        {
            printf("AddMoney: amount would overflow the account\n");
            return;
        }
        linking->IncMoney(amount);
    }

    CConsoleCommandSetNotoriety::CConsoleCommandSetNotoriety(const char* name, const char* description)
        : ZDebugCommand(name, description) {}

    void CConsoleCommandSetNotoriety::Execute(uint32_t argc, const char** argv)
    {
        int value;
        if (!ParseInteger(argc, argv, value) || value < 0 || value > 100)
            return;
        auto* linking = RequireLinking("notoriety");
        if (linking)
        {
            auto& profile = linking->m_sProfile;
            profile.m_aDifficulties[profile.m_iDifficulty].m_iNotoriety = static_cast<uint32_t>(value);
        }
    }
}
