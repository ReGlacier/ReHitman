#include <BloodMoney/Game/UI/Elements/ZHM3HintDetail.h>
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

namespace Hitman
{
    ZHM3HintDetail::ZHM3HintDetail() : m_pText(nullptr)
    {
    }

    Glacier::ZGUIElementLink ZHM3HintDetail::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* yellow = game.m_pMenuElements->GetColorSet("Yellow");
        const Glacier::ZVector2 textPosition{position[0] + 2.0f, position[1] + 5.0f};
        m_pText = resources->GetTextGroup(textPosition, yellow, parent, 128,
            Glacier::FT_TEXT, true, Glacier::ELEFT);
        auto* window = reinterpret_cast<Glacier::IWindowInterface*>(
            game.m_pMenuElements->m_pXMLGUISystem->GetTopWindow()->GetTopSubWindow());
        const char* name = window->GetName();
        const char* number = name;
        while (*number && (*number < '0' || *number > '9'))
            ++number;
        const auto hint = static_cast<int8_t>(std::atoi(number));
        Glacier::zstring key;
        if (game.m_LevelLinking.IsHintPurchased(hint))
            key.format("/%s/MissionObjectives/Hints/%s", game.m_LevelLinking.GetCurrentLevelName(), name);
        else
            key = Glacier::zstring("/AllLevels/Interface/BuyIntel");
        SetLineWidth(m_pText, 200);
        SetLineSpace(m_pText, -5);
        m_pText->SetText(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", key.c_str()));
        return {};
    }

    void ZHM3HintDetail::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        resources->ReleaseTextGroup(m_pText);
        m_pText = nullptr;
    }
}
