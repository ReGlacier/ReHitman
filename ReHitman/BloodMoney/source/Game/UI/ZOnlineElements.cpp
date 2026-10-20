#include <BloodMoney/Game/UI/ZOnlineElements.h>

#include <BloodMoney/Game/UI/Elements/ZSavedAccounts.h>
#include <BloodMoney/Game/UI/Elements/ZStatBloodMoneyTable.h>
#include <BloodMoney/Game/UI/Elements/ZStatBloodMoneyText.h>
#include <BloodMoney/Game/UI/Elements/ZStatCareerEarningTable.h>
#include <BloodMoney/Game/UI/Elements/ZStatCareerEarningText.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>


namespace Hitman
{
    ZOnlineElements::ZOnlineElements()
        : m_pLeaderboardList(nullptr)
        , m_pStatBloodMoneyTable(ZUniMemory::New<ZStatBloodMoneyTable>())
        , m_pPlayersList(nullptr)
        , m_pStatCareerEarningTable(ZUniMemory::New<ZStatCareerEarningTable>())
        , m_pNameList(nullptr)
        , m_pPersonalBestList(nullptr)
        , m_pOnlineFriendList(nullptr)
    {
    }

    ZOnlineElements::~ZOnlineElements()
    {
        ZUniMemory::Delete(m_pStatBloodMoneyTable);
        ZUniMemory::Delete(m_pStatCareerEarningTable);
    }

    Glacier::ZListDataInterface* ZOnlineElements::GetListDataInterface(const char*)
    {
        return nullptr;
    }

    Glacier::ITableDataInterface* ZOnlineElements::GetTableDataInterface(const char* pszName)
    {
        if (std::strcmp(pszName, "StatBloodMoneyTable") == 0)
            return m_pStatBloodMoneyTable;
        if (std::strcmp(pszName, "StatCareerEarningTable") == 0)
            return m_pStatCareerEarningTable;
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
        if (std::strcmp(pszName, "StatCareerEarningTextClass") == 0)
            return ZUniMemory::New<ZStatCareerEarningText>();
        if (std::strcmp(pszName, "StatBloodMoneyTextClass") == 0)
            return ZUniMemory::New<ZStatBloodMoneyText>();
        return nullptr;
    }
}
