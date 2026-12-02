#include <Tests/EngineFixture.h>
#include <BloodMoney/Game/UI/HM3LeaderBoardView_t.h>
#include <BloodMoney/Game/UI/ZOnlineMenuRuntime.h>
#include <Glacier/Network/ZLobby.h>
#include <cstring>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(!std::is_polymorphic_v<HM3LeaderBoardView_t>);
    static_assert(!std::has_virtual_destructor_v<LeaderBoardView_t>);
    static_assert(!std::has_virtual_destructor_v<ZLobbyFriend>);
    static_assert(!std::has_virtual_destructor_v<ZLobbyFriends_t>);
    static_assert(std::has_virtual_destructor_v<ZLobby>);
    static_assert(std::is_abstract_v<ZLobby>);
    static_assert(std::is_abstract_v<ZLobbyFriend>);
    static_assert(std::is_abstract_v<ZLobbyProfile>);
    static_assert(std::is_same_v<OnlineMenu::FriendList, ZLobbyFriends_t::FriendList>);

    class OnlineLeaderboard : public Tests::EngineFixture
    {
    protected:
        // Only the reader callbacks are a test double; no lobby/SDK backend is constructed.
        class Reader : public LeaderBoardView_t
        {
        public:
            bool OnReadComplete() override { return true; }
            void OnReadFailed() override {}
            void OnReadFinished() override {}
        };

        void SetUp() override
        {
            EngineFixture::SetUp();
            m_PreviousView = OnlineMenu::g_pLeaderBoardView;
            OnlineMenu::g_pLeaderBoardView = &m_View;
            m_View.m_pReader = &m_Reader;
            m_View.m_iCategory = 2;
            m_Reader.m_pRows = m_Rows;
            m_Reader.m_iCount = 2;
            m_Reader.m_iPlayerRow = -1;
        }

        void TearDown() override
        {
            OnlineMenu::g_pLeaderBoardView = m_PreviousView;
            EngineFixture::TearDown();
        }

        HM3LeaderBoardView_t m_View{};
        Reader m_Reader{};
        LeaderBoardView_t::SRow m_Rows[2]{};
        HM3LeaderBoardView_t* m_PreviousView{};
    };

    TEST_F(OnlineLeaderboard, ReadsTypedRowsAndFormatsScoreMoneyAndTime)
    {
        auto& row = m_Rows[1];
        std::strcpy(row.m_szName, "Agent47");
        row.m_iRank = 47;
        row.m_fScore = 1234.5f;
        row.m_Stats.m_aColumns[0].m_iValue = -123;
        row.m_Stats.m_aColumns[1].m_nValue = 3723000;
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(1, 0, 0).c_str(), "000047");
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(1, 1, 0).c_str(), "Agent47");
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(1, 2, 0).c_str(), "1,234.50");
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(1, 2, 1).c_str(), "-123");
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(1, 2, 2).c_str(), "01:02:03");
    }

    TEST_F(OnlineLeaderboard, MissingRowsUseNativeMetricLabels)
    {
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(2, 0, 0).c_str(), "<NoRank>");
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(2, 1, 0).c_str(), "<NoName>");
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(2, 2, 1).c_str(), "<NoMoney>");
        EXPECT_STREQ(OnlineMenu::GetLeaderboardCellText(2, 2, 2).c_str(), "<NoTime>");
    }

    TEST_F(OnlineLeaderboard, PlayerFriendAndRandomColorsUseTypedReaderState)
    {
        EXPECT_EQ(OnlineMenu::GetLeaderboardCount(), 2);
        EXPECT_STREQ(OnlineMenu::GetLeaderboardRowColor(0), "RandomDude");
        m_Rows[0].m_bFriend = 1;
        EXPECT_STREQ(OnlineMenu::GetLeaderboardRowColor(0), "Friend");
        m_Reader.m_iPlayerRow = 0;
        EXPECT_STREQ(OnlineMenu::GetLeaderboardRowColor(0), "Player");
        m_Reader.m_bIgnoreMiddleRow = 1;
        EXPECT_TRUE(OnlineMenu::IgnoreLeaderboardRow(5));
        EXPECT_FALSE(OnlineMenu::IgnoreLeaderboardRow(4));
    }

    TEST_F(OnlineLeaderboard, PersonalBestCategoryCountUsesCareerSentinel)
    {
        m_View.m_iLevel = 0;
        EXPECT_FALSE(OnlineMenu::IsGlobalLeaderboard());
        EXPECT_EQ(OnlineMenu::GetPersonalBestCount(), 6);
        m_View.m_iLevel = 0xFF;
        EXPECT_TRUE(OnlineMenu::IsGlobalLeaderboard());
        EXPECT_EQ(OnlineMenu::GetPersonalBestCount(), 3);
    }

    TEST_F(OnlineLeaderboard, OverwriteRejectsInvalidSelectionBeforeAccessingLobby)
    {
        m_View.m_iSelectedProfile = -1;
        EXPECT_FALSE(OnlineMenu::OverwriteSelectedAccount());
        m_View.m_iSelectedProfile = 16;
        EXPECT_FALSE(OnlineMenu::OverwriteSelectedAccount());
    }
}
