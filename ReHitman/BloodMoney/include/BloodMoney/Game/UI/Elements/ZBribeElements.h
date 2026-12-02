#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZGUIToggle.h>
#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/GUI/XMLInterface/Elements/ZXMLFrame.h>

namespace Hitman
{
    class ZGuiNoterietyIndicator : public Glacier::ZXMLFrame
    {
    public:
        void UpdateIndicator();
        void PreviewBribes(bool civilians, bool police, bool identity);
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
    };
    RE_VERIFY_SIZE(ZGuiNoterietyIndicator, 0x80);

    class ZGuiToggleBribesCivi : public Glacier::ZGUIToggle
    {
    public:
        ZGuiToggleBribesCivi();
        void Update(bool active) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void FocusUpdate() override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void OptionChanged() override;
        void SetActive(bool active) override;
        Glacier::zstring m_sUnusedText; // +0xB8; constructed, no PC reader
        bool m_bSettingUp; // +0xC4
        bool m_bRefreshPending; // +0xC5
    };
    RE_VERIFY_SIZE(ZGuiToggleBribesCivi, 0xC8);
    RE_VERIFY_OFFSET(ZGuiToggleBribesCivi, m_sUnusedText, 0xB8);
    RE_VERIFY_OFFSET(ZGuiToggleBribesCivi, m_bSettingUp, 0xC4);
    RE_VERIFY_OFFSET(ZGuiToggleBribesCivi, m_bRefreshPending, 0xC5);

    class ZGuiToggleBribesPolice : public Glacier::ZGUIToggle
    {
    public:
        ZGuiToggleBribesPolice();
        void Update(bool active) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void FocusUpdate() override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void OptionChanged() override;
        void SetActive(bool active) override;
        Glacier::zstring m_sUnusedText; // +0xB8; constructed, no PC reader
        bool m_bSettingUp; // +0xC4
        bool m_bRefreshPending; // +0xC5
    };
    RE_VERIFY_SIZE(ZGuiToggleBribesPolice, 0xC8);
    RE_VERIFY_OFFSET(ZGuiToggleBribesPolice, m_sUnusedText, 0xB8);
    RE_VERIFY_OFFSET(ZGuiToggleBribesPolice, m_bSettingUp, 0xC4);
    RE_VERIFY_OFFSET(ZGuiToggleBribesPolice, m_bRefreshPending, 0xC5);

    class ZGuiToggleBribesIdentity : public Glacier::ZGUIToggle
    {
    public:
        ZGuiToggleBribesIdentity();
        void Update(bool active) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void FocusUpdate() override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void OptionChanged() override;
        void SetActive(bool active) override;
        Glacier::zstring m_sUnusedText; // +0xB8; constructed, no PC reader
        bool m_bSettingUp; // +0xC4
        bool m_bRefreshPending; // +0xC5
    };
    RE_VERIFY_SIZE(ZGuiToggleBribesIdentity, 0xC8);
    RE_VERIFY_OFFSET(ZGuiToggleBribesIdentity, m_sUnusedText, 0xB8);
    RE_VERIFY_OFFSET(ZGuiToggleBribesIdentity, m_bSettingUp, 0xC4);
    RE_VERIFY_OFFSET(ZGuiToggleBribesIdentity, m_bRefreshPending, 0xC5);

    class ZBribesNavigator : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZBribesNavigator, 0x98);
}
