#pragma once

#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>

namespace Hitman
{
    class ZTextSliderGeneric : public ZTextSlider
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;

        Glacier::zstring m_sID; // +0xD8
    };
    RE_VERIFY_SIZE(ZTextSliderGeneric, 0xE4);
    RE_VERIFY_OFFSET(ZTextSliderGeneric, m_sID, 0xD8);
}
