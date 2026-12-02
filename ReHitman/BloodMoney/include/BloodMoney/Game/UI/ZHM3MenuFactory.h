#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GUI/XMLInterface/System/IMenuFactoryInterface.h>

namespace Hitman
{
    class ZGameList;
    class ZLevelList;
    class ZSaveGameList;

    class ZHM3MenuFactory : public Glacier::IMenuFactoryInterface
    {
    public:
        ZHM3MenuFactory();
        ~ZHM3MenuFactory();

        Glacier::ZListDataInterface* GetListDataInterface(const char* pszName) override;
        Glacier::ITableDataInterface* GetTableDataInterface(const char* pszName) override;
        Glacier::IWindowInterface* WindowFactory(const char* pszName, Glacier::ZMenuElements* pMenuElements) override;
        Glacier::IGUIElement* GUIElementFactory(const char* pszName) override;

    public:
        Glacier::ZListDataInterface* m_pProfileList; // +0x04
        Glacier::ZListDataInterface* m_pLoadGameList; // +0x08
        ZSaveGameList* m_pSaveGameList; // +0x0C
        Glacier::ZListDataInterface* m_pButtonConfigurationList; // +0x10
        Glacier::ZListDataInterface* m_pOnlineLevelStats; // +0x14
        ZLevelList* m_pLevelList; // +0x18
    };

    RE_VERIFY_SIZE(ZHM3MenuFactory, 0x1C);
    RE_VERIFY_OFFSET(ZHM3MenuFactory, m_pProfileList, 0x04);
    RE_VERIFY_OFFSET(ZHM3MenuFactory, m_pLoadGameList, 0x08);
    RE_VERIFY_OFFSET(ZHM3MenuFactory, m_pSaveGameList, 0x0C);
    RE_VERIFY_OFFSET(ZHM3MenuFactory, m_pButtonConfigurationList, 0x10);
    RE_VERIFY_OFFSET(ZHM3MenuFactory, m_pOnlineLevelStats, 0x14);
    RE_VERIFY_OFFSET(ZHM3MenuFactory, m_pLevelList, 0x18);
}
