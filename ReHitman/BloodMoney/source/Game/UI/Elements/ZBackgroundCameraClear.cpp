#include <BloodMoney/Game/UI/Elements/ZBackgroundCameraClear.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    ZBackgroundCameraClear::ZBackgroundCameraClear()
        : m_bUseAlways(false)
        , m_bClear(true)
        , m_bRestore(false)
        , m_bPreviousClear(false)
    {
    }

    void ZBackgroundCameraClear::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        IGUIElement::readParams(ppParams, pElems);
        Glacier::GuiOption::readBool(&m_bClear, ppParams, "Clear", false);
        Glacier::GuiOption::readBool(&m_bRestore, ppParams, "Restore", false);
        Glacier::GuiOption::readBool(&m_bUseAlways, ppParams, "UseAlways", false);
    }

    bool ZBackgroundCameraClear::Use()
    {
        return Glacier::g_pGameData->IsFrontEnd() || m_bUseAlways;
    }

    Glacier::ZGUIElementLink ZBackgroundCameraClear::Setup(float*, Glacier::ZResourceManager*, Glacier::ZWINGROUP*)
    {
        Glacier::ZXMLGUISystem* pGUI = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        pGUI->Set2DBackgroundCamClear(m_bClear);
        m_bPreviousClear = pGUI->Get2DBackgroundCamClear();
        return Glacier::ZGUIElementLink();
    }

    void ZBackgroundCameraClear::ReleaseResources(Glacier::ZResourceManager*)
    {
        if (m_bRestore)
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->Set2DBackgroundCamClear(m_bPreviousClear);
    }
}
