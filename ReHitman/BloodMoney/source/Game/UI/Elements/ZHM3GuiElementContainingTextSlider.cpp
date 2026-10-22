#include <BloodMoney/Game/UI/Elements/ZHM3GuiElementContainingTextSlider.h>
#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <cstring>

namespace Hitman
{
    ZHM3GuiElementContainingTextSlider::ZHM3GuiElementContainingTextSlider()
        : m_pTextSlider(nullptr), m_bScrollUp(false)
    {
    }

    void ZHM3GuiElementContainingTextSlider::addElement(const char* name, Glacier::ZGUIBase* element)
    {
        if (std::strcmp(name, "GuiElement") == 0)
            m_pTextSlider = static_cast<ZTextSlider*>(element);
    }

    void ZHM3GuiElementContainingTextSlider::SetText()
    {
        if (m_pTextSlider && m_pTextSlider->m_iTextLineCount > m_pTextSlider->m_iLineCount)
        {
            if (m_bScrollUp)
                m_bScrollUp = !m_pTextSlider->ScrollUp(true);
            else
                m_bScrollUp = m_pTextSlider->ScrollDown(true);
        }
    }
}
