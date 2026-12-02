#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetailButton.h>
#include <BloodMoney/Game/UI/Elements/ZHM3GuiElementContainingTextSlider.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    int32_t ZHM3BriefingDetailButton::m_iNextObjective = 1;
    int32_t ZHM3BriefingDetailButton::m_iNextTarget = 1;

    ZHM3BriefingDetailButton::ZHM3BriefingDetailButton()
    {
    }

    bool ZHM3BriefingDetailButton::Use()
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        m_iObjective = 0;
        if (game.m_BriefingControl.ObjectiveExists(m_iNextObjective, false))
            m_iObjective = m_iNextObjective;
        if (++m_iNextObjective == 7)
        {
            m_iNextObjective = 1;
            m_iNextTarget = 1;
        }
        return m_iObjective > 0;
    }

    Glacier::ZGUIElementLink ZHM3BriefingDetailButton::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        auto link = ZNavigator::Setup(position, resources, parent);
        link.m_fSizeY = 22.0f;
        return link;
    }

    void ZHM3BriefingDetailButton::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != 127 && static_cast<int>(event) != m_iActivateButton)
            return;
        auto* system = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        auto* window = reinterpret_cast<Glacier::IWindowInterface*>(system->GetTopWindow()->GetTopSubWindow());
        for (auto* element : *window->GetCurrentElements())
        {
            if (std::strcmp(element->GetName(), "BriefingDetail") == 0)
                static_cast<ZHM3GuiElementContainingTextSlider*>(element)->SetText();
        }
    }

    void ZHM3BriefingDetailButton::SetText()
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* green = game.m_pMenuElements->GetColorSet("Green");
        auto* red = game.m_pMenuElements->GetColorSet("Red");
        if (!m_iObjective)
            return;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* changedPath = game.m_BriefingControl.GetChangedObjectivePath(m_iObjective);
        Glacier::zstring key;
        if (changedPath && *changedPath)
            key.format("%s/MissionObjectives/%s/Type", game.m_LevelLinking.GetCurrentLevelName(), changedPath);
        else
            key.format("%s/MissionObjectives/%d/Type", game.m_LevelLinking.GetCurrentLevelName(), m_iObjective);
        Glacier::zstring text;
        auto* colors = green;
        if (locale->HasResource(key.c_str()))
        {
            const char* type = locale->GetResourceText("", key.c_str());
            struct ObjectiveType
            {
                const char* Code;
                EBriefingDetailType Type;
                const char* Label;
                bool Green;
            };
            static constexpr ObjectiveType types[]{
                {"T", eBriefingTypeTarget, "Target", true},
                {"R", eBriefingTypeRetrieve, "Retrieve", false},
                {"E", eBriefingTypeEscape, "Escape", false},
                {"D", eBriefingTypeDispose, "Dispose", false},
                {"P", eBriefingTypeProtect, "Protect", false},
                {"O", eBriefingTypeOptional, "Optional", true},
            };
            for (const auto& entry : types)
            {
                if (std::strcmp(type, entry.Code) != 0)
                    continue;
                game.m_LevelLinking.m_eBriefingDetailType = entry.Type;
                text = Glacier::zstring(locale->GetResourceText("AllLevels/Interface", entry.Label));
                colors = entry.Green ? green : red;
                break;
            }
        }
        // PC checks the string's allocated buffer, including an empty localized label.
        if (text.m_pData)
        {
            if (game.m_LevelLinking.m_eBriefingDetailType == eBriefingTypeTarget)
            {
                Glacier::zstring number;
                number.format(" %d", m_iNextTarget++);
                text.append(number.c_str(), number.length());
            }
            text.append("\n", 1);
        }
        SetLineSpace(m_pButton, -8);
        ChangeColorSet(m_pButton, colors);
        m_pButton->SetText(text.c_str());
    }
}
