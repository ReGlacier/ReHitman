#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Network/ZLobbyProfile.h>
#include <Glacier/ZSTL/ZStaticVector.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier
{
    class ZLobbyFriend
    {
    public:
        // PC ZLobbyFriendRendezvous vtable 0x752D0C; there is no destructor slot.
        virtual const char* GetName() = 0;
        virtual bool IsOnline() = 0;
        virtual bool HasVoice() = 0;
        virtual bool GetFlag03() = 0;
        virtual bool GetFlag04() = 0;
        virtual int32_t FriendInviteSent() = 0;
        virtual int32_t FriendInviteReceived() = 0;
        virtual bool GetFlag07() = 0;
        virtual bool GameInviteReceived() = 0;
        virtual bool GetFlag09() = 0;
        virtual bool GetFlag10() = 0;
        virtual bool GetFlag11() = 0;
        virtual const char* GetActivity() = 0;
        virtual const char* GetName13() = 0;
        virtual bool GetFlag14() = 0;
    };
    RE_VERIFY_SIZE(ZLobbyFriend, 0x04); // Interface prefix, not the Rendezvous record.

    class ZLobbyFriends_t
    {
    public:
        using FriendList = ZStaticVector<ZLobbyFriend*, 100>;

        // PC ZLobbyRendezvousFriends_t vtable 0x752D4C, 18 slots, no destructor.
        virtual void Update() = 0;
        virtual bool Begin() = 0;
        virtual void Close() = 0;
        virtual bool ReadFriends(FriendList* rows, int32_t* revision) = 0;
        virtual uint32_t GetNumFriends() = 0;
        virtual int32_t SendFriendRequest(const char* name) = 0;
        virtual int32_t PollOperation() = 0;
        virtual int32_t RemoveFriend(ZLobbyFriend* entry) = 0;
        virtual int32_t ReplyToFriendRequest(ZLobbyFriend* entry, int32_t reply) = 0;

    private:
        // PC 0x6F7FC0: six unused byte-returning slots, each pops one 32-bit word.
        // Only the ABI is recovered; do not ascribe SDK semantics to these slots.
        virtual bool Operation09(uintptr_t argument) = 0;
        virtual bool Operation10(uintptr_t argument) = 0;
        virtual bool Operation11(uintptr_t argument) = 0;
        virtual bool Operation12(uintptr_t argument) = 0;
        virtual bool Operation13(uintptr_t argument) = 0;
        virtual bool Operation14(uintptr_t argument) = 0;

    public:
        virtual int32_t BlockFriend(ZLobbyFriend* entry) = 0;
        virtual bool GetFlag16() = 0;
        virtual void Finish() = 0;

        ZLobbyFriend* m_pSelectedFriend;         // +0x04
    };
    RE_VERIFY_SIZE(ZLobbyFriends_t, 0x08); // Base prefix, not the Quazal implementation.
    RE_VERIFY_OFFSET(ZLobbyFriends_t, m_pSelectedFriend, 0x04);

    class ZLobby
    {
    public:
        // PC base vtable 0x752A44 / Rendezvous override 0x752DA4.
        virtual ~ZLobby() = 0;
        virtual int32_t Initialize() = 0;
        virtual int32_t Shutdown() = 0;
        virtual void Update() = 0;
        virtual void* GetOperation() = 0;
        virtual zstring GetBanReason() = 0;
        virtual int32_t SetOperation(void* operation) = 0;
        virtual int32_t SignIn(ZLobbyProfile* profile, void* operation) = 0;
        virtual int32_t SignOut() = 0;
        virtual int32_t PollSignIn() = 0;
        virtual int32_t PollSignOut() = 0;
        virtual bool GetFlag11() = 0;
        virtual ZLobbyFriends_t* GetFriends() = 0;
        virtual void* GetStatistics() = 0;
        virtual int32_t IsLoggedIn() = 0;
        virtual bool GetFlag15() = 0;

        void* m_pOperation;                     // +0x04
        ZLobbyProfileList* m_pProfiles;          // +0x08
    };
    RE_VERIFY_SIZE(ZLobby, 0x0C);
    RE_VERIFY_OFFSET(ZLobby, m_pOperation, 0x04);
    RE_VERIFY_OFFSET(ZLobby, m_pProfiles, 0x08);
}
