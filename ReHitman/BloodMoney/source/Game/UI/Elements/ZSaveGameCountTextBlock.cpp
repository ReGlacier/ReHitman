#include <BloodMoney/Game/UI/Elements/ZSaveGameCountTextBlock.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZSaveGameCountTextBlock::ZSaveGameCountTextBlock() = default;

    int ZSaveGameCountTextBlock::GetSaveGameCount() const
    {
        return static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_pSaveInterface->GetNumOfGameInfo();
    }

    void ZSaveGameCountTextBlock::Update(bool)
    {
        if (m_iLastSaveGameCount != GetSaveGameCount())
            SetText();
    }

    void ZSaveGameCountTextBlock::SetText()
    {
        m_iLastSaveGameCount = GetSaveGameCount();
        const char* pFormat = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface", m_sText.c_str());
        Glacier::zstring text;
        text.format(pFormat, m_iLastSaveGameCount);
        m_pWinGroupText->SetText(text.c_str());
    }
}
