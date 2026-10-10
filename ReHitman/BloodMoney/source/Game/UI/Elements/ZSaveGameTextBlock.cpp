#include <BloodMoney/Game/UI/Elements/ZSaveGameTextBlock.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZSaveGameTextBlock::ZSaveGameTextBlock() = default;

    void ZSaveGameTextBlock::SetText()
    {
        auto* pMenuElements = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        auto* pList = pMenuElements->GetListDataInterface("SaveGameList");
        Glacier::zstring gameText;
        pList->Begin();
        pList->GetCellText(pMenuElements->m_pSaveInterface->GetSaveGameSlot(), 0, gameText);

        const char* pFormat = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface", m_sText.c_str());
        Glacier::zstring text;
        text.format(pFormat, gameText.c_str());
        m_pWinGroupText->SetText(text.c_str());
    }
}
