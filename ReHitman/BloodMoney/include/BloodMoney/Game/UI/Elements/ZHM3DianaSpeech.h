#pragma once

#include <BloodMoney/Game/UI/Elements/ZHM3GuiElementContainingTextSlider.h>

namespace Hitman
{
    class ZHM3DianaSpeech : public ZHM3GuiElementContainingTextSlider
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;
    };
    RE_VERIFY_SIZE(ZHM3DianaSpeech, 0x70);
}
