#include <BloodMoney/Game/UI/Elements/ZNavigatorGeneric.h>

namespace Hitman
{
    void ZNavigatorGeneric::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZNavigator::readParams(params, elements);
        Glacier::GuiOption::readString(m_sID, "ID", params);
    }

    void ZNavigatorGeneric::Click(Glacier::eZWUserEvents, int, Glacier::ZXMLGUISystem*)
    {
        // PC vtable 0x7A5B04 uses the shared null callback, not ZNavigator::Click.
    }
}
