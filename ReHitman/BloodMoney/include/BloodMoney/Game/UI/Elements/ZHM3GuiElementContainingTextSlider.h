#pragma once

#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>

namespace Hitman
{
    class ZTextSlider;

    class ZHM3GuiElementContainingTextSlider : public Glacier::IGUIElement
    {
    public:
        ZHM3GuiElementContainingTextSlider();
        void addElement(const char* name, Glacier::ZGUIBase* element) override;
        virtual void SetText(); // PC slot 14: alternate page down/up at the text boundaries

        ZTextSlider* m_pTextSlider; // +0x68
        bool m_bScrollUp; // +0x6C
    };
    RE_VERIFY_SIZE(ZHM3GuiElementContainingTextSlider, 0x70);
    RE_VERIFY_OFFSET(ZHM3GuiElementContainingTextSlider, m_pTextSlider, 0x68);
    RE_VERIFY_OFFSET(ZHM3GuiElementContainingTextSlider, m_bScrollUp, 0x6C);
}
