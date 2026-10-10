#include <BloodMoney/Game/UI/Elements/ZSaveGameSizeTextBlock.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZSaveGameSizeTextBlock::ZSaveGameSizeTextBlock() = default;

    void ZSaveGameSizeTextBlock::SetText()
    {
        auto* pElems = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        const int size = pElems->m_pSaveInterface->GetSaveGameSize();
        const char* pFormat = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface", m_sText.c_str());
        int substitutions = 0;
        for (const char* p = pFormat; *p; ++p)
            substitutions += *p == '%';

        Glacier::zstring text(pFormat);
        if (substitutions == 1)
            text.format(pFormat, size);
        else if (substitutions == 2)
            text.format(pFormat, size, size);
        m_pWinGroupText->SetText(text.c_str());
    }
}
