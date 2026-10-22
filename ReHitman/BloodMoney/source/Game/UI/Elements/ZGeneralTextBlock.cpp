#include <BloodMoney/Game/UI/Elements/ZGeneralTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZHeader.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZHeader::SetText()
    {
        auto* locale = Glacier::g_pEngineData->m_pLocaleResources;
        const char* text;
        if (m_sText.empty())
        {
            auto* window = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->GetTopWindow();
            text = locale->GetResourceText("AllLevels/Interface/Headers", window->GetName());
        }
        else
        {
            text = locale->GetResourceText("AllLevels/Interface", m_sText.c_str());
        }
        m_pWinGroupText->SetText(text);
    }

    ZGeneralTextBlock::ZGeneralTextBlock() = default;
    ZGeneralTextBlock::~ZGeneralTextBlock() = default;
    void ZGeneralTextBlock::SetText(const char* text)
    {
        m_str = Glacier::zstring(text);
    }
    void ZGeneralTextBlock::Update(bool)
    {
        m_pWinGroupText->SetText(m_str.c_str());
    }
}
