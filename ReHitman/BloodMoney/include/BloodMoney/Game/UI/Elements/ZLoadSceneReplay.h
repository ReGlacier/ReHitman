#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadScene.h>

namespace Hitman
{
    class ZLoadSceneReplay : public ZLoadScene
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;

        Glacier::zstring m_sReplayScene; // +0xA4
    };
    RE_VERIFY_SIZE(ZLoadSceneReplay, 0xB0);
    RE_VERIFY_OFFSET(ZLoadSceneReplay, m_sReplayScene, 0xA4);
}
