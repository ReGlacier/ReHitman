#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/Elements/ZHM3OpenHint.h>
#include <BloodMoney/Game/UI/Elements/ZLimitSaves.h>
#include <BloodMoney/Game/UI/Elements/ZSaveCheck.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameCountTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameList.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameSizeTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZSaveLoadDisable.h>
#include <BloodMoney/Game/UI/Elements/ZSaveProfile.h>

#include <Glacier/ZUniMemory.h>
#include <cstring>

namespace Hitman
{
    ZHM3MenuFactory::ZHM3MenuFactory()
        : m_pProfileList(nullptr)
        , m_pLoadGameList(nullptr)
        , m_pSaveGameList(ZUniMemory::New<ZSaveGameList>())
        , m_pButtonConfigurationList(nullptr)
        , m_pOnlineLevelStats(nullptr)
        , m_pLevelList(nullptr)
    {
    }

    ZHM3MenuFactory::~ZHM3MenuFactory()
    {
        ZUniMemory::Delete(m_pSaveGameList);
    }

    Glacier::ZListDataInterface* ZHM3MenuFactory::GetListDataInterface(const char* pszName)
    {
        if (std::strcmp(pszName, "ZOnlineLevelStats") == 0)
            return m_pOnlineLevelStats;
        if (std::strcmp(pszName, "ProfileList") == 0)
            return m_pProfileList;
        if (std::strcmp(pszName, "LoadGameList") == 0)
            return m_pLoadGameList;
        if (std::strcmp(pszName, "SaveGameList") == 0)
            return m_pSaveGameList;
        if (std::strcmp(pszName, "ButtonConfigurationList") == 0)
            return m_pButtonConfigurationList;
        if (std::strcmp(pszName, "LevelList") == 0)
            return m_pLevelList;
        return nullptr;
    }

    Glacier::ITableDataInterface* ZHM3MenuFactory::GetTableDataInterface(const char*)
    {
        return nullptr;
    }

    Glacier::IWindowInterface* ZHM3MenuFactory::WindowFactory(const char* pszName, Glacier::ZMenuElements* pMenuElements)
    {
        (void)pszName;
        (void)pMenuElements;
        return nullptr;
    }

    Glacier::IGUIElement* ZHM3MenuFactory::GUIElementFactory(const char* pszName)
    {
        if (std::strcmp(pszName, "OpenHint") == 0)
            return ZUniMemory::New<ZHM3OpenHint>();
        if (std::strcmp(pszName, "SaveGameSizeTextBlock") == 0)
            return ZUniMemory::New<ZSaveGameSizeTextBlock>();
        if (std::strcmp(pszName, "SaveProfile") == 0)
            return ZUniMemory::New<ZSaveProfile>();
        if (std::strcmp(pszName, "SaveGameTextBlock") == 0)
            return ZUniMemory::New<ZSaveGameTextBlock>();
        if (std::strcmp(pszName, "SaveLoadDisable") == 0)
            return ZUniMemory::New<ZSaveLoadDisable>();
        if (std::strcmp(pszName, "SaveCheck") == 0)
            return ZUniMemory::New<ZSaveCheck>();
        if (std::strcmp(pszName, "LimitSaves") == 0)
            return ZUniMemory::New<ZLimitSaves>();
        if (std::strcmp(pszName, "SaveGameCountTextBlock") == 0)
            return ZUniMemory::New<ZSaveGameCountTextBlock>();

        return nullptr;
    }
}
