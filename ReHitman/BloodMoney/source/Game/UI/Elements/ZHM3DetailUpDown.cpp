#include <BloodMoney/Game/UI/Elements/ZHM3DetailUpDown.h>
#include <BloodMoney/Game/UI/Elements/ZHM3GuiElementContainingTextSlider.h>
#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <cstring>

namespace Hitman
{
    uint8_t ZHM3DetailUpDown::m_iScrollDirection = 0;

    ZHM3DetailUpDown::ZHM3DetailUpDown()
        : m_pTarget(nullptr), m_bCanScroll(false)
    {
        m_iScrollDirection = 0;
    }

    void ZHM3DetailUpDown::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZNavigator::readParams(params, elements);
        Glacier::GuiOption::readString(m_sTargetName, "TargetName", params);
    }

    void ZHM3DetailUpDown::FindTarget()
    {
        const bool briefing = std::strcmp(m_sTargetName.c_str(), "BriefingDetail") == 0;
        if (!briefing && std::strcmp(m_sTargetName.c_str(), "DianaSpeech") != 0)
            return;
        auto* window = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->GetTopWindow();
        if (briefing)
            window = reinterpret_cast<Glacier::IWindowInterface*>(window->GetTopSubWindow());
        for (auto* element : *window->GetCurrentElements())
        {
            if (std::strcmp(element->GetName(), m_sTargetName.c_str()) == 0)
                m_pTarget = static_cast<ZHM3GuiElementContainingTextSlider*>(element);
        }
    }

    void ZHM3DetailUpDown::PageTarget(Glacier::eZWUserEvents event)
    {
        if (!m_bCanScroll || static_cast<int>(event) != 127)
            return;
        if (auto* sound = Glacier::g_pGameData->m_pSoundDef_OSD)
            sound->PlaySound(5);
        m_pTarget->SetText();
    }

    void ZHM3DetailDown::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        PageTarget(event);
    }

    void ZHM3DetailUp::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        PageTarget(event);
    }

    Glacier::ZGUIElementLink ZHM3DetailDown::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_iType = 41;
        auto link = ZNavigator::Setup(position, resources, parent);
        FindTarget();
        m_iScrollDirection = 0;
        const auto* slider = m_pTarget->m_pTextSlider;
        if (slider->m_iTextLineCount <= slider->m_iVisibleLineCount)
        {
            m_pButton->Hide(true);
            m_bCanScroll = false;
        }
        else
        {
            m_pButton->Hide(false);
            m_bCanScroll = true;
            m_iScrollDirection = 1;
        }
        return link;
    }

    Glacier::ZGUIElementLink ZHM3DetailUp::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_iType = 41;
        auto link = ZNavigator::Setup(position, resources, parent);
        FindTarget();
        m_pButton->Hide(true);
        m_bCanScroll = false;
        return link;
    }

    void ZHM3DetailDown::Update(bool)
    {
        if (!m_iScrollDirection)
            return;
        if (!m_pTarget->m_bScrollUp)
        {
            if (!m_bCanScroll)
            {
                m_pButton->Hide(false);
                m_bCanScroll = true;
            }
            m_iScrollDirection = 1;
        }
        else if (m_bCanScroll)
        {
            m_pButton->Hide(true);
            m_bCanScroll = false;
            m_iScrollDirection = 2;
            return;
        }
        if (m_iScrollDirection != 2 && !m_bCanScroll)
        {
            m_pButton->Hide(false);
            m_bCanScroll = true;
        }
    }

    void ZHM3DetailUp::Update(bool)
    {
        if (!m_iScrollDirection)
            return;
        if (m_pTarget->m_bScrollUp)
        {
            if (!m_bCanScroll)
            {
                m_pButton->Hide(false);
                m_bCanScroll = true;
            }
            m_iScrollDirection = 2;
        }
        else if (m_bCanScroll)
        {
            m_pButton->Hide(true);
            m_bCanScroll = false;
            m_iScrollDirection = 1;
            return;
        }
        if (m_iScrollDirection != 1 && !m_bCanScroll)
        {
            m_pButton->Hide(false);
            m_bCanScroll = true;
        }
    }
}
