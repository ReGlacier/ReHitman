#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GUI/XMLInterface/System/IMenuFactoryInterface.h>


namespace Hitman
{
    class ZOnlineElements : public Glacier::IMenuFactoryInterface
    {
    public:
        ZOnlineElements();

        Glacier::ZListDataInterface* GetListDataInterface(const char* pszName) override;
        Glacier::ITableDataInterface* GetTableDataInterface(const char* pszName) override;
        Glacier::IWindowInterface* WindowFactory(const char* pszName, Glacier::ZMenuElements* pMenuElements) override;
        Glacier::IGUIElement* GUIElementFactory(const char* pszName) override;

        void* m_pLeaderboardList; // +0x04
        void* m_pFriendsList; // +0x08
        void* m_pPlayersList; // +0x0C
        void* m_pServerList; // +0x10
        void* m_pNameList; // +0x14
        void* m_pPersonalBestList; // +0x18
        void* m_pOnlineFriendList; // +0x1C
    };

    RE_VERIFY_SIZE(ZOnlineElements, 0x20);
    RE_VERIFY_OFFSET(ZOnlineElements, m_pLeaderboardList, 0x04);
    RE_VERIFY_OFFSET(ZOnlineElements, m_pOnlineFriendList, 0x1C);
}
