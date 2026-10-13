#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/UI/Elements/ZButtonConfigurationList.h>
#include <BloodMoney/Game/UI/Elements/ZLoadGameList.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameList.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/PC/ZSavePC.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIList.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace
{
    using GetCheckedSignature = bool (Glacier::ZListDataInterface::*)(int);
    static_assert(std::is_same_v<decltype(&Glacier::ZListDataInterface::GetChecked), GetCheckedSignature>,
        "PC GetChecked takes only the row index");

    template <typename T>
    class ScopedValue
    {
    public:
        ScopedValue(T& value, T replacement)
            : m_Value(value), m_Previous(value)
        {
            m_Value = replacement;
        }

        ~ScopedValue()
        {
            m_Value = m_Previous;
        }

    private:
        T& m_Value;
        T m_Previous;
    };

    // The game constructor publishes itself and creates ZSavePC before initializing
    // its profile and weapon-table pointers. Zero the backing storage before that
    // constructor runs, using the project's placement mechanism for this union member.
    class ZeroInitializedGameData
    {
    public:
        ZeroInitializedGameData() : m_aStorage{}
        {
            znew_placement(&m_GameData);
        }

        ~ZeroInitializedGameData()
        {
            auto* menu = static_cast<Hitman::ZHM3MenuElements*>(m_GameData.m_pMenuElements);
            if (menu)
            {
                // These constructor-created objects are not released by the current
                // menu/factory destructors. Null the slots to remain safe if they are.
                if (menu->m_pHM3MenuFactory)
                {
                    auto*& online = menu->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(online));
                    online = nullptr;
                }
                for (int i = 0; i < menu->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menu->m_apMenuFactory[i];
                    if (factory != menu->m_pStandardFactory && factory != menu->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            m_GameData.~ZHM3GameData();
        }

        union
        {
            uint8_t m_aStorage[sizeof(Hitman::ZHM3GameData)];
            Hitman::ZHM3GameData m_GameData;
        };
    };

    class SaveInfoDouble : public Hitman::ZSavePC
    {
    public:
        int GetNumOfGameInfo() override { return m_iCount; }
        const Hitman::SGameInfo* GetGameInfo(int iIndex) override
        {
            m_iRequestedIndex = iIndex;
            return &m_Info;
        }
        void SetSaveGameSlot(int iSlot) override
        {
            ++m_iSlotWrites;
            m_iWrittenSlot = iSlot;
        }

        Hitman::SGameInfo m_Info;
        int m_iCount{3};
        int m_iRequestedIndex{-1};
        int m_iSlotWrites{};
        int m_iWrittenSlot{-1};
    };

    class MenuListRegressionTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            m_PreviousGameData = Glacier::g_pGameData;
            m_PreviousLoading = Hitman::ZHM3SaveBase::s_bLoadingSaveGame;
            m_PreviousKeepSave = Hitman::ZHM3SaveBase::s_bKeepSave;
            m_PreviousNumOfSaves = Hitman::ZHM3SaveBase::s_iNumOfSaves;
            for (int i = 0; i < 3; ++i)
                m_PreviousGameInfo[i] = Hitman::ZHM3SaveBase::s_aGameInfo[i];

            // EngineFixture owns the system interface and its engine-data member;
            // g_pEngineData is a macro dereferencing that interface, not a global.
            Tests::EngineFixture::SetUp();
            // ZHM3GameData constructs menu options, which require a configuration.
            // Keep its process-wide defaults intact; this empty instance needs no I/O.
            {
                ScopedValue<bool> defaults(Glacier::CConfiguration::m_bInitConfig, false);
                m_Configuration = ZUniMemory::New<Glacier::CConfiguration>();
            }
            SysInterface().m_pConfiguration = m_Configuration;
            m_Data = ZUniMemory::New<ZeroInitializedGameData>();
            GameData().m_LevelLinking.m_sProfile = {};
            GameData().m_pMoneySystem = &m_Money;
            for (auto& binding : GameData().m_LevelLinking.m_sProfile.m_aBindings)
            {
                binding.iDevice = -1;
                binding.iControl = -1;
            }
        }

        void TearDown() override
        {
            ZUniMemory::Delete(m_Data);
            m_Data = nullptr;
            Glacier::g_pGameData = m_PreviousGameData;
            Hitman::ZHM3SaveBase::s_bLoadingSaveGame = m_PreviousLoading;
            Hitman::ZHM3SaveBase::s_bKeepSave = m_PreviousKeepSave;
            Hitman::ZHM3SaveBase::s_iNumOfSaves = m_PreviousNumOfSaves;
            for (int i = 0; i < 3; ++i)
                Hitman::ZHM3SaveBase::s_aGameInfo[i] = m_PreviousGameInfo[i];
            // Options die with game data before their borrowed configuration does.
            if (m_Configuration)
            {
                SysInterface().m_pConfiguration = nullptr;
                ZUniMemory::Delete(m_Configuration);
                m_Configuration = nullptr;
            }
            Tests::EngineFixture::TearDown();
        }

        Hitman::ZHM3GameData& GameData() { return m_Data->m_GameData; }
        Hitman::SLevelStats& Stats(int iDifficulty = 0)
        {
            return GameData().m_LevelLinking.m_sProfile.m_aDifficulties[iDifficulty].m_sStats;
        }
        void ExpectCell(Hitman::ZOnlineLevelStats& list, int row, int column, const char* expected)
        {
            SCOPED_TRACE(testing::Message() << "row=" << row << ", column=" << column);
            Glacier::zstring text("previous cell");
            list.GetCellText(row, column, text);
            EXPECT_STREQ(text.c_str(), expected);
        }

        Hitman::ZMoneySystem m_Money{};

    private:
        ZeroInitializedGameData* m_Data{};
        Glacier::CConfiguration* m_Configuration{};
        Glacier::ZGameData* m_PreviousGameData{};
        bool m_PreviousLoading{};
        bool m_PreviousKeepSave{};
        int m_PreviousNumOfSaves{};
        Hitman::SGameInfo m_PreviousGameInfo[3];
    };

    class RecordingActionManager : public Glacier::ZActionManager
    {
    public:
        const char* GetSystemKeyName(const char*, bool firstKey) override
        {
            ++m_iSystemNameCalls;
            m_bAllFirstKey = m_bAllFirstKey && firstKey;
            return "";
        }
        const char* GetKeyName(const char*) override
        {
            ++m_iFallbackCalls;
            return m_pszKeyName;
        }
        void RevertToDefault() override { ++m_iResetCalls; }

        const char* m_pszKeyName{"fallback key"};
        int m_iSystemNameCalls{};
        int m_iFallbackCalls{};
        int m_iResetCalls{};
        bool m_bAllFirstKey{true};
    };

    class MenuControlListTest : public MenuListRegressionTest
    {
    protected:
        void SetUp() override
        {
            MenuListRegressionTest::SetUp();
            m_PreviousAction = Glacier::Action::instance;
            m_PreviousSequence = Glacier::ZActionManager::m_iSeq;
            // The recording double needs no mappings. The base constructor would
            // otherwise parse static camera bindings requiring real input devices.
            {
                ScopedValue<Glacier::Action::ZStaticBinds*> bindings(
                    Glacier::Action::ZStaticBinds::pFirst, nullptr);
                m_Action = ZUniMemory::New<RecordingActionManager>();
            }
            Glacier::Action::instance = m_Action;
        }
        void TearDown() override
        {
            ZUniMemory::Delete(m_Action);
            m_Action = nullptr;
            Glacier::Action::instance = m_PreviousAction;
            Glacier::ZActionManager::m_iSeq = m_PreviousSequence;
            MenuListRegressionTest::TearDown();
        }

        void InitializeSnapshot(Hitman::ZButtonConfigurationList& list)
        {
            for (auto& binding : list.m_aBindings)
            {
                binding.iDevice = -1;
                binding.iControl = -1;
            }
            list.m_iActivatedItem = 7;
            list.m_bSnapshotValid = true;
            list.FocusChanged(11);
        }
        void ExpectClosedState(Hitman::ZButtonConfigurationList& list)
        {
            EXPECT_FALSE(list.m_bCancel);
            EXPECT_FALSE(list.m_bResetToDefault);
            EXPECT_FALSE(list.m_bSnapshotValid);
            EXPECT_FALSE(list.m_bSkipClose);
            EXPECT_EQ(list.GetFocus(), 0);
            EXPECT_EQ(list.m_iActivatedItem, 7);
        }

        RecordingActionManager* m_Action{};

    private:
        Glacier::ZActionManager* m_PreviousAction{};
        int32_t m_PreviousSequence{};
    };

    class MenuListValueTest : public testing::Test {};

    class UncheckedTextListData : public Glacier::ZListDataInterface
    {
    public:
        void GetCellText(int row, int column, Glacier::zstring& text) override
        {
            m_iRow = row;
            m_iColumn = column;
            text = "unchecked row";
        }
        void Begin() override {}
        int GetNumOfItems() override { return 2; }

        int m_iRow{-1};
        int m_iColumn{-1};
    };

    class MenuListGUIListTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            m_PreviousGeomBuffer = Glacier::ZGeomBuffer::m_Instance;
            m_PreviousDeleteType = Glacier::ZGeomBuffer::m_lDeleteGeomType;
            Tests::EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<Glacier::ZGeomBuffer>(
                sizeof(Glacier::ZBaseGeom) * 3, 4096, 512, 4096);
        }

        void TearDown() override
        {
            for (auto* geom : m_Geoms)
            {
                if (!geom)
                    continue;
                auto* base = geom->BaseGeom();
                // Extra objects use ZUniMemory; only the base slots belong to the pool.
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            Tests::EngineFixture::TearDown();
            Glacier::ZGeomBuffer::m_Instance = m_PreviousGeomBuffer;
            Glacier::ZGeomBuffer::m_lDeleteGeomType = m_PreviousDeleteType;
        }

        template <typename T>
        T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("menu-list-checked-order", base);
            m_Geoms[m_iNumGeoms++] = geom;
            return geom;
        }

    private:
        Glacier::ZGEOM* m_Geoms[3]{};
        int m_iNumGeoms{};
        Glacier::ZGeomBuffer* m_PreviousGeomBuffer{};
        uint32_t m_PreviousDeleteType{};
    };
}

TEST_F(MenuListGUIListTest, NonTemplateRefreshUsesPCCheckedVectorOrder)
{
    UncheckedTextListData data;
    Glacier::ZGUIList list;
    auto* button = MakeGeom<Glacier::ZBUTTON>();
    // These group links normally come from pool/RTP initialization.
    button->m_pGroupFirst = button->m_pGroupLast = nullptr;
    auto* atC0 = MakeGeom<Glacier::ZWINOBJ>();
    auto* at324 = MakeGeom<Glacier::ZWINOBJ>();
    atC0->MakeInactive();
    at324->MakeActive();

    list.m_pDataInterface = &data;
    list.m_bUseTemplate = false;
    list.m_iNumOfButtonsUsed = 1;
    list.m_paButtons[0] = button;
    list.m_VecCheckedWinObjs[0].push_back(atC0); // PC +0xC0: first SetChecked argument
    list.m_VecUncheckedWinObjs[0].push_back(at324); // PC +0x324: second argument
    ASSERT_FALSE(data.GetChecked(1));

    // Public scroll-button handling invokes the actual private text-refresh path.
    list.Click(Glacier::eZW_SELECT, 3334, nullptr);

    EXPECT_EQ(list.m_iIdTop, 1);
    EXPECT_EQ(data.m_iRow, 1);
    EXPECT_EQ(data.m_iColumn, 0);
    EXPECT_EQ(atC0->BaseGeom()->Control() & Glacier::ZCINACTIVE, 0u);
    EXPECT_NE(at324->BaseGeom()->Control() & Glacier::ZCINACTIVE, 0u);
}

TEST_F(MenuListRegressionTest, OnlineFormatsAllFourRowsAndBothColumns)
{
    Hitman::ZOnlineLevelStats list;
    Stats().m_iCiviliansCleanedUp = 2;
    Stats().m_iPolicemenCleanedUp = 3;
    Stats().m_iCustomWeapons = 4;
    Stats().m_iSuitRetrieval = 0x100;
    m_Money.m_sPrices.iInnocentDamageControl = 11;
    m_Money.m_sPrices.iPoliceDamageControl = 13;
    m_Money.m_sPrices.iRetrieveWeapons = 17;
    m_Money.m_sPrices.iReplacementSuit = 19;

    const char* labels[4] = {"2 CIVILIANS CLEANED UP", "3 POLICEMEN CLEANED UP", "4 CUSTOM WEAPONS", "SUIT RETRIEVAL"};
    const char* costs[4] = {"22", "39", "68", "19"};
    list.Begin();
    for (int row = 0; row < 4; ++row)
    {
        ExpectCell(list, row, 0, labels[row]);
        ExpectCell(list, row, 1, costs[row]);
    }
    EXPECT_EQ(list.GetNumOfItems(), 4);
}

TEST_F(MenuListRegressionTest, OnlineSuitNotRequiredUsesLiteralZero)
{
    Hitman::ZOnlineLevelStats list;
    Stats().m_iSuitRetrieval = 0;
    m_Money.m_sPrices.iReplacementSuit = 12345;
    ExpectCell(list, 3, 0, "SUIT RETRIEVAL NOT NECESSARY");
    ExpectCell(list, 3, 1, "0");
}

TEST_F(MenuListRegressionTest, OnlineClampsCivilianAndPoliceCountsAsUnsigned)
{
    Hitman::ZOnlineLevelStats list;
    struct Case { uint32_t input; int expected; };
    const Case cases[] = {{0, 0}, {19, 19}, {20, 20}, {21, 20}, {0x80000000u, 20}, {0xFFFFFFFFu, 20}};
    m_Money.m_sPrices.iInnocentDamageControl = 2;
    m_Money.m_sPrices.iPoliceDamageControl = 3;
    for (const auto& value : cases)
    {
        SCOPED_TRACE(value.input);
        Stats().m_iCiviliansCleanedUp = value.input;
        Stats().m_iPolicemenCleanedUp = value.input;
        Glacier::zstring expected;
        expected.format("%d CIVILIANS CLEANED UP", value.expected);
        ExpectCell(list, 0, 0, expected.c_str());
        expected.format("%d POLICEMEN CLEANED UP", value.expected);
        ExpectCell(list, 1, 0, expected.c_str());
        expected.format("%d", value.expected * 2);
        ExpectCell(list, 0, 1, expected.c_str());
        expected.format("%d", value.expected * 3);
        ExpectCell(list, 1, 1, expected.c_str());
    }
}

TEST_F(MenuListRegressionTest, OnlineCostsWrapAt32BitsAndCustomWeaponsAreNotClamped)
{
    Hitman::ZOnlineLevelStats list;
    Stats().m_iCiviliansCleanedUp = 20;
    Stats().m_iPolicemenCleanedUp = 20;
    Stats().m_iCustomWeapons = 0xFFFFFFFFu;
    m_Money.m_sPrices.iInnocentDamageControl = 0x40000001;
    m_Money.m_sPrices.iPoliceDamageControl = 0x08000000;
    m_Money.m_sPrices.iRetrieveWeapons = 2;
    ExpectCell(list, 0, 1, "20");
    ExpectCell(list, 1, 1, "-1610612736");
    ExpectCell(list, 2, 0, "-1 CUSTOM WEAPONS");
    ExpectCell(list, 2, 1, "-2");

    Stats().m_iCustomWeapons = 0x80000000u;
    ExpectCell(list, 2, 1, "0");
    Stats().m_iCustomWeapons = 27;
    m_Money.m_sPrices.iRetrieveWeapons = -3;
    ExpectCell(list, 2, 0, "27 CUSTOM WEAPONS");
    ExpectCell(list, 2, 1, "-81");
}

TEST_F(MenuListRegressionTest, OnlineInvalidCellsLeaveTextAndStorageUntouched)
{
    Hitman::ZOnlineLevelStats list;
    const int invalidRows[] = {-1, 4, std::numeric_limits<int>::max()};
    const int invalidColumns[] = {-1, 2, std::numeric_limits<int>::max()};
    Glacier::zstring text("keep this cell");
    const char* originalData = text.c_str();
    const uint32_t originalLength = text.m_iLength;
    const uint32_t originalCapacity = text.m_iCapacity;
    for (int row : invalidRows)
        for (int column = 0; column < 2; ++column)
            list.GetCellText(row, column, text);
    for (int row = 0; row < 4; ++row)
        for (int column : invalidColumns)
            list.GetCellText(row, column, text);
    EXPECT_STREQ(text.c_str(), "keep this cell");
    EXPECT_EQ(text.c_str(), originalData);
    EXPECT_EQ(text.m_iLength, originalLength);
    EXPECT_EQ(text.m_iCapacity, originalCapacity);
}

TEST_F(MenuListRegressionTest, OnlineReadsSelectedDifficultyOnEveryCall)
{
    Hitman::ZOnlineLevelStats list;
    m_Money.m_sPrices.iInnocentDamageControl = 10;
    for (int difficulty = 0; difficulty < 4; ++difficulty)
        Stats(difficulty).m_iCiviliansCleanedUp = difficulty + 1;
    list.Begin();
    for (int difficulty = 3; difficulty >= 0; --difficulty)
    {
        GameData().m_LevelLinking.m_sProfile.m_iDifficulty = difficulty;
        Glacier::zstring expected;
        expected.format("%d CIVILIANS CLEANED UP", difficulty + 1);
        ExpectCell(list, 0, 0, expected.c_str());
        expected.format("%d", (difficulty + 1) * 10);
        ExpectCell(list, 0, 1, expected.c_str());
    }
}

TEST_F(MenuListRegressionTest, TypedStatsAccessorCopiesEntireSnapshotForEveryDifficulty)
{
    auto& linking = GameData().m_LevelLinking;
    for (int difficulty = 0; difficulty < 4; ++difficulty)
    {
        auto& stats = Stats(difficulty);
        std::memset(&stats, 0x31 + difficulty, sizeof(stats));
        stats.m_iCiviliansCleanedUp = difficulty + 10;
        stats.m_iPolicemenCleanedUp = difficulty + 20;
        stats.m_iSuitRetrieval = 0x100u << difficulty;
        stats.m_iCustomWeapons = difficulty + 30;
    }
    for (int difficulty = 0; difficulty < 4; ++difficulty)
    {
        SCOPED_TRACE(difficulty);
        linking.m_sProfile.m_iDifficulty = difficulty;
        struct Output { uint32_t before; Hitman::SLevelStats stats; uint32_t after; } output{};
        output.before = 0x12345678u;
        output.after = 0x87654321u;
        linking.GetCurrentLevelStats(output.stats);
        EXPECT_EQ(std::memcmp(&output.stats, &Stats(difficulty), sizeof(output.stats)), 0);
        EXPECT_EQ(output.before, 0x12345678u);
        EXPECT_EQ(output.after, 0x87654321u);
        EXPECT_EQ(linking.m_sProfile.m_iDifficulty, difficulty);
        output.stats.m_iCustomWeapons = 999;
        EXPECT_EQ(Stats(difficulty).m_iCustomWeapons, static_cast<uint32_t>(difficulty + 30));
    }
}

TEST_F(MenuListRegressionTest, TypedBindingAccessorReadsAll32SignedPairsWithoutMutation)
{
    auto& linking = GameData().m_LevelLinking;
    linking.m_sProfile.m_iDifficulty = 3;
    for (int i = 0; i < 32; ++i)
    {
        linking.m_sProfile.m_aBindings[i].iDevice = i - 16;
        linking.m_sProfile.m_aBindings[i].iControl = -1 - i;
    }
    const Hitman::SLevelLinkingProfile original = linking.m_sProfile;
    for (int i = 0; i < 32; ++i)
    {
        SCOPED_TRACE(i);
        int device = 999;
        int control = 999;
        linking.GetControlBinding(i, device, control);
        EXPECT_EQ(device, i - 16);
        EXPECT_EQ(control, -1 - i);
    }
    EXPECT_EQ(std::memcmp(&original, &linking.m_sProfile, sizeof(original)), 0);
}

TEST_F(MenuListRegressionTest, LoadAndSaveBeginAcquireInterfaceAndCountsStayLive)
{
    SaveInfoDouble save;
    auto& menu = *static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements);
    ScopedValue<Hitman::IHM3SaveInterface*> savedInterface(menu.m_pSaveInterface, &save);
    Hitman::ZLoadGameList loadList;
    Hitman::ZSaveGameList saveList;
    loadList.Begin();
    saveList.Begin();
    EXPECT_EQ(loadList.m_pSaveInterface, &save);
    EXPECT_EQ(saveList.m_pSaveInterface, &save);
    for (int count : {0, 1, 3})
    {
        save.m_iCount = count;
        EXPECT_EQ(loadList.GetNumOfItems(), count);
        EXPECT_EQ(saveList.GetNumOfItems(), count);
    }
    EXPECT_EQ(loadList.GetMaxNumOfButtons(), 9);
    EXPECT_EQ(saveList.GetMaxNumOfButtons(), 9);
    EXPECT_EQ(loadList.GetFocus(), 0);
    EXPECT_EQ(saveList.GetSelectedItem(), -1);
}

TEST_F(MenuListRegressionTest, LoadEmptySlotDoesNotSelectSlotOrOpenWindow)
{
    SaveInfoDouble save;
    save.m_Info.bEmpty = true;
    save.m_Info.iSaveSlot = 23;
    Hitman::ZLoadGameList list;
    list.m_pSaveInterface = &save;
    ASSERT_EQ(GameData().m_pMenuElements->m_pXMLGUISystem, nullptr);
    list.Activate(2);
    EXPECT_EQ(save.m_iRequestedIndex, 2);
    EXPECT_EQ(save.m_iSlotWrites, 0);
    EXPECT_EQ(save.m_iWrittenSlot, -1);
}

TEST_F(MenuListRegressionTest, EmptySaveSlotNonTextColumnsLeaveOutputUntouched)
{
    SaveInfoDouble save;
    save.m_Info.bEmpty = true;
    Hitman::ZSaveGameList list;
    list.m_pSaveInterface = &save;
    Glacier::zstring text("keep empty slot details");
    for (int column : {-1, 1, 2})
    {
        list.GetCellText(2, column, text);
        EXPECT_STREQ(text.c_str(), "keep empty slot details");
    }
    EXPECT_EQ(save.m_iRequestedIndex, 2);
}

TEST_F(MenuListValueTest, SaveWindowSplitsFirstColonAndKeepsNamesWithoutSeparator)
{
    Hitman::ZSaveGameList list;
    Glacier::zstring argument("empty:occupied:detail");
    list.SetWindow(argument);
    argument = "changed argument";
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied:detail");
    list.SetWindow(Glacier::zstring("without separator"));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied:detail");
    list.SetWindow(Glacier::zstring(""));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied:detail");
}

TEST_F(MenuListValueTest, SaveWindowAcceptsEmptyComponentsAndReplacesPreviousNames)
{
    Hitman::ZSaveGameList list;
    list.SetWindow(Glacier::zstring(":occupied"));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied");
    list.SetWindow(Glacier::zstring("empty:"));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "");
    list.SetWindow(Glacier::zstring(":"));
    EXPECT_TRUE(list.m_sEmptyWindow.empty());
    EXPECT_TRUE(list.m_sOccupiedWindow.empty());
}

TEST_F(MenuListValueTest, LoadWindowCopiesEntireArgumentIncludingColon)
{
    Hitman::ZLoadGameList list;
    Glacier::zstring argument("load:confirmation");
    list.SetWindow(argument);
    argument = "changed argument";
    EXPECT_STREQ(list.m_sWindow.c_str(), "load:confirmation");
    list.SetWindow(Glacier::zstring(""));
    EXPECT_TRUE(list.m_sWindow.empty());
}

TEST_F(MenuListValueTest, FixedCountsFocusAndCheckedDefaultsMatchPC)
{
    Hitman::ZOnlineLevelStats online;
    Hitman::ZButtonConfigurationList controls;
    EXPECT_EQ(online.GetNumOfItems(), 4);
    EXPECT_EQ(online.GetMaxNumOfButtons(), 4);
    EXPECT_EQ(controls.GetNumOfItems(), 32);
    EXPECT_EQ(controls.GetMaxNumOfButtons(), 15);
    EXPECT_EQ(controls.GetFocus(), 0);
    EXPECT_FALSE(controls.m_bSnapshotValid);
    EXPECT_FALSE(controls.m_bSkipClose);
    EXPECT_FALSE(controls.m_bResetToDefault);
    EXPECT_FALSE(controls.m_bCancel);
    controls.FocusChanged(31);
    EXPECT_EQ(controls.GetFocus(), 31);
    EXPECT_FALSE(online.GetChecked(0));
    EXPECT_FALSE(controls.GetChecked(31));
}

TEST_F(MenuListValueTest, ControlSkipCloseClearsOnlySkipFlagWithoutEngineAccess)
{
    ScopedValue<Glacier::ZGameData*> gameData(Glacier::g_pGameData, nullptr);
    ScopedValue<Glacier::ZActionManager*> action(Glacier::Action::instance, nullptr);
    Hitman::ZButtonConfigurationList list;
    list.m_bSnapshotValid = true;
    list.m_bSkipClose = true;
    list.m_bResetToDefault = true;
    list.Cancel();
    list.FocusChanged(9);
    list.m_iActivatedItem = 17;
    list.m_aBindings[0] = {4, 5};
    list.Close();
    EXPECT_FALSE(list.m_bSkipClose);
    EXPECT_TRUE(list.m_bSnapshotValid);
    EXPECT_TRUE(list.m_bResetToDefault);
    EXPECT_TRUE(list.m_bCancel);
    EXPECT_EQ(list.GetFocus(), 9);
    EXPECT_EQ(list.m_iActivatedItem, 17);
    EXPECT_EQ(list.m_aBindings[0].iDevice, 4);
    EXPECT_EQ(list.m_aBindings[0].iControl, 5);
}

TEST_F(MenuListValueTest, ControlNonzeroColumnsUseCachedNamesWithoutEngineAccess)
{
    ScopedValue<Glacier::ZSysInterface*> sysInterface(Glacier::g_pSysInterface, nullptr);
    Hitman::ZButtonConfigurationList list;
    list.m_asKeyNames[31] = "cached select key";
    Glacier::zstring text;
    for (int column : {-1, 1, 2})
    {
        list.GetCellText(31, column, text);
        EXPECT_STREQ(text.c_str(), "cached select key");
    }
    Glacier::zstring window("capture key");
    list.SetWindow(window);
    window.clear();
    EXPECT_STREQ(list.m_sWindow.c_str(), "capture key");
}

TEST_F(MenuControlListTest, BeginSnapshotsOnlyOnceButRefreshesAllKeyNames)
{
    Hitman::ZButtonConfigurationList list;
    for (int i = 0; i < 32; ++i)
    {
        auto& binding = GameData().m_LevelLinking.m_sProfile.m_aBindings[i];
        binding.iDevice = i - 1;
        binding.iControl = 100 + i;
    }
    list.Begin();
    EXPECT_TRUE(list.m_bSnapshotValid);
    for (int i = 0; i < 32; ++i)
    {
        EXPECT_EQ(list.m_aBindings[i].iDevice, i - 1);
        EXPECT_EQ(list.m_aBindings[i].iControl, 100 + i);
        EXPECT_STREQ(list.m_asKeyNames[i].c_str(), "fallback key");
        GameData().m_LevelLinking.m_sProfile.m_aBindings[i] = {-1, -1};
    }
    m_Action->m_pszKeyName = "refreshed key";
    list.Begin();
    for (int i = 0; i < 32; ++i)
    {
        EXPECT_EQ(list.m_aBindings[i].iDevice, i - 1);
        EXPECT_EQ(list.m_aBindings[i].iControl, 100 + i);
        EXPECT_STREQ(list.m_asKeyNames[i].c_str(), "refreshed key");
    }
    EXPECT_EQ(m_Action->m_iSystemNameCalls, 64);
    EXPECT_EQ(m_Action->m_iFallbackCalls, 64);
    EXPECT_TRUE(m_Action->m_bAllFirstKey);
}

TEST_F(MenuControlListTest, CloseWithUnsetBindingsResetsSessionButKeepsActivatedRow)
{
    Hitman::ZButtonConfigurationList list;
    InitializeSnapshot(list);
    list.Close();
    ExpectClosedState(list);
    EXPECT_EQ(m_Action->m_iResetCalls, 0);
    for (const auto& binding : list.m_aBindings)
    {
        EXPECT_EQ(binding.iDevice, -1);
        EXPECT_EQ(binding.iControl, -1);
    }
}

TEST_F(MenuControlListTest, DefaultResetClearsAllProfileBindingsAndSessionState)
{
    Hitman::ZButtonConfigurationList list;
    InitializeSnapshot(list);
    list.m_bResetToDefault = true;
    auto& profile = GameData().m_LevelLinking.m_sProfile;
    profile.m_aOpaque5D8C[0] = 0x5A;
    for (int i = 0; i < 32; ++i)
        profile.m_aBindings[i] = {i, 100 + i};
    list.Close();
    ExpectClosedState(list);
    EXPECT_EQ(m_Action->m_iResetCalls, 1);
    for (const auto& binding : profile.m_aBindings)
    {
        EXPECT_EQ(binding.iDevice, -1);
        EXPECT_EQ(binding.iControl, -1);
    }
    EXPECT_EQ(profile.m_aOpaque5D8C[0], 0x5A);
}

TEST_F(MenuControlListTest, CancelTakesPriorityOverDefaultReset)
{
    Hitman::ZButtonConfigurationList list;
    InitializeSnapshot(list);
    list.m_bResetToDefault = true;
    list.Cancel();
    for (int i = 0; i < 32; ++i)
        GameData().m_LevelLinking.m_sProfile.m_aBindings[i] = {42 + i, -1};
    list.Close();
    ExpectClosedState(list);
    EXPECT_EQ(m_Action->m_iResetCalls, 1);
    for (int i = 0; i < 32; ++i)
    {
        EXPECT_EQ(GameData().m_LevelLinking.m_sProfile.m_aBindings[i].iDevice, 42 + i);
        EXPECT_EQ(GameData().m_LevelLinking.m_sProfile.m_aBindings[i].iControl, -1);
    }
}
