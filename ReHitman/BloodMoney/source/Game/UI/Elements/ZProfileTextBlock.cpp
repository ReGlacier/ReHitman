#include <BloodMoney/Game/UI/Elements/ZProfileTextBlock.h>

#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZProfileTextBlock::SetText()
    {
        const char* pszFormat = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface", m_sText.c_str());
        const auto* pGameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);

        Glacier::zstring text;
        text.format(pszFormat, reinterpret_cast<const char*>(pGameData->m_LevelLinking.m_Profile));
        m_pWinGroupText->SetText(text.c_str());
    }

    void ZMaxProfileTextBlock::SetText()
    {
        const char* pszFormat = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface", m_sText.c_str());
        auto* pMenuElements = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);

        Glacier::zstring text;
        text.format(pszFormat, pMenuElements->m_pSaveInterface->GetMaxNumberOfProfiles());
        m_pWinGroupText->SetText(text.c_str());
    }
}
