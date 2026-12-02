#include <BloodMoney/Debug/GameplayCommands.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <Glacier/Com/CCOMFormat.h>
#include <Glacier/Com/CCOMTypeCast.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <climits>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <string>
#include <type_traits>

namespace Glacier
{
    extern CCOMTypeCast CCOMTypeTable[18];
}

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(CConsoleCommandSetCheatsEnabled) == sizeof(ZDebugCommand));
    static_assert(sizeof(CConsoleCommandGoto) == sizeof(ZDebugCommand));
    static_assert(sizeof(CConsoleCommandWeaponProperties) == sizeof(ZDebugCommand));
    static_assert(sizeof(CConsoleCommandCustomDisplayInfo) == sizeof(ZDebugCommand));
    static_assert(sizeof(CConsoleCommandCustomClearUpgrades) == sizeof(ZDebugCommand));
    static_assert(sizeof(CConsoleCommandCustomAddUpgrade) == sizeof(ZDebugCommand));
    static_assert(sizeof(CConsoleCommandAddMoney) == sizeof(ZDebugCommand));
    static_assert(sizeof(CConsoleCommandSetNotoriety) == sizeof(ZDebugCommand));
    static_assert(sizeof(ZHM3WeaponsControl) == 0x50);
    static_assert(sizeof(ZHM3WeaponsControl::WeaponInfo) == 0x10);
    using UpdateWeaponInfoSignature = void (ZHM3WeaponsControl::*)(ZHM3WeaponsControl::WeaponInfo*, ZHM3ItemWeapon*);
    static_assert(std::is_same_v<decltype(&ZHM3WeaponsControl::UpdateWeaponInfo), UpdateWeaponInfoSignature>);

    template <typename T>
    class ScopedValue
    {
    public:
        ScopedValue(T& value, T replacement) : Value(value), Previous(value) { Value = replacement; }
        ~ScopedValue() { Value = Previous; }

        ScopedValue(const ScopedValue&) = delete;
        ScopedValue& operator=(const ScopedValue&) = delete;

    private:
        T& Value;
        T Previous;
    };

    // Real serialized BS_Runtime types with empty tables: player constructors only
    // look up ContactDust, ContactSound and SoundMaterial, which may be absent.
    struct EmptyMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        EmptyMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Materials));
            Root.m_PropertyDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Properties));
            Root.m_EnumDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Enums));
            Root.m_StringDB.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Strings));
            Root.m_MaterialData.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Data));
        }
    };

    class GameplayCommandsTest : public testing::Test
    {
    protected:
        void SetUp() override
        {
            PreviousSystem = g_pSysInterface;
            PreviousGameData = g_pGameData;
            g_pSysInterface = nullptr;
            g_pGameData = nullptr;
        }
        void TearDown() override
        {
            g_pGameData = PreviousGameData;
            g_pSysInterface = PreviousSystem;
        }
        ZSysInterface* PreviousSystem = nullptr;
        ZGameData* PreviousGameData = nullptr;
    };

    // The existing menu-list fixture uses this same typed union: game-data construction
    // leaves owned primitive-table pointers untouched, and menu construction reads profile bytes.
    class GameplayGameData
    {
    public:
        GameplayGameData() : Storage{}
        {
            znew_placement(&Data);
        }
        ~GameplayGameData()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menus)
            {
                if (menus->m_pHM3MenuFactory)
                {
                    auto*& online = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(online));
                    online = nullptr;
                }
                // Current menu destruction does not own this extra constructor-created factory.
                for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menus->m_apMenuFactory[i];
                    if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(ZHM3GameData)];
            ZHM3GameData Data;
        };
    };

    class GameplayBaseData : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
    };

    class GameplayPlayer : public ZPlayer
    {
    public:
        using ZPlayer::ZPlayer;
        void ControlBody() override {}
    };

    class GameplayRuntimeTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGameData = g_pGameData;
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEventBuffer = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousCheats = CConfiguration::m_bCheatsEnabled;
            PreviousLoading = ZHM3SaveBase::s_bLoadingSaveGame;
            PreviousKeepSave = ZHM3SaveBase::s_bKeepSave;
            PreviousNumSaves = ZHM3SaveBase::s_iNumOfSaves;
            for (int i = 0; i < 3; ++i)
                PreviousSaveInfo[i] = ZHM3SaveBase::s_aGameInfo[i];
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            EngineFixture::SetUp();
            {
                ScopedValue<bool> defaults(CConfiguration::m_bInitConfig, false);
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<GameplayGameData>();
            Game->Data.m_LevelLinking.m_sProfile = {};
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 16384, 2048, 8192);
            Base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Player = ZUniMemory::New<GameplayPlayer>("hero", Base);
            Game->Data.SetPlayer(Player, 0);
        }
        void TearDown() override
        {
            Game->Data.m_apPlayerIndex[0] = nullptr;
            // Extra geometry is separately allocated; retain the actual pool-owned base slot.
            Base->SetParent(nullptr);
            Base->SetPrev(nullptr);
            Base->SetNext(nullptr);
            Base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(Player);
            Base->m_pExtraGeom = nullptr;
            Base->~ZBaseGeom();
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGameData;
            ZHM3SaveBase::s_bLoadingSaveGame = PreviousLoading;
            ZHM3SaveBase::s_bKeepSave = PreviousKeepSave;
            ZHM3SaveBase::s_iNumOfSaves = PreviousNumSaves;
            for (int i = 0; i < 3; ++i)
                ZHM3SaveBase::s_aGameInfo[i] = PreviousSaveInfo[i];
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            CConfiguration::m_bCheatsEnabled = PreviousCheats;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEventBuffer;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }
        ZLevelLinking& Linking() { return Game->Data.m_LevelLinking; }
        ZGameData* PreviousGameData = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEventBuffer = nullptr;
        uint32_t PreviousDeleteType = 0;
        bool PreviousCheats = false;
        bool PreviousLoading = false;
        bool PreviousKeepSave = false;
        int PreviousNumSaves = 0;
        SGameInfo PreviousSaveInfo[3];
        CConfiguration* Configuration = nullptr;
        GameplayGameData* Game = nullptr;
        GameplayPlayer* Player = nullptr;
        ZBaseGeom* Base = nullptr;

    private:
        EmptyMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        ScopedValue<BS_Runtime::ZMaterialDescriptionDB*> MaterialBinding{
            BS_Runtime::ZMaterialDescriptionDB::m_Instance, &MaterialDatabase};
        ScopedValue<TScenePropertyID> SavedContactDust{ZIKLNKOBJ::ContactDepris, ZIKLNKOBJ::ContactDepris};
        ScopedValue<TAudioPropertyID> SavedContactSound{
            ZLNKWHANDS::m_MaterialProperty_SoundContact, ZLNKWHANDS::m_MaterialProperty_SoundContact};
        ScopedValue<TAudioPropertyID> SavedSoundMaterial{
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial, ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        ScopedValue<ZMSGID> SavedCutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd, ZLNKWHANDS::s_msgCutSequenceEnd};
        ScopedValue<bool> SavedStaticAnims{
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS, ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        // CCom tests replace entry 4 with a string cast. Keep real player/scene
        // reference publications independent of the preceding suite's table state.
        ScopedValue<CCOMTypeCast> ReferenceTypeCast{
            CCOMTypeTable[4], {('r' << 24) | (' ' << 16) | (' ' << 8) | ' ', 1,
                CCOM_TYPE_REF, 4, CCOM_FORMAT_int32}};
    };
}

TEST_F(GameplayCommandsTest, ConstructorsPreserveAllOriginalStringsAndBaseBehavior)
{
    CConsoleCommandSetCheatsEnabled cheats;
    CConsoleCommandGoto go;
    CConsoleCommandWeaponProperties properties;
    CConsoleCommandCustomDisplayInfo info;
    CConsoleCommandCustomClearUpgrades clear;
    CConsoleCommandCustomAddUpgrade apply;
    CConsoleCommandAddMoney money;
    CConsoleCommandSetNotoriety notoriety;
    ZDebugCommand* commands[] = {&cheats, &go, &properties, &info, &clear, &apply, &money, &notoriety};
    const char* names[] = {"Cheats", "Goto", "weaponprop", "custominfo", "customclr", "customapply", "AddMoney", "notoriety"};
    const char* descriptions[] = {
        "1 Enables, 0 disables cheats", "Moves player to position given <x,y,z>",
        "Displays the properties of a weapon", "Displays the properties of a weapon",
        "Clears all upgrades for the weapon", "Applies one or more upgrades to a weapon",
        "Add money to hitmans account (0-1000000)", "Sets the notoriety (0-100)"
    };
    for (int i = 0; i < 8; ++i)
    {
        EXPECT_STREQ(commands[i]->Name(), names[i]);
        EXPECT_STREQ(commands[i]->Description(), descriptions[i]);
        EXPECT_EQ(commands[i]->GetType(), ECLASS_UNKNOWN);
        EXPECT_STREQ(commands[i]->GetValue(), "");
        commands[i]->GetTabCompletionList(0, nullptr, nullptr);
        if (i != 7)
            EXPECT_EQ(commands[i]->Next(), commands[i + 1]);
    }
}

TEST_F(GameplayCommandsTest, ConstructorsAcceptCallerSuppliedStrings)
{
    CConsoleCommandSetCheatsEnabled cheats("test_cheats", nullptr);
    CConsoleCommandGoto go("test_goto", nullptr);
    CConsoleCommandWeaponProperties properties("test_properties", nullptr);
    CConsoleCommandCustomDisplayInfo info("test_info", nullptr);
    CConsoleCommandCustomClearUpgrades clear("test_clear", nullptr);
    CConsoleCommandCustomAddUpgrade apply("test_apply", nullptr);
    CConsoleCommandAddMoney money("test_money", nullptr);
    CConsoleCommandSetNotoriety notoriety("test_notoriety", nullptr);
    ZDebugCommand* commands[] = {&cheats, &go, &properties, &info, &clear, &apply, &money, &notoriety};
    const char* names[] = {"test_cheats", "test_goto", "test_properties", "test_info", "test_clear", "test_apply", "test_money", "test_notoriety"};
    for (int i = 0; i < 8; ++i)
    {
        EXPECT_STREQ(commands[i]->Name(), names[i]);
        EXPECT_EQ(commands[i]->Description(), nullptr);
    }
}

TEST_F(GameplayCommandsTest, MissingArgumentsAreRejectedBeforeRuntimeAccess)
{
    CConsoleCommandSetCheatsEnabled cheats;
    CConsoleCommandGoto go;
    CConsoleCommandCustomAddUpgrade apply;
    CConsoleCommandAddMoney money;
    CConsoleCommandSetNotoriety notoriety;
    ZDebugCommand* commands[] = {&cheats, &go, &apply, &money, &notoriety};
    const char* onlyCommand[] = {"command"};
    const char* nullValue[] = {"command", nullptr};
    const char* emptyValue[] = {"command", ""};
    testing::internal::CaptureStdout();
    for (auto* command : commands)
    {
        command->Execute(0, nullptr);
        command->Execute(2, nullptr);
        command->Execute(1, onlyCommand);
        command->Execute(2, nullValue);
        command->Execute(2, emptyValue);
    }
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
}

TEST_F(GameplayCommandsTest, InvalidNumbersAreRejectedBeforeRuntimeAccess)
{
    CConsoleCommandSetCheatsEnabled cheats;
    CConsoleCommandAddMoney money;
    CConsoleCommandSetNotoriety notoriety;
    ZDebugCommand* commands[] = {&cheats, &money, &notoriety};
    const char* invalid[] = {
        "text", "1tail", "1.5", "0x10", "-0x1", " ", "+", "--1", "+-1", "1 2",
        "2147483648", "-2147483649", "9223372036854775808", "-9223372036854775809",
        "99999999999999999999999999", "-99999999999999999999999999"
    };
    testing::internal::CaptureStdout();
    for (auto* command : commands)
        for (const char* value : invalid)
        {
            const char* args[] = {"command", value};
            command->Execute(2, args);
        }
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
}

TEST_F(GameplayCommandsTest, InvalidCoordinatesAreRejectedBeforeRuntimeAccess)
{
    CConsoleCommandGoto command;
    const char* invalid[] = {"1,2", "1,2,3,4", "1,2,3tail", "nan,2,3", "1,inf,3", "1,2,-inf", "1e100,2,3", "1e-100,2,3", "1 2 3", ",2,3", "1,,3", "1,2,"};
    testing::internal::CaptureStdout();
    for (const char* value : invalid)
    {
        const char* args[] = {"Goto", value};
        command.Execute(2, args);
    }
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
}

TEST_F(GameplayCommandsTest, UnknownOrIncompleteUpgradeReplacementNeverTouchesRuntime)
{
    CConsoleCommandCustomAddUpgrade command;
    const char* unknown[] = {"customapply", "not-an-upgrade"};
    const char* incomplete[] = {"customapply", "Silencer1", nullptr};
    const char* unsupported[] = {"customapply", "ClipX2"};
    testing::internal::CaptureStdout();
    command.Execute(2, unknown);
    command.Execute(3, incomplete);
    command.Execute(2, unsupported);
    const auto output = testing::internal::GetCapturedStdout();
    EXPECT_EQ(output.find("runtime"), output.npos);
    EXPECT_NE(output.find("unknown or missing upgrade"), output.npos);
}

TEST_F(GameplayCommandsTest, EveryOriginalUpgradeNameIsAcceptedBeforeRuntimeChecks)
{
    CConsoleCommandCustomAddUpgrade command;
    const char* names[] = {
        "Dummy", "AmmoACP", "AmmoArmorPiercing", "Ammo127mm", "AmmoMagnum", "AmmoFlechetteSlugs",
        "AmmoGaugesSlugs", "AmmoLowVelocity", "Magazine", "Silencer1", "Silencer2", "LaserSight",
        "DualAction", "DualActionAuto", "DoubleCapMag", "FullAuto", "ReloadBoost", "BeltFeeding", "BiPod",
        "ScopeType1", "ScopeType2", "ScopeType3", "NightVision", "Lightweight", "DefaultAmmo", "DefaultNoScope",
        "DefaultBarrel", "DefaultMagazine", "RailMount", "CarbonBarrel", "Buttstock", "Suitcase", "DefaultButtStock",
        "DefaultGrip", "DefaultHandguard", "DefaultHandle", "DefaultSight", "BoltAction", "RedDotSight",
        "ShortBarrel", "PistolGrip", "HandGuard", "RapidFire", "LongSlide"
    };
    for (const char* name : names)
    {
        SCOPED_TRACE(name);
        const char* args[] = {"customapply", name};
        testing::internal::CaptureStdout();
        command.Execute(2, args);
        EXPECT_EQ(testing::internal::GetCapturedStdout(), "customapply: player runtime is unavailable\n");
    }
}

TEST_F(GameplayCommandsTest, ValidInputsAndArgumentlessCommandsSafelyHandleMissingRuntime)
{
    CConsoleCommandSetCheatsEnabled cheats;
    CConsoleCommandGoto go;
    CConsoleCommandWeaponProperties properties;
    CConsoleCommandCustomDisplayInfo info;
    CConsoleCommandCustomClearUpgrades clear;
    CConsoleCommandCustomAddUpgrade apply;
    CConsoleCommandAddMoney money;
    CConsoleCommandSetNotoriety notoriety;
    const char* number[] = {"command", "1"};
    const char* position[] = {"Goto", "1,2,3"};
    const char* upgrade[] = {"customapply", "sIlEnCeR1", "aMmOaRmOrPiErCiNg"};
    testing::internal::CaptureStdout();
    cheats.Execute(2, number);
    go.Execute(2, position);
    properties.Execute(0, nullptr);
    info.Execute(0, nullptr);
    clear.Execute(0, nullptr);
    apply.Execute(3, upgrade);
    money.Execute(2, number);
    notoriety.Execute(2, number);
    const auto output = testing::internal::GetCapturedStdout();
    EXPECT_NE(output.find("Cheats: configuration is unavailable"), output.npos);
    EXPECT_NE(output.find("Goto: player runtime is unavailable"), output.npos);
    EXPECT_NE(output.find("customapply: player runtime is unavailable"), output.npos);
    EXPECT_EQ(output.find("unknown or missing upgrade"), output.npos);
    EXPECT_NE(output.find("AddMoney: Blood Money game data is unavailable"), output.npos);
    EXPECT_NE(output.find("notoriety: Blood Money game data is unavailable"), output.npos);
}

TEST_F(GameplayRuntimeTest, CheatsEnablesOnlyForOneAndRejectsMalformedValues)
{
    CConsoleCommandSetCheatsEnabled command;
    const char* args[] = {"Cheats", "1"};
    command.Execute(2, args);
    EXPECT_TRUE(Configuration->GetCheatsEnabled());
    args[1] = "bad";
    command.Execute(2, args);
    EXPECT_TRUE(Configuration->GetCheatsEnabled());
    args[1] = "2";
    command.Execute(2, args);
    EXPECT_FALSE(Configuration->GetCheatsEnabled());
    args[1] = " +1 \t";
    command.Execute(2, args);
    EXPECT_TRUE(Configuration->GetCheatsEnabled());
    args[1] = "-1";
    command.Execute(2, args);
    EXPECT_FALSE(Configuration->GetCheatsEnabled());
    args[1] = "0";
    command.Execute(2, args);
    EXPECT_FALSE(Configuration->GetCheatsEnabled());
}

TEST_F(GameplayRuntimeTest, IntegerParserAcceptsSignedBoundariesAndRejectsOverflow)
{
    CConsoleCommandSetCheatsEnabled command;
    for (const char* valid : {"-2147483648", "2147483647", " +2147483647 \t", "-0"})
    {
        Configuration->SetCheatsEnabled(true);
        const char* args[] = {"Cheats", valid};
        command.Execute(2, args);
        EXPECT_FALSE(Configuration->GetCheatsEnabled());
    }
    for (const char* invalid : {"-2147483649", "2147483648", "99999999999999999999999999", "-99999999999999999999999999"})
    {
        Configuration->SetCheatsEnabled(true);
        const char* args[] = {"Cheats", invalid};
        command.Execute(2, args);
        EXPECT_TRUE(Configuration->GetCheatsEnabled());
    }
}

TEST_F(GameplayRuntimeTest, GotoMovesTheRealBaseGeomAndPreservesOrientation)
{
    CConsoleCommandGoto command;
    ZMat3x3 before;
    before.Reset();
    before.data[0] = 0.0f;
    before.data[2] = -1.0f;
    before.data[6] = 1.0f;
    before.data[8] = 0.0f;
    const ZVector3 initial(3.0f, 4.0f, 5.0f);
    Base->SetMatSimple(before.Get());
    Base->SetPosSimple(initial.Get());
    const char* args[] = {"Goto", " 1.25 , -2.5 , 3e2 "};
    command.Execute(2, args);
    ZMat3x3 after;
    ZVector3 position;
    Base->GetMatPos(after, position);
    EXPECT_FLOAT_EQ(position.x, 1.25f);
    EXPECT_FLOAT_EQ(position.y, -2.5f);
    EXPECT_FLOAT_EQ(position.z, 300.0f);
    EXPECT_EQ(std::memcmp(before.Get(), after.Get(), sizeof(float) * 9), 0);
    args[1] = "1,2,nan";
    command.Execute(2, args);
    EXPECT_FLOAT_EQ(Base->m_vPos.x, 1.25f);
    EXPECT_FLOAT_EQ(Base->m_vPos.y, -2.5f);
    EXPECT_FLOAT_EQ(Base->m_vPos.z, 300.0f);
}

TEST_F(GameplayRuntimeTest, GotoRejectsBaseOnlyPlayerSlotWithoutMovingIt)
{
    CConsoleCommandGoto command;
    const ZVector3 initial(4.0f, 5.0f, 6.0f);
    Base->SetPosSimple(initial.Get());
    Base->m_pExtraGeom = nullptr;
    const char* args[] = {"Goto", "10,20,30"};
    testing::internal::CaptureStdout();
    command.Execute(2, args);
    const auto output = testing::internal::GetCapturedStdout();
    Base->m_pExtraGeom = Player;
    EXPECT_NE(output.find("player is unavailable"), output.npos);
    EXPECT_FLOAT_EQ(Base->m_vPos.x, 4.0f);
    EXPECT_FLOAT_EQ(Base->m_vPos.y, 5.0f);
    EXPECT_FLOAT_EQ(Base->m_vPos.z, 6.0f);
}

TEST_F(GameplayRuntimeTest, WeaponCommandsHandleMissingHitmanWithoutUncheckedCasts)
{
    CConsoleCommandWeaponProperties properties;
    CConsoleCommandCustomDisplayInfo info;
    CConsoleCommandCustomClearUpgrades clear;
    CConsoleCommandCustomAddUpgrade apply;
    const char* args[] = {"customapply", "Silencer1"};
    testing::internal::CaptureStdout();
    properties.Execute(0, nullptr);
    info.Execute(0, nullptr);
    clear.Execute(0, nullptr);
    apply.Execute(2, args);
    const auto output = testing::internal::GetCapturedStdout();
    EXPECT_NE(output.find("weaponprop: player is unavailable"), output.npos);
    EXPECT_NE(output.find("custominfo: player is unavailable"), output.npos);
    EXPECT_NE(output.find("customclr: player is unavailable"), output.npos);
    EXPECT_NE(output.find("customapply: player is unavailable"), output.npos);
}

TEST_F(GameplayRuntimeTest, ProfileCommandsRejectOtherGameDataTypes)
{
    GameplayBaseData otherGame;
    g_pGameData = &otherGame;
    CConsoleCommandAddMoney money;
    CConsoleCommandSetNotoriety notoriety;
    const char* args[] = {"command", "10"};
    testing::internal::CaptureStdout();
    money.Execute(2, args);
    notoriety.Execute(2, args);
    const auto output = testing::internal::GetCapturedStdout();
    g_pGameData = &Game->Data;
    EXPECT_NE(output.find("AddMoney: Blood Money game data is unavailable"), output.npos);
    EXPECT_NE(output.find("notoriety: Blood Money game data is unavailable"), output.npos);
}

TEST_F(GameplayRuntimeTest, MoneyUsesTheSelectedProfileAndPreservesZeroClamp)
{
    CConsoleCommandAddMoney command;
    for (int difficulty = 0; difficulty < 4; ++difficulty)
    {
        Linking().m_sProfile.m_iDifficulty = difficulty;
        auto& account = Linking().m_sProfile.m_aDifficulties[difficulty];
        account.m_iMoney = 10;
        const char* args[] = {"AddMoney", "25"};
        command.Execute(2, args);
        EXPECT_EQ(account.m_iMoney, 35u);
        args[1] = "-100";
        command.Execute(2, args);
        EXPECT_EQ(account.m_iMoney, 0u);
        args[1] = "text";
        command.Execute(2, args);
        EXPECT_EQ(account.m_iMoney, 0u);
    }
}

TEST_F(GameplayRuntimeTest, MoneyHandlesIntMinAndIntMaxWithoutOverflow)
{
    CConsoleCommandAddMoney command;
    auto& account = Linking().m_sProfile.m_aDifficulties[0];
    const char* args[] = {"AddMoney", "2147483647"};
    command.Execute(2, args);
    EXPECT_EQ(account.m_iMoney, static_cast<uint32_t>(INT_MAX));
    args[1] = "-2147483648";
    command.Execute(2, args);
    EXPECT_EQ(account.m_iMoney, 0u);
    command.Execute(2, args);
    EXPECT_EQ(account.m_iMoney, 0u);
    args[1] = "-2147483649";
    command.Execute(2, args);
    EXPECT_EQ(account.m_iMoney, 0u);
}

TEST_F(GameplayRuntimeTest, MoneyRejectsOverflowWithoutChangingTheProfile)
{
    CConsoleCommandAddMoney command;
    auto& account = Linking().m_sProfile.m_aDifficulties[0];
    account.m_iMoney = INT_MAX;
    const char* args[] = {"AddMoney", "1"};
    testing::internal::CaptureStdout();
    command.Execute(2, args);
    EXPECT_NE(testing::internal::GetCapturedStdout().find("overflow"), std::string::npos);
    EXPECT_EQ(account.m_iMoney, static_cast<uint32_t>(INT_MAX));
}

TEST_F(GameplayRuntimeTest, NotorietyWritesTheSelectedProfileOnly)
{
    CConsoleCommandSetNotoriety command;
    for (int difficulty = 0; difficulty < 4; ++difficulty)
    {
        Linking().m_sProfile.m_iDifficulty = difficulty;
        const char* args[] = {"notoriety", "73"};
        command.Execute(2, args);
        EXPECT_EQ(Linking().m_sProfile.m_aDifficulties[difficulty].m_iNotoriety, 73u);
        for (const char* invalid : {"-1", "101", "text", "12tail"})
        {
            args[1] = invalid;
            command.Execute(2, args);
            EXPECT_EQ(Linking().m_sProfile.m_aDifficulties[difficulty].m_iNotoriety, 73u);
        }
        args[1] = "0";
        command.Execute(2, args);
        EXPECT_EQ(Linking().m_sProfile.m_aDifficulties[difficulty].m_iNotoriety, 0u);
        args[1] = "100";
        command.Execute(2, args);
        EXPECT_EQ(Linking().m_sProfile.m_aDifficulties[difficulty].m_iNotoriety, 100u);
    }
}

TEST_F(GameplayRuntimeTest, ProfileCommandsRejectInvalidDifficulty)
{
    CConsoleCommandAddMoney money;
    CConsoleCommandSetNotoriety notoriety;
    const char* args[] = {"command", "10"};
    for (int invalid : {-1, 4, INT_MAX})
    {
        Linking().m_sProfile.m_iDifficulty = invalid;
        testing::internal::CaptureStdout();
        money.Execute(2, args);
        notoriety.Execute(2, args);
        EXPECT_NE(testing::internal::GetCapturedStdout().find("profile difficulty is invalid"), std::string::npos);
    }
}
