#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZGUIGroup.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIVirtualKeyboard.h>
#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZNewButton : public Glacier::ZNavigator
    {
    public:
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
    };
    RE_VERIFY_SIZE(ZNewButton, 0x98);

    class ZContinueToNextMission : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZContinueToNextMission, 0x98);

    class ZLimitSaveGameTextBlock : public Glacier::ZTextBlock
    {
    public:
        void SetText() override;
    };
    RE_VERIFY_SIZE(ZLimitSaveGameTextBlock, 0x80);

    class ZBootCheck : public Glacier::ZTextBlock
    {
    public:
        ZBootCheck();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        int32_t m_iLastStatus; // +0x80
        Glacier::zstring m_sNoMCMessage; // +0x84
        Glacier::zstring m_sInsufficientSpaceMessage; // +0x90
        Glacier::zstring m_sNextWindow; // +0x9C
    };
    RE_VERIFY_SIZE(ZBootCheck, 0xA8);
    RE_VERIFY_OFFSET(ZBootCheck, m_iLastStatus, 0x80);
    RE_VERIFY_OFFSET(ZBootCheck, m_sNoMCMessage, 0x84);
    RE_VERIFY_OFFSET(ZBootCheck, m_sInsufficientSpaceMessage, 0x90);
    RE_VERIFY_OFFSET(ZBootCheck, m_sNextWindow, 0x9C);

    class ZEnterProfileNameConsole : public Glacier::ZGUIVirtualKeyboard
    {
    public:
        ZEnterProfileNameConsole();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Done(Glacier::ZXMLGUISystem* system) override;
        Glacier::zstring m_sNextMenu; // +0x4DC
        Glacier::zstring m_sEmptyProfileNameMenu; // +0x4E8
        bool m_bPushOnStack; // +0x4F4
    };
    RE_VERIFY_SIZE(ZEnterProfileNameConsole, 0x4F8);
    RE_VERIFY_OFFSET(ZEnterProfileNameConsole, m_sNextMenu, 0x4DC);
    RE_VERIFY_OFFSET(ZEnterProfileNameConsole, m_sEmptyProfileNameMenu, 0x4E8);
    RE_VERIFY_OFFSET(ZEnterProfileNameConsole, m_bPushOnStack, 0x4F4);

    class ZListBox : public Glacier::IGUIElement
    {
    public:
        ZListBox();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void addElement(const char* name, Glacier::ZGUIBase* element) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        bool SetFocus(bool focused) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        int32_t m_iLineCount; // +0x68
        Glacier::ZGUIGroup m_aLines[16]; // +0x6C
        float m_afSize[2]; // +0xBEC
        int32_t m_iMaxNumberOfLines; // +0xBF4
        int32_t m_iVisibleLines; // +0xBF8
        int32_t m_iFirstLine; // +0xBFC
        Glacier::ZWINGROUP* m_pParent; // +0xC00
        Glacier::ZResourceManager* m_pResources; // +0xC04
        float m_afPosition[2]; // +0xC08
        Glacier::ZBUTTON* m_pButton; // +0xC10
    private:
        void SetupLines();
    };
    RE_VERIFY_SIZE(ZListBox, 0xC14);
    RE_VERIFY_OFFSET(ZListBox, m_iLineCount, 0x68);
    RE_VERIFY_OFFSET(ZListBox, m_aLines, 0x6C);
    RE_VERIFY_OFFSET(ZListBox, m_afSize, 0xBEC);
    RE_VERIFY_OFFSET(ZListBox, m_iMaxNumberOfLines, 0xBF4);
    RE_VERIFY_OFFSET(ZListBox, m_iVisibleLines, 0xBF8);
    RE_VERIFY_OFFSET(ZListBox, m_iFirstLine, 0xBFC);
    RE_VERIFY_OFFSET(ZListBox, m_pParent, 0xC00);
    RE_VERIFY_OFFSET(ZListBox, m_pResources, 0xC04);
    RE_VERIFY_OFFSET(ZListBox, m_afPosition, 0xC08);
    RE_VERIFY_OFFSET(ZListBox, m_pButton, 0xC10);
}
