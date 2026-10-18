#include <BloodMoney/Game/UI/Elements/ZHM3Objectives.h>
#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZHM3Objectives::ZHM3Objectives() : m_pObjectives{}, m_pStatus{} {}

    Glacier::ZGUIElementLink ZHM3Objectives::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        const auto link = ZNavigator::Setup(position, resources, parent);
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto& briefing = game.m_BriefingControl;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        m_pParent = parent;
        m_pResources = resources;
        m_vPosition = {position[0], position[1]};
        auto* green = game.m_pMenuElements->GetColorSet("Green");
        auto* white = game.m_pMenuElements->GetColorSet("White");
        game.m_pMenuElements->GetColorSet("UltraWhite");
        int32_t row = 0;
        for (int32_t i = 0; i < 6; ++i)
        {
            if (!briefing.ObjectiveExists(i + 1, false))
            {
                m_pArrows[i] = nullptr;
                continue;
            }
            const Glacier::ZVector2 textPosition{position[0] + 8.0f, position[1] + row - 44.0f};
            row += 18;
            const Glacier::ZVector2 statusPosition{textPosition.x + 220.0f, textPosition.y};
            m_pObjectives[i] = resources->GetTextGroup(textPosition, green, parent,
                128, Glacier::FT_MENU, true, static_cast<Glacier::EAlignment>(1));
            m_pStatus[i] = resources->GetTextGroup(statusPosition, white, parent,
                128, Glacier::FT_MENU, true, static_cast<Glacier::EAlignment>(1));
            Glacier::zstring key;
            const char* changedPath = briefing.m_aszChangedObjectivePaths[i];
            const char* changedText = briefing.m_aszChangedObjectiveTexts[i];
            if (changedPath && *changedPath)
                key.format("/%s/MissionObjectives/%s/Objective", game.m_LevelLinking.GetCurrentLevelName(), changedPath);
            else
                key.format("/%s/MissionObjectives/%d/Objective", game.m_LevelLinking.GetCurrentLevelName(), i + 1);
            const char* text = changedText && *changedText ? changedText : locale->GetResourceText("", key.c_str());
            Glacier::zstring upper;
            ZActionMenuFade::AppendUppercaseText(upper, text);
            m_pObjectives[i]->SetText(upper.c_str());
            const bool completed = briefing.IsObjectiveCompleted(i + 1);
            const Glacier::ZVector2 arrowPosition{statusPosition.x - 20.0f, statusPosition.y - 12.0f};
            m_pArrows[i] = resources->GetGraphic(arrowPosition, white, parent,
                completed ? "BriefingCompletedArrow*" : "BriefingNotCompletedArrow*",
                static_cast<Glacier::EAlignment>(1), -1);
            m_pStatus[i]->SetText(locale->GetResourceText("AllLevels/Interface", completed ? "Completed" : "NotCompleted"));
        }
        return link;
    }

    void ZHM3Objectives::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        for (int32_t i = 0; i < 6; ++i)
        {
            resources->ReleaseTextGroup(m_pObjectives[i]);
            m_pObjectives[i] = nullptr;
            resources->ReleaseTextGroup(m_pStatus[i]);
            m_pStatus[i] = nullptr;
            resources->ReleaseGraphic(m_pArrows[i]);
            m_pArrows[i] = nullptr;
        }
        ZNavigator::ReleaseResources(resources);
    }
}
