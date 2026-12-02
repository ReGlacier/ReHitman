#include <BloodMoney/Game/UI/Elements/ZCreateProfile.h>
#include <BloodMoney/Game/UI/Elements/ZEnterProfileName.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>

namespace Hitman
{
    void ZCreateProfile::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZNavigator::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sWindow, "Window", ppParams);
        Glacier::GuiOption::readString(m_sEmptyProfileNameMenu, "EmptyProfileNameMenu", ppParams);
    }

    void ZCreateProfile::Click(Glacier::eZWUserEvents eEvent, int, Glacier::ZXMLGUISystem*)
    {
        if (eEvent != m_iActivateButton)
            return;

        auto* pEnterProfileName = static_cast<ZEnterProfileName*>(
            Glacier::g_pGameData->m_pMenuElements->GetGUIElement("EnterProfileName"));
        if (pEnterProfileName)
            pEnterProfileName->Submit();
    }
}
