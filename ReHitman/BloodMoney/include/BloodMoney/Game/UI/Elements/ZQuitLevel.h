#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadScene.h>

namespace Hitman
{
    class ZQuitLevel : public ZLoadScene
    {
    public:
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;
    };

    RE_VERIFY_SIZE(ZQuitLevel, 0xA4);
}
