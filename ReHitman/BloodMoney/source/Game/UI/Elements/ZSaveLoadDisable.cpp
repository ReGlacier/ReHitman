#include <BloodMoney/Game/UI/Elements/ZSaveLoadDisable.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    ZSaveLoadDisable::ZSaveLoadDisable() = default;

    Glacier::ZGUIElementLink ZSaveLoadDisable::Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup)
    {
        Glacier::ZGUIElementLink link = Glacier::ZNavigator::Setup(pfPos, pResourceManager, pGroup);
        const char* pSceneName = Glacier::g_pSysInterface->m_pEngineData->GetSceneName();
        const auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const char* pLevelName = pGameData->m_LevelLinking.GetCurrentLevelName();
        if ((pSceneName && std::strcmp(pSceneName, "HideOut") != 0) ||
            (pLevelName && std::strcmp(pLevelName, "M13") == 0))
        {
            m_pButton->Disable();
        }
        return link;
    }
}
