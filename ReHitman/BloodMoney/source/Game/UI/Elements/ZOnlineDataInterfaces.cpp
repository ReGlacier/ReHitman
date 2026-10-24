#include <BloodMoney/Game/UI/Elements/ZOnlineDataInterfaces.h>
#include <BloodMoney/Game/UI/Elements/ZGeneralTextBlock.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZOnlineListInterface::ZOnlineListInterface() : m_iStatsType(0) {}
    void ZOnlineListInterface::GetCellText(int index, int column, Glacier::zstring& text)
    {
        text = OnlineMenu::GetLeaderboardCellText(static_cast<unsigned int>(index), column, m_iStatsType);
    }
    void ZOnlineListInterface::Begin()
    {
        if (!OnlineMenu::IsLoggedIn()) Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->CloseWindow(false);
    }
    int ZOnlineListInterface::GetNumOfItems() { return OnlineMenu::GetLeaderboardCount(); }
    bool ZOnlineListInterface::IgnoreLineInGUI(int index) { return OnlineMenu::IgnoreLeaderboardRow(index); }
    const char* ZOnlineListInterface::GetColorSet(int index) { return OnlineMenu::GetLeaderboardRowColor(index); }

    ZOnlineListPersonalBest::ZOnlineListPersonalBest() : m_iFocus(0) {}
    void ZOnlineListPersonalBest::GetCellText(int index, int column, Glacier::zstring& text)
    {
        text = OnlineMenu::GetPersonalBestCellText(index, column);
    }
    void ZOnlineListPersonalBest::Activate(int index)
    {
        OnlineMenu::ActivatePersonalBest(index);
        m_iFocus = index;
    }
    void ZOnlineListPersonalBest::Begin()
    {
        if (OnlineMenu::IsLoggedIn()) return;
        auto* system = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        if ((system->m_iNumOfWindows <= 0 || system->m_eCurrentLayer != 2) && system->m_iNumOfTRCWindows <= 0)
            system->CloseWindow(false);
    }
    int ZOnlineListPersonalBest::GetNumOfItems() { return OnlineMenu::GetPersonalBestCount(); }
    int ZOnlineListPersonalBest::GetFocus() { return m_iFocus; }

    ZOnlineFriendListInterface::ZOnlineFriendListInterface() : m_iFocus(0), m_iRevision(-1) {}
    bool ZOnlineFriendListInterface::Refresh()
    {
        const int32_t previous = m_iRevision;
        const bool ready = OnlineMenu::ReadFriends(m_Friends, m_iRevision);
        if (previous != m_iRevision) m_iFocus = 0;
        return ready;
    }
    void ZOnlineFriendListInterface::GetCellText(int index, int column, Glacier::zstring& text)
    {
        if (!Refresh() || !column) return;
        auto* entry = m_Friends[index];
        if (column == 1) text = Glacier::zstring(OnlineMenu::GetFriendName(entry));
        else if (column == 2)
            text = Glacier::zstring(OnlineMenu::FriendIsOnline(entry) ? OnlineMenu::GetFriendActivity(entry) :
                Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface/Online", "NotOnline"));
        else text = Glacier::zstring("<N/A>");
    }
    void ZOnlineFriendListInterface::Click(int index, Glacier::eZWUserEvents event)
    {
        m_iFocus = index;
        if (static_cast<int>(event) != 127 || !Refresh()) return;
        auto* entry = m_Friends[index];
        OnlineMenu::SelectFriend(entry);
        const char* window;
        if (OnlineMenu::FriendInviteReceived(entry)) window = "OnlineWindowFriends1010";
        else if (OnlineMenu::FriendInviteSent(entry)) window = "OnlineWindowFriends1030";
        else if (OnlineMenu::GameInviteReceived(entry)) window = "OnlineXboxFriends1050";
        else window = "OnlineWindowFriends1021";
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(window, true, false);
    }
    int ZOnlineFriendListInterface::GetNumOfItems()
    {
        Refresh();
        const int count = static_cast<int>(m_Friends.size());
        OnlineMenu::UpdateFriendListIndicators(count);
        return count;
    }
    int ZOnlineFriendListInterface::GetFocus()
    {
        Refresh();
        return m_iFocus;
    }
    void ZOnlineFriendListInterface::UpdateInfo(unsigned int index)
    {
        auto* information = static_cast<ZGeneralTextBlock*>(Glacier::g_pGameData->m_pMenuElements->GetGUIElement("OnlineFriendInfoElm"));
        Glacier::zstring text;
        if (Refresh() && index < static_cast<unsigned int>(GetNumOfItems()))
        {
            if (!information) return;
            auto* entry = m_Friends[index];
            const char* key = nullptr;
            if (OnlineMenu::FriendInviteReceived(entry)) key = "WantsFriendship";
            else if (OnlineMenu::FriendInviteSent(entry)) key = "FriendshipRequested";
            else if (!OnlineMenu::FriendInviteReceived(entry)) OnlineMenu::FriendInviteSent(entry);
            if (key) text = Glacier::zstring(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface/Online", key));
        }
        if (information) information->SetText(text.c_str());
    }
    void ZOnlineFriendListInterface::FocusChanged(int index)
    {
        m_iFocus = index;
        UpdateInfo(static_cast<unsigned int>(index));
    }
    void ZOnlineFriendListInterface::Begin()
    {
        const bool ready = OnlineMenu::ReadFriends(m_Friends, m_iRevision);
        m_iFocus = 0;
        if (ready) UpdateInfo(0);
    }
    const char* ZOnlineFriendListInterface::GetButtonGraphicMultiple(int index, int column)
    {
        auto* entry = m_Friends[index];
        if (column == 1 && OnlineMenu::FriendHasVoice(entry)) return "FriendHasVoice";
        if (column == 0)
        {
            if (OnlineMenu::FriendInviteReceived(entry)) return "FriendInviteReceived";
            if (OnlineMenu::GameInviteReceived(entry)) return "GameInviteReceived";
            if (OnlineMenu::FriendInviteSent(entry)) return "FriendInviteSent";
            if (OnlineMenu::FriendIsOnline(entry)) return "FriendOnline";
        }
        return nullptr;
    }
}
