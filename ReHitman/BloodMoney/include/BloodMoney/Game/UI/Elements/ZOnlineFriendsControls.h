#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <Glacier/GUI/XMLInterface/Windows/ZStandardWindow.h>

namespace Hitman
{
    class ZOnlineFriends1010Header : public Glacier::ZTextBlock
    {
    public:
        void Update(bool active) override;
        Glacier::zstring m_sFormattedHeader; // +0x80
    };
    RE_VERIFY_SIZE(ZOnlineFriends1010Header, 0x8C);
    RE_VERIFY_OFFSET(ZOnlineFriends1010Header, m_sFormattedHeader, 0x80);

    class ZOnlineFriends1011Header : public Glacier::ZTextBlock
    {
    public:
        void Update(bool active) override;
        Glacier::zstring m_sFormattedHeader; // +0x80
    };
    RE_VERIFY_SIZE(ZOnlineFriends1011Header, 0x8C);
    RE_VERIFY_OFFSET(ZOnlineFriends1011Header, m_sFormattedHeader, 0x80);

    class ZOnlineFriends1030Header : public Glacier::ZTextBlock
    {
    public:
        void Update(bool active) override;
        Glacier::zstring m_sFormattedHeader; // +0x80
    };
    RE_VERIFY_SIZE(ZOnlineFriends1030Header, 0x8C);
    RE_VERIFY_OFFSET(ZOnlineFriends1030Header, m_sFormattedHeader, 0x80);

    class ZOnlineFriends1021Header : public Glacier::ZTextBlock
    {
    public:
        void Update(bool active) override;
        Glacier::zstring m_sFormattedHeader; // +0x80
    };
    RE_VERIFY_SIZE(ZOnlineFriends1021Header, 0x8C);
    RE_VERIFY_OFFSET(ZOnlineFriends1021Header, m_sFormattedHeader, 0x80);

    class ZOnlineFriends1010Reply : public Glacier::ZNavigator
    {
    public:
        ZOnlineFriends1010Reply();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        int32_t m_iReply; // +0x98
    };
    RE_VERIFY_SIZE(ZOnlineFriends1010Reply, 0x9C);
    RE_VERIFY_OFFSET(ZOnlineFriends1010Reply, m_iReply, 0x98);

    class ZOnlineFriends1030Reply : public Glacier::ZNavigator
    {
    public:
        ZOnlineFriends1030Reply();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        int32_t m_iReply; // +0x98
    };
    RE_VERIFY_SIZE(ZOnlineFriends1030Reply, 0x9C);
    RE_VERIFY_OFFSET(ZOnlineFriends1030Reply, m_iReply, 0x98);

    class ZOnlineFriends1021Reply : public Glacier::ZNavigator
    {
    public:
        ZOnlineFriends1021Reply();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        int32_t m_iReply; // +0x98
    };
    RE_VERIFY_SIZE(ZOnlineFriends1021Reply, 0x9C);
    RE_VERIFY_OFFSET(ZOnlineFriends1021Reply, m_iReply, 0x98);

    class ZOnlineWindowFriends1000 : public Glacier::ZStandardWindow
    {
    public:
        explicit ZOnlineWindowFriends1000(Glacier::ZMenuElements* elements);
        void OpenWindow(Glacier::ZResourceManager* resources, bool firstOpen,
            Glacier::ZWINGROUP* parent, bool fromRollback) override;
        void CloseWindow(Glacier::ZResourceManager* resources, bool closeAll) override;
        bool Update(int event) override;
    };
    RE_VERIFY_SIZE(ZOnlineWindowFriends1000, 0x15C);

    class ZOnlineWindowFriendsOperationInProgress : public Glacier::ZStandardWindow
    {
    public:
        explicit ZOnlineWindowFriendsOperationInProgress(Glacier::ZMenuElements* elements);
        void OpenWindow(Glacier::ZResourceManager* resources, bool firstOpen,
            Glacier::ZWINGROUP* parent, bool fromRollback) override;
        bool Update(int event) override;
        float m_fOperationDelay; // +0x15C
    };
    RE_VERIFY_SIZE(ZOnlineWindowFriendsOperationInProgress, 0x160);
    RE_VERIFY_OFFSET(ZOnlineWindowFriendsOperationInProgress, m_fOperationDelay, 0x15C);
}
