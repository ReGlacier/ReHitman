#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadScene.h>

namespace Hitman
{
    class ZStartMission : public ZLoadScene
    {
    public:
        ZStartMission();

        void Click(Glacier::eZWUserEvents event, int subId, Glacier::ZXMLGUISystem* gui) override;
    };

    RE_VERIFY_SIZE(ZStartMission, 0xA4);
    RE_VERIFY_OFFSET(ZStartMission, m_iActivateButton, 0x6C);
    RE_VERIFY_OFFSET(ZStartMission, m_sScene, 0x98);
}
