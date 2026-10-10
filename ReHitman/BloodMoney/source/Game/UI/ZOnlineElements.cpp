#include <BloodMoney/Game/UI/ZOnlineElements.h>

#include <BloodMoney/Game/UI/Elements/ZSavedAccounts.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>


namespace Hitman
{
    ZOnlineElements::ZOnlineElements()
        : m_pLeaderboardList(nullptr)
        , m_pFriendsList(nullptr)
        , m_pPlayersList(nullptr)
        , m_pServerList(nullptr)
        , m_pNameList(nullptr)
        , m_pPersonalBestList(nullptr)
        , m_pOnlineFriendList(nullptr)
    {
    }

    Glacier::ZListDataInterface* ZOnlineElements::GetListDataInterface(const char*)
    {
        return nullptr;
    }

    Glacier::ITableDataInterface* ZOnlineElements::GetTableDataInterface(const char*)
    {
        return nullptr;
    }

    Glacier::IWindowInterface* ZOnlineElements::WindowFactory(const char*, Glacier::ZMenuElements*)
    {
        return nullptr;
    }

    Glacier::IGUIElement* ZOnlineElements::GUIElementFactory(const char* pszName)
    {
        if (std::strcmp(pszName, "SavedAccounts") == 0)
            return ZUniMemory::New<ZSavedAccounts>();
        return nullptr;
    }
}
