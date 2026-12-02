#include <BloodMoney/Game/UI/ZOnlineElements.h>

#include <BloodMoney/Game/UI/Elements/ZSavedAccounts.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineDataInterfaces.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineStatisticsControls.h>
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
        , m_pNameList(ZUniMemory::New<ZOnlineListInterface>())
        , m_pPersonalBestList(ZUniMemory::New<ZOnlineListPersonalBest>())
        , m_pOnlineFriendList(ZUniMemory::New<ZOnlineFriendListInterface>())
    {
    }

    ZOnlineElements::~ZOnlineElements()
    {
        ZUniMemory::Delete(m_pStatBloodMoneyTable);
        ZUniMemory::Delete(m_pStatCareerEarningTable);
        ZUniMemory::Delete(m_pNameList);
        ZUniMemory::Delete(m_pPersonalBestList);
        ZUniMemory::Delete(m_pOnlineFriendList);
    }

    Glacier::ZListDataInterface* ZOnlineElements::GetListDataInterface(const char* name)
    {
        if (std::strcmp(name, "ZOnlineListInterface") == 0) return m_pNameList;
        if (std::strcmp(name, "ZOnlineListPersonalBest") == 0) return m_pPersonalBestList;
        if (std::strcmp(name, "ZOnlineFriendListInterface") == 0) return m_pOnlineFriendList;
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
        if (std::strcmp(pszName, "ZOnlineStat") == 0)
            return ZUniMemory::New<ZOnlineStat>();
        if (std::strcmp(pszName, "SavedAccounts") == 0)
            return ZUniMemory::New<ZSavedAccounts>();
        if (std::strcmp(pszName, "StatCareerEarningTextClass") == 0)
            return ZUniMemory::New<ZStatCareerEarningText>();
        if (std::strcmp(pszName, "StatBloodMoneyTextClass") == 0)
            return ZUniMemory::New<ZStatBloodMoneyText>();
        return nullptr;
    }
}
