#include <BloodMoney/Game/UI/Elements/ZHM3HintButton.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    int32_t ZHM3HintButton::m_iNextHint = 1;

    ZHM3HintButton::ZHM3HintButton()
    {
    }

    bool ZHM3HintButton::Use()
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        m_iHint = 0;
        if (game.m_BriefingControl.HintExists(m_iNextHint) &&
            (m_iNextHint == 1 || game.m_LevelLinking.IsHintPurchased(static_cast<int8_t>(m_iNextHint - 1))))
            m_iHint = m_iNextHint;
        if (++m_iNextHint == 9)
            m_iNextHint = 1;
        return m_iHint > 0;
    }

    Glacier::ZGUIElementLink ZHM3HintButton::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        auto link = ZNavigator::Setup(position, resources, parent);
        link.m_fSizeY = 22.0f;
        return link;
    }

    void ZHM3HintButton::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != 127 && static_cast<int>(event) != m_iActivateButton)
            return;
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto& linking = game.m_LevelLinking;
        if (linking.IsHintPurchased(static_cast<int8_t>(m_iHint)))
            Glacier::ZEngineDataBase::GetGlobalCom()->SetVal("bNoButtonSound", true);
        else if (linking.GetHitmanMoney() >= 3500)
        {
            linking.PurchaseHint(static_cast<int8_t>(m_iHint));
            linking.IncMoney(-3500);
            game.m_pMenuElements->m_pXMLGUISystem->GetTopWindow()->Invalidate();
        }
    }

    void ZHM3HintButton::SetText()
    {
        auto* menus = Glacier::g_pGameData->m_pMenuElements;
        auto* green = menus->GetColorSet("Green");
        menus->GetColorSet("Red");
        if (!m_iHint)
            return;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* key = "AllLevels/Interface/Hint";
        if (!locale->HasResource(key))
            return;
        Glacier::zstring text(locale->GetResourceText("", key));
        Glacier::zstring number;
        number.format(" %d", m_iHint);
        text.append(number.c_str(), number.length());
        SetLineSpace(m_pButton, -5);
        ChangeColorSet(m_pButton, green);
        m_pButton->SetText(text.c_str());
    }
}
