#include <BloodMoney/Game/UI/Elements/ZMissingSpaceGameSizeTextBlock.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZMissingSpaceGameSizeTextBlock::SetText()
    {
        auto* menus = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        const char* format = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface", m_sText.c_str());
        Glacier::zstring text;
        text.format(format, menus->m_pSaveInterface->GetMissingSpace());
        Glacier::zstring withIcons;
        Glacier::g_pGameData->InsertIconsInText(withIcons, text.c_str(), false);
        m_pWinGroupText->SetText(withIcons.c_str());
    }
}
