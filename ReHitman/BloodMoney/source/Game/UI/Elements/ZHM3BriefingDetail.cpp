#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetail.h>
#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstdlib>
#include <cstring>

namespace Hitman
{
    ZHM3BriefingDetail::ZHM3BriefingDetail()
        : m_pWhoOrWhat(nullptr), m_pPicture(nullptr), m_pAttributes(nullptr)
    {
    }

    Glacier::zstring ZHM3BriefingDetail::GetObjectiveAttribute(const char* objective, const char* attribute)
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        Glacier::zstring key;
        key.format("/%s/MissionObjectives/%s/%s", game.m_LevelLinking.GetCurrentLevelName(), objective, attribute);
        Glacier::zstring text;
        if (locale->HasResource(key.c_str()))
        {
            const char* label = locale->GetResourceText("AllLevels/Interface", attribute);
            text.append(label, static_cast<uint32_t>(std::strlen(label)));
            text.append(" ", 1);
            const char* value = locale->GetResourceText("", key.c_str());
            text.append(value, static_cast<uint32_t>(std::strlen(value)));
            text.append("\n", 1);
        }
        Glacier::zstring upper;
        ZActionMenuFade::AppendUppercaseText(upper, text.c_str());
        return upper;
    }

    Glacier::ZGUIElementLink ZHM3BriefingDetail::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto& briefing = game.m_BriefingControl;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* level = game.m_LevelLinking.GetCurrentLevelName();
        auto* green = game.m_pMenuElements->GetColorSet("Green");
        auto* yellow = game.m_pMenuElements->GetColorSet("Yellow");
        auto* window = reinterpret_cast<Glacier::IWindowInterface*>(
            game.m_pMenuElements->m_pXMLGUISystem->GetTopWindow()->GetTopSubWindow());
        Glacier::zstring objective(window->GetName());
        const int32_t objectiveId = std::atoi(objective.c_str());
        const char* changedPath = briefing.GetChangedObjectivePath(objectiveId);
        if (changedPath && *changedPath)
            objective = Glacier::zstring(changedPath);
        const bool specialPicture = level && std::strcmp(level, "M04") == 0 &&
            (objectiveId == 2 || objectiveId == 5 || objectiveId == 6);
        Glacier::zstring picture;
        if (specialPicture)
            picture = objective;
        else
            picture.format("%sPicture", objective.c_str());
        Glacier::ZVector2 textPosition{position[0] + 4.0f, position[1] - 8.0f};
        m_pPicture = resources->GetGraphic(textPosition, m_pColorSet, parent,
            picture.c_str(), Glacier::ELEFT, -1);
        textPosition.y += m_pPicture ? 98.0f : 32.0f;
        textPosition.x -= 2.0f;
        const Glacier::ZVector2 titlePosition{
            textPosition.x + (m_pPicture ? 80.0f : 0.0f), textPosition.y - 20.0f};
        m_pWhoOrWhat = resources->GetTextGroup(titlePosition, green, parent, 128, Glacier::FT_MENU, true, Glacier::ELEFT);
        Glacier::zstring key;
        if (changedPath && *changedPath)
            key.format("%s/MissionObjectives/%s/WhoOrWhat", level, changedPath);
        else
            key.format("%s/MissionObjectives/%d/WhoOrWhat", level, objectiveId);
        if (locale->HasResource(key.c_str()))
        {
            Glacier::zstring upper;
            ZActionMenuFade::AppendUppercaseText(upper, locale->GetResourceText("", key.c_str()));
            m_pWhoOrWhat->SetText(upper.c_str());
        }
        key.format("/%s/MissionObjectives/%s/ObjectiveDetail", level, objective.c_str());
        if (m_pTextSlider)
        {
            m_pTextSlider->m_pColorSet = yellow;
            float sliderPosition[]{textPosition.x, textPosition.y};
            m_pTextSlider->Setup(sliderPosition, resources, parent);
            m_pTextSlider->m_iLineCount = m_pPicture ? 10 : 12;
            m_pTextSlider->SetText(locale->GetResourceText("", key.c_str()));
        }
        Glacier::zstring attributes;
        const char* attributeNames[]{"Height", "Weight", "Hair", "Age"};
        for (const char* attribute : attributeNames)
        {
            const auto text = GetObjectiveAttribute(objective.c_str(), attribute);
            attributes.append(text.c_str(), text.length());
        }
        const Glacier::ZVector2 attributePosition{position[0] + 258.0f, position[1] + 28.0f};
        m_pAttributes = resources->GetTextGroup(attributePosition, green, parent, 128, Glacier::FT_MENU, true, Glacier::ELEFT);
        if (!attributes.empty())
        {
            Glacier::zstring upper;
            ZActionMenuFade::AppendUppercaseText(upper, attributes.c_str());
            m_pAttributes->SetLineSpacing(-5);
            m_pAttributes->SetText(upper.c_str());
        }
        return {};
    }

    void ZHM3BriefingDetail::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        resources->ReleaseTextGroup(m_pAttributes);
        resources->ReleaseTextGroup(m_pWhoOrWhat);
        if (m_pPicture)
            resources->ReleaseGraphic(m_pPicture);
        m_pAttributes = nullptr;
        m_pPicture = nullptr;
        if (m_pTextSlider)
            m_pTextSlider->ReleaseResources(resources);
    }
}
