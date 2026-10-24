#include <BloodMoney/Game/UI/Elements/ZOnlineFriendsControls.h>
#include <BloodMoney/Game/UI/ZOnlineMenuRuntime.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstdio>
#include <cstdint>

namespace Hitman
{
    namespace
    {
        void FormatFriendHeader(Glacier::zstring& text, Glacier::ZWINGROUP* group,
            const char* directory, const char* key)
        {
            const char* format = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(directory, key);
            char buffer[128]{};
            auto* friends = OnlineMenu::GetFriends();
            const char* name = OnlineMenu::GetFriendName(OnlineMenu::GetSelectedFriend(friends));
            std::sprintf(buffer, format, name);
            text = Glacier::zstring(buffer);
            group->SetText(text.c_str());
        }
    }

    void ZOnlineFriends1010Header::Update(bool)
    {
        FormatFriendHeader(m_sFormattedHeader, m_pWinGroupText, "AllLevels/Interface/Headers", "txtFriendRequest");
    }

    void ZOnlineFriends1011Header::Update(bool)
    {
        FormatFriendHeader(m_sFormattedHeader, m_pWinGroupText, "AllLevels/Interface/Headers", "txtBlockRequest");
    }

    void ZOnlineFriends1030Header::Update(bool)
    {
        // PC1030 and1021 intentionally share the same formatted-header callback.
        FormatFriendHeader(m_sFormattedHeader, m_pWinGroupText, "AllLevels/Interface/Online", "OnlineFriends1021");
    }

    void ZOnlineFriends1021Header::Update(bool)
    {
        FormatFriendHeader(m_sFormattedHeader, m_pWinGroupText, "AllLevels/Interface/Online", "OnlineFriends1021");
    }

    ZOnlineFriends1010Reply::ZOnlineFriends1010Reply() {}
    ZOnlineFriends1030Reply::ZOnlineFriends1030Reply() {}
    ZOnlineFriends1021Reply::ZOnlineFriends1021Reply() {}

    void ZOnlineFriends1010Reply::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZNavigator::readParams(params, elements);
        Glacier::GuiOption::readInt(m_iReply, params, "Id");
    }

    void ZOnlineFriends1030Reply::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZNavigator::readParams(params, elements);
        // Native reuses its elements stack argument as the temporary Id value.
        int32_t reply = static_cast<int32_t>(reinterpret_cast<uintptr_t>(elements));
        Glacier::GuiOption::readInt(reply, params, "Id");
        m_iReply = reply;
    }

    void ZOnlineFriends1021Reply::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZNavigator::readParams(params, elements);
        Glacier::GuiOption::readInt(m_iReply, params, "Id");
    }

    void ZOnlineFriends1010Reply::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != 127) return;
        ZASSERT(m_iReply < 3);
        auto* friends = OnlineMenu::GetFriends();
        auto* selected = OnlineMenu::GetSelectedFriend(OnlineMenu::GetFriends());
        OnlineMenu::HandleFriendOperationResult(OnlineMenu::ReplyToFriendRequest(friends, selected, m_iReply), true);
    }

    void ZOnlineFriends1030Reply::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != 127 || m_iReply != 1) return;
        auto* friends = OnlineMenu::GetFriends();
        auto* selected = OnlineMenu::GetSelectedFriend(OnlineMenu::GetFriends());
        OnlineMenu::HandleFriendOperationResult(OnlineMenu::RemoveFriend(friends, selected), true);
    }

    void ZOnlineFriends1021Reply::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != 127 || m_iReply != 1) return;
        auto* friends = OnlineMenu::GetFriends();
        auto* selected = OnlineMenu::GetSelectedFriend(OnlineMenu::GetFriends());
        OnlineMenu::HandleFriendOperationResult(OnlineMenu::BlockFriend(friends, selected), true);
    }

    ZOnlineWindowFriends1000::ZOnlineWindowFriends1000(Glacier::ZMenuElements* elements)
        : ZStandardWindow(elements)
    {
    }

    void ZOnlineWindowFriends1000::OpenWindow(Glacier::ZResourceManager* resources, bool firstOpen,
        Glacier::ZWINGROUP* parent, bool fromRollback)
    {
        ZStandardWindow::OpenWindow(resources, firstOpen, parent, fromRollback);
    }

    void ZOnlineWindowFriends1000::CloseWindow(Glacier::ZResourceManager* resources, bool closeAll)
    {
        OnlineMenu::CloseFriends(OnlineMenu::GetFriends());
        ZStandardWindow::CloseWindow(resources, closeAll);
    }

    bool ZOnlineWindowFriends1000::Update(int event)
    {
        return ZStandardWindow::Update(static_cast<uint16_t>(event));
    }

    ZOnlineWindowFriendsOperationInProgress::ZOnlineWindowFriendsOperationInProgress(Glacier::ZMenuElements* elements)
        : ZStandardWindow(elements)
    {
    }

    void ZOnlineWindowFriendsOperationInProgress::OpenWindow(Glacier::ZResourceManager* resources,
        bool firstOpen, Glacier::ZWINGROUP* parent, bool fromRollback)
    {
        ZStandardWindow::OpenWindow(resources, firstOpen, parent, fromRollback);
        m_fOperationDelay = 1.0f;
    }

    bool ZOnlineWindowFriendsOperationInProgress::Update(int event)
    {
        if (m_fOperationDelay > 0.0f) m_fOperationDelay -= Glacier::g_pSysInterface->m_fActualTimeDelta;
        if (!(m_fOperationDelay > 0.0f))
            OnlineMenu::HandleFriendOperationResult(OnlineMenu::PollFriendOperation(OnlineMenu::GetFriends()), false);
        return ZStandardWindow::Update(static_cast<uint16_t>(event));
    }
}
