#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadScene.h>

namespace Hitman
{
    class ZLoadSceneUncomplete : public ZLoadScene
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZLoadSceneUncomplete, 0xA4);
}
