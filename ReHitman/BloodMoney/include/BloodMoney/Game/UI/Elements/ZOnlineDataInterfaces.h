#pragma once

#include <BloodMoney/Game/UI/ZOnlineMenuRuntime.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>

namespace Hitman
{
    class ZOnlineListInterface : public Glacier::ZListDataInterface
    {
    public:
        ZOnlineListInterface();
        void GetCellText(int index, int column, Glacier::zstring& text) override;
        void Begin() override;
        int GetNumOfItems() override;
        bool IgnoreLineInGUI(int index) override;
        const char* GetColorSet(int index) override;
        int32_t m_iStatsType; // +0x04
    };
    RE_VERIFY_SIZE(ZOnlineListInterface, 0x08);
    RE_VERIFY_OFFSET(ZOnlineListInterface, m_iStatsType, 0x04);

    class ZOnlineListPersonalBest : public Glacier::ZListDataInterface
    {
    public:
        ZOnlineListPersonalBest();
        void GetCellText(int index, int column, Glacier::zstring& text) override;
        void Activate(int index) override;
        void Begin() override;
        int GetNumOfItems() override;
        int GetFocus() override;
        int32_t m_iFocus; // +0x04
    };
    RE_VERIFY_SIZE(ZOnlineListPersonalBest, 0x08);
    RE_VERIFY_OFFSET(ZOnlineListPersonalBest, m_iFocus, 0x04);

    class ZOnlineFriendListInterface : public Glacier::ZListDataInterface
    {
    public:
        ZOnlineFriendListInterface();
        void GetCellText(int index, int column, Glacier::zstring& text) override;
        void Click(int index, Glacier::eZWUserEvents event) override;
        void FocusChanged(int index) override;
        void Begin() override;
        int GetNumOfItems() override;
        int GetFocus() override;
        const char* GetButtonGraphicMultiple(int index, int column) override;

        int32_t m_iFocus; // +0x04
        OnlineMenu::FriendList m_Friends; // +0x08
        int32_t m_iRevision; // +0x19C
    private:
        bool Refresh();
        void UpdateInfo(unsigned int index);
    };
    RE_VERIFY_SIZE(ZOnlineFriendListInterface, 0x1A0);
    RE_VERIFY_OFFSET(ZOnlineFriendListInterface, m_iFocus, 0x04);
    RE_VERIFY_OFFSET(ZOnlineFriendListInterface, m_Friends, 0x08);
    RE_VERIFY_OFFSET(ZOnlineFriendListInterface, m_iRevision, 0x19C);
}
