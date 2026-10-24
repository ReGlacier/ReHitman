#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGraphic.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <Glacier/GUI/XMLInterface/Elements/ZXMLFrame.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIToggle.h>
#include <Glacier/GUI/XMLInterface/Elements/ZCheckBox.h>
#include <Glacier/GUI/XMLInterface/Elements/ZToggleText.h>
#include <Glacier/GUI/XMLInterface/Elements/ZToggleTextSimple.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUISlider.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUISliderText.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindowTimer.h>
#include <Glacier/GUI/XMLInterface/Elements/ZCloseWindow.h>
#include <Glacier/GUI/XMLInterface/Elements/ZCloseAndDeleteTextMessage.h>
#include <Glacier/GUI/XMLInterface/Elements/ZCloseAndDeleteVoiceMessage.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOpenSubwindow.h>
#include <Glacier/GUI/XMLInterface/Elements/ZQuitGame.h>
#include <Glacier/GUI/XMLInterface/Elements/ZAnimation.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIEdit.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUITable.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIList.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIVirtualKeyboard.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/System/ZStandardMenuFactory.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/Windows/ZComponentWindow.h>
#include <Glacier/GUI/XMLInterface/Windows/ZStandardWindow.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>


namespace Glacier
{
    ZListDataInterface* ZStandardMenuFactory::GetListDataInterface(const char*)
    {
        return nullptr;
    }

    ITableDataInterface* ZStandardMenuFactory::GetTableDataInterface(const char*)
    {
        return nullptr;
    }

    IWindowInterface* ZStandardMenuFactory::WindowFactory(const char* pszType, ZMenuElements* pMenuElements)
    {
        if (strcmp(pszType, "Standard") == 0)
            return ZUniMemory::New<ZStandardWindow>(pMenuElements);

        if (strcmp(pszType, "Component") == 0)
            return ZUniMemory::New<ZComponentWindow>(pMenuElements);

        ZASSERT(false);
        return nullptr;
    }

    IGUIElement* ZStandardMenuFactory::GUIElementFactory(const char* pszType)
    {
        if (strcmp(pszType, "ZGuiEdit") == 0)
            return ZUniMemory::New<ZGUIEdit>();

        if (strcmp(pszType, "ZGUIVirtualKeyboard") == 0)
            return ZUniMemory::New<ZGUIVirtualKeyboard>();

        if (strcmp(pszType, "ToggleText") == 0)
            return ZUniMemory::New<ZToggleText>();

        if (strcmp(pszType, "ToggleTextSimple") == 0)
            return ZUniMemory::New<ZToggleTextSimple>();

        if (strcmp(pszType, "Slider") == 0)
            return ZUniMemory::New<ZGUISlider>();

        if (strcmp(pszType, "SliderText") == 0)
            return ZUniMemory::New<ZGUISliderText>();

        if (strcmp(pszType, "CloseWindow") == 0)
            return ZUniMemory::New<ZCloseWindow>();

        if (strcmp(pszType, "CloseAndDeleteTextMessage") == 0)
            return ZUniMemory::New<ZCloseAndDeleteTextMessage>();

        if (strcmp(pszType, "CloseAndDeleteVoiceMessage") == 0)
            return ZUniMemory::New<ZCloseAndDeleteVoiceMessage>();

        if (strcmp(pszType, "OpenWindow") == 0)
            return ZUniMemory::New<ZOpenWindow>();

        if (strcmp(pszType, "OpenWindowTimer") == 0)
            return ZUniMemory::New<ZOpenWindowTimer>();

        if (strcmp(pszType, "QuitGame") == 0)
            return ZUniMemory::New<ZQuitGame>();

        if (strcmp(pszType, "TextBlock") == 0)
            return ZUniMemory::New<ZTextBlock>();

        if (strcmp(pszType, "TextBlockSpeech") == 0)
            return ZUniMemory::New<ZTextBlockSpeech>();

        if (strcmp(pszType, "Graphic") == 0)
            return ZUniMemory::New<ZGraphic>();

        if (strcmp(pszType, "OpenSubwindow") == 0)
            return ZUniMemory::New<ZOpenSubwindow>();

        if (strcmp(pszType, "Frame") == 0)
            return ZUniMemory::New<ZXMLFrame>();

        if (strcmp(pszType, "GUIList") == 0)
            return ZUniMemory::New<ZGUIList>();

        if (strcmp(pszType, "GUITable") == 0)
            return ZUniMemory::New<ZGUITable>();

        if (strcmp(pszType, "Animation") == 0)
            return ZUniMemory::New<ZAnimation>();

        if (strcmp(pszType, "GUIToggle") == 0)
            return ZUniMemory::New<ZGUIToggle>();

        if (strcmp(pszType, "CheckBox") == 0)
            return ZUniMemory::New<ZCheckBox>();

        return nullptr;
    }
}
