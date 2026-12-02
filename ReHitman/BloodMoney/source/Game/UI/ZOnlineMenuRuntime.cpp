#include <BloodMoney/Game/UI/ZOnlineMenuRuntime.h>
#include <BloodMoney/Game/UI/HM3LeaderBoardView_t.h>
#include <Glacier/Network/ZLobby.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGraphic.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZGeneralTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineDataInterfaces.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineStatisticsControls.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace Hitman::OnlineMenu
{
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(Glacier::ZLobby*, g_pLobby, 0x00820848, nullptr);
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(HM3LeaderBoardView_t*, g_pLeaderBoardView, 0x009B3A64, nullptr);

    namespace
    {
        Glacier::ZLobbyProfile* ProfileAt(int index)
        {
            return g_pLobby->m_pProfiles->m_apProfiles[index];
        }
    }

    Glacier::ZLobbyFriends_t* GetFriends()
    {
        return g_pLobby->GetFriends();
    }

    Glacier::ZLobbyFriend* GetSelectedFriend(Glacier::ZLobbyFriends_t* friends)
    {
        return friends->m_pSelectedFriend;
    }

    const char* GetFriendName(Glacier::ZLobbyFriend* friendEntry)
    {
        return friendEntry->GetName();
    }

    int ReplyToFriendRequest(Glacier::ZLobbyFriends_t* friends, Glacier::ZLobbyFriend* friendEntry, int reply)
    {
        return friends->ReplyToFriendRequest(friendEntry, reply);
    }

    int RemoveFriend(Glacier::ZLobbyFriends_t* friends, Glacier::ZLobbyFriend* friendEntry)
    {
        return friends->RemoveFriend(friendEntry);
    }

    int BlockFriend(Glacier::ZLobbyFriends_t* friends, Glacier::ZLobbyFriend* friendEntry)
    {
        return friends->BlockFriend(friendEntry);
    }

    int PollFriendOperation(Glacier::ZLobbyFriends_t* friends)
    {
        return friends->PollOperation();
    }

    void CloseFriends(Glacier::ZLobbyFriends_t* friends)
    {
        friends->Close();
    }

    bool IsLoggedIn()
    {
        return g_pLobby->IsLoggedIn() != 0;
    }

    const char* GetSignedInAccountName()
    {
        return ProfileAt(g_pLeaderBoardView->m_iSignedInProfile)->m_pszName;
    }

    const char* GetStatsErrorText()
    {
        return g_pLeaderBoardView->m_sStatsError.c_str();
    }

    bool OverwriteSelectedAccount()
    {
        const int selected = g_pLeaderBoardView->m_iSelectedProfile;
        if (selected < 0 || selected >= 16) return false;
        auto* profile = ProfileAt(selected);
        // PC GetSelectedProfile returns -1 for an unused slot; never index that sentinel.
        if (!profile->m_bValid) return false;
        return profile->SetCredentials(g_pLeaderBoardView->m_sAccountName.c_str(),
            g_pLeaderBoardView->m_sPassword.c_str());
    }

    void CycleStatsType(Glacier::ZListDataInterface* list)
    {
        auto& type = static_cast<ZOnlineListInterface*>(list)->m_iStatsType;
        if (++type == 3) type = 0;
        auto* menus = Glacier::g_pGameData->m_pMenuElements;
        auto* statistic = menus->GetGUIElement("Stat0");
        ZASSERT(statistic);
        auto* label = static_cast<ZOnlineStat*>(statistic);
        label->m_iID = type;
        label->SetText();
        menus->m_pXMLGUISystem->GetTopWindow()->Invalidate();
    }

    namespace
    {
        Glacier::LeaderBoardView_t* LeaderboardReader()
        {
            return g_pLeaderBoardView->m_pReader;
        }
        Glacier::LeaderBoardView_t::SRow* LeaderboardRow(unsigned int row)
        {
            return &LeaderboardReader()->m_pRows[row];
        }
        int LeaderboardCategory()
        {
            return g_pLeaderBoardView->m_iCategory;
        }
        Glacier::zstring FormatScore(const Glacier::zstring& source)
        {
            const uint32_t length = source.length();
            const uint32_t integerLength = length >= 3 ? length - 3 : 0;
            Glacier::zstring text;
            for (uint32_t i = 0; i < length; ++i)
            {
                if (i && i < integerLength && (integerLength - i) % 3 == 0) text.append(",", 1);
                text.append(source.c_str() + i, 1);
            }
            return text;
        }
        Glacier::zstring LeaderboardMetric(unsigned int row, const char* metric)
        {
            const bool missing = row >= LeaderboardReader()->m_iCount;
            Glacier::zstring text;
            if (missing)
            {
                text.format("<No%s>", metric);
                return text;
            }
            auto* data = LeaderboardRow(row);
            if (!std::strcmp(metric, "Rank")) text.format("%06i", data->m_iRank);
            else if (!std::strcmp(metric, "Name")) text = Glacier::zstring(data->m_szName);
            else if (!std::strcmp(metric, "Score")) text.format("%.2f", data->m_fScore);
            else if (!std::strcmp(metric, "Money")) text.format("%i", data->m_Stats.m_aColumns[0].m_iValue);
            else if (!std::strcmp(metric, "Time"))
            {
                const int category = LeaderboardCategory();
                uint32_t time = 0;
                if (category == 1 || category == 9) time = data->m_Stats.m_aColumns[2].m_nValue;
                else if (category == 2 || category == 5 || category == 7) time = data->m_Stats.m_aColumns[1].m_nValue;
                else if (category == 3 || category == 8) time = data->m_Stats.m_aColumns[0].m_nValue;
                else ZASSERT(false);
                const uint32_t seconds = time / 1000u;
                text.format("%02i:%02i:%02i", seconds / 3600u, seconds % 3600u / 60u, seconds % 60u);
            }
            else if (!std::strcmp(metric, "Rating"))
            {
                const int category = LeaderboardCategory();
                uint32_t noise;
                uint32_t violence;
                if (category == 1 || category == 9)
                {
                    noise = data->m_Stats.m_aColumns[0].m_nValue;
                    violence = data->m_Stats.m_aColumns[1].m_nValue;
                }
                else
                {
                    ZASSERT(category == 6);
                    noise = data->m_Stats.m_aColumns[1].m_nValue;
                    violence = data->m_Stats.m_aColumns[2].m_nValue;
                }
                text = Glacier::zstring(ZRatingSystem::GetRatingName(violence, noise, 0));
            }
            else if (!std::strcmp(metric, "Saves")) text.format("%u", data->m_Stats.m_aColumns[1].m_nValue);
            else text.format("%u", data->m_Stats.m_aColumns[0].m_nValue);
            return text;
        }
    }

    bool IsGlobalLeaderboard()
    {
        return g_pLeaderBoardView->m_iLevel == 0xFF;
    }
    int GetLeaderboardCount()
    {
        return static_cast<int>(LeaderboardReader()->m_iCount);
    }
    bool IgnoreLeaderboardRow(int row)
    {
        return LeaderboardReader()->m_bIgnoreMiddleRow && row == 5;
    }
    const char* GetLeaderboardRowColor(int row)
    {
        if (LeaderboardReader()->m_iPlayerRow == row) return "Player";
        const uint32_t count = LeaderboardReader()->m_iCount;
        ZASSERT(static_cast<uint32_t>(row) < count);
        auto* record = static_cast<uint32_t>(row) < count ? LeaderboardRow(static_cast<uint32_t>(row)) : LeaderboardRow(0);
        return record->m_bFriend ? "Friend" : "RandomDude";
    }
    Glacier::zstring GetLeaderboardCellText(unsigned int row, int column, int type)
    {
        if (column == 0) return LeaderboardMetric(row, "Rank");
        if (column == 1) return LeaderboardMetric(row, "Name");
        if (column != 2) return Glacier::zstring("<ERROR>");
        if (type == 0) return FormatScore(LeaderboardMetric(row, "Score"));
        const int category = LeaderboardCategory();
        const char* metric = nullptr;
        if (type == 1)
        {
            switch (category)
            {
            case 1: case 9: metric = "Rating"; break;
            case 2: case 7: metric = "Money"; break;
            case 3: case 8: metric = "Time"; break;
            case 4: metric = "HeadShots"; break;
            case 5: metric = "Kills"; break;
            case 6: metric = "FiberKills"; break;
            default: break;
            }
        }
        else if (type == 2)
        {
            switch (category)
            {
            case 1: case 2: case 5: case 7: case 9: metric = "Time"; break;
            case 3: case 8: metric = "Saves"; break;
            case 4: metric = "Shots"; break;
            case 6: metric = "Rating"; break;
            default: break;
            }
        }
        return metric ? LeaderboardMetric(row, metric) : Glacier::zstring("<ERROR>");
    }
    Glacier::zstring GetStatisticsLabel(int type)
    {
        const int category = LeaderboardCategory();
        if (!category) return Glacier::zstring("UNKNOWN");
        const char* keys[][3]{
            {"CategoryScore", "BestRating", "Time"}, {"CategoryScore", "Money", "Time"},
            {"CategoryScore", "Time", "Saves"}, {"CategoryScore", "Headshots", "Shots"},
            {"CategoryScore", "Kills", "Time"}, {"CategoryScore", "FiberKills", "BestRating"},
            {"CategoryScore", "Money", "Time"}, {"CategoryScore", "Time", "Saves"},
            {"CategoryScore", "BestRating", "Time"}
        };
        return Glacier::zstring(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface/Online", keys[category - 1][type]));
    }
    int GetPersonalBestCount() { return IsGlobalLeaderboard() ? 3 : 6; }
    Glacier::zstring GetPersonalBestCellText(int row, int column)
    {
        const int index = row + (IsGlobalLeaderboard() ? 6 : 0);
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        if (column == 0)
        {
            const char* keys[]{"TitleBestHitman", "TitleHighestPaidHitman", "TitleFastestHitman",
                "TitleMostAccurateHitman", "TitleFrenzyKiller", "TitleFiberWireAssassin",
                "TitleHighestCareerEarnings", "TitleFastestPlaythrough", "TitleBestOverallHitman"};
            return Glacier::zstring(locale->GetResourceText("AllLevels/Interface", keys[index]));
        }
        const float rank = static_cast<float>(g_pLeaderBoardView->m_aiPersonalBestRanks[index]);
        Glacier::zstring text;
        if (rank > 0.1f)
        {
            if (column == 1) text.format("%d", static_cast<uint32_t>(static_cast<uint64_t>(rank)));
            else
            {
                const float score = g_pLeaderBoardView->m_afPersonalBestScores[index];
                text.format("%.2f", score);
            }
        }
        else text = Glacier::zstring(locale->GetResourceText("AllLevels/Interface/Online", column == 1 ? "NoRank" : "NoScore"));
        if (column == 2 && std::atoi(text.c_str()) > 0) text = FormatScore(text);
        return text;
    }
    void ActivatePersonalBest(int row)
    {
        g_pLeaderBoardView->m_iLeaderboardFilter = 1;
        const bool global = IsGlobalLeaderboard();
        ZASSERT(row >= 0 && row < (global ? 3 : 6));
        if (row < 0 || row >= (global ? 3 : 6)) return;
        auto* system = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        if (!IsLoggedIn()) system->OpenWindow("OnlineWindowXboxSignIn", true, false);
        else
        {
            g_pLeaderBoardView->m_iCategory = row + (global ? 7 : 1);
            g_pLeaderBoardView->m_iSignInDestination = 2;
            system->OpenWindow("OnlineWindow410ScoreBoard", true, false);
        }
    }

    bool ReadFriends(FriendList& rows, int32_t& revision)
    {
        return GetFriends()->ReadFriends(&rows, &revision);
    }
    void SelectFriend(Glacier::ZLobbyFriend* entry) { GetFriends()->m_pSelectedFriend = entry; }
    bool FriendIsOnline(Glacier::ZLobbyFriend* entry) { return entry->IsOnline(); }
    bool FriendHasVoice(Glacier::ZLobbyFriend* entry) { return entry->HasVoice(); }
    bool FriendInviteSent(Glacier::ZLobbyFriend* entry) { return entry->FriendInviteSent() != 0; }
    bool FriendInviteReceived(Glacier::ZLobbyFriend* entry) { return entry->FriendInviteReceived() != 0; }
    bool GameInviteReceived(Glacier::ZLobbyFriend* entry) { return entry->GameInviteReceived(); }
    const char* GetFriendActivity(Glacier::ZLobbyFriend* entry) { return entry->GetActivity(); }
    void UpdateFriendListIndicators(int count)
    {
        auto* menus = Glacier::g_pGameData->m_pMenuElements;
        auto* up = menus->GetGUIElement("scrollUp2");
        auto* down = menus->GetGUIElement("scrollDown2");
        if (up && down)
        {
            if (auto* group = static_cast<Glacier::ZGraphic*>(up)->m_pGraphicGroup) group->Hide(count <= 4);
            if (auto* group = static_cast<Glacier::ZGraphic*>(down)->m_pGraphicGroup) group->Hide(count <= 4);
        }
        auto* empty = menus->GetGUIElement("emptyFriendsList");
        ZASSERT(empty);
        static_cast<Glacier::ZTextBlock*>(empty)->m_pWinGroupText->Hide(count != 0);
    }

    void SetFriendOperationError(int result)
    {
        Glacier::zstring key;
        auto* menus = Glacier::g_pGameData->m_pMenuElements;
        menus->GetGUIElement("XboxLiveErrorDesc2");
        switch (result)
        {
        case 1: key = "ErrorCantAddSelf"; break;
        case 2: key = "ErrorRequestPending"; break;
        case 3: key = "ErrorNoUser"; break;
        case 4: key = "ErrorYourListFull"; break;
        case 5: key = "ErrorOtherListFull"; break;
        case 6: key = "ErrorRequestBlocked"; break;
        case 7: key = "ErrorAlreadyFriend"; break;
        case 8: key = "ErrorUnspecified"; break;
        default: ZASSERT(false); break;
        }
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        if (auto* description = menus->GetGUIElement("OnlineErrorDesc"))
            static_cast<ZGeneralTextBlock*>(description)->SetText(locale->GetResourceText("AllLevels/Interface/Online", key.c_str()));
        if (auto* instructions = menus->GetGUIElement("OnlineErrorWhatToDo"))
        {
            key.append("Long", 4);
            static_cast<ZGeneralTextBlock*>(instructions)->SetText(locale->GetResourceText("AllLevels/Interface/Online", key.c_str()));
        }
    }

    void HandleFriendOperationResult(int result, bool openProgressWindow)
    {
        auto* system = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        switch (result)
        {
        case 0:
            system->RollBack("OnlineWindowFriends1000", nullptr, false);
            break;
        case 1: case 2: case 3: case 4: case 5: case 6: case 7:
            SetFriendOperationError(result);
            system->OpenWindow("OnlineFriendsOperationFailed", true, false);
            break;
        case 8:
            system->OpenWindow("OnlineUnspecifiedError", true, false);
            break;
        case 9:
            if (openProgressWindow)
                system->OpenWindow("OnlineWindowFriendsOperationInProgress", true, false);
            break;
        default:
            ZASSERT(false);
            break;
        }
    }
}
