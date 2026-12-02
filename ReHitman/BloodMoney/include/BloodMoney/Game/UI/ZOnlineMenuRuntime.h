#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZStaticVector.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier
{
    class ZLobby;
    class ZLobbyFriends_t;
    class ZLobbyFriend;
    class ZLobbyProfile;
    class ZLobbyProfileList;
    class ZLobbyProfileManager;
    class ZListDataInterface;
}

namespace Hitman { class HM3LeaderBoardView_t; }

namespace Hitman::OnlineMenu
{
    // Native PC lobby binding (0x820848). This is not a replacement SDK backend.
    STATIC_GLOBAL_CLASS_INSTANCE(Glacier::ZLobby*, g_pLobby);
    STATIC_GLOBAL_CLASS_INSTANCE(HM3LeaderBoardView_t*, g_pLeaderBoardView);

    Glacier::ZLobbyFriends_t* GetFriends();
    Glacier::ZLobbyFriend* GetSelectedFriend(Glacier::ZLobbyFriends_t* friends);
    const char* GetFriendName(Glacier::ZLobbyFriend* friendEntry);
    int ReplyToFriendRequest(Glacier::ZLobbyFriends_t* friends, Glacier::ZLobbyFriend* friendEntry, int reply);
    int RemoveFriend(Glacier::ZLobbyFriends_t* friends, Glacier::ZLobbyFriend* friendEntry);
    int BlockFriend(Glacier::ZLobbyFriends_t* friends, Glacier::ZLobbyFriend* friendEntry);
    int PollFriendOperation(Glacier::ZLobbyFriends_t* friends);
    void CloseFriends(Glacier::ZLobbyFriends_t* friends);
    bool IsLoggedIn();
    const char* GetSignedInAccountName();
    const char* GetStatsErrorText();
    bool OverwriteSelectedAccount();
    void CycleStatsType(Glacier::ZListDataInterface* list);
    bool IsGlobalLeaderboard();
    int GetLeaderboardCount();
    bool IgnoreLeaderboardRow(int row);
    const char* GetLeaderboardRowColor(int row);
    Glacier::zstring GetLeaderboardCellText(unsigned int row, int column, int type);
    Glacier::zstring GetStatisticsLabel(int type);
    int GetPersonalBestCount();
    Glacier::zstring GetPersonalBestCellText(int row, int column);
    void ActivatePersonalBest(int row);
    using FriendList = Glacier::ZStaticVector<Glacier::ZLobbyFriend*, 100>;
    bool ReadFriends(FriendList& rows, int32_t& revision);
    void SelectFriend(Glacier::ZLobbyFriend* friendEntry);
    bool FriendIsOnline(Glacier::ZLobbyFriend* friendEntry);
    bool FriendHasVoice(Glacier::ZLobbyFriend* friendEntry);
    bool FriendInviteSent(Glacier::ZLobbyFriend* friendEntry);
    bool FriendInviteReceived(Glacier::ZLobbyFriend* friendEntry);
    bool GameInviteReceived(Glacier::ZLobbyFriend* friendEntry);
    const char* GetFriendActivity(Glacier::ZLobbyFriend* friendEntry);
    void UpdateFriendListIndicators(int count);
    void SetFriendOperationError(int result);
    void HandleFriendOperationResult(int result, bool openProgressWindow);
}
