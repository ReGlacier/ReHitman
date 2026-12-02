#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/UI/Elements/ZStatBloodMoneyTable.h>
#include <BloodMoney/Game/UI/Elements/ZStatBloodMoneyText.h>
#include <BloodMoney/Game/UI/Elements/ZStatCareerEarningTable.h>
#include <BloodMoney/Game/UI/Elements/ZStatCareerEarningText.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUITable.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>

#include <cstdlib>
#include <cstring>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(std::is_abstract_v<ZOnlineTableInterface>);
    static_assert(!std::has_virtual_destructor_v<ZOnlineElements>);
    using TableTitleSignature = void (ITableDataInterface::*)(int, zstring&);
    using TableCellSignature = void (ITableDataInterface::*)(int, int, zstring&);
    static_assert(std::is_same_v<decltype(&ITableDataInterface::GetColumnTitle), TableTitleSignature>);
    static_assert(std::is_same_v<decltype(&ITableDataInterface::GetCellText), TableCellSignature>);
    static_assert(!std::has_virtual_destructor_v<ZOnlineTableInterface>);
    static_assert(!std::has_virtual_destructor_v<ZStatBloodMoneyTable>);
    static_assert(!std::has_virtual_destructor_v<ZStatCareerEarningTable>);
    static_assert(!std::has_virtual_destructor_v<ZStatBloodMoneyText>);
    static_assert(!std::has_virtual_destructor_v<ZStatCareerEarningText>);

    zstring ColumnTitle(ITableDataInterface& table, int column)
    {
        zstring text;
        table.GetColumnTitle(column, text);
        return text;
    }

    zstring CellText(ITableDataInterface& table, int row, int column)
    {
        zstring text;
        table.GetCellText(row, column, text);
        return text;
    }

    template <typename T>
    class OnlineEarningTableTest : public Tests::EngineFixture
    {
    };

    using EarningTables = testing::Types<ZStatBloodMoneyTable, ZStatCareerEarningTable>;
    TYPED_TEST_SUITE(OnlineEarningTableTest, EarningTables);

    TYPED_TEST(OnlineEarningTableTest, ConstructsEmptyAndExposesTheSevenSlotContract)
    {
        TypeParam table;
        ITableDataInterface& data = table;
        EXPECT_TRUE(table.m_Entries.empty());
        EXPECT_TRUE(table.m_Player.m_sGamerTag.empty());
        EXPECT_EQ(table.m_iSortColumn, 0);
        EXPECT_STREQ(ColumnTitle(data, 0).c_str(), "Rank");
        EXPECT_STREQ(ColumnTitle(data, 1).c_str(), "Earnings");
        EXPECT_STREQ(ColumnTitle(data, 2).c_str(), "GamerTag");
        EXPECT_STREQ(ColumnTitle(data, -1).c_str(), "Unknown");
        EXPECT_STREQ(ColumnTitle(data, 3).c_str(), "Unknown");
        int rows = -1;
        int columns = -1;
        data.GetSize(rows, columns);
        EXPECT_EQ(rows, 5);
        EXPECT_EQ(columns, 3);
        data.SelectRow(2);
        data.Setup();
        data.End();
        EXPECT_EQ(table.m_iSortColumn, 2);
        EXPECT_TRUE(table.m_Entries.empty());
    }

    TYPED_TEST(OnlineEarningTableTest, SeedsThePcNamesAndConsumesExactlyTwelveRandomValues)
    {
        const char* names[] = {
            "Peter Marino", "Morten Larsen", "Henrik Edwards", "Peter A.", "Micky Mouse"
        };
        uint32_t ranks[5];
        uint32_t earnings[5];
        std::srand(31415);
        for (int i = 0; i < 5; ++i)
        {
            ranks[i] = static_cast<uint32_t>(std::rand() % 100);
            earnings[i] = static_cast<uint32_t>(std::rand());
        }
        const auto playerRank = static_cast<uint32_t>(std::rand() % 100);
        const auto playerEarnings = static_cast<uint32_t>(std::rand());
        const int nextRandom = std::rand();

        std::srand(31415);
        TypeParam table;
        table.Begin();
        ASSERT_EQ(table.m_Entries.size(), 5u);
        EXPECT_EQ(std::rand(), nextRandom);
        EXPECT_STREQ(table.m_Player.m_sGamerTag.c_str(), "Lars Piester");
        EXPECT_EQ(table.m_Player.m_iRank, playerRank);
        EXPECT_EQ(table.m_Player.m_iEarnings, playerEarnings);
        for (int i = 0; i < 5; ++i)
        {
            int matches = 0;
            for (const auto& entry : table.m_Entries)
            {
                if (std::strcmp(entry.m_sGamerTag.c_str(), names[i]) == 0)
                {
                    ++matches;
                    EXPECT_EQ(entry.m_iRank, ranks[i]);
                    EXPECT_EQ(entry.m_iEarnings, earnings[i]);
                    EXPECT_EQ(entry.m_iSortColumn, 0);
                }
            }
            EXPECT_EQ(matches, 1);
        }
        for (int i = 1; i < 5; ++i)
            EXPECT_LE(table.m_Entries[i - 1].m_iRank, table.m_Entries[i].m_iRank);
    }

    TYPED_TEST(OnlineEarningTableTest, RepeatedBeginSortsWithoutReseedingOrChangingThePlayer)
    {
        TypeParam table;
        table.Begin();
        const auto playerRank = table.m_Player.m_iRank;
        const auto playerEarnings = table.m_Player.m_iEarnings;
        table.SelectRow(2);
        std::srand(2718);
        const int expectedRandom = std::rand();
        std::srand(2718);
        table.Begin();
        EXPECT_EQ(std::rand(), expectedRandom);
        ASSERT_EQ(table.m_Entries.size(), 5u);
        const char* sortedNames[] = {
            "Henrik Edwards", "Micky Mouse", "Morten Larsen", "Peter A.", "Peter Marino"
        };
        for (int i = 0; i < 5; ++i)
        {
            EXPECT_STREQ(CellText(table, i, 2).c_str(), sortedNames[i]);
            EXPECT_EQ(table.m_Entries[i].m_iSortColumn, 2);
        }
        EXPECT_EQ(table.m_Player.m_iRank, playerRank);
        EXPECT_EQ(table.m_Player.m_iEarnings, playerEarnings);
        table.SelectRow(1);
        table.Begin();
        for (int i = 1; i < 5; ++i)
            EXPECT_LE(table.m_Entries[i - 1].m_iEarnings, table.m_Entries[i].m_iEarnings);
    }

    TYPED_TEST(OnlineEarningTableTest, ComparesUnsignedValuesButFormatsTheirSignedPcBits)
    {
        TypeParam table;
        table.m_Entries.push_back({0xFFFFFFFFu, 2u, "Aa", 0});
        table.m_Entries.push_back({2u, 0xFFFFFFFFu, "B", 0});
        table.m_Entries.push_back({0x80000000u, 0x80000000u, "A", 0});
        ITableDataInterface& data = table;
        data.Begin();
        EXPECT_STREQ(CellText(data, 0, 2).c_str(), "B");
        EXPECT_STREQ(CellText(data, 1, 0).c_str(), "-2147483648");
        EXPECT_STREQ(CellText(data, 2, 0).c_str(), "-1");
        data.SelectRow(1);
        data.Begin();
        EXPECT_STREQ(CellText(data, 0, 1).c_str(), "$2");
        EXPECT_STREQ(CellText(data, 1, 1).c_str(), "$-2147483648");
        EXPECT_STREQ(CellText(data, 2, 1).c_str(), "$-1");
        data.SelectRow(2);
        data.Begin();
        EXPECT_STREQ(CellText(data, 0, 2).c_str(), "A");
        EXPECT_STREQ(CellText(data, 1, 2).c_str(), "Aa");
        EXPECT_STREQ(CellText(data, 2, 2).c_str(), "B");
        zstring unchanged("sentinel");
        data.GetCellText(0, -1, unchanged);
        EXPECT_STREQ(unchanged.c_str(), "sentinel");
        data.GetCellText(0, 3, unchanged);
        EXPECT_STREQ(unchanged.c_str(), "sentinel");
        int rows = 0;
        int columns = 0;
        data.GetSize(rows, columns);
        EXPECT_EQ(rows, 5);
        EXPECT_EQ(columns, 3);
    }

    TYPED_TEST(OnlineEarningTableTest, UnsupportedSortPreservesRowsAndNamesCopyTheirFullByteLength)
    {
        TypeParam table;
        table.m_Entries.push_back({3u, 9u, "C", 0});
        table.m_Entries.push_back({1u, 4u, "A", 0});
        table.m_Entries.push_back({2u, 7u, "B", 0});
        table.SelectRow(-7);
        table.Begin();
        EXPECT_EQ(table.m_Entries[0].m_iRank, 3u);
        EXPECT_EQ(table.m_Entries[1].m_iRank, 1u);
        EXPECT_EQ(table.m_Entries[2].m_iRank, 2u);
        for (const auto& entry : table.m_Entries)
            EXPECT_EQ(entry.m_iSortColumn, -7);
        table.m_Entries[0].m_sGamerTag.assign("A\0B", 3);
        zstring name;
        table.GetCellText(0, 2, name);
        EXPECT_EQ(name.length(), 3u);
        EXPECT_EQ(std::memcmp(name.c_str(), "A\0B", 3), 0);
    }


    class OnlineMenuElements : public ZMenuElements
    {
    public:
        void ReadXML() override {}
    };

    class OnlineGuiTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 16384, 1024, 4096);
        }
        void TearDown() override
        {
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    using OnlineFactoryTest = OnlineGuiTest;

    TEST_F(OnlineFactoryTest, ResolvesBothTableNamesThroughTheRegisteredXmlFactory)
    {
        ZOnlineElements factory;
        OnlineMenuElements menu;
        menu.AddFactory(&factory);
        auto* blood = menu.GetTableDataInterface("StatBloodMoneyTable");
        auto* career = menu.GetTableDataInterface("StatCareerEarningTable");
        EXPECT_EQ(blood, factory.m_pStatBloodMoneyTable);
        EXPECT_EQ(career, factory.m_pStatCareerEarningTable);
        ASSERT_NE(dynamic_cast<ZStatBloodMoneyTable*>(blood), nullptr);
        ASSERT_NE(dynamic_cast<ZStatCareerEarningTable*>(career), nullptr);
        EXPECT_EQ(menu.GetTableDataInterface("StatBloodMoneyTable"), blood);
        EXPECT_EQ(menu.GetTableDataInterface("StatCareerEarningTable"), career);
        EXPECT_EQ(factory.GetTableDataInterface("statbloodmoneytable"), nullptr);
        EXPECT_EQ(factory.GetTableDataInterface("NotAnEarningsTable"), nullptr);
    }

    TEST_F(OnlineFactoryTest, CreatesBothPcXmlTextTypesWithoutChangingFactoryVtableShape)
    {
        ZOnlineElements factory;
        IMenuFactoryInterface& xmlFactory = factory;
        auto* career = dynamic_cast<ZStatCareerEarningText*>(
            xmlFactory.GUIElementFactory("StatCareerEarningTextClass"));
        auto* blood = dynamic_cast<ZStatBloodMoneyText*>(
            xmlFactory.GUIElementFactory("StatBloodMoneyTextClass"));
        EXPECT_NE(career, nullptr);
        EXPECT_NE(blood, nullptr);
        EXPECT_EQ(xmlFactory.GUIElementFactory("StatCareerEarningText"), nullptr);
        EXPECT_EQ(xmlFactory.GUIElementFactory("statbloodmoneytextclass"), nullptr);
        ZUniMemory::Delete(career);
        ZUniMemory::Delete(blood);
    }

    class EarningsLocale : public ResourceCollection
    {
    public:
        const char* GetResourceText(const char* base, const char* key) override
        {
            EXPECT_STREQ(base, "AllLevels/Interface");
            EXPECT_STREQ(key, "EarningLabel");
            ++Calls;
            return Result;
        }
        const char* Result = "Career earnings";
        int Calls = 0;
    };

    class EarningsTextGroup : public ZWINGROUP
    {
    public:
        EarningsTextGroup() : ZWINGROUP("EarningsTextProbe", znew_placement(ZGeomBuffer::Instance().AllocBaseGeom()))
        {
            m_pGroupFirst = m_pGroupLast = nullptr;
            m_NrAttachGeom = 0;
        }
        ~EarningsTextGroup() override { BaseGeom()->m_pExtraGeom = nullptr; }
        void SetText(const char* text) override { Text = zstring(text); }
        zstring Text;
    };

    class TableTextButton : public ZBUTTON
    {
    public:
        TableTextButton() : ZBUTTON("TableTextProbe", znew_placement(ZGeomBuffer::Instance().AllocBaseGeom()))
        {
            m_pGroupFirst = m_pGroupLast = nullptr;
            m_NrAttachGeom = 0;
        }
        ~TableTextButton() override { BaseGeom()->m_pExtraGeom = nullptr; }
        void SetText(const char* text) override { Text = zstring(text); }
        zstring Text;
    };

    class RecordingTableData : public ITableDataInterface
    {
    public:
        void GetColumnTitle(int column, zstring& text) override
        {
            EXPECT_FALSE(Began);
            EXPECT_TRUE(text.empty());
            text.format("H%d", column);
            ++Titles;
        }
        void Begin() override
        {
            EXPECT_EQ(Titles, 2);
            Began = true;
        }
        void End() override
        {
            EXPECT_EQ(Cells, 4);
            Ended = true;
        }
        void GetCellText(int row, int column, zstring& text) override
        {
            EXPECT_TRUE(Began);
            EXPECT_FALSE(Ended);
            EXPECT_TRUE(text.empty());
            text.format("%d:%d", row, column);
            ++Cells;
        }
        void SelectRow(int column) override { Selected = column; }
        void Setup() override {}
        void GetSize(int& rows, int& columns) override { rows = 15; columns = 2; }
        int Titles = 0;
        int Cells = 0;
        int Selected = -1;
        bool Began = false;
        bool Ended = false;
    };

    class TableScrollLocale : public ResourceCollection
    {
    public:
        const char* GetResourceText(const char* base, const char* key) override
        {
            EXPECT_STREQ(base, "AllLevels/Interface");
            EXPECT_TRUE(std::strcmp(key, "Up") == 0 || std::strcmp(key, "Down") == 0);
            ++Calls;
            return key;
        }
        int Calls = 0;
    };

    TEST_F(OnlineFactoryTest, GuiTableClickUsesOutputReferencesAndBracketsCellReadsWithBeginEnd)
    {
        RecordingTableData data;
        TableScrollLocale locale;
        auto* previousLocale = EngineData().m_pLocaleResources;
        EngineData().m_pLocaleResources = &locale;
        TableTextButton buttons[4];
        EarningsTextGroup cells[4];
        ZGUITable table;
        table.m_pTableDataInterface = &data;
        table.m_iNumOfColumns = 2;
        table.m_iNumOfRowsDisplayed = 2;
        table.m_iTopRow = 7;
        for (int i = 0; i < 4; ++i)
        {
            table.m_paButtons[i] = &buttons[i];
            table.m_paCells[i] = &cells[i];
        }
        table.Click(eZW_SELECT, 1, nullptr);
        EXPECT_EQ(data.Selected, 8);
        EXPECT_TRUE(data.Ended);
        EXPECT_EQ(locale.Calls, 2);
        EXPECT_STREQ(buttons[0].Text.c_str(), "H0");
        EXPECT_STREQ(buttons[1].Text.c_str(), "H1");
        EXPECT_STREQ(buttons[2].Text.c_str(), "Up");
        EXPECT_STREQ(buttons[3].Text.c_str(), "Down");
        EXPECT_STREQ(cells[0].Text.c_str(), "7:0");
        EXPECT_STREQ(cells[1].Text.c_str(), "7:1");
        EXPECT_STREQ(cells[2].Text.c_str(), "8:0");
        EXPECT_STREQ(cells[3].Text.c_str(), "8:1");
        EngineData().m_pLocaleResources = previousLocale;
    }

    template <typename T>
    class OnlineEarningTextTest : public OnlineGuiTest
    {
    protected:
        void SetUp() override
        {
            OnlineGuiTest::SetUp();
            PreviousGame = g_pGameData;
            PreviousLocale = this->EngineData().m_pLocaleResources;
            g_pGameData = nullptr;
            this->EngineData().m_pLocaleResources = &Locale;
        }
        void TearDown() override
        {
            this->EngineData().m_pLocaleResources = PreviousLocale;
            g_pGameData = PreviousGame;

            OnlineGuiTest::TearDown();
        }
        EarningsLocale Locale;

        ZGameData* PreviousGame = nullptr;
        ResourceCollection* PreviousLocale = nullptr;
    };

    using EarningTexts = testing::Types<ZTextBlock, ZStatBloodMoneyText, ZStatCareerEarningText>;
    TYPED_TEST_SUITE(OnlineEarningTextTest, EarningTexts);

    TYPED_TEST(OnlineEarningTextTest, PreservesTextBlockDefaultsAndAddsNoVirtualDestructor)
    {
        TypeParam text;
        EXPECT_EQ(sizeof(text), 0x80u);
        EXPECT_EQ(text.m_pWinGroupText, nullptr);
        EXPECT_EQ(text.m_iLineSpace, 0);
        EXPECT_EQ(text.m_iWidth, 400);
        EXPECT_TRUE(text.m_sText.empty());
        EXPECT_EQ(text.m_eFontType, FT_MENU);
        EXPECT_EQ(text.m_eAlignment, ELEFT);
        EXPECT_TRUE(text.m_bShadow);
    }

    TYPED_TEST(OnlineEarningTextTest, SetTextDispatchesThroughTheBaseToTheLocaleAndTextGroup)
    {
        TypeParam text;
        EarningsTextGroup group;
        text.m_sText = zstring("EarningLabel");
        text.m_pWinGroupText = &group;
        ZTextBlock& block = text;
        block.SetText();
        EXPECT_EQ(this->Locale.Calls, 1);
        EXPECT_STREQ(group.Text.c_str(), "Career earnings");
        text.m_pWinGroupText = nullptr;
    }

    TYPED_TEST(OnlineEarningTextTest, LiteralPercentPrefixIsRemovedWithoutLocalizing)
    {
        TypeParam text;
        EarningsTextGroup group;
        text.m_sText = zstring("%$123");
        text.m_pWinGroupText = &group;
        ZTextBlock& block = text;
        block.SetText();
        EXPECT_EQ(this->Locale.Calls, 0);
        EXPECT_STREQ(group.Text.c_str(), "$123");
        text.m_pWinGroupText = nullptr;
    }

    TYPED_TEST(OnlineEarningTextTest, RemovesBraceTokensAndPreservesUtf8LiteralBytesWithoutGameData)
    {
        TypeParam text;
        EarningsTextGroup group;
        text.m_sText = zstring("%caf\xC3\xA9{Accept} / {Cancel}\xE2\x82\xAC");
        text.m_pWinGroupText = &group;
        text.SetText();
        EXPECT_EQ(g_pGameData, nullptr);
        EXPECT_EQ(this->Locale.Calls, 0);
        EXPECT_STREQ(group.Text.c_str(), "caf\xC3\xA9 / \xE2\x82\xAC");
        text.m_pWinGroupText = nullptr;
    }

    TYPED_TEST(OnlineEarningTextTest, FiltersLocalizedTokensAndPreservesStrayClosingBraces)
    {
        TypeParam text;
        EarningsTextGroup group;
        this->Locale.Result = "{First}Rank {Second}{Third} 9}";
        text.m_sText = zstring("EarningLabel");
        text.m_pWinGroupText = &group;
        text.SetText();
        EXPECT_EQ(this->Locale.Calls, 1);
        EXPECT_STREQ(group.Text.c_str(), "Rank  9}");
        text.m_pWinGroupText = nullptr;
    }

    TYPED_TEST(OnlineEarningTextTest, EmptyLiteralDoesNotLocalizeOrReadBeyondItsTerminator)
    {
        TypeParam text;
        EarningsTextGroup group;
        text.m_sText = zstring("%");
        text.m_pWinGroupText = &group;
        text.SetText();
        EXPECT_EQ(this->Locale.Calls, 0);
        EXPECT_TRUE(group.Text.empty());
        text.m_pWinGroupText = nullptr;
    }
}
