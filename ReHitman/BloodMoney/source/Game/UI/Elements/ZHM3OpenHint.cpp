#include <BloodMoney/Game/UI/Elements/ZHM3OpenHint.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <cstring>

namespace Hitman
{
    ZHM3OpenHint::ZHM3OpenHint() = default;

    Glacier::ZGUIElementLink ZHM3OpenHint::Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup)
    {
        Glacier::ZGUIElementLink link = Glacier::ZNavigator::Setup(pfPos, pResourceManager, pGroup);
        const auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const char* pLevelName = pGameData->m_LevelLinking.GetCurrentLevelName();
        if (pLevelName && _stricmp(pLevelName, "M13") == 0)
            m_pButton->Disable();
        return link;
    }
}
