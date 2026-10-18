#include <BloodMoney/Game/UI/Elements/ZHM3NextPrev.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingNext.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingPrev.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace
    {
        ZHM3GameData& GameData()
        {
            return *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        }

        uint32_t HintCount()
        {
            return GameData().m_OSD->GetInfoDisplay()->m_InfoHistory.Count();
        }

        Glacier::ZXMLGUISystem* MenuSystem()
        {
            return Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        }

        bool AcceptClick(Glacier::ZBUTTON* button, Glacier::eZWUserEvents event,
            Glacier::eZWUserEvents controllerEvent)
        {
            auto* system = MenuSystem();
            if ((system->m_iNumOfWindows > 0 && system->m_eCurrentLayer == Glacier::ZXMLGUISystem::ETRC)
                || button->m_dwControlState == 32)
                return false;
            return event == (Glacier::g_pSysInterface->m_bUseGameController ? controllerEvent : Glacier::eZW_SELECT);
        }
    }

    int8_t ZHM3NextPrev::m_iCurrentHint = 0; // PC 0x9B3A55
    bool ZHM3NextPrev::m_bFocusPrev = false; // PC 0x9B3A56
    bool ZHM3NextPrev::m_bFocusNext = false; // PC 0x9B3A57

    ZHM3NextPrev::ZHM3NextPrev()
    {
        m_iCurrentHint = 0;
    }

    ZHM3TrainingPrev::ZHM3TrainingPrev() = default;
    ZHM3TrainingNext::ZHM3TrainingNext() = default;

    Glacier::ZGUIElementLink ZHM3TrainingPrev::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_iType = 41;
        const auto link = ZNavigator::Setup(position, resources, parent);
        const uint32_t count = HintCount();
        m_iHint = GameData().m_BriefingControl.m_iCurrentHint;
        if (static_cast<uint32_t>(m_iHint) >= count && count)
            m_iHint = static_cast<int8_t>(count - 1);
        m_iCurrentHint = m_iHint;
        if (count <= 1 || GameData().m_BriefingControl.m_iCurrentHint == static_cast<int32_t>(count) - 1)
            m_pButton->Disable();
        else
            m_pButton->Enable();
        return link;
    }

    Glacier::ZGUIElementLink ZHM3TrainingNext::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_iType = 41;
        const auto link = ZNavigator::Setup(position, resources, parent);
        if (GameData().m_BriefingControl.m_iCurrentHint <= 0)
            m_pButton->Disable();
        else
            m_pButton->Enable();
        m_iHint = GameData().m_BriefingControl.m_iCurrentHint;
        m_iCurrentHint = m_iHint;
        return link;
    }

    void ZHM3TrainingPrev::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (!AcceptClick(m_pButton, event, Glacier::eZW_LEFT))
            return;
        const uint32_t count = HintCount();
        ++m_iCurrentHint;
        if (m_iCurrentHint == static_cast<int32_t>(count) - 1)
        {
            MenuSystem()->SetFocus();
            m_pButton->Disable();
            m_bFocusNext = true;
        }
        m_iHint = m_iCurrentHint;
        GameData().m_BriefingControl.m_iCurrentHint = m_iCurrentHint;
        MenuSystem()->GetTopWindow()->Invalidate();
    }

    void ZHM3TrainingNext::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (!AcceptClick(m_pButton, event, Glacier::eZW_RIGHT))
            return;
        if (!--m_iCurrentHint)
        {
            MenuSystem()->SetFocus();
            m_pButton->Disable();
            m_bFocusPrev = true;
        }
        m_iHint = m_iCurrentHint;
        GameData().m_BriefingControl.m_iCurrentHint = m_iCurrentHint;
        MenuSystem()->GetTopWindow()->Invalidate();
    }

    void ZHM3TrainingPrev::Update(bool)
    {
        const uint32_t count = HintCount();
        if (m_iHint == m_iCurrentHint || count <= 1)
            return;
        // PC tests against count here, not count - 1 (unlike Click/Setup).
        if (m_iCurrentHint == static_cast<int32_t>(count))
            m_pButton->Disable();
        else
            m_pButton->Enable();
        m_iHint = m_iCurrentHint;
        if (!Glacier::g_pSysInterface->m_bUseGameController && m_pButton->m_dwControlState != 32 && m_bFocusPrev)
        {
            m_bFocusPrev = false;
            m_pButton->GrabFocus();
        }
    }

    void ZHM3TrainingNext::Update(bool)
    {
        if (m_iHint == m_iCurrentHint || HintCount() <= 1)
            return;
        if (m_iCurrentHint)
            m_pButton->Enable();
        else
            m_pButton->Disable();
        m_iHint = m_iCurrentHint;
        if (!Glacier::g_pSysInterface->m_bUseGameController && m_pButton->m_dwControlState != 32 && m_bFocusNext)
        {
            m_bFocusNext = false;
            m_pButton->GrabFocus();
        }
    }
}
