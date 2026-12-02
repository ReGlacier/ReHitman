#include <BloodMoney/Game/UI/Elements/ZHM3ObjectivesBrief.h>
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
    ZHM3ObjectivesBrief::ZHM3ObjectivesBrief() : m_pObjectives{} {}

    Glacier::ZGUIElementLink ZHM3ObjectivesBrief::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        const auto link = ZNavigator::Setup(position, resources, parent);
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        m_pParent = parent;
        m_pResources = resources;
        auto* green = game.m_pMenuElements->GetColorSet("Green");
        int32_t row = 0;
        for (int32_t i = 0; i < 6; ++i)
        {
            if (!game.m_BriefingControl.ObjectiveExists(i + 1, false))
                continue;
            const Glacier::ZVector2 textPosition{position[0] + 155.0f, position[1] + row - 35.0f};
            row += 18;
            m_pObjectives[i] = resources->GetTextGroup(textPosition, green, parent,
                128, Glacier::FT_MENU, true, static_cast<Glacier::EAlignment>(2));
            Glacier::zstring key;
            key.format("/%s/MissionObjectives/%d/Objective", game.m_LevelLinking.GetCurrentLevelName(), i + 1);
            const char* text = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", key.c_str());
            Glacier::zstring upper;
            ZActionMenuFade::AppendUppercaseText(upper, text);
            m_pObjectives[i]->SetText(upper.c_str());
        }
        return link;
    }

    void ZHM3ObjectivesBrief::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        for (auto*& objective : m_pObjectives)
        {
            resources->ReleaseTextGroup(objective);
            objective = nullptr;
        }
        ZNavigator::ReleaseResources(resources);
    }
}
