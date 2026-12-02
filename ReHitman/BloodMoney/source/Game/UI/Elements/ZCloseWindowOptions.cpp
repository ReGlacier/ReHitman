#include <BloodMoney/Game/UI/Elements/ZCloseWindowOptions.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/IOptionsInterface.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZCloseWindowOptions::ZCloseWindowOptions()
        : m_bSaveOptions(false)
        , m_bSaveToMainIni(false)
    {
    }

    void ZCloseWindowOptions::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        Glacier::ZCloseWindow::readParams(ppParams, pElems);
        Glacier::GuiOption::readBool(&m_bSaveOptions, ppParams, "SaveOptions", false);
        Glacier::GuiOption::readBool(&m_bSaveToMainIni, ppParams, "SaveToMainIni", false);
    }

    void ZCloseWindowOptions::Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI)
    {
        if (eEvent == static_cast<Glacier::eZWUserEvents>(m_iActivateButton))
        {
            auto* pMenuElements = Glacier::g_pGameData->m_pMenuElements;
            if (m_bSaveToMainIni)
            {
                pMenuElements->GetOptionsInterface()->ApplyOptions();
                Glacier::g_pSysInterface->GetConfiguration()->Save();
            }
            if (m_bSaveOptions)
                static_cast<ZHM3MenuElements*>(pMenuElements)->m_pSaveInterface->SaveSettings();
        }
        Glacier::ZCloseWindow::Click(eEvent, iSubId, pGUI);
    }
}
