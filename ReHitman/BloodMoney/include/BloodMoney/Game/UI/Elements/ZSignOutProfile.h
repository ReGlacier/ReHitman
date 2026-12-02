#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    class ZSignOutProfile : public Glacier::ZOpenWindow
    {
    public:
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;
    };

    RE_VERIFY_SIZE(ZSignOutProfile, 0xB8);
}
