#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>

namespace Hitman
{
    class ZHM3GuiElementContainingTextSlider;

    class ZHM3DetailUpDown : public Glacier::ZNavigator
    {
    public:
        ZHM3DetailUpDown();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;

        ZHM3GuiElementContainingTextSlider* m_pTarget; // +0x98
        bool m_bCanScroll; // +0x9C
        Glacier::zstring m_sTargetName; // +0xA0

    protected:
        void FindTarget();
        void PageTarget(Glacier::eZWUserEvents event);
        static uint8_t m_iScrollDirection; // 0: no paging, 1: down, 2: up
    };
    RE_VERIFY_SIZE(ZHM3DetailUpDown, 0xAC);
    RE_VERIFY_OFFSET(ZHM3DetailUpDown, m_pTarget, 0x98);
    RE_VERIFY_OFFSET(ZHM3DetailUpDown, m_bCanScroll, 0x9C);
    RE_VERIFY_OFFSET(ZHM3DetailUpDown, m_sTargetName, 0xA0);

    class ZHM3DetailDown : public ZHM3DetailUpDown
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
    };
    RE_VERIFY_SIZE(ZHM3DetailDown, 0xAC);

    class ZHM3DetailUp : public ZHM3DetailUpDown
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
    };
    RE_VERIFY_SIZE(ZHM3DetailUp, 0xAC);
}
